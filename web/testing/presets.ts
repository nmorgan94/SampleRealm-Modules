// Stand-ins and shared checks for a plugin's preset tests
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import type { PluginBackend, UiInfo } from '../backend.ts';
import { parsePreset, type PresetStorage } from '../demo/localPresets.ts';
import { parseState } from '../demo/workletBackend.ts';

// The preset files a plugin ships, as text
export const presetFiles = (folder: URL) =>
  readdirSync(folder).filter((file) => !file.startsWith('.')).map((file) => readFileSync(new URL(file, folder), 'utf8'));

// As factoryPresetsSetEveryParameter in Tests/PluginTestHelpers.h, on a demo backend made with `files` as its factory presets
// and no user presets
export async function factoryPresetsSetEveryParameter({ presets, getValue }: Pick<PluginBackend, 'presets' | 'getValue'>, info: UiInfo, files: string[]) {
  assert.notEqual(files.length, 0);
  const ids = info.params.filter(({ isPerformanceControl }) => !isPerformanceControl).map(({ id }) => id).sort();

  assert.equal((await presets.list()).length, files.length);

  for (const xml of files) {
    const { name, category, values } = parsePreset(xml, parseState);
    assert.ok(await presets.load({ name, category, isFactory: true }), name);
    assert.deepEqual(presets.status(), { current: { name, category, isFactory: true }, modified: false });
    assert.deepEqual(Object.keys(values).sort(), ids, name);

    for (const { id, min, max, defaultValue, isPerformanceControl } of info.params) {
      const value = isPerformanceControl ? defaultValue : values[id]!;
      assert.ok(value >= min && value <= max, `${name}: ${id} is ${value}`);
      assert.equal(getValue(id), value, `${name}: ${id}`);
    }
  }
}

// The browser's storage, in memory. `items` is what's stored
export function memoryStorage(initial: Record<string, string> = {}): PresetStorage & { items: Map<string, string> } {
  const items = new Map(Object.entries(initial));
  return { items, getItem: (key) => items.get(key) ?? null, setItem: (key, value) => void items.set(key, value) };
}

// A preset file as PresetManager writes it
export const presetXml = (name: string, category: string, values: Record<string, number>) =>
  `<?xml version="1.0" encoding="UTF-8"?>
<PRESET name="${name}" category="${category}" author="Test" formatVersion="1">
  <Parameters>
${Object.entries(values).map(([id, value]) => `    <PARAM id="${id}" value="${value}"/>`).join('\n')}
  </Parameters>
</PRESET>`;
