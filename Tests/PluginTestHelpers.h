#pragma once

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <array>
#include <map>
#include <vector>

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
    inline const bool updatesNeverAsked = (updates::UpdateCheck::neverAsk(), true);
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
    void setParameter (Processor& processor, juce::StringRef id, float value)
    {
        auto* parameter = processor.getAPVTS().getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    template <typename Processor>
    float getParameter (Processor& processor, juce::StringRef id)
    {
        auto* value = processor.getAPVTS().getRawParameterValue (id);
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

    //==============================================================================
    // What every plugin checks the same way: each is the body of a test. The processor gives its
    // presets as getPresetManager() and createPresetConfig()

    inline std::vector<float> valuesOf (const juce::AudioProcessor& processor)
    {
        std::vector<float> values;

        for (const auto* parameter : processor.getParameters())
            values.push_back (parameter->getValue());

        return values;
    }

    // Off its default, as a host would move it
    inline void moveEveryParameter (juce::AudioProcessor& processor)
    {
        for (auto* parameter : processor.getParameters())
        {
            INFO (parameter->getName (100));
            parameter->setValueNotifyingHost (parameter->getDefaultValue() < 0.5f ? 0.9f : 0.1f);
            REQUIRE (std::abs (parameter->getValue() - parameter->getDefaultValue()) > 0.1f);
        }
    }

    // What hosts and saved sessions see of a parameter
    struct ParameterSnapshot
    {
        const char* id;
        int versionHint;
        const char* name;
        const char* label;
        float start, end, interval, skew, defaultValue;
        std::array<const char*, 3> textAt0HalfAnd1;
        bool automatable = true;
    };

    inline void parametersMatch (const juce::AudioProcessor& processor, const std::vector<ParameterSnapshot>& snapshot)
    {
        const auto& parameters = processor.getParameters();
        REQUIRE (static_cast<size_t> (parameters.size()) == snapshot.size());

        const auto isNear = [] (float actual, float expected, float tolerance = 1.0e-6f) { return std::abs (actual - expected) <= tolerance; };

        for (size_t i = 0; i < snapshot.size(); ++i)
        {
            const auto& expected = snapshot[i];
            CAPTURE (i, expected.id);

            auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (parameters[static_cast<int> (i)]);
            REQUIRE (parameter != nullptr);

            CHECK (parameter->getParameterID() == expected.id);
            CHECK (parameter->getVersionHint() == expected.versionHint);
            CHECK (parameter->getName (100) == expected.name);
            CHECK (parameter->getLabel() == expected.label);

            CHECK (parameter->isAutomatable() == expected.automatable);

            const auto& range = parameter->getNormalisableRange();
            CHECK (isNear (range.start, expected.start));
            CHECK (isNear (range.end, expected.end));
            CHECK (isNear (range.interval, expected.interval));
            CHECK (isNear (range.skew, expected.skew));

            // Skewed ranges round the default slightly, by less than half a step where there are steps
            const auto defaultValue = parameter->convertFrom0to1 (parameter->getDefaultValue());
            const auto rounding = (expected.end - expected.start) * 1.0e-5f;
            CAPTURE (defaultValue);
            CHECK (isNear (defaultValue, expected.defaultValue, expected.interval > 0.0f ? std::min (rounding, expected.interval * 0.5f) : rounding));

            CHECK (parameter->getText (0.0f, 100) == expected.textAt0HalfAnd1[0]);
            CHECK (parameter->getText (0.5f, 100) == expected.textAt0HalfAnd1[1]);
            CHECK (parameter->getText (1.0f, 100) == expected.textAt0HalfAnd1[2]);
        }
    }

    // Against a session the last release saved: a parameter gone, or one added without a higher version hint.
    // Empty when there's neither. A shipped parameter's changed hint is the snapshot test's to catch.
    inline juce::String releaseProblems (const juce::AudioProcessor& processor, const juce::XmlElement& releasedSession)
    {
        if (releasedSession.getChildByName ("PARAM") == nullptr)
            return "The session has no parameters";

        std::map<juce::String, int> addedHints;

        for (auto* parameter : processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                addedHints[ranged->getParameterID()] = ranged->getVersionHint();

        juce::StringArray problems;
        int highestReleasedHint = 0;

        for (auto* saved : releasedSession.getChildWithTagNameIterator ("PARAM"))
        {
            const auto id = saved->getStringAttribute ("id");

            if (const auto found = addedHints.find (id); found != addedHints.end())
            {
                highestReleasedHint = std::max (highestReleasedHint, found->second);
                addedHints.erase (found);
            }
            else
            {
                problems.add (id + " is gone");
            }
        }

        for (const auto& [id, hint] : addedHints)
            if (hint <= highestReleasedHint)
                problems.add (id + " was added with version hint " + juce::String (hint) + ", not above " + juce::String (highestReleasedHint));

        return problems.joinIntoString ("; ");
    }

    // For a synth: one output bus and no input, as a host asks
    inline void onlyMonoOrStereoOut (const juce::AudioProcessor& processor)
    {
        using Set = juce::AudioChannelSet;

        CHECK (processor.checkBusesLayoutSupported ({ {}, { Set::mono() } }));
        CHECK (processor.checkBusesLayoutSupported ({ {}, { Set::stereo() } }));

        CHECK_FALSE (processor.checkBusesLayoutSupported ({ {}, { Set::disabled() } }));
        CHECK_FALSE (processor.checkBusesLayoutSupported ({ {}, { Set::quadraphonic() } }));
        CHECK_FALSE (processor.checkBusesLayoutSupported ({ {}, { Set::create5point1() } }));
        CHECK_FALSE (processor.checkBusesLayoutSupported ({ { Set::stereo() }, { Set::stereo() } }));
    }

    // Each kind of state that isn't the plugin's, as a section of the test: for state of the
    // plugin's own, which invalidStateIsIgnored doesn't know of
    inline void giveInvalidState (juce::AudioProcessor& processor)
    {
        SECTION ("Random bytes")
        {
            const char garbage[] = "definitely not plugin state";
            processor.setStateInformation (garbage, static_cast<int> (sizeof (garbage)));
        }

        SECTION ("Empty data")
        {
            processor.setStateInformation (nullptr, 0);
        }

        SECTION ("Valid XML with the wrong root tag")
        {
            juce::MemoryBlock state;
            juce::AudioProcessor::copyXmlToBinary (juce::XmlElement ("SomethingElse"), state);
            processor.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        }
    }

    // Every parameter and the preset shown stay as they were
    template <typename Processor>
    void invalidStateIsIgnored (Processor& processor)
    {
        auto& presets = processor.getPresetManager();
        REQUIRE_FALSE (presets.getFactoryPresets().isEmpty());
        REQUIRE (presets.loadPreset (presets.getFactoryPresets().getLast()));
        moveEveryParameter (processor);

        const auto values = valuesOf (processor);
        const auto shown = presets.getCurrent();
        REQUIRE (presets.isModified());

        giveInvalidState (processor);

        CHECK (valuesOf (processor) == values);
        CHECK (presets.getCurrent().name == shown.name);
        CHECK (presets.getCurrent().isFactory == shown.isFactory);
        CHECK (presets.isModified());
    }

    // A session saved with a factory preset showing opens in a new instance with that preset,
    // modified or not, and every parameter where it was
    template <typename Processor>
    void sessionReopensAsSaved (Processor& processor)
    {
        auto& presets = processor.getPresetManager();
        REQUIRE_FALSE (presets.getFactoryPresets().isEmpty());
        REQUIRE (presets.loadPreset (presets.getFactoryPresets().getLast()));

        SECTION ("As loaded")
        {
            REQUIRE_FALSE (presets.isModified());
        }

        SECTION ("With every parameter moved since")
        {
            moveEveryParameter (processor);
            REQUIRE (presets.isModified());
        }

        juce::MemoryBlock state;
        processor.getStateInformation (state);

        Processor reopened;
        reopened.setStateInformation (state.getData(), static_cast<int> (state.getSize()));

        const auto saved = presets.getCurrent();
        const auto shown = reopened.getPresetManager().getCurrent();
        CHECK (shown.name == saved.name);
        CHECK (shown.category == saved.category);
        CHECK (shown.isFactory);
        CHECK (reopened.getPresetManager().isModified() == presets.isModified());

        const auto values = valuesOf (processor);
        const auto reopenedValues = valuesOf (reopened);
        REQUIRE (reopenedValues.size() == values.size());

        for (size_t i = 0; i < values.size(); ++i)
        {
            INFO (processor.getParameters()[static_cast<int> (i)]->getName (100));
            CHECK (std::abs (reopenedValues[i] - values[i]) <= 1.0e-5f);
        }
    }

    // Every factory preset file is listed, sets every parameter once and in range, but those
    // presets don't save, names no other, and loads as itself, unmodified
    template <typename Processor>
    void factoryPresetsSetEveryParameter (Processor& processor)
    {
        auto& presets = processor.getPresetManager();
        const auto config = Processor::createPresetConfig();

        REQUIRE_FALSE (config.factoryPresets.empty());
        REQUIRE (static_cast<size_t> (presets.getFactoryPresets().size()) == config.factoryPresets.size());
        const auto numSaved = processor.getParameters().size() - static_cast<int> (config.ignoredParameterIds.size());

        for (const auto& preset : presets.getFactoryPresets())
        {
            const auto& name = preset.name;
            const auto xml = juce::parseXML (config.factoryPresets[preset.factoryIndex].toString());
            REQUIRE (xml != nullptr);
            const auto* saved = xml->getChildByName (processor.getAPVTS().state.getType());
            REQUIRE (saved != nullptr);

            REQUIRE (presets.loadPreset (preset));
            CHECK (presets.getCurrent().name == name);
            CHECK_FALSE (presets.isModified());

            int numParams = 0;

            for (const auto* param : saved->getChildWithTagNameIterator ("PARAM"))
            {
                INFO (name << ": " << param->getStringAttribute ("id"));
                CHECK (processor.getAPVTS().getParameter (param->getStringAttribute ("id")) != nullptr);
                ++numParams;
            }

            INFO (name);
            CHECK (numParams == numSaved);

            for (auto* parameter : processor.getParameters())
            {
                const auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
                REQUIRE (ranged != nullptr);
                const auto id = ranged->getParameterID();
                const auto* param = saved->getChildByAttribute ("id", id);
                INFO (name << ": " << id);

                if (std::ranges::find (config.ignoredParameterIds, id) != config.ignoredParameterIds.end())
                {
                    CHECK (param == nullptr);
                    continue;
                }

                REQUIRE (param != nullptr);
                const auto value = param->getStringAttribute ("value").getFloatValue();
                const auto loaded = ranged->convertFrom0to1 (ranged->getValue());
                CAPTURE (value, loaded);
                CHECK (value >= ranged->getNormalisableRange().start);
                CHECK (value <= ranged->getNormalisableRange().end);
                CHECK (std::abs (loaded - value) <= std::max (1.0e-6f, std::abs (value) * 1.0e-4f));
            }
        }
    }
}
