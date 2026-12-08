#include <catch2/catch_test_macros.hpp>

#include <editor/editor.h>

#if JUCE_MODULE_AVAILABLE_licensing || JUCE_MODULE_AVAILABLE_activation
 #error "samplerealm::editor brought in licensing; a plugin without activation must have none"
#endif

#include "../StubPlugin.h"

//==============================================================================
TEST_CASE ("Presets work in a plugin with no licensing", "[editor]")
{
    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    StubPlugin::Processor processor;
    PresetManager presets { processor.getAPVTS(), {} };

    CHECK (presets.getCurrent().name == "Init");
}
