#include <updates/updates.h>

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <memory>
#include <vector>

using namespace updates;

namespace
{
    const juce::String page { "https://example.com/plugins/example" };

    // A check for a 1.2.0 build, with a clock and a website of the test's own
    struct UpdateFixture
    {
        UpdateFixture()   { folder.createDirectory(); }
        ~UpdateFixture()  { folder.deleteRecursively(); }

        UpdateCheck::Config config (const juce::String& pageToAsk = page)
        {
            return { .page = pageToAsk,
                     .thisVersion = "1.2.0",
                     .stateFile = stateFile,
                     .fetch = [this] (const juce::String& address)
                     {
                         asked.add (address);
                         return reply;
                     },
                     .now = [this] { return clock; } };
        }

        static juce::String replyWith (const juce::String& version)   { return "{\"version\":\"" + version + "\"}"; }

        juce::ScopedJuceInitialiser_GUI juceInitialiser;
        juce::File folder { juce::File::createTempFile ("updates") };
        juce::File stateFile { folder.getChildFile ("Example").getChildFile ("Example.updates") };

        juce::Time clock { 2026, 10, 17, 9, 0 };
        std::optional<juce::String> reply { replyWith ("1.3.0") };
        juce::StringArray asked;
    };

}

//==============================================================================
TEST_CASE ("A version is up to four dotted numbers", "[updates]")
{
    for (const auto* version : { "0", "1.2", "0.0.1", "1.10.0", "1.2.3.4", "123456789.0" })
        CHECK (isVersion (version));

    for (const auto* notVersion : { "", "v1.2.3", "1.2.3.4.5", "1..2", ".1", "1.", "1.2-beta", "1,2", "1234567890", " 1.2" })
        CHECK_FALSE (isVersion (notVersion));
}

TEST_CASE ("Versions are compared part by part as numbers", "[updates]")
{
    CHECK (isNewer ("0.0.2", "0.0.1"));
    CHECK (isNewer ("1.10.0", "1.9.2"));
    CHECK (isNewer ("2.0", "1.9.9"));
    CHECK (isNewer ("1.2.0.1", "1.2"));

    CHECK_FALSE (isNewer ("0.0.1", "0.0.1"));
    CHECK_FALSE (isNewer ("1.2", "1.2.0"));
    CHECK_FALSE (isNewer ("1.9.2", "1.10.0"));
    CHECK_FALSE (isNewer ("", "0.0.1"));
}

TEST_CASE ("Only the reply the website documents gives a version", "[updates]")
{
    CHECK (versionInReply ("{\"version\":\"0.0.2\"}") == juce::String ("0.0.2"));
    CHECK (versionInReply ("{ \"version\": \"1.2.3\", \"later\": true }\n") == juce::String ("1.2.3"));

    for (const auto* refused : { "", "0.0.2", "\"0.0.2\"", "[\"0.0.2\"]", "{\"version\":2}", "{\"version\":\"v0.0.2\"}",
                                 "{\"version\":\"https://example.com\"}", "{\"error\":\"Plugin not found\"}", "<html>0.0.2</html>" })
        CHECK_FALSE (versionInReply (refused).has_value());

    const auto padding = juce::String::repeatedString (" ", static_cast<int> (largestReplyBytes));
    CHECK_FALSE (versionInReply ("{\"version\":\"0.0.2\"}" + padding).has_value());
}

//==============================================================================
TEST_CASE_METHOD (UpdateFixture, "A newer version on the website is available, and still is when the plugin next opens", "[updates]")
{
    UpdateCheck check (config());

    CHECK_FALSE (check.availableVersion().has_value());

    check.askIfDue();

    CHECK (check.availableVersion() == juce::String ("1.3.0"));
    CHECK (asked == juce::StringArray { page + "/version" });

    const UpdateCheck onNextOpen (config());
    CHECK (onNextOpen.availableVersion() == juce::String ("1.3.0"));
}

TEST_CASE_METHOD (UpdateFixture, "The website's version is no update once this build has it or is past it", "[updates]")
{
    for (const auto* websiteVersion : { "1.2.0", "1.1.9" })
    {
        stateFile.deleteFile();
        reply = replyWith (websiteVersion);

        UpdateCheck check (config());
        check.askIfDue();

        CHECK (asked.size() == 1);
        CHECK_FALSE (check.availableVersion().has_value());
        asked.clear();
    }
}

TEST_CASE_METHOD (UpdateFixture, "A reply that gives no version changes nothing, and counts as today's ask", "[updates]")
{
    for (const auto& unusable : { std::optional<juce::String>(), std::optional<juce::String> ("not json"), std::optional<juce::String> (replyWith ("v9")) })
    {
        stateFile.deleteFile();
        reply = unusable;

        UpdateCheck check (config());
        check.askIfDue();

        CHECK_FALSE (check.availableVersion().has_value());
        CHECK_FALSE (check.isDue());
    }
}

TEST_CASE_METHOD (UpdateFixture, "A version heard before is kept when a later ask fails", "[updates]")
{
    UpdateCheck check (config());
    check.askIfDue();

    clock += juce::RelativeTime::days (2);
    reply = std::nullopt;
    check.askIfDue();

    CHECK (asked.size() == 2);
    CHECK (check.availableVersion() == juce::String ("1.3.0"));
}

TEST_CASE_METHOD (UpdateFixture, "The website is asked once a day at most, by however many instances", "[updates]")
{
    UpdateCheck check (config());
    UpdateCheck otherInstance (config());

    check.askIfDue();
    check.askIfDue();
    otherInstance.askIfDue();

    clock += juce::RelativeTime::hours (23);
    check.askIfDue();
    otherInstance.askIfDue();

    CHECK (asked.size() == 1);

    clock += juce::RelativeTime::hours (1);
    otherInstance.askIfDue();
    check.askIfDue();

    CHECK (asked.size() == 2);
}

TEST_CASE_METHOD (UpdateFixture, "A clock put back asks again", "[updates]")
{
    UpdateCheck check (config());
    check.askIfDue();

    clock -= juce::RelativeTime::days (30);
    check.askIfDue();

    CHECK (asked.size() == 2);
}

TEST_CASE_METHOD (UpdateFixture, "Switched off, the website isn't asked and a known update isn't shown, until switched back on", "[updates]")
{
    UpdateCheck check (config());
    CHECK (check.isChecking());

    check.askIfDue();
    check.setChecking (false);
    clock += juce::RelativeTime::days (7);
    check.askIfDue();

    CHECK (asked.size() == 1);
    CHECK_FALSE (check.isDue());
    CHECK_FALSE (check.availableVersion().has_value());

    {
        UpdateCheck onNextOpen (config());
        CHECK_FALSE (onNextOpen.isChecking());

        onNextOpen.askIfDue();
        CHECK (asked.size() == 1);
    }

    reply = std::nullopt;
    check.setChecking (true);
    CHECK (check.availableVersion() == juce::String ("1.3.0"));
}

TEST_CASE_METHOD (UpdateFixture, "Switching off keeps the ask another instance made today", "[updates]")
{
    UpdateCheck check (config());
    UpdateCheck otherInstance (config());

    otherInstance.askIfDue();
    check.setChecking (false);
    check.setChecking (true);
    check.askIfDue();

    CHECK (asked.size() == 1);
    CHECK (check.availableVersion() == juce::String ("1.3.0"));
}

TEST_CASE_METHOD (UpdateFixture, "A switch turned in another process while the website is asked survives the reply", "[updates]")
{
    auto switchingConfig = config();
    switchingConfig.fetch = [&] (const juce::String&)
    {
        stateFile.replaceWithText ("{\"checking\": false, \"lastAsked\": " + juce::String (clock.toMilliseconds()) + ", \"latest\": \"\"}");
        return reply;
    };

    UpdateCheck check (switchingConfig);
    check.askIfDue();

    CHECK_FALSE (check.isChecking());
    CHECK_FALSE (UpdateCheck (config()).isChecking());

    check.setChecking (true);
    CHECK (check.availableVersion() == juce::String ("1.3.0"));
}

TEST_CASE_METHOD (UpdateFixture, "Where the file can't be written, the switch and today's ask still hold until the plugin closes", "[updates]")
{
    // A file where the folder would be
    stateFile.getParentDirectory().create();

    UpdateCheck check (config());
    check.askIfDue();
    check.askIfDue();

    CHECK (asked.size() == 1);
    CHECK (check.availableVersion() == juce::String ("1.3.0"));
    REQUIRE_FALSE (stateFile.existsAsFile());

    check.setChecking (false);
    clock += juce::RelativeTime::days (7);
    check.askIfDue();

    CHECK_FALSE (check.isChecking());
    CHECK (asked.size() == 1);
}

TEST_CASE_METHOD (UpdateFixture, "Instances whose editors open together ask the website once between them", "[updates]")
{
    std::atomic<int> timesAsked { 0 };

    auto countingConfig = config();
    countingConfig.fetch = [&] (const juce::String&)
    {
        ++timesAsked;
        juce::Thread::sleep (20);
        return std::optional<juce::String> (replyWith ("1.3.0"));
    };

    {
        std::vector<std::unique_ptr<UpdateCheck>> restoredSession;

        for (int instance = 0; instance < 16; ++instance)
            restoredSession.push_back (std::make_unique<UpdateCheck> (countingConfig));

        for (auto& instance : restoredSession)
            instance->checkIfDue();

        juce::Thread::sleep (200);
    }

    CHECK (timesAsked == 1);
}

TEST_CASE_METHOD (UpdateFixture, "Another open instance has the update found and the switch turned, even where the file can't be written", "[updates]")
{
    for (const auto fileCanBeWritten : { true, false })
    {
        folder.deleteRecursively();
        folder.createDirectory();

        if (! fileCanBeWritten)
            stateFile.getParentDirectory().create();

        UpdateCheck check (config());
        UpdateCheck otherInstance (config());

        check.askIfDue();
        CHECK (otherInstance.availableVersion() == juce::String ("1.3.0"));

        check.setChecking (false);
        CHECK_FALSE (otherInstance.isChecking());

        clock += juce::RelativeTime::days (7);
        otherInstance.askIfDue();
        CHECK (asked.size() == 1);

        asked.clear();
    }
}

TEST_CASE_METHOD (UpdateFixture, "A build with no page never asks", "[updates]")
{
    UpdateCheck check (config ({}));

    CHECK_FALSE (check.isConfigured());
    CHECK_FALSE (check.isDue());

    check.askIfDue();
    check.checkIfDue();

    CHECK (asked.isEmpty());
    CHECK_FALSE (stateFile.existsAsFile());
}

TEST_CASE ("A page is an https address with a path, or one on this machine", "[updates]")
{
    for (const auto* address : { "https://example.com/plugins/example", "http://localhost/plugins/example", "http://localhost:3000/plugins/example" })
        CHECK (isPage (address));

    for (const auto* notPage : { "", "http://example.com/plugins/example", "https://example.com/plugins/example/", "https://",
                                 "http://localhost.example.com/plugins/example", "http://localhost:3000", "https://example.com/plugins/example?x=1",
                                 "ftp://example.com/plugins/example", " https://example.com/plugins/example" })
        CHECK_FALSE (isPage (notPage));
}

TEST_CASE_METHOD (UpdateFixture, "A file that isn't the check's own is read as a first run", "[updates]")
{
    stateFile.getParentDirectory().createDirectory();

    for (const auto* contents : { "", "not json", "[]", "{\"checking\":\"no\",\"lastAsked\":\"today\",\"latest\":\"https://example.com\"}" })
    {
        stateFile.replaceWithText (contents);
        UpdateCheck check (config());

        CHECK (check.isChecking());
        CHECK (check.isDue());
        CHECK_FALSE (check.availableVersion().has_value());
    }

    stateFile.replaceWithText (juce::String::repeatedString (" ", static_cast<int> (largestReplyBytes)) + "{\"checking\":false}");
    CHECK (UpdateCheck (config()).isChecking());
}

TEST_CASE_METHOD (UpdateFixture, "A due check runs on a background thread, and closing the plugin waits for it", "[updates]")
{
    juce::WaitableEvent fetchStarted;
    std::atomic<bool> fetchFinished { false };

    auto slowConfig = config();
    slowConfig.fetch = [&] (const juce::String&)
    {
        fetchStarted.signal();
        juce::Thread::sleep (100);
        fetchFinished = true;
        return std::optional<juce::String> (replyWith ("1.3.0"));
    };

    {
        UpdateCheck check (slowConfig);
        check.checkIfDue();
        check.checkIfDue();

        REQUIRE (fetchStarted.wait (5000));
        CHECK_FALSE (fetchFinished);
    }

    CHECK (fetchFinished);
    CHECK (UpdateCheck (config()).availableVersion() == juce::String ("1.3.0"));
}

//==============================================================================
TEST_CASE_METHOD (UpdateFixture, "There is a notice only while there is an update, and the switch starts on", "[updates][ui]")
{
    // Asked before the actions are made: they start a check on another thread, which reads the clock and the reply
    SECTION ("Up to date")
    {
        reply = replyWith ("1.2.0");

        UpdateCheck check (config());
        check.askIfDue();

        const UpdateActions actions (check);
        CHECK (actions.isConfigured());
        CHECK (actions.isChecking());
        CHECK (actions.notice().isEmpty());
    }

    SECTION ("An update")
    {
        UpdateCheck check (config());
        check.askIfDue();

        const UpdateActions actions (check);
        CHECK (actions.notice() == "v1.3.0 available");
    }
}

TEST_CASE_METHOD (UpdateFixture, "Turning the switch off hides the notice and tells the editor", "[updates][ui]")
{
    UpdateCheck check (config());
    check.askIfDue();

    UpdateActions actions (check);
    int changes = 0;
    actions.onChange = [&changes] { ++changes; };

    actions.setChecking (false);

    CHECK_FALSE (actions.isChecking());
    CHECK (actions.notice().isEmpty());
    CHECK (changes == 1);
}

TEST_CASE_METHOD (UpdateFixture, "Opening an editor starts the check that is due", "[updates][ui]")
{
    juce::WaitableEvent fetched;

    auto signallingConfig = config();
    signallingConfig.fetch = [&] (const juce::String&)
    {
        fetched.signal();
        return std::optional<juce::String>();
    };

    UpdateCheck check (signallingConfig);
    const UpdateActions actions (check);

    CHECK (fetched.wait (5000));
}

//==============================================================================
namespace
{
    // A Mac's download of 1.3.0, with a website and a Downloads folder of the test's own
    struct DownloadFixture
    {
        DownloadFixture()   { downloads.createDirectory(); }
        ~DownloadFixture()  { folder.deleteRecursively(); }

        UpdateDownload::Config config()
        {
            return { .page = page,
                     .platform = platform,
                     .fileStem = "Example-Plugin",
                     .folder = downloads,
                     .fetch = [this] (const juce::String& address)
                     {
                         asked.add (address);
                         return reply;
                     },
                     .fetchFile = [this] (const juce::String& address, juce::OutputStream& written, const UpdateDownload::Progress& progress)
                     {
                         asked.add (address);

                         // In two halves, as a download arrives in parts
                         const auto half = installer.length() / 2;
                         written << installer.substring (0, half);
                         const auto goOn = progress (half, installer.length());
                         duringDownload();

                         if (! goOn || ! progress (half, installer.length()))
                             return false;

                         sentWhole = true;
                         written << installer.substring (half);
                         return progress (installer.length(), installer.length()) && websiteHasInstaller;
                     } };
        }

        static juce::String releaseWith (const juce::String& downloads, const juce::String& notes = "Fixes the filter.")
        {
            return "{\"version\":\"1.3.0\",\"notes\":\"" + notes + "\",\"downloads\":" + downloads + "}";
        }

        juce::StringArray filesInDownloads() const
        {
            juce::StringArray names;

            for (const auto& file : downloads.findChildFiles (juce::File::findFilesAndDirectories, false))
                names.add (file.getFileName());

            return names;
        }

        juce::ScopedJuceInitialiser_GUI juceInitialiser;
        juce::File folder { juce::File::createTempFile ("downloads") };
        juce::File downloads { folder.getChildFile ("Downloads") };

        juce::String platform { "mac" };
        std::optional<juce::String> reply { releaseWith ("[\"mac\",\"windows\"]") };
        juce::String installer { "the installer's bytes" };
        bool websiteHasInstaller = true;
        bool sentWhole = false;
        std::function<void()> duringDownload = [] {};
        juce::StringArray asked;
    };
}

TEST_CASE ("Only the reply the website documents gives a release", "[updates][download]")
{
    const auto release = releaseInReply ("{\"version\":\"0.0.2\",\"notes\":\"Fixes the filter.\\nAdds a knob.\",\"downloads\":[\"mac\",\"windows\"]}", "mac");

    REQUIRE (release.has_value());
    CHECK (release->version == "0.0.2");
    CHECK (release->notes == "Fixes the filter.\nAdds a knob.");
    CHECK (release->hasInstaller);

    SECTION ("An installer is only this platform's, listed by the website")
    {
        CHECK (releaseInReply ("{\"version\":\"0.0.2\",\"downloads\":[\"windows\"]}", "windows")->hasInstaller);

        for (const auto* downloads : { "[]", "[\"windows\"]", "[\"macOS\"]", "\"mac\"", "true", "{\"mac\":true}", "[[\"mac\"]]" })
            CHECK_FALSE (releaseInReply ("{\"version\":\"0.0.2\",\"downloads\":" + juce::String (downloads) + "}", "mac")->hasInstaller);

        CHECK_FALSE (releaseInReply ("{\"version\":\"0.0.2\"}", "mac")->hasInstaller);
        CHECK_FALSE (releaseInReply ("{\"version\":\"0.0.2\",\"downloads\":[\"\"]}", "")->hasInstaller);
    }

    SECTION ("Notes that aren't text are none")
    {
        CHECK (releaseInReply ("{\"version\":\"0.0.2\"}", "mac")->notes.isEmpty());
        CHECK (releaseInReply ("{\"version\":\"0.0.2\",\"notes\":[\"Fixes\"]}", "mac")->notes.isEmpty());
    }

    SECTION ("Any other reply gives none")
    {
        for (const auto* refused : { "", "not json", "[]", "{\"notes\":\"Fixes\"}", "{\"version\":\"v0.0.2\"}", "{\"version\":2}", "{\"error\":\"Plugin not found\"}" })
            CHECK_FALSE (releaseInReply (refused, "mac").has_value());

        const auto padding = juce::String::repeatedString (" ", static_cast<int> (largestReleaseBytes));
        CHECK_FALSE (releaseInReply ("{\"version\":\"0.0.2\"}" + padding, "mac").has_value());
    }
}

TEST_CASE_METHOD (DownloadFixture, "Opening an update asks the website what it holds", "[updates][download]")
{
    UpdateDownload download (config());

    CHECK (download.status().stage == UpdateDownload::Stage::idle);

    download.askNow ("1.3.0");

    const auto status = download.status();
    CHECK (status.stage == UpdateDownload::Stage::ready);
    CHECK (status.release.version == "1.3.0");
    CHECK (status.release.notes == "Fixes the filter.");
    CHECK (status.release.hasInstaller);
    CHECK (asked == juce::StringArray { page + "/release" });
}

TEST_CASE_METHOD (DownloadFixture, "An update the website can't describe is the version heard, with no installer", "[updates][download]")
{
    for (const auto& unusable : { std::optional<juce::String>(), std::optional<juce::String> ("not json") })
    {
        reply = unusable;

        UpdateDownload download (config());
        download.askNow ("1.3.0");

        const auto status = download.status();
        CHECK (status.stage == UpdateDownload::Stage::ready);
        CHECK (status.release.version == "1.3.0");
        CHECK (status.release.notes.isEmpty());
        CHECK_FALSE (status.release.hasInstaller);

        download.downloadNow();
        CHECK (download.status().stage == UpdateDownload::Stage::ready);
    }

    CHECK_FALSE (asked.contains (page + "/download/mac"));
}

TEST_CASE_METHOD (DownloadFixture, "A release older than the version heard isn't the update, and a newer one is", "[updates][download]")
{
    UpdateDownload download (config());

    SECTION ("Older")
    {
        download.askNow ("1.4.0");

        const auto status = download.status();
        CHECK (status.stage == UpdateDownload::Stage::ready);
        CHECK (status.release.version == "1.4.0");
        CHECK (status.release.notes.isEmpty());
        CHECK_FALSE (status.release.hasInstaller);
    }

    SECTION ("Newer")
    {
        download.askNow ("1.2.5");

        const auto status = download.status();
        CHECK (status.release.version == "1.3.0");
        CHECK (status.release.notes == "Fixes the filter.");
        CHECK (status.release.hasInstaller);
    }
}

TEST_CASE_METHOD (DownloadFixture, "The installer is saved whole in Downloads, under the plugin's name, version and platform", "[updates][download]")
{
    SECTION ("On a Mac")
    {
        UpdateDownload download (config());
        download.askNow ("1.3.0");
        download.downloadNow();

        const auto status = download.status();
        CHECK (status.stage == UpdateDownload::Stage::saved);
        CHECK (status.file == downloads.getChildFile ("Example-Plugin-1.3.0-macOS.dmg"));
        CHECK (status.file.loadFileAsString() == installer);
        CHECK (filesInDownloads() == juce::StringArray { "Example-Plugin-1.3.0-macOS.dmg" });
        CHECK (asked == juce::StringArray { page + "/release", page + "/download/mac" });
    }

    SECTION ("On Windows")
    {
        platform = "windows";

        UpdateDownload download (config());
        download.askNow ("1.3.0");
        download.downloadNow();

        CHECK (download.status().file == downloads.getChildFile ("Example-Plugin-1.3.0-Windows.exe"));
        CHECK (asked.contains (page + "/download/windows"));
    }

    SECTION ("In place of one saved before")
    {
        downloads.getChildFile ("Example-Plugin-1.3.0-macOS.dmg").replaceWithText ("an older download");

        UpdateDownload download (config());
        download.askNow ("1.3.0");
        download.downloadNow();

        CHECK (download.status().file.loadFileAsString() == installer);
        CHECK (filesInDownloads().size() == 1);
    }
}

TEST_CASE_METHOD (DownloadFixture, "A download is told how far it is", "[updates][download]")
{
    std::vector<double> heard;

    UpdateDownload download (config());
    duringDownload = [&] { heard.push_back (download.status().progress); };

    download.askNow ("1.3.0");
    download.downloadNow();

    REQUIRE (heard.size() == 1);
    CHECK (heard.front() > 0.4);
    CHECK (heard.front() < 0.6);
}

TEST_CASE_METHOD (DownloadFixture, "A download that fails leaves no file, and says so", "[updates][download]")
{
    SECTION ("The website has no installer after all")
    {
        websiteHasInstaller = false;
    }

    SECTION ("The installer is empty")
    {
        installer = {};
    }

    SECTION ("The installer is too large to be one")
    {
        auto oversized = config();
        oversized.fetchFile = [] (const juce::String&, juce::OutputStream& written, const UpdateDownload::Progress& progress)
        {
            written << "the start of far too much";
            return progress (largestInstallerBytes + 1, -1);
        };

        UpdateDownload download (oversized);
        download.askNow ("1.3.0");
        download.downloadNow();

        CHECK (download.status().stage == UpdateDownload::Stage::failed);
        CHECK (filesInDownloads().isEmpty());
        return;
    }

    UpdateDownload download (config());
    download.askNow ("1.3.0");
    download.downloadNow();

    const auto status = download.status();
    CHECK (status.stage == UpdateDownload::Stage::failed);
    CHECK (status.file == juce::File());
    CHECK (filesInDownloads().isEmpty());
}

TEST_CASE_METHOD (DownloadFixture, "With no Downloads folder nothing is asked for or saved", "[updates][download]")
{
    downloads.deleteRecursively();

    UpdateDownload download (config());
    download.askNow ("1.3.0");
    download.downloadNow();

    CHECK (download.status().stage == UpdateDownload::Stage::failed);
    CHECK_FALSE (asked.contains (page + "/download/mac"));
    CHECK_FALSE (downloads.exists());
}

TEST_CASE_METHOD (DownloadFixture, "A cancelled download leaves no file, and can be started again", "[updates][download]")
{
    UpdateDownload download (config());
    duringDownload = [&] { download.cancel(); };

    download.askNow ("1.3.0");
    download.downloadNow();

    CHECK (download.status().stage == UpdateDownload::Stage::ready);
    CHECK (filesInDownloads().isEmpty());
    CHECK_FALSE (sentWhole);

    duringDownload = [] {};
    download.downloadNow();

    CHECK (download.status().stage == UpdateDownload::Stage::saved);
    CHECK (download.status().file.loadFileAsString() == installer);
}

TEST_CASE_METHOD (DownloadFixture, "A failed download can be tried again once the update is opened again", "[updates][download]")
{
    websiteHasInstaller = false;

    UpdateDownload download (config());
    download.askNow ("1.3.0");
    download.downloadNow();
    REQUIRE (download.status().stage == UpdateDownload::Stage::failed);

    websiteHasInstaller = true;
    download.askNow ("1.3.0");
    download.downloadNow();

    CHECK (download.status().stage == UpdateDownload::Stage::saved);
}

TEST_CASE_METHOD (DownloadFixture, "Opening the update again keeps a saved installer showing, and asks again once it has gone or isn't the version heard", "[updates][download]")
{
    UpdateDownload download (config());
    download.askNow ("1.3.0");
    download.downloadNow();
    REQUIRE (download.status().stage == UpdateDownload::Stage::saved);
    asked.clear();

    SECTION ("Still there")
    {
        download.askNow ("1.3.0");

        CHECK (download.status().stage == UpdateDownload::Stage::saved);
        CHECK (asked.isEmpty());
        return;
    }

    SECTION ("Deleted")
    {
        download.status().file.deleteFile();
        download.askNow ("1.3.0");

        CHECK (download.status().release.version == "1.3.0");
    }

    SECTION ("A newer version heard")
    {
        reply = releaseWith ("[\"mac\"]").replace ("1.3.0", "1.4.0");
        download.askNow ("1.4.0");

        CHECK (download.status().release.version == "1.4.0");
    }

    CHECK (download.status().stage == UpdateDownload::Stage::ready);
    CHECK (download.status().file == juce::File());
    CHECK (asked == juce::StringArray { page + "/release" });
}

TEST_CASE_METHOD (DownloadFixture, "A download part way shows no file in Downloads", "[updates][download]")
{
    juce::StringArray seen;

    UpdateDownload download (config());
    duringDownload = [&]
    {
        for (const auto& name : filesInDownloads())
            if (! name.startsWithChar ('.'))
                seen.add (name);
    };

    download.askNow ("1.3.0");
    download.downloadNow();

    CHECK (seen.isEmpty());
    CHECK (filesInDownloads() == juce::StringArray { "Example-Plugin-1.3.0-macOS.dmg" });
}

TEST_CASE_METHOD (DownloadFixture, "A download runs on a background thread, and closing the editor stops it and leaves no file", "[updates][download]")
{
    juce::WaitableEvent downloadStarted;

    {
        UpdateDownload download (config());
        duringDownload = [&]
        {
            downloadStarted.signal();
            juce::Thread::sleep (100);
        };

        download.askNow ("1.3.0");
        download.download();

        REQUIRE (downloadStarted.wait (5000));
        CHECK (download.status().stage == UpdateDownload::Stage::downloading);
    }

    CHECK (filesInDownloads().isEmpty());
}

TEST_CASE_METHOD (DownloadFixture, "The update's screen asks about the version the check heard, and names the page's site", "[updates][download][ui]")
{
    UpdateFixture website;

    // Asked before the actions are made, as they start a check on another thread
    SECTION ("With nothing newer there is nothing to show")
    {
        website.reply = UpdateFixture::replyWith ("1.2.0");

        UpdateCheck check (website.config());
        check.askIfDue();

        UpdateActions actions (check, config());
        actions.showRelease();

        CHECK (actions.site() == "example.com");
        CHECK (actions.release().stage == UpdateDownload::Stage::idle);
        CHECK (asked.isEmpty());
    }

    SECTION ("With an update")
    {
        reply = std::nullopt;

        UpdateCheck check (website.config());
        check.askIfDue();

        UpdateActions actions (check, config());
        actions.showRelease();

        for (int waited = 0; waited < 5000 && actions.release().stage != UpdateDownload::Stage::ready; waited += 10)
            juce::Thread::sleep (10);

        CHECK (actions.release().stage == UpdateDownload::Stage::ready);
        CHECK (actions.release().release.version == "1.3.0");
    }
}
