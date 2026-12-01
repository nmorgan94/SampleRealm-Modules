/*******************************************************************************
 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 editor
  vendor:             SampleRealm
  version:            1.0.0
  name:               Editor
  description:        What the WebView editor needs natively: presets, screenshots and where the plugin is running. The editor's parts are in web/editor.
  dependencies:       juce_audio_processors, juce_gui_basics, controls
  minimumCppStandard: 20

 END_JUCE_MODULE_DECLARATION
*******************************************************************************/

#pragma once

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <controls/controls.h>

#include "Screenshot.h"
#include "PresetManager.h"
#include "About.h"
