import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { MenuItem } from '../../web/editor/Menu.tsx';
import { isMenuKey, nextChoice, scrollTopShowing } from '../../web/editor/menuKeys.ts';

const items: MenuItem[] = [
  { kind: 'header', label: 'Factory' },
  { kind: 'item', label: 'Init' },
  { kind: 'item', label: 'Locked', disabled: true },
  { kind: 'separator' },
  { kind: 'submenu', label: 'Kicks', items: [] },
];

test('the keys step over headers, separators and disabled items, and go round at the ends', () => {
  assert.equal(nextChoice(items, 1, 1), 4);
  assert.equal(nextChoice(items, 4, 1), 1);
  assert.equal(nextChoice(items, 1, -1), 4);
  assert.equal(nextChoice(items, 4, -1), 1);
});

test('the first key lands on the first row going down, and the last going up', () => {
  assert.equal(nextChoice(items, null, 1), 1);
  assert.equal(nextChoice(items, null, -1), 4);
});

test('an open menu keeps every key that moves in one, and lets the rest by', () => {
  for (const key of ['ArrowLeft', 'ArrowRight', 'Home', 'End', 'PageUp', 'PageDown']) assert.equal(isMenuKey(key), true);
  assert.equal(isMenuKey('Escape'), false);
  assert.equal(isMenuKey('a'), false);
});

test('a list scrolls only as far as brings the row into view', () => {
  // Rows 17 high in a view of 100, scrolled to 50
  assert.equal(scrollTopShowing(68, 17, 50, 100), 50);
  assert.equal(scrollTopShowing(34, 17, 50, 100), 34);
  assert.equal(scrollTopShowing(170, 17, 50, 100), 87);
});

test('a menu with nothing to choose has no row for the keys', () => {
  assert.equal(nextChoice([{ kind: 'header', label: 'Empty' }, { kind: 'item', label: 'No presets yet', disabled: true }], null, 1), null);
  assert.equal(nextChoice([], null, 1), null);
});
