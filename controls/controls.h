/*******************************************************************************
 BEGIN_JUCE_MODULE_DECLARATION

  ID:                 controls
  vendor:             SampleRealm
  version:            1.0.0
  name:               Controls
  description:        The parameter layout made from the specs. The controls themselves are in web/editor.
  dependencies:       juce_audio_processors
  minimumCppStandard: 20

 END_JUCE_MODULE_DECLARATION
*******************************************************************************/

#pragma once

#include <functional>
#include <span>

#include <juce_audio_processors/juce_audio_processors.h>
#include <samplerealm/ParameterSpec.h>

#include "ParameterLayout.h"
#include "ParameterValues.h"
