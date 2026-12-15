namespace updates
{
    juce::String thisPlatform()
    {
       #if JUCE_MAC
        return "mac";
       #elif JUCE_WINDOWS
        return "windows";
       #else
        return {};
       #endif
    }

    std::optional<Release> releaseInReply (const juce::String& reply, const juce::String& platform)
    {
        if (reply.getNumBytesAsUTF8() > largestReleaseBytes)
            return std::nullopt;

        juce::var parsed;

        if (juce::JSON::parse (reply, parsed).failed() || ! parsed.isObject())
            return std::nullopt;

        const auto version = parsed["version"];

        if (! version.isString() || ! isVersion (version.toString()))
            return std::nullopt;

        Release release { .version = version.toString() };

        if (parsed["notes"].isString())
            release.notes = parsed["notes"].toString();

        if (const auto* downloads = parsed["downloads"].getArray(); downloads != nullptr && platform.isNotEmpty())
            release.hasInstaller = downloads->contains (juce::var (platform));

        return release;
    }

    static constexpr int chunkBytes = 64 * 1024;

    // As Plugin-Installer-Builder names them
    static juce::String installerSuffix (const juce::String& platform)
    {
        return platform == "mac" ? "macOS.dmg" : "Windows.exe";
    }

    UpdateDownload::Config UpdateDownload::configFor (const juce::String& page)
    {
        return { .page = page,
                 .fileStem = fromConfig (config::companyName) + "-" + fromConfig (config::productName),
                 .folder = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads") };
    }

    UpdateDownload::UpdateDownload (Config configToUse)
        : juce::Thread ("Update download"), config (std::move (configToUse))
    {
    }

    UpdateDownload::~UpdateDownload()
    {
        signalThreadShouldExit();
        cancel();

        // A request that couldn't be cancelled ends at its timeout
        stopThread (-1);
    }

    UpdateDownload::Status UpdateDownload::status() const
    {
        const juce::ScopedLock lock (statusLock);
        return current;
    }

    void UpdateDownload::setProgress (double progress)
    {
        {
            const juce::ScopedLock lock (statusLock);
            current.progress = progress;
        }

        sendChangeMessage();
    }

    void UpdateDownload::start (Job jobToRun)
    {
        // One that has set its last stage is only finishing
        waitForThreadToExit (-1);

        job = jobToRun;
        startThread();
    }

    void UpdateDownload::run()
    {
        if (job == Job::ask)
            fetchRelease();
        else
            fetchInstaller();
    }

    //==============================================================================
    bool UpdateDownload::startAsking (const juce::String& versionHeard)
    {
        {
            const juce::ScopedLock lock (statusLock);

            // A download under way, or saved and still there, is what to show
            const auto stillSaved = current.stage == Stage::saved && current.release.version == versionHeard && current.file.existsAsFile();

            if (current.stage == Stage::asking || current.stage == Stage::downloading || stillSaved)
                return false;

            current = { .stage = Stage::asking, .release = { .version = versionHeard } };
        }

        sendChangeMessage();
        return true;
    }

    void UpdateDownload::ask (const juce::String& versionHeard)
    {
        if (startAsking (versionHeard))
            start (Job::ask);
    }

    void UpdateDownload::askNow (const juce::String& versionHeard)
    {
        if (startAsking (versionHeard))
            fetchRelease();
    }

    void UpdateDownload::fetchRelease()
    {
        const auto address = releaseAddress();
        const auto reply = config.fetch != nullptr ? config.fetch (address) : fetchFromWebsite (address);
        const auto release = reply.has_value() ? releaseInReply (*reply, config.platform) : std::nullopt;

        {
            const juce::ScopedLock lock (statusLock);

            // The website's two replies can be a day apart
            if (release.has_value() && ! isNewer (current.release.version, release->version))
                current.release = *release;

            current.stage = Stage::ready;
        }

        sendChangeMessage();
    }

    //==============================================================================
    bool UpdateDownload::startDownloading()
    {
        {
            const juce::ScopedLock lock (statusLock);

            if (current.stage != Stage::ready || ! current.release.hasInstaller)
                return false;

            current.stage = Stage::downloading;
            current.progress = -1.0;
        }

        cancelled = false;
        sendChangeMessage();
        return true;
    }

    void UpdateDownload::download()
    {
        if (startDownloading())
            start (Job::download);
    }

    void UpdateDownload::downloadNow()
    {
        if (startDownloading())
            fetchInstaller();
    }

    void UpdateDownload::cancel()
    {
        cancelled = true;

        const juce::ScopedLock lock (requestLock);

        if (request != nullptr)
            request->cancel();
    }

    void UpdateDownload::fetchInstaller()
    {
        const auto version = status().release.version;
        const auto target = config.folder.getChildFile (config.fileStem + "-" + version + "-" + installerSuffix (config.platform));

        // Told a whole percent at a time
        const Progress progress = [this, lastPercent = -1] (juce::int64 bytesSoFar, juce::int64 bytesInAll) mutable
        {
            if (cancelled || threadShouldExit() || bytesSoFar > largestInstallerBytes)
                return false;

            const auto percent = bytesInAll > 0 ? juce::jlimit (0, 100, juce::roundToInt (100.0 * static_cast<double> (bytesSoFar) / static_cast<double> (bytesInAll))) : -1;

            if (percent != std::exchange (lastPercent, percent))
                setProgress (percent < 0 ? -1.0 : percent / 100.0);

            return true;
        };

        auto saved = false;

        // A folder that isn't there or can't be written, as in a sandboxed host, saves nothing
        if (config.folder.isDirectory())
        {
            juce::TemporaryFile partial (target, juce::TemporaryFile::useHiddenFile);
            auto fetched = false;

            if (juce::FileOutputStream written (partial.getFile()); written.openedOk())
            {
                const auto address = installerAddress();

                fetched = (config.fetchFile != nullptr ? config.fetchFile (address, written, progress)
                                                       : fetchFileFromWebsite (address, written, progress))
                       && written.getPosition() > 0;

                written.flush();
                fetched = fetched && written.getStatus().wasOk();
            }

            saved = fetched && ! cancelled && partial.overwriteTargetFileWithTemporary();
        }

        {
            const juce::ScopedLock lock (statusLock);
            current.stage = saved ? Stage::saved : cancelled ? Stage::ready : Stage::failed;
            current.progress = -1.0;
            current.file = saved ? target : juce::File();
        }

        sendChangeMessage();
    }

    //==============================================================================
    bool UpdateDownload::beginRequest (juce::WebInputStream& stream)
    {
        const juce::ScopedLock lock (requestLock);

        if (threadShouldExit())
            return false;

        request = &stream;
        return true;
    }

    void UpdateDownload::endRequest()
    {
        const juce::ScopedLock lock (requestLock);
        request = nullptr;
    }

    std::optional<juce::String> UpdateDownload::fetchFromWebsite (const juce::String& address)
    {
        juce::WebInputStream stream (juce::URL (address), false);
        askAsThePlugin (stream);

        if (! beginRequest (stream))
            return std::nullopt;

        std::optional<juce::String> reply;

        if (stream.connect (nullptr) && stream.getStatusCode() == 200)
        {
            // One byte over is enough for it to be ignored
            juce::MemoryBlock body;
            stream.readIntoMemoryBlock (body, largestReleaseBytes + 1);
            reply = body.toString();
        }

        endRequest();
        return reply;
    }

    // The website redirects to the installer, which is followed. A reply that gives no length can't be told from one cut short
    bool UpdateDownload::fetchFileFromWebsite (const juce::String& address, juce::OutputStream& written, const Progress& progress)
    {
        juce::WebInputStream stream (juce::URL (address), false);
        askAsThePlugin (stream);

        if (! beginRequest (stream))
            return false;

        auto whole = false;

        if (stream.connect (nullptr) && stream.getStatusCode() == 200)
        {
            const auto bytesInAll = stream.getTotalLength();
            juce::HeapBlock<char> chunk (chunkBytes);
            juce::int64 bytesSoFar = 0;

            for (;;)
            {
                const auto bytesRead = stream.read (chunk, chunkBytes);

                if (bytesRead <= 0)
                {
                    whole = bytesSoFar == bytesInAll;
                    break;
                }

                bytesSoFar += bytesRead;

                if (! written.write (chunk, static_cast<size_t> (bytesRead)) || ! progress (bytesSoFar, bytesInAll))
                    break;
            }
        }

        endRequest();
        return whole;
    }
}
