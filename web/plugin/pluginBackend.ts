// The C++ side of these names is webview_editor/WebViewEditor.cpp
import { getNativeFunction, getSliderState } from '@juce-framework/webview';
import { listenerSet, paramLookup, type ActivationBackend, type ActivationStatus, type EditorBackend, type Level, type PluginBackend, type PresetBackend, type PresetEntry, type PresetStatus, type UiInfo, type UpdateBackend, type UpdateStatus } from '../backend.ts';
import { toProportion } from '../editor/params.ts';
import { showLicence } from './licence.ts';

// JUCE's type lists only its own initialisation data. presetStatus is there when the plugin has presets, updateStatus when it checks for updates
type InitialisationData = { uiInfo: string[]; presetStatus?: string[]; activationStatus: string[]; updateStatus?: string[]; running: string[] };

// A native function that can fail completes with why, or nothing when it worked
const error = async (result: Promise<unknown>) => ((await result) as string) || null;

function pluginActivation(initial: ActivationStatus): ActivationBackend {
  let status = initial;
  const listeners = listenerSet<[ActivationStatus]>();

  const update = (payload: unknown) => {
    status = payload as ActivationStatus;
    listeners.notify(status);
  };

  const call = (name: string) => getNativeFunction(name)();

  // Activated or not, the bar follows what the plugin now says
  const message = async (result: Promise<unknown>) => {
    const said = await error(result);
    update(await call('activationStatus'));
    return said;
  };

  window.__JUCE__.backend.addEventListener('activationStatus', update);

  return {
    status: () => status,
    onStatus: listeners.add,
    openBrowser: () => void call('activationOpenBrowser'),
    paste: () => message(call('activationPaste')),
    importFile: () => message(call('activationImport')),
  };
}

function pluginUpdates(initial: UpdateStatus): UpdateBackend {
  let status = initial;
  const listeners = listenerSet<[UpdateStatus]>();

  const update = (payload: unknown) => {
    status = payload as UpdateStatus;
    listeners.notify(status);
  };

  const call = (name: string, ...args: unknown[]) => getNativeFunction(name)(...args);

  // Asked again once listening, in case the check finished first
  window.__JUCE__.backend.addEventListener('updateStatus', update);
  call('updateStatus').then(update);

  return {
    status: () => status,
    onStatus: listeners.add,
    openPage: () => void call('updateOpenPage'),
    setChecking: (checking) => void call('updateSetChecking', checking),
    showRelease: async () => update(await call('updateShowRelease')),
    download: () => void call('updateDownload'),
    cancelDownload: () => void call('updateCancelDownload'),
    showDownloaded: () => void call('updateShowDownloaded'),
  };
}

function pluginPresets(initial: PresetStatus): PresetBackend {
  let status = initial;
  const listeners = listenerSet<[PresetStatus]>();

  const update = (payload: unknown) => {
    status = payload as PresetStatus;
    listeners.notify(status);
  };

  const call = (name: string, ...args: unknown[]) => getNativeFunction(name)(...args);

  // Asked again once listening, in case a change came first
  window.__JUCE__.backend.addEventListener('presetStatus', update);
  call('presetStatus').then(update);

  return {
    status: () => status,
    onStatus: listeners.add,
    list: async () => (await call('presetList')) as PresetEntry[],
    current: async () => ((await call('presetCurrent')) as PresetEntry | null | undefined) ?? null,
    load: async (preset) => (await call('presetLoad', preset)) === true,
    loadInit: async () => void (await call('presetInit')),
    loadNext: async () => void (await call('presetStep', 1)),
    loadPrevious: async () => void (await call('presetStep', -1)),
    exists: async (name) => (await call('presetExists', name)) as boolean,
    save: (name, category) => error(call('presetSave', name, category)),
    rename: (preset, newName) => error(call('presetRename', preset, newName)),
    remove: (preset) => error(call('presetDelete', preset)),
    showFolder: () => void call('presetShowFolder'),
  };
}

const initialisationData = () => window.__JUCE__.initialisationData as unknown as InitialisationData;

// A plugin's own initialisation data from Plugin::withOptions. JUCE wraps each item in an array
export const initialData = <Data>(name: string) => (window.__JUCE__.initialisationData as unknown as Record<string, Data[]>)[name]![0]!;

// What WebViewEditor emits, a plugin's own events from Plugin::onTick included. Returns how to stop listening
export const onEvent = <Payload>(name: string, listener: (payload: Payload) => void) => {
  const handle = window.__JUCE__.backend.addEventListener(name, (payload) => listener(payload as Payload));
  return () => window.__JUCE__.backend.removeEventListener(handle);
};

// For a plugin whose WebViewEditor was given a meter
export const onLevel = (listener: (level: Level) => void) => onEvent('level', listener);

// WebViewEditor sends a page nothing while it can't be seen, as when its window is behind others
let reportingVisibility = false;

function reportVisibility() {
  if (reportingVisibility) return;
  reportingVisibility = true;
  const pageVisible = getNativeFunction('pageVisible');
  const report = () => void pageVisible(document.visibilityState === 'visible');
  document.addEventListener('visibilitychange', report);
  report();
}

// For a plugin whose WebViewEditor was given no presets
export function editorBackend(data = initialisationData()): EditorBackend {
  reportVisibility();
  const { uiInfo, activationStatus, updateStatus, running } = data;
  const activation = JSON.parse(activationStatus[0]) as ActivationStatus;
  const info = JSON.parse(uiInfo[0]) as UiInfo;
  // A slider state for every kind, as WebViewEditor's relays
  const entry = paramLookup(new Map(info.params.map((param) => [param.id, { param, slider: getSliderState(param.id) }])));

  const param = (id: string) => entry(id).param;
  const slider = (id: string) => entry(id).slider;

  return {
    info,
    running: running[0],
    // Its functions exist only where the bar could show
    activation: activation.show ? pluginActivation(activation) : undefined,
    updates: updateStatus ? pluginUpdates(JSON.parse(updateStatus[0]) as UpdateStatus) : undefined,
    showLicence: showLicence(),
    screenshot: () => error(getNativeFunction('screenshot')()),
    param,
    getValue: (id) => slider(id).getScaledValue(),
    setValue: (id, value) => slider(id).setNormalisedValue(toProportion(param(id), value)),
    beginGesture: (id) => slider(id).sliderDragStarted(),
    endGesture: (id) => slider(id).sliderDragEnded(),
    subscribe: (id, listener) => {
      const state = slider(id);
      const handle = state.valueChangedEvent.addListener(() => listener(state.getScaledValue()));
      return () => state.valueChangedEvent.removeListener(handle);
    },
  };
}

export function pluginBackend(): PluginBackend {
  const data = initialisationData();
  if (!data.presetStatus) throw new Error('The plugin has no presets: its page uses editorBackend()');

  return { ...editorBackend(data), presets: pluginPresets(JSON.parse(data.presetStatus[0]) as PresetStatus), onLevel };
}
