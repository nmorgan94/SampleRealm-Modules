namespace updates
{
    // The website's newest release, as its docs/update-check.md
    struct Release
    {
        juce::String version;
        juce::String notes;

        // The website hands out this platform's installer
        bool hasInstaller = false;
    };

    // Nothing longer is read as a release
    inline constexpr std::size_t largestReleaseBytes = 32 * 1024;

    // Nothing larger is kept as an installer
    inline constexpr juce::int64 largestInstallerBytes = 1024LL * 1024 * 1024;

    // As the website names it: "mac" or "windows". Empty where there are no installers
    juce::String thisPlatform();

    // The release in the website's reply. Nothing for any other reply
    std::optional<Release> releaseInReply (const juce::String& reply, const juce::String& platform);

    /**
     * What an update holds, and its installer saved where the user keeps downloads. It never runs one.
     * Asks and downloads on a background thread, and listeners hear as either moves on.
     */
    class UpdateDownload : public juce::ChangeBroadcaster,
                           private juce::Thread
    {
    public:
        enum class Stage { idle, asking, ready, downloading, saved, failed };

        struct Status
        {
            Stage stage = Stage::idle;
            Release release;

            // 0 to 1. Below 0 while the installer's size isn't known
            double progress = -1.0;

            // The installer, once saved
            juce::File file;
        };

        // False stops the download
        using Progress = std::function<bool (juce::int64 bytesSoFar, juce::int64 bytesInAll)>;

        // Writes the file at the address. False for anything but the whole file
        using FetchFile = std::function<bool (const juce::String& address, juce::OutputStream&, const Progress&)>;

        struct Config
        {
            // The plugin's page on the website
            juce::String page;
            juce::String platform = thisPlatform();

            // The installer is saved as <fileStem>-<version>-<macOS|Windows>.<dmg|exe>
            juce::String fileStem;
            juce::File folder;

            // Null asks the website
            UpdateCheck::Fetch fetch = nullptr;
            FetchFile fetchFile = nullptr;
        };

        // The plugin's own: <COMPANY_NAME>-<PRODUCT_NAME> in the user's Downloads
        static Config configFor (const juce::String& page);

        explicit UpdateDownload (Config);
        ~UpdateDownload() override;

        Status status() const;

        juce::String releaseAddress() const      { return config.page + "/release"; }
        juce::String installerAddress() const    { return config.page + "/download/" + config.platform; }

        // Asks the website what the release holds. Until it answers, and if it can't, the release is the version heard
        void ask (const juce::String& versionHeard);

        // Saves the installer of a release that has one
        void download();

        // Stops a download, leaving no file
        void cancel();

        // The same on the calling thread
        void askNow (const juce::String& versionHeard);
        void downloadNow();

    private:
        enum class Job { ask, download };

        void run() override;
        void start (Job);
        bool startAsking (const juce::String& versionHeard);
        void fetchRelease();
        bool startDownloading();
        void fetchInstaller();
        void setProgress (double);

        std::optional<juce::String> fetchFromWebsite (const juce::String& address);
        bool fetchFileFromWebsite (const juce::String& address, juce::OutputStream&, const Progress&);
        bool beginRequest (juce::WebInputStream&);
        void endRequest();

        const Config config;

        juce::CriticalSection statusLock;
        Status current;

        Job job = Job::ask;
        std::atomic<bool> cancelled { false };

        juce::CriticalSection requestLock;
        juce::WebInputStream* request = nullptr;

        JUCE_DECLARE_NON_COPYABLE (UpdateDownload)
    };
}
