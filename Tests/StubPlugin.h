#pragma once

#include <editor/editor.h>

//==============================================================================
/** A plugin with one parameter and no sound, for these tests. */
namespace StubPlugin
{
    inline constexpr int versionHint = 1;

    inline constexpr ParameterSpecs::Spec gain { "gain", "Gain", ParameterSpecs::Kind::real, -24.0f, 24.0f, 0.0f, 0.1f, 1.0f, "dB" };
    inline constexpr std::array all { &gain };

    inline const juce::ParameterID gainId { gain.id, versionHint };

    // A preset file as PresetManager writes it
    inline juce::MemoryBlock presetFile (const juce::String& name, const juce::String& category, float gainValue)
    {
        const auto text = "<PRESET name=\"" + name + "\" category=\"" + category + "\" author=\"Example\" formatVersion=\"1\">"
                          "<Parameters><PARAM id=\"gain\" value=\"" + juce::String (gainValue) + "\"/></Parameters></PRESET>";

        return { text.toRawUTF8(), text.getNumBytesAsUTF8() };
    }

    struct SilentProcessor : juce::AudioProcessor
    {
        using juce::AudioProcessor::AudioProcessor;

        const juce::String getName() const override   { return "Test"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override   { return 0.0; }
        bool acceptsMidi() const override   { return false; }
        bool producesMidi() const override   { return false; }
        juce::AudioProcessorEditor* createEditor() override   { return nullptr; }
        bool hasEditor() const override   { return false; }
        int getNumPrograms() override   { return 1; }
        int getCurrentProgram() override   { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override   { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}
    };

    class Processor : public SilentProcessor
    {
    public:
        using SilentProcessor::SilentProcessor;

        juce::AudioProcessorValueTreeState& getAPVTS()   { return apvts; }

    private:
        juce::AudioProcessorValueTreeState apvts { *this, nullptr, "Parameters", createParameterLayout (all, versionHint) };
    };

    /** A synth with presets and state, as a plugin has them. */
    class Synth : public Processor
    {
    public:
        Synth() : Processor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)) {}

        static PresetManager::Config createPresetConfig()
        {
            PresetManager::Config config;
            config.fileExtension = ".srtest";
            config.userDirectory = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("srtest-no-presets");
            config.factoryPresets = { presetFile ("Cut -6", "Down", -6.0f), presetFile ("Boost +3", "Up", 3.0f) };
            return config;
        }

        PresetManager& getPresetManager()   { return presetManager; }

        bool isBusesLayoutSupported (const BusesLayout& layouts) const override
        {
            const auto output = layouts.getMainOutputChannelSet();
            return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
        }

        void getStateInformation (juce::MemoryBlock& destData) override
        {
            auto state = getAPVTS().copyState();
            presetManager.addPresetInfoTo (state);

            if (const auto xml = state.createXml())
                copyXmlToBinary (*xml, destData);
        }

        void setStateInformation (const void* data, int sizeInBytes) override
        {
            const auto xml = getXmlFromBinary (data, sizeInBytes);

            if (xml != nullptr && xml->hasTagName (getAPVTS().state.getType()))
                presetManager.restoreState (juce::ValueTree::fromXml (*xml));
        }

    private:
        PresetManager presetManager { getAPVTS(), createPresetConfig() };
    };
}
