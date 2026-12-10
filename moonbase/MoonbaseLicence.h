#pragma once

//==============================================================================
/** The plugin's Moonbase licence: whether it may be heard, and Moonbase's panel in place of the page. */
class MoonbaseLicence final : private juce::ChangeListener
{
public:
    MoonbaseLicence();

    // An effect gives its channels and block size too, for the input it keeps
    void prepare (double sampleRate, int numChannels = 0, int maxBlockSize = 0);

    // An instrument's, after its own processing: silence without a licence
    void process (juce::AudioBuffer<float>&);

    // An effect's, before and after its own processing: without a licence its input goes on as it came, the
    // last input channel to any output past it
    void keepInput (const juce::AudioBuffer<float>&, int numInputChannels);
    void restoreInput (juce::AudioBuffer<float>&);

    // The panel, and the function behind the page's "Licence" menu item
    void addTo (WebViewEditor::Plugin&);

    // For tests, before the processor is made: Moonbase is never asked and no licence file is read
    static void stayOffline (bool licensed);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    bool isOpen() const;

    moonbase::juce_integration::ActivationController controller;
    moonbase::juce_integration::LicenseGate gate;
    juce::AudioBuffer<float> input;
    bool inputKept = false;
    // While Moonbase first reads the stored licence, when a licensed plugin would otherwise start locked
    std::atomic<bool> checking { false };
    // Beside the licence, once a trial has run on this computer
    const juce::File trialStarted;
    juce::Component::SafePointer<moonbase::juce_integration::ActivationComponent> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MoonbaseLicence)
};
