// Neither compiler sees across the bridge, so this checks both sides use the same names
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

const read = (path: string) => readFileSync(new URL(path, import.meta.url), 'utf8');
const names = (text: string, pattern: RegExp) => [...text.matchAll(pattern)].map((match) => match[1]).sort();

const editor = read('../../webview_editor/WebViewEditor.cpp');

test('the page calls the native functions the editor defines for updates', () => {
  const defined = names(editor, /withNativeFunction \("(update\w+)"/g);
  const called = names(read('../../web/plugin/pluginBackend.ts'), /call\('(update\w+)'/g);

  assert.ok(defined.length > 0);
  assert.deepEqual([...new Set(called)], defined);
});

test('the editor names each stage as the page does', () => {
  const sent = names(editor, /case Stage::\w+:\s+return "(\w+)";/g);
  const stages = read('../../web/backend.ts').match(/export type UpdateStage = ([^;]+);/)?.[1] ?? '';

  assert.ok(sent.length > 0);
  assert.deepEqual(names(stages, /'(\w+)'/g), sent);
});
