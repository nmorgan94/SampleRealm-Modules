/*******************************************************************************
 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 webview_editor
  vendor:             SampleRealm
  version:            1.0.0
  name:               WebView editor
  description:        The plugin's ui/ shown in a WebView, and the native side of web/plugin/pluginBackend.ts.
  dependencies:       juce_gui_extra, editor
  minimumCppStandard: 20

 END_JUCE_MODULE_DECLARATION
*******************************************************************************/

#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include <editor/editor.h>
#include <samplerealm/PeakMeter.h>

// Only a plugin that links samplerealm::activation has it
#if JUCE_MODULE_AVAILABLE_activation
 #include <activation/activation.h>
#endif

// Only a plugin that links samplerealm::updates has it
#if JUCE_MODULE_AVAILABLE_updates
 #include <updates/updates.h>
#endif

#include "WebViewScreenshot.h"
#include "WebViewEditor.h"
