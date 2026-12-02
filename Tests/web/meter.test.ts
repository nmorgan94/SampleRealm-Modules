import assert from 'node:assert/strict';
import { test } from 'node:test';
import { CLIP_HOLD_TICKS, emptyBar, FLOOR_DB, isAtRest, isClipping, isOnScale, updateBar, UPDATE_HZ, type Bar } from '../../web/editor/meter.ts';

const near = (actual: number, expected: number, tolerance: number) =>
  assert.ok(Math.abs(actual - expected) <= tolerance, `${actual} is not within ${tolerance} of ${expected}`);

const tick = (bar: Bar, peak: number, times = 1) => {
  for (let i = 0; i < times; i++) bar = updateBar(bar, peak);
  return bar;
};

test('bars rise at once and fall smoothly', () => {
  let bar = emptyBar();
  assert.equal(bar.levelDb, FLOOR_DB);

  bar = tick(bar, 0.5);
  near(bar.levelDb, -6.02, 0.01);

  bar = tick(bar, 1);
  near(bar.levelDb, 0, 1e-6);

  // One second of silence falls 20 dB
  bar = tick(bar, 0, UPDATE_HZ);
  near(bar.levelDb, -20, 0.01);

  // Then it settles on the floor and stops asking for repaints
  bar = tick(bar, 0, 10 * UPDATE_HZ);
  assert.equal(bar.levelDb, FLOOR_DB);
  assert.deepEqual(updateBar(bar, 0), bar);
});

test('a bar is at rest once it has fallen to the floor and its clip light is out, and silence keeps it there', () => {
  assert.ok(isAtRest(emptyBar()));
  assert.ok(!isAtRest(tick(emptyBar(), 0.5)));
  // -90 dB is under the scale's floor, so it wakes nothing
  assert.ok(!isOnScale(0));
  assert.ok(!isOnScale(0.00003));
  assert.ok(isOnScale(0.01));

  const clipped = tick(tick(emptyBar(), 2), 0, CLIP_HOLD_TICKS - 1);
  assert.ok(!isAtRest(clipped));

  const fallen = tick(clipped, 0, 3 * UPDATE_HZ);
  assert.ok(isAtRest(fallen));
  assert.deepEqual(tick(fallen, 0), fallen);
});

test('the clip light holds after going over 0 dB', () => {
  for (const peak of [1.5, Infinity]) {
    let bar = emptyBar();
    assert.equal(isClipping(bar), false);

    bar = tick(bar, peak);
    assert.equal(isClipping(bar), true, `${peak}`);
    assert.equal(bar.levelDb, 0, 'capped at the top of the scale');

    bar = tick(bar, 0, CLIP_HOLD_TICKS - 1);
    assert.equal(isClipping(bar), true);
    assert.ok(bar.levelDb < 0, 'even an infinite peak falls away');

    assert.equal(isClipping(updateBar(bar, 0)), false);
  }
});
