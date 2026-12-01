// Web only: values that ease to their target, unless the system asks for less motion
import { useEffect, useReducer, useRef, useSyncExternalStore } from 'react';
import { useLowPowerUi } from './lowPower.ts';

export interface Spring {
  position: number;
  velocity: number;
}

export interface SpringShape {
  stiffness: number;
  damping: number;
}

// Just under critical damping, for a proportion from 0 to 1
export const KNOB_SPRING: SpringShape = { stiffness: 600, damping: 44 };

const MAX_STEP_SECONDS = 1 / 240;
// A frame that arrives late, after the page was hidden say, moves no further than this
const MAX_FRAME_SECONDS = 0.1;
const REST_DISTANCE = 0.0005;
const REST_SPEED = 0.005;

export const restingAt = (position: number): Spring => ({ position, velocity: 0 });

export const isSettled = (spring: Spring, target: number) =>
  Math.abs(target - spring.position) < REST_DISTANCE && Math.abs(spring.velocity) < REST_SPEED;

export function stepSpring(spring: Spring, target: number, seconds: number, shape: SpringShape): Spring {
  let { position, velocity } = spring;

  for (let remaining = Math.min(seconds, MAX_FRAME_SECONDS); remaining > 0; remaining -= MAX_STEP_SECONDS) {
    const step = Math.min(remaining, MAX_STEP_SECONDS);
    velocity += (shape.stiffness * (target - position) - shape.damping * velocity) * step;
    position += velocity * step;
  }

  const moved = { position, velocity };
  return isSettled(moved, target) ? restingAt(target) : moved;
}

const systemSetting = () => window.matchMedia('(prefers-reduced-motion: reduce)');

const whenSystemSettingChanges = (changed: () => void) => {
  const setting = systemSetting();
  setting.addEventListener('change', changed);
  return () => setting.removeEventListener('change', changed);
};

// The system's "Reduce motion" setting
export function useReducedMotion() {
  return useSyncExternalStore(whenSystemSettingChanges, () => systemSetting().matches);
}

// Whether the editor's decoration should keep still: the system asks for less motion, or "Low power UI" is on
export function useStillUi() {
  const reduced = useReducedMotion();
  const lowPower = useLowPowerUi();
  return reduced || lowPower;
}

// The target itself while immediate, as during a drag, or while the UI keeps still
export function useSpring(target: number, { shape = KNOB_SPRING, immediate = false } = {}) {
  const still = useStillUi();
  const jump = immediate || still;
  const spring = useRef(restingAt(target));
  const [, redraw] = useReducer((frames: number) => frames + 1, 0);
  // Null at rest. Kept across targets: one that changes between frames must not restart the clock
  const steppedAt = useRef<number | null>(null);

  useEffect(() => {
    if (jump) {
      spring.current = restingAt(target);
      steppedAt.current = null;
      return;
    }

    if (isSettled(spring.current, target)) {
      steppedAt.current = null;
      return;
    }

    steppedAt.current ??= performance.now();

    const advance = (now: number) => {
      spring.current = stepSpring(spring.current, target, (now - (steppedAt.current ?? now)) / 1000, shape);
      redraw();
      const settled = isSettled(spring.current, target);
      steppedAt.current = settled ? null : now;
      if (!settled) frame = requestAnimationFrame(advance);
    };

    let frame = requestAnimationFrame(advance);
    return () => cancelAnimationFrame(frame);
  }, [target, jump, shape]);

  return jump ? target : spring.current.position;
}
