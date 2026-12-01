import assert from 'node:assert/strict';
import { test } from 'node:test';
import type { KeyValueStorage } from '../../web/browserStorage.ts';
import { lowPowerMenuItems, lowPowerSetting, LOW_POWER_TICKS_PER_DRAW } from '../../web/editor/lowPower.ts';
import type { MenuItem } from '../../web/editor/Menu.tsx';
import { emptyBar, updateBar, updateBarAfter, UPDATE_HZ } from '../../web/editor/meter.ts';
import { memoryStorage } from '../../web/testing/presets.ts';

const switchItem = (items: MenuItem[]) => {
  const item = items[0];
  assert.ok(item?.kind === 'item');
  return item;
};

test('low power is off until switched on, and is remembered', () => {
  const storage = memoryStorage();
  assert.equal(lowPowerSetting(storage).on(), false);
  assert.equal(lowPowerSetting(undefined).on(), false);

  lowPowerSetting(storage).set(true);
  assert.equal(lowPowerSetting(storage).on(), true);

  lowPowerSetting(storage).set(false);
  assert.equal(lowPowerSetting(storage).on(), false);
});

test('the menu switch is ticked while on, and choosing it turns it the other way and tells listeners', () => {
  const setting = lowPowerSetting(memoryStorage());
  let notified = 0;
  setting.subscribe(() => notified++);

  assert.equal(switchItem(lowPowerMenuItems(setting)).label, 'Low power UI');
  assert.equal(switchItem(lowPowerMenuItems(setting)).ticked, false);

  switchItem(lowPowerMenuItems(setting)).onSelect?.();
  assert.equal(setting.on(), true);
  assert.equal(switchItem(lowPowerMenuItems(setting)).ticked, true);
  assert.equal(notified, 1);

  switchItem(lowPowerMenuItems(setting)).onSelect?.();
  assert.equal(setting.on(), false);
  assert.equal(notified, 2);
});

test('storage that refuses still lets the switch work for the page', () => {
  const refusing: KeyValueStorage = {
    getItem: () => {
      throw new Error('blocked');
    },
    setItem: () => {
      throw new Error('full');
    },
  };
  const setting = lowPowerSetting(refusing);
  let notified = 0;
  setting.subscribe(() => notified++);

  assert.equal(setting.on(), false);
  setting.set(true);
  assert.equal(setting.on(), true);
  assert.equal(notified, 1);
});

test('a meter drawn half as often falls and holds its clip light just as long', () => {
  const loud = updateBar(emptyBar(), 2);
  let everyTick = loud;
  let everyOtherTick = loud;

  for (let tick = 0; tick < UPDATE_HZ; tick++) everyTick = updateBar(everyTick, 0);
  for (let drawing = 0; drawing < UPDATE_HZ / LOW_POWER_TICKS_PER_DRAW; drawing++) everyOtherTick = updateBarAfter(everyOtherTick, 0, LOW_POWER_TICKS_PER_DRAW);

  assert.deepEqual(everyOtherTick, everyTick);
  assert.equal(updateBarAfter(emptyBar(), 0.5, LOW_POWER_TICKS_PER_DRAW).levelDb, updateBar(emptyBar(), 0.5).levelDb);
});
