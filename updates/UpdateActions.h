//==============================================================================
/**
 * What the menu's update items and the update's own screen show and do, for the WebView.
 * Making one starts a check if one is due, so an editor makes it as it opens.
 * A download stops when it goes, so with the editor.
 */
class UpdateActions : private juce::ChangeListener
{
public:
    explicit UpdateActions (updates::UpdateCheck&);
    UpdateActions (updates::UpdateCheck&, updates::UpdateDownload::Config);
    ~UpdateActions() override;

    // False with no page, which shows no items
    bool isConfigured() const    { return check.isConfigured(); }

    // "v0.0.2 available", or empty when there is nothing newer
    juce::String notice() const;

    bool isChecking() const      { return check.isChecking(); }
    void setChecking (bool shouldCheck);

    // The plugin's page, in the browser
    void openPage();

    // Where the page is, as "example.com"
    juce::String site() const;

    // The update, asked for as the user opens its screen
    void showRelease();
    updates::UpdateDownload::Status release() const    { return installer.status(); }

    void download()              { installer.download(); }
    void cancelDownload()        { installer.cancel(); }

    // The saved installer, in Finder or Explorer
    void showDownloaded();

    // The notice, the switch or the release changed
    std::function<void()> onChange;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    updates::UpdateCheck& check;
    updates::UpdateDownload installer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UpdateActions)
};
