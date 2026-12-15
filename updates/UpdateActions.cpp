UpdateActions::UpdateActions (updates::UpdateCheck& checkToShow)
    : UpdateActions (checkToShow, updates::UpdateDownload::configFor (checkToShow.pageAddress()))
{
}

UpdateActions::UpdateActions (updates::UpdateCheck& checkToShow, updates::UpdateDownload::Config installerConfig)
    : check (checkToShow), installer (std::move (installerConfig))
{
    check.addChangeListener (this);
    installer.addChangeListener (this);
    check.checkIfDue();
}

UpdateActions::~UpdateActions()
{
    installer.removeChangeListener (this);
    check.removeChangeListener (this);
}

juce::String UpdateActions::notice() const
{
    const auto available = check.availableVersion();
    return available.has_value() ? "v" + *available + " available" : juce::String();
}

void UpdateActions::setChecking (bool shouldCheck)
{
    check.setChecking (shouldCheck);
}

void UpdateActions::openPage()
{
    juce::URL (check.pageAddress()).launchInDefaultBrowser();
}

juce::String UpdateActions::site() const
{
    return juce::URL (check.pageAddress()).getDomain();
}

void UpdateActions::showRelease()
{
    if (const auto available = check.availableVersion())
        installer.ask (*available);
}

void UpdateActions::showDownloaded()
{
    if (const auto file = installer.status().file; file.existsAsFile())
        file.revealToUser();
}

void UpdateActions::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (onChange != nullptr)
        onChange();
}
