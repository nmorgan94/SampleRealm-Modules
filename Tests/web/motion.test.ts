import assert from 'node:assert/strict';
import { test } from 'node:test';
import { isSettled, KNOB_SPRING, restingAt, stepSpring } from '../../web/editor/motion.ts';

const FRAME_SECONDS = 1 / 60;

test('a knob spring settles exactly on its target within half a second, barely overshooting', () => {
  let spring = restingAt(0);
  let furthest = 0;
  let frames = 0;

  while (!isSettled(spring, 1)) {
    spring = stepSpring(spring, 1, FRAME_SECONDS, KNOB_SPRING);
    furthest = Math.max(furthest, spring.position);
    frames++;
    assert.ok(frames <= 30, 'still moving after half a second');
  }

  assert.deepEqual(spring, restingAt(1));
  assert.ok(furthest < 1.02, `overshot to ${furthest}`);
});

test('a spring follows a target that moves before it arrives', () => {
  let spring = restingAt(0);
  for (let frame = 0; frame < 5; frame++) spring = stepSpring(spring, 1, FRAME_SECONDS, KNOB_SPRING);
  assert.ok(spring.position > 0 && spring.position < 1);

  for (let frame = 0; frame < 60; frame++) spring = stepSpring(spring, 0.25, FRAME_SECONDS, KNOB_SPRING);
  assert.deepEqual(spring, restingAt(0.25));
});

test('a late frame stays stable and moves no further than a tenth of a second would', () => {
  const late = stepSpring(restingAt(0), 1, 30, KNOB_SPRING);
  const tenthOfASecond = stepSpring(restingAt(0), 1, 0.1, KNOB_SPRING);

  assert.deepEqual(late, tenthOfASecond);
  assert.ok(late.position > 0 && late.position < 1.02);
});
