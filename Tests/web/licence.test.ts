// Neither compiler sees across the bridge, so this checks both sides use the same name
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

const read = (path: string) => readFileSync(new URL(path, import.meta.url), 'utf8');

test('the page calls the native function the licence defines', () => {
  const defined = [...read('../../moonbase/MoonbaseLicence.cpp').matchAll(/withNativeFunction \("(\w+)"/g)].map((match) => match[1]);
  assert.equal(defined.length, 1);
  assert.equal(read('../../web/plugin/licence.ts').match(/const name = '(\w+)';/)?.[1], defined[0]);
});
