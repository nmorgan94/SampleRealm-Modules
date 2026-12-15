namespace
{
    using namespace moonbase::juce_integration;

    // A plugin that costs nothing offers no trial
    constexpr bool isFree = SAMPLEREALM_MOONBASE_FREE;

    // Background, widget, thumb and accent
    constexpr juce::uint32 colours[4] { SAMPLEREALM_MOONBASE_COLOURS };

    std::optional<bool> offlineLicensed;

    // By any instance, until one holds a licence
    bool askedForTrial = false;

    struct Typefaces
    {
        juce::Typeface::Ptr regular, bold;
    };

    ActivationConfig makeConfig()
    {
        ActivationConfig config;

        // While one is empty the panel says which, and the plugin is unlicensed
        if (! offlineLicensed.has_value())
        {
            config.endpoint = SAMPLEREALM_MOONBASE_ENDPOINT;
            config.productId = SAMPLEREALM_MOONBASE_PRODUCT;
            config.publicKey = juce::String::fromUTF8 (MoonbaseAssets::PublicKey_pem, MoonbaseAssets::PublicKey_pemSize).trim();
        }

        // Moonbase's own page while empty
        config.activationUrl = juce::URL (SAMPLEREALM_MOONBASE_OFFLINE_PAGE);

        // Beside the presets. Moonbase's own place on a Mac is outside Application Support
        config.licenseFile = PresetManager::getDefaultUserDirectory (JucePlugin_Manufacturer, JucePlugin_Name)
                                 .getSiblingFile ("license.mb");

        // How long a licence lasts without Moonbase being reached
        config.onlineGracePeriod = std::chrono::hours (24 * 14);

        // Each check is billed. Activating and starting a trial don't wait for it
        config.onlineCheckInterval = std::chrono::hours (24);

        // The plugin is open while the first check waits, so it doesn't wait long
        config.httpConnectTimeout = std::chrono::seconds (5);
        config.httpRequestTimeout = std::chrono::seconds (10);

        // A new version is offered by the updates module, as in a plugin with no licence
        config.enableUpdatePrompt = false;

        // The button's page also starts the trial of a plugin that is sold
        if (isFree)
        {
            config.strings.welcomeBody = JucePlugin_Name " is free. Activate it through your " JucePlugin_Manufacturer " account.";
            config.strings.activateOnline = "Activate";
        }
        else
        {
            config.strings.welcomeBody = "Start a free trial or activate your license through your " JucePlugin_Manufacturer " account.";
            config.strings.activateOnline = "Try or activate";
        }

        const juce::Colour background (colours[0]), widget (colours[1]), thumb (colours[2]), accent (colours[3]);

        config.logo = juce::Drawable::createFromImageData (MoonbaseAssets::Logo_svg, MoonbaseAssets::Logo_svgSize);
        config.accent = thumb;
        config.palette.backgroundTop = widget;
        config.palette.backgroundMid = background;
        config.palette.backgroundBottom = background;
        config.palette.panelTop = widget;
        config.palette.panelMid = widget.interpolatedWith (background, 0.5f);
        config.palette.panelBottom = background;
        config.palette.link = accent;
        config.palette.glow = thumb;

        // Nothing moves while the panel waits
        config.reduceMotion = true;

        // Made when a panel first draws, once for every instance
        config.fonts.makeFont = [typefaces = juce::SharedResourcePointer<Typefaces>()] (ActivationFonts::Role role, float height)
        {
            if (role == ActivationFonts::Role::mono)
                return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));

            if (typefaces->regular == nullptr)
            {
                typefaces->regular = juce::Typeface::createSystemTypefaceFor (MoonbaseAssets::OrbitronVariable_ttf, MoonbaseAssets::OrbitronVariable_ttfSize);

                if (typefaces->regular != nullptr)
                {
                    const std::array boldWeight { juce::FontVariableSetting { "wght", 700.0f } };
                    typefaces->bold = typefaces->regular->cloneWithVariableSettings (boldWeight);
                }
            }

            const auto& typeface = role == ActivationFonts::Role::heading ? typefaces->bold : typefaces->regular;

            if (typeface == nullptr)
                return juce::Font (juce::FontOptions (height));

            return juce::Font (juce::FontOptions (typeface).withHeight (height));
        };

        return config;
    }
}

MoonbaseLicence::MoonbaseLicence()
    : controller (makeConfig()),
      trialStarted (controller.config().resolvedLicenseFile().getSiblingFile ("trial-started"))
{
    if (offlineLicensed.has_value())
    {
        if (*offlineLicensed)
            controller.setPreviewState (ActivationController::Screen::Details, moonbase::license {});

        return;
    }

    controller.addChangeListener (this);
    controller.start();
    changeListenerCallback (nullptr);
}

void MoonbaseLicence::changeListenerCallback (juce::ChangeBroadcaster*)
{
    // Moonbase's first read of the stored licence. A product that isn't set has none
    checking = controller.screen() == ActivationController::Screen::Loading;

    if (const auto& licence = controller.license())
    {
        askedForTrial = false;

        if (licence->trial)
            trialStarted.create();

        return;
    }

    if (isFree || askedForTrial)
        return;

    // A computer taken off its licence gets back what is left of a trial it had started. Moonbase removes a
    // licence that was revoked and keeps any other it refuses, which a trial must not replace
    const auto revoked = controller.lockReason() == LockReason::Invalid
                         && ! controller.config().resolvedLicenseFile().existsAsFile();

    if (! revoked || ! trialStarted.existsAsFile())
        return;

    askedForTrial = true;
    controller.requestTrial ([this] (bool started, const juce::String&)
    {
        // Back to why the licence was refused, and the button
        if (! started && controller.screen() == ActivationController::Screen::Error)
            controller.showWelcome();
    });
}

bool MoonbaseLicence::isOpen() const
{
    return checking || controller.licensedFlag();
}

void MoonbaseLicence::stayOffline (bool licensed)
{
    offlineLicensed = licensed;
}

void MoonbaseLicence::prepare (double sampleRate, int numChannels, int maxBlockSize)
{
    gate.prepare (sampleRate);
    gate.reset (isOpen());
    input.setSize (numChannels, maxBlockSize);
}

void MoonbaseLicence::process (juce::AudioBuffer<float>& buffer)
{
    gate.process (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples(), isOpen());
}

void MoonbaseLicence::keepInput (const juce::AudioBuffer<float>& buffer, int numInputChannels)
{
    // Licensed and not fading, the effect's output stays as it is to the bit
    inputKept = ! (isOpen() && juce::exactlyEqual (gate.currentGain(), 1.0f));

    if (! inputKept)
        return;

    input.setSize (buffer.getNumChannels(), buffer.getNumSamples(), false, false, true);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        if (numInputChannels > 0)
            input.copyFrom (channel, 0, buffer, juce::jmin (channel, numInputChannels - 1), 0, buffer.getNumSamples());
        else
            input.clear (channel, 0, buffer.getNumSamples());
    }
}

void MoonbaseLicence::restoreInput (juce::AudioBuffer<float>& buffer)
{
    if (! inputKept)
        return;

    jassert (input.getNumChannels() == buffer.getNumChannels() && input.getNumSamples() == buffer.getNumSamples());

    // The gate fades what the effect added to its input
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        buffer.addFrom (channel, 0, input, channel, 0, buffer.getNumSamples(), -1.0f);

    process (buffer);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        buffer.addFrom (channel, 0, input, channel, 0, buffer.getNumSamples());
}

void MoonbaseLicence::addTo (WebViewEditor::Plugin& plugin)
{
    plugin.withOptions = [this, withOwnOptions = std::move (plugin.withOptions)] (juce::WebBrowserComponent::Options options)
    {
        if (withOwnOptions != nullptr)
            options = withOwnOptions (std::move (options));

        // As showLicence in web/plugin/licence.ts
        return options.withNativeFunction ("licenceShow", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
        {
            complete ({});

            if (panel != nullptr)
                panel->appear();
        });
    };

    plugin.makeOverlay = [this]
    {
        auto made = std::make_unique<ActivationComponent> (controller);
        made->onClose = [shown = made.get()] { shown->dismiss(); };
        panel = made.get();

        return made;
    };
}
