#include <catch2/catch_test_macros.hpp>

#include "PluginTestHelpers.h"
#include "StubPlugin.h"

using namespace TestHelpers;
using SynthFixture = PreparedProcessor<StubPlugin::Synth>;

namespace
{
    constexpr auto mute = ParameterSpecs::toggle ("mute", "Mute", false);
    constexpr auto muteAddedLater = ParameterSpecs::withVersionHint (mute, 2);
    constexpr ParameterSpecs::Spec drive { "drive", "Drive", ParameterSpecs::Kind::real, 0.0f, 1.0f, 0.0f };

    struct PluginWith
    {
        explicit PluginWith (std::span<const ParameterSpecs::Spec* const> specs)
            : apvts { host, nullptr, "Parameters", createParameterLayout (specs) } {}

        StubPlugin::SilentProcessor host;
        juce::AudioProcessorValueTreeState apvts;
    };

    std::unique_ptr<juce::XmlElement> sessionSavedWith (std::span<const ParameterSpecs::Spec* const> specs)
    {
        return PluginWith { specs }.apvts.copyState().createXml();
    }
}

//==============================================================================
// The checks plugins share, on a plugin that passes them
TEST_CASE_METHOD (SynthFixture, "The stub's parameter matches its snapshot", "[helpers]")
{
    parametersMatch (processor, {
        { "gain", 1, "Gain", "dB", -24.0f, 24.0f, 0.1f, 1.0f, 0.0f, { "-24.0", "0.0", "24.0" } },
    });
}

TEST_CASE_METHOD (SynthFixture, "The stub has only mono or stereo out", "[helpers]")
{
    onlyMonoOrStereoOut (processor);
}

TEST_CASE_METHOD (SynthFixture, "The stub ignores invalid state", "[helpers]")
{
    invalidStateIsIgnored (processor);
}

TEST_CASE_METHOD (SynthFixture, "The stub's session reopens as saved", "[helpers]")
{
    sessionReopensAsSaved (processor);
}

TEST_CASE_METHOD (SynthFixture, "The stub's factory presets set every parameter", "[helpers]")
{
    factoryPresetsSetEveryParameter (processor);
}

TEST_CASE ("A plugin that kept every released parameter, and added one with a higher hint, follows the release", "[helpers]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    static constexpr std::array released { &StubPlugin::gain };
    static constexpr std::array specs { &StubPlugin::gain, &muteAddedLater };
    PluginWith plugin { specs };

    CHECK (releaseProblems (plugin.host, *sessionSavedWith (released)) == "");
}

TEST_CASE ("The release check names a parameter that's gone, one added without a higher hint, and a session with none", "[helpers]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;
    static constexpr std::array released { &StubPlugin::gain, &drive };
    static constexpr std::array specs { &StubPlugin::gain, &mute };
    PluginWith plugin { specs };

    CHECK (releaseProblems (plugin.host, *sessionSavedWith (released)) == "drive is gone; mute was added with version hint 1, not above 1");
    CHECK (releaseProblems (plugin.host, *sessionSavedWith ({})) == "The session has no parameters");
}
