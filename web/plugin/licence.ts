import { getNativeFunction } from '@juce-framework/webview';

// As licenceShow in moonbase/MoonbaseLicence.cpp
const name = 'licenceShow';

// What the header's "Licence" menu item does. Only a plugin licensed by Moonbase has it
export const showLicence = (): (() => void) | undefined =>
  window.__JUCE__.initialisationData.__juce__functions.includes(name) ? () => void getNativeFunction(name)() : undefined;
