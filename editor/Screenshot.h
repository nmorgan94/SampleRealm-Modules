#pragma once

//==============================================================================
/** Saves a picture of the editor, for the header's menu. WebViewEditor takes the picture. */
namespace Screenshot
{
    /** Given an invalid image when the picture couldn't be taken. May be called later. */
    using ImageCallback = std::function<void (const juce::Image&)>;

    juce::Result writePng (const juce::Image&, const juce::File&);

    /** "Acme 2026-01-31 14.03.22.png" in a folder, never a file already there. */
    juce::File fileIn (const juce::File& folder, const juce::String& pluginName, juce::Time);

    /** Saved on the desktop under the plugin's name, then shown in Finder or Explorer. */
    juce::Result saveToDesktop (const juce::Image&, const juce::String& pluginName);
}
