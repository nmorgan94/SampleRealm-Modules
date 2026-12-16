# SampleRealm-Modules

Code shared by every SampleRealm plugin, fetched by each at a pinned commit.
[JUCE-Starter](https://github.com/nmorgan94/JUCE-Starter) shows the wiring.

## Where things are

### C++

| Folder | Holds |
| --- | --- |
| `core/samplerealm/` | Headers the plugin and its wasm engine share: parameter specs and values, UI info, transport, peak meter, spectrum analyser |
| `licensing/` | JUCE module: machine code, offline licence verification, activation |
| `controls/` | JUCE module: `createParameterLayout` and `ParameterValues`. Needs none of the modules below |
| `editor/` | JUCE module: what the editor needs natively: presets, screenshots, where the plugin runs. No licensing |
| `activation/` | JUCE module: what the activation bar's buttons do, on `editor/` and `licensing/` |
| `updates/` | JUCE module: asks the website for the plugin's latest version, and what the menu's update items do. Needs none of the modules above |
| `webview_editor/` | JUCE module: `WebViewEditor`, which shows a plugin's `ui/` and is the native side of `web/plugin/pluginBackend.ts` |
| `moonbase/` | JUCE module: `MoonbaseLicence`, a plugin's [Moonbase](https://moonbase.sh) licence, on Moonbase's own JUCE module and `webview_editor/`. With the panel's logo and font, and SampleRealm's public key |

The editor itself is in `web/editor/`. The native JUCE one (header, overlays, slider, meter, activation bar) was
removed after commit `bffda6e`: a plugin that still has a native editor stays pinned at or before it.

### CMake

A plugin links the modules it uses, as it links JUCE's, and only those are built into it. Each file starts
with how to use it.

```cmake
include(${SampleRealm-Modules_SOURCE_DIR}/cmake/SampleRealm.cmake)
add_plugin_core(${PROJECT_NAME})
add_webview_ui(${PROJECT_NAME})
target_link_libraries(${PROJECT_NAME} PRIVATE samplerealm::webview_editor)
```

| File | Gives |
| --- | --- |
| `cmake/SampleRealm.cmake` | `samplerealm::controls`, `samplerealm::editor` (with controls), `samplerealm::webview_editor` (with the editor) and `samplerealm::updates`, and the two files below |
| `cmake/Core.cmake` | `add_plugin_core(<target>)`: `<samplerealm/...>` and `buildCommit` |
| `cmake/WebUi.cmake` | `add_webview_ui(<plugin target>)`: `ui/` built into the plugin, for `samplerealm::webview_editor` |
| `cmake/Licensing.cmake` | `add_samplerealm_licence(<plugin target> KEYS <keys> ACTIVATION_PAGE <page>)`: `samplerealm::licensing` and `samplerealm::activation` (with the editor and licensing) linked into the plugin, and `licensing::fixtures` for the plugin's tests |
| `cmake/Moonbase.cmake` | `add_moonbase_licence(<plugin target> PRODUCT_ID <id> FREE <bool>)`: Moonbase's JUCE module, fetched at a pinned commit, and `samplerealm::moonbase` linked into the plugin |
| `cmake/WasmDemo.cmake` | `add_wasm_demo(SOURCES ...)`: the web demo's engine and page |
| `cmake/Tests.cmake` | `add_unit_tests(<plugin target>)`: the plugin's `Tests/` with Catch2 and CTest |
| `cmake/Pluginval.cmake` | `add_pluginval_tests(<plugin target>)`: pluginval on each format. The AU only when the plugin has `COPY_PLUGIN_AFTER_BUILD`, as it is validated where it is installed |

### Web

The npm package `@samplerealm/modules`. Imports name the file: `@samplerealm/modules/demo/localPresets.ts`.

| Folder | Holds |
| --- | --- |
| `web/backend.ts` | The contract between an editor and what runs it |
| `web/editor/` | The editor's parts: header, presets, overlays, slider, meter, menu, text button, parameter maths, `useParam`, `usePixelRatio`, `motion.ts`, `lowPower.ts` and `ShaderCanvas.tsx` |
| `web/plugin/` | `pluginBackend`, the backend inside a WebView |
| `web/demo/` | The web demo: frame, engine loading, worklet backend, local presets (`processor.js` is imported with `?url`) |
| `web/build/` | `webuiConfig`, for the plugin's `ui/vite.config.ts` |
| `web/testing/` | Set-up for a plugin's own web tests |

### Tests

| Folder | Holds |
| --- | --- |
| `Tests/` | The C++ tests, and headers a plugin's tests include: `LicenceFixtures.h`, `PluginTestHelpers.h` |
| `Tests/editor-only/` | The editor module built as a plugin without activation has it, with no licensing |
| `Tests/plugin/` | Tests built into every plugin's tests through `licensing::fixtures`: its company and product names, and that it never trusts the test key |
| `Tests/fixtures/licence/` | The test key and licences, copied from the website |
| `Tests/web/` | The web tests |

```bash
cmake --workflow --preset test           # Debug
cmake --workflow --preset test-release   # Release, as CI runs
npm ci && npm run typecheck && npm test  # web/
```

### Measuring an editor

macOS only, on the plugin's installed Audio Unit. Its windows come to the front for about 40 seconds.

```bash
tools/editor-host/measure.sh <type> <subtype> <manufacturer> <editors> [audio]
tools/editor-host/measure.sh aufx Plgn Cmpy 4 audio   # JUCE-Starter
```

- It gives CPU as a share of one core, from CPU time used over 20 seconds, and memory, for the host and WebKit together.
- It fails unless every window counted as visible and every page drew: a covered page is sent nothing, so costs nothing.
- With `audio` an effect is fed a pulsing tone and an instrument is played 16ths at 174 bpm; neither is heard.
- Its last words say whether the host was in front: a run in front costs more, so compare like with like, and repeat a run before trusting a difference of a few points.
- Measure one and four editors, with and without audio, before and after a change to an editor.

## Using it in a plugin

One line in the plugin's `ui/package.json` names the copy every build uses (`webui/` in a plugin
pinned before the folder was renamed):

```json
"dependencies": {
  "@samplerealm/modules": "github:nmorgan94/SampleRealm-Modules#<full commit id>"
}
```

- The plugin's `cmake/Modules.cmake` reads that line and sets `SampleRealm-Modules_SOURCE_DIR`.
- To try a change before pushing, make the line `"file:../../SampleRealm-Modules"` and run
  `npm install` in the plugin's `ui/`.
- A plugin's licence keys and activation page are in its own `CMakeLists.txt`, given to `add_samplerealm_licence`.
  This repo holds none of them. It does hold SampleRealm's Moonbase address and public key, which are not secrets.
- Tailwind needs `@source '<path to node_modules>/@samplerealm/modules/web';` in the demo's
  stylesheet and `.../web/editor` in the plugin's.
- A plugin's web tests run as `node --import @samplerealm/modules/testing/typescript.mjs --test ...`,
  because Node won't run TypeScript from `node_modules`.
- What every plugin tests the same way is a helper here, called in one line from the plugin's test:
  `parametersMatch`, `onlyMonoOrStereoOut`, `invalidStateIsIgnored`, `sessionReopensAsSaved` and
  `factoryPresetsSetEveryParameter` in `Tests/PluginTestHelpers.h`, and the last one's twin for the demo in
  `web/testing/presets.ts`. `Tests/PluginTestHelperTests.cpp` runs them on a stub. `releaseProblems` is for
  once a plugin has shipped: see Parameters across versions.

### A plugin without the header

- `WebViewEditor::Plugin` takes `presets` and `meter` as pointers, null by default. Its page then
  uses `editorBackend()`, an `EditorBackend`, in place of `pluginBackend()`, adding `onLevel` if it has a meter.
- `DemoFrame` takes an `overlay`, shown over the editor without being scaled with it.
- `LABEL_HEIGHT` in `layout.ts` is the height a slider's name adds under the knob.
- `Plugin::onTick` sends the plugin's own events to the page, and `Plugin::background` is its colour.
  `Plugin::withOptions` adds the plugin's own native functions and initialisation data.
- `LabeledSlider.tsx` takes the plugin's `rotary` drawing, a `unit`, and a `labelClassName`, for a box behind the name say.
- The name goes above with `namePlacement="above"`, sized by `nameHeight`. `pixelsForFullDrag` and `valueText`
  set its drag distance and value text.
- A choice parameter reads a typed name in any case, then a number, from the host and in `parseValue`.
- `engineAt(path)(channels, rate)` takes a sample rate, or `null` for an engine never prepared.
- `HeaderBar.tsx` takes a `{ bold, regular }`, for a title in two weights.
- `LevelMeter.tsx` takes `channels`, the bars shown before the first level, and `onPaint`, to paint its bars on a
  canvas the plugin already draws with the sound.
- `TestHelpers::process (processor, buffer, message)` plays one MIDI message at the start of the block, for a synth.
- A `toggle (...)` spec is an `AudioParameterBool`; `notAutomatable (...)` around any spec keeps hosts from automating it.
- `performanceControl (...)` around a spec, such as pitch bend, marks it played live: give
  `PresetManager::performanceControlIds (specs)` to `PresetManager::Config::ignoredParameterIds`, so presets don't save it and moving it isn't an edit. The web
  demo's presets do the same from `uiInfo`, where `isPerformanceControl` is there only when true.
- `createParameterLayout (specs, floatAttributesFor)` gives a real parameter value text of the plugin's own.
- `withVersionHint (spec, n)` gives a parameter added after a release its version hint: see Parameters across versions.
- `ParameterValues { apvts, specs }`, a member after the APVTS, is how `processBlock` reads parameters: `valueOf (spec)`
  takes no lock and allocates nothing.
- `WorkletBackend.showValue (id, value)` shows a value the engine set itself, from MIDI say, without sending it back.
- `onEvent (name, listener)` in `pluginBackend.ts` hears what `Plugin::onTick` emits, and
  `initialData (name)` reads what `Plugin::withOptions` adds.
- `withCentre (spec, value)` skews a real spec's range so that value sits half way, in place of `skew`; `skewOf (spec)` is the skew either way.
- `HeaderBar.tsx` takes a function of the title's bounds in place of the title, for a title of the plugin's own.
- `ownMenuItems` in `HeaderBar.tsx` adds the plugin's own items to the menu.
- `labelHeight` in `LabeledSlider.tsx` sets the room the name takes. `parseText` reads typed
  text the plugin's way, and the `rotary` drawing is given the `param`.
- `workletBackend`'s `typeParameter` types presets by a choice, as `PresetManager::Config::typeParameterId`, and `extraState` adds
  state outside the parameters to them, stored as each preset's `extra`; `markModified()` reports an edit to it.
- `WorkletBackend.post ({ type: 'call', name, args, floats: { at, values } })` calls an export of the plugin's own in the
  worklet, writing the floats where the export `at` points first. `processorOptions.watch` names exports
  to report: `onMessage` hears `{ type: 'watch', values }` when one changes. A call or a
  watched name the engine can't take comes back as `{ type: 'error', message }`, which the backend logs.
  `processorOptions.frames = { name, size, perSecond }` posts `{ type: 'frame', frame }` about that often: the floats the
  export `name` points at, given the seconds since its last call, as many as the export `size` says.
- `Plugin::tickHz` calls `onTick` faster than the meter's 30 a second, `Plugin::resizeLimits` makes the WebView editor
  resizable, opening at `width` and `height`, and `Plugin::onResized` hears its size.
- `Transport::available` is false where there's no host transport, as in the Standalone. `Transport::hostPlaying` is the
  host's own flag, for a plugin that doesn't need the position. A wasm engine's `setTransport` sets both itself.
- `TextButton` in `controls.tsx` takes a `label` for screen readers.
- A `parseText` answer is snapped to the parameter's range and step.
- For info of the plugin's own beside `uiInfo`: `JsonText::quoted` and `JsonText::number` in `UiInfoJson.h` write it, and
  `readJson (engine, pointer)` reads it. `loadEngine` also gives the compiled `module`, for an engine of the page's own.

### The editor

As JUCE-Starter. Every build needs Node, and on Windows the WebView2 package.

- `juce_add_plugin` takes `NEEDS_WEB_BROWSER TRUE` and `NEEDS_WEBVIEW2 TRUE`, and `add_webview_ui` is called on
  every build. `samplerealm::webview_editor` defines `JUCE_WEB_BROWSER=1` and
  `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` itself.
- `samplerealm::webview_editor` brings in `editor/` and `controls/`: `WebViewEditor` uses their presets and screenshots.
- `useSpring (target)` in `motion.ts` eases a drawn value to its target, and follows it exactly while `immediate`, as during a drag.
- `ShaderCanvas.tsx` draws a fragment shader behind or between the editor's parts. Its `uniforms` returns null
  when nothing changed, and it then draws nothing until `onChange` calls back. Its first answer is its first
  frame. A shader this GPU won't take is logged and not drawn.
- With a `mesh`, `ShaderCanvas` draws that many vertices with depth, in WebGL 2. A uniform can then be a `DataTexture`.
- `HeaderBar` adds "Low power UI" to its menu, kept in the page's `localStorage`. With it on, or the system's
  "Reduce motion", springs jump and a `ShaderCanvas` shows its `restingUniforms` as one frame, leaving
  `uniforms` and `onChange` alone. A plugin's own motion asks `useStillUi()`.
- "Low power UI" also draws `LevelMeter` every other tick (`updateBarAfter`), and a plugin's own displays
  should ask `useLowPowerUi()` and halve their rate.
- `ShaderCanvas` draws 30 times a second at most, or its `framesPerSecond`.
- Send the page nothing when nothing changed: `WebViewEditor` sends a silent `level` once, and an `onTick` does the same.
- A page that can't be seen, its window behind others say, tells `WebViewEditor` (`pageVisible`), which then
  sends it nothing and doesn't call `onTick`.
- `Plugin::makeOverlay` makes a JUCE component of the plugin's own, a licence panel say, which the editor keeps at its
  own size. The page is hidden while it is visible: JUCE draws nothing over a web view.

### A plugin without activation

It has no licensing code: it doesn't include `cmake/Licensing.cmake`, and leaves out
`Plugin::activation`. Its page is told the bar never shows. A plugin with activation
includes `cmake/Licensing.cmake`, calls `add_samplerealm_licence` and includes `<activation/activation.h>`.

### A plugin licensed through Moonbase

Only its licensed build includes `cmake/Moonbase.cmake`, which `SampleRealm.cmake` leaves out: a build without it
has no Moonbase code, and neither have this repo's tests. Modulate shows the wiring.

```cmake
if(PLUGIN_LICENSING STREQUAL "moonbase")
    include(${SampleRealm-Modules_SOURCE_DIR}/cmake/Moonbase.cmake)
    add_moonbase_licence(${PROJECT_NAME} PRODUCT_ID example-product FREE TRUE)
endif()
```

- The account's address and public key, the offline page, the logo and the colours are SampleRealm's unless
  `ENDPOINT`, `PUBLIC_KEY`, `OFFLINE_PAGE`, `LOGO` and `COLOURS` say otherwise. None is a secret; the API key never
  goes in a plugin. The file starts with what each takes.
- The plugin's code is behind `#if JUCE_MODULE_AVAILABLE_moonbase`, including `<moonbase/moonbase.h>`.
- The processor owns a `MoonbaseLicence` and calls `prepare`. An instrument calls `process (buffer)` after its own
  processing, which fades to silence without a licence. An effect gives `prepare` its channels and block size too, and
  calls `keepInput (buffer, inputChannels)` before its processing and `restoreInput (buffer)` after it: without a
  licence its input goes on as it came, and the effect keeps running so the two fade.
- `addTo (plugin)` on the `WebViewEditor::Plugin` gives the editor Moonbase's panel, as `makeOverlay`, and the
  native function behind the backend's `showLicence` (`web/plugin/licence.ts`), which `HeaderBar` shows as a
  "Licence" menu item. A plugin without a licence has neither.
- The plugin is open while Moonbase first reads the stored licence, so a licensed plugin never starts locked.
- The licence is `license.mb` beside the plugin's presets. It lasts 14 days without Moonbase being reached, and a
  loaded plugin checks it online at most once a day, as Moonbase bills each check.
- A plugin that is sold asks for its trial itself only when Moonbase revoked and removed the stored licence, on a
  computer where a trial has run. A free one offers no trial.
- A plugin's tests run licensed, with Moonbase never asked and no licence file read: `Tests/PluginTestHelpers.h`
  calls `MoonbaseLicence::stayOffline (true)`. A processor made while its `Unlicensed` lives has no licence, and
  `peakOfANote` is for an instrument's test of the gate. A plugin's own test of it is the only test of this module.

### Update notices

The contract is the website's `docs/update-check.md`. The plugin tells the user, shows the release's notes and saves
its installer in Downloads when asked. It never runs one.

- The processor owns one `updates::UpdateCheck`, made on first use from the plugin's page, as
  `https://example.com/plugins/example`: `PLUGIN_UPDATE_PAGE` in the plugin's `CMakeLists.txt`, the same in every build. An empty
  page, or one that isn't https or on `http://localhost`, never asks and shows nothing.
- It asks `<page>/version` at most once a day, on a background thread, and keeps what it heard in
  `<COMPANY_NAME>/<PRODUCT_NAME>.updates`.
- An editor makes an `UpdateActions` as it opens, which starts the check that is due: never the processor, as hosts
  load plugins to scan them.
- A process's instances share what they know, so one asks for all of them and each shows the same switch.
- `Tests/PluginTestHelpers.h` calls `UpdateCheck::neverAsk()`, so a plugin's tests never ask the website.
- The plugin gives `WebViewEditor::Plugin::updates`, and `HeaderBar.tsx` takes the backend's `updates`. The demo has none.
- Choosing the notice opens `UpdateOverlay.tsx`, which `HeaderBar` shows itself. `UpdateActions` owns an
  `updates::UpdateDownload`: it asks `<page>/release` for the notes, and saves `<page>/download/<mac|windows>`
  as `<COMPANY_NAME>-<PRODUCT_NAME>-<version>-<macOS.dmg|Windows.exe>` in the user's Downloads, on a background thread.
- Where the website hands out no installer, or the download fails or can't be saved, the screen's button opens the
  plugin's page. Closing the editor stops a download and leaves no file.
- A Moonbase build shows the same: `MoonbaseLicence` turns Moonbase's own update prompt off.

### Screenshots

"Screenshot" in the header's menu saves a PNG of the editor, at exactly its bounds, on the desktop as
`<plugin name> <date> <time>.png`, and shows it in Finder or Explorer. A plugin does nothing to have it.

- JUCE can't paint the page, so `WebViewEditor` asks the web view (`WebViewScreenshot`), which
  gives the display's scale: twice the size only on a Retina screen. The page waits for its menu to go first.
- The demo has none, and neither has a plugin without the header.

### What the plugin supplies to the editor

- Colours: its stylesheet defines `--color-` `background`, `widget`, `line`, `fg`, `thumb`,
  `clip`, `header`, `title`, `activation`, `activation-outline`, `overlay-dim`, `overlay-panel`,
  `overlay-outline`, `input`, `input-outline`, `input-focus`, `input-highlight` and `scrollbar`.
  Optional, falling back to those: `button-text`, `meter-background`, `menu`, `menu-header`,
  `menu-highlight` and `menu-highlight-text`.
- Fonts: `fonts.ts` assumes Orbitron.
- The manual: `useManual(markdown)`.

## Parameters across versions

Once a plugin has shipped, sessions, presets and host automation saved with it must still work. Logic and GarageBand
find a parameter by its place in the AU list, which is sorted by version hint.

- **Adding:** every spec's hint is 1 unless given. A parameter added after a release is
  `withVersionHint ({ ... }, n)`, n being one more than the highest hint already shipped. Those added in the same
  release share n.
- **Retiring, never removing:** keep its spec in `all` with the same id, range and hint, and its snapshot row. Stop
  reading it in the DSP, and take away its control and its part of the manual. Its name may end "(unused)". An old
  project that used it may now sound different: decide that as any change to the sound.
- **Changing one that shipped:**

  | Change | |
  | --- | --- |
  | Name, unit, value text, default, a choice's name | Safe |
  | A choice added at the end | Sessions keep theirs; automation and modulation of that parameter shift. Say so in the release notes |
  | Range, skew, step, centre | Avoid: automation is saved as 0 to 1 and would play other values. Add a parameter instead |
  | `automatable` turned off | Avoid: automation saved for it stops playing |
  | Kind, a choice inserted, removed or moved, the id, the hint | Never |
  | What it does to the sound | Only on purpose: the plugin's golden renders catch it |

  A changed row in the plugin's snapshot test is a change to a shipped parameter, so it is checked against this table.
- **At each release:** from the release commit, write the processor's state as `Tests/fixtures/session-<version>.xml`
  with a hidden test, as golden renders are recorded: `getStateInformation`, then `getXmlFromBinary` and `writeTo`.
  Point the plugin's release test at it: `CHECK (TestHelpers::releaseProblems (processor, *session) == "")`.
  It names a parameter that's gone, or one added without a higher hint. The first release adds the test.
- **Before a release that adds or retires parameters:** open a project saved with the last release in Logic and in a
  VST3 host, and check its automation still moves the same controls.

## Rules

- A plugin pins a commit id, never a branch: its cache would keep the branch's first fetch.
- The `add_licensing`, `add_plugin_activation`, `add_plugin_updates`, `add_plugin_editor` and `add_plugin_controls`
  helpers are gone. A plugin pinned before that keeps them; one that moves its pin links `samplerealm::` modules instead.
- A module's settings are compile definitions its cmake file gives whatever links it. `COMPANY_NAME` and
  `PRODUCT_NAME` that can't name a file fail the build, not the configure.
- The machine code recipe and the licence format can't change: shipped plugins and issued licences
  depend on them. `Tests/LicenceTests.cpp` holds the known answer.
- A licence is for one plugin on one machine: the machine code's salt is
  `<COMPANY_NAME>/<PRODUCT_NAME>/machine-code/v1` and the file `<COMPANY_NAME>/<PRODUCT_NAME>.licence`,
  so neither name can change once the plugin ships.
- Plugin builds must never trust the test key, and its private half must never be copied here.
- `core/` builds for wasm: `juce_core` and `juce_audio_basics` only, and no `juce::String`, `var`,
  `JSON`, printf or `to_chars`.
- A plugin's wasm engine exports `uiInfo()`, `prepare(sampleRate, channels)`, `setParam(index, value)`,
  `channel(index)` (an effect's input is written there, and the output read back),
  `render(numSamples)` and, for a plugin with a meter, `peak(index)`. An effect adds `setTransport(bpm, playing, ppq)`, a synth
  `midi(status, data1, data2)`. `web/demo/processor.js` and `web/testing/engine.ts` rely on these.
