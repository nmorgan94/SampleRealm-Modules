#include <catch2/catch_test_macros.hpp>

#include "PluginTestHelpers.h"
#include "StubPlugin.h"

using namespace TestHelpers;
using SynthFixture = PreparedProcessor<StubPlugin::Synth>;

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
