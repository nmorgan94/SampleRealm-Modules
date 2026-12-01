#pragma once

// For web/editor/about.ts, which writes the rest
namespace About
{
    /** "VST3 in Ableton Live", or the format alone when the host is unknown. */
    juce::String running (const juce::AudioProcessor&);
}
