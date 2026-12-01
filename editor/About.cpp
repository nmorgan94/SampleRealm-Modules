#include "About.h"

namespace About
{
    juce::String running (const juce::AudioProcessor& processor)
    {
        const juce::String format (juce::AudioProcessor::getWrapperTypeDescription (processor.wrapperType));
        const juce::PluginHostType host;

        return host.type == juce::PluginHostType::UnknownHost ? format : format + " in " + host.getHostDescription();
    }
}
