#pragma once

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#if JUCE_MODULE_AVAILABLE_updates
 #include <updates/updates.h>
#endif

#if JUCE_MODULE_AVAILABLE_moonbase
 #include <moonbase/moonbase.h>
#endif

//==============================================================================
/** For a plugin's own tests. Its processor gives its parameters as getAPVTS(). */
namespace TestHelpers
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

   #if JUCE_MODULE_AVAILABLE_updates
    // A plugin's tests never ask the website
    inline const bool updateUrlIgnored = (updates::UpdateCheck::ignoreUpdateUrl(), true);
   #endif

   #if JUCE_MODULE_AVAILABLE_moonbase
    // A plugin's tests run licensed, and never ask Moonbase
    inline const bool licenceOffline = (MoonbaseLicence::stayOffline (true), true);

    // For a test of the gate: a processor made while this lives has no licence
    struct Unlicensed
    {
        Unlicensed() { MoonbaseLicence::stayOffline (false); }
        ~Unlicensed() { MoonbaseLicence::stayOffline (true); }
    };
   #endif

    // Sets a parameter in its real units (e.g. dB) the way a host would
    template <typename Processor>
    void setParameter (Processor& processor, const juce::ParameterID& id, float value)
    {
        auto* parameter = processor.getAPVTS().getParameter (id.getParamID());
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    template <typename Processor>
    float getParameter (Processor& processor, const juce::ParameterID& id)
    {
        auto* value = processor.getAPVTS().getRawParameterValue (id.getParamID());
        REQUIRE (value != nullptr);
        return value->load();
    }

    // Fills every channel with the same constant value, which makes gain easy to check
    inline juce::AudioBuffer<float> makeConstantBuffer (int numChannels, int numSamples, float value)
    {
        juce::AudioBuffer<float> buffer (numChannels, numSamples);

        for (int channel = 0; channel < numChannels; ++channel)
            juce::FloatVectorOperations::fill (buffer.getWritePointer (channel), value, numSamples);

        return buffer;
    }

    inline juce::AudioBuffer<float> makeSineBuffer (int numChannels, int numSamples,
                                                    float frequency, float amplitude)
    {
        juce::AudioBuffer<float> buffer (numChannels, numSamples);
        const auto increment = juce::MathConstants<double>::twoPi * frequency / sampleRate;

        for (int channel = 0; channel < numChannels; ++channel)
            for (int i = 0; i < numSamples; ++i)
                buffer.setSample (channel, i, amplitude * static_cast<float> (std::sin (increment * i)));

        return buffer;
    }

    inline void process (juce::AudioProcessor& processor, juce::AudioBuffer<float>& buffer)
    {
        juce::MidiBuffer midi;
        processor.processBlock (buffer, midi);
    }

    // For a synth: the message arrives at the start of the block
    inline void process (juce::AudioProcessor& processor, juce::AudioBuffer<float>& buffer, const juce::MidiMessage& message)
    {
        juce::MidiBuffer midi;
        midi.addEvent (message, 0);
        processor.processBlock (buffer, midi);
    }

    inline bool allSamplesFinite (const juce::AudioBuffer<float>& buffer)
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                if (! std::isfinite (buffer.getSample (channel, i)))
                    return false;

        return true;
    }

    // A PresetManager's list, by name
    template <typename Presets>
    juce::StringArray namesOf (const Presets& presets)
    {
        juce::StringArray names;

        for (const auto& preset : presets)
            names.add (preset.name);

        return names;
    }

    //==============================================================================
    // A prepared processor, as a host would have it just before playback starts
    template <typename Processor>
    struct PreparedProcessor
    {
        PreparedProcessor()
        {
            // A host sets these before preparing, and a processor may read them back through
            // getSampleRate() while preparing. Without this they stay 0
            processor.setRateAndBufferSizeDetails (sampleRate, blockSize);
            processor.prepareToPlay (sampleRate, blockSize);
        }

        ~PreparedProcessor()
        {
            processor.releaseResources();
        }

        // Parameters notify listeners on the message thread, so JUCE must be initialised
        juce::ScopedJuceInitialiser_GUI juceInitialiser;
        Processor processor;
    };

    // For a synth: the loudest a new one's first channel gets in the blocks from the start of a note
    template <typename Processor>
    float peakOfANote()
    {
        PreparedProcessor<Processor> fixture;
        juce::AudioBuffer<float> buffer (2, blockSize);

        buffer.clear();
        process (fixture.processor, buffer, juce::MidiMessage::noteOn (1, 60, 1.0f));
        auto peak = buffer.getMagnitude (0, blockSize);

        for (int block = 0; block < 8; ++block)
        {
            buffer.clear();
            process (fixture.processor, buffer);
            peak = juce::jmax (peak, buffer.getMagnitude (0, blockSize));
        }

        return peak;
    }
}
