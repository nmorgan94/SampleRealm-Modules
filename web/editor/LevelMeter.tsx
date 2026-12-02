// A bar per channel, with a clip light above it
import { useEffect, useRef, useState } from 'react';
import type { PluginBackend } from '../backend.ts';
import { centred } from './layout.ts';
import { LOW_POWER_TICKS_PER_DRAW, useLowPowerUi } from './lowPower.ts';
import { emptyBar, FLOOR_DB, isAtRest, isClipping, isOnScale, updateBarAfter, UPDATE_HZ, type Bar } from './meter.ts';

export const BAR_WIDTH = 12;
const GAP = 3;
const MAX_CHANNELS = 2;
const CLIP_LIGHT_HEIGHT = 6;
const CLIP_LIGHT_GAP = 3;

const widthFor = (numChannels: number) => BAR_WIDTH * numChannels + GAP * (numChannels - 1);
export const PREFERRED_WIDTH = widthFor(MAX_CHANNELS);

type LevelSource = Pick<PluginBackend, 'onLevel'>;

// Moves a layer: no repaint, and cheaper than an animation per peak
function placeFill(fill: HTMLElement | null | undefined, bar: Bar) {
  if (fill) fill.style.transform = `translateY(${(1 - (bar.levelDb - FLOOR_DB) / -FLOOR_DB) * 100}%)`;
}

function useBars(backend: LevelSource, channels: number) {
  // What React draws: a clip light per channel
  const [clipping, setClipping] = useState<boolean[]>(() => new Array(channels).fill(false));
  // The loudest peak per channel since the last tick
  const pending = useRef<number[]>(new Array(channels).fill(0));
  const ticksPerDraw = useLowPowerUi() ? LOW_POWER_TICKS_PER_DRAW : 1;
  const shown = useRef<Bar[]>(clipping.map(emptyBar));
  const fills = useRef<(HTMLElement | null)[]>([]);
  const wake = useRef(() => {});

  // Silence is heard once, and may bring a new number of channels
  useEffect(
    () =>
      backend.onLevel(({ peaks }) => {
        const next = peaks.slice(0, MAX_CHANNELS).map((peak, channel) => Math.max(peak, pending.current[channel] ?? 0));
        pending.current = next;
        if (next.length !== shown.current.length || next.some(isOnScale)) wake.current();
      }),
    [backend]
  );

  // Ticks while a bar has somewhere to fall, then sleeps until there's sound: a timer that only wakes the page costs too
  useEffect(() => {
    let timer: number | undefined;

    const tick = () => {
      const peaks = pending.current;
      pending.current = new Array(peaks.length).fill(0);
      const before = shown.current;
      const next = peaks.map((peak, channel) => updateBarAfter(before[channel] ?? emptyBar(), peak, ticksPerDraw));
      shown.current = next;

      next.forEach((bar, channel) => {
        if (bar.levelDb !== before[channel]?.levelDb) placeFill(fills.current[channel], bar);
      });
      if (next.length !== before.length || next.some((bar, channel) => isClipping(bar) !== isClipping(before[channel]!))) setClipping(next.map(isClipping));

      if (next.every(isAtRest)) {
        window.clearInterval(timer);
        timer = undefined;
      }
    };

    wake.current = () => (timer ??= window.setInterval(tick, (1000 * ticksPerDraw) / UPDATE_HZ));
    wake.current();

    return () => {
      window.clearInterval(timer);
      wake.current = () => {};
    };
  }, [ticksPerDraw]);

  // A fill takes its place as it's drawn, and from the tick after that
  const fillAt = (channel: number) => (fill: HTMLElement | null) => {
    fills.current[channel] = fill;
    placeFill(fill, shown.current[channel] ?? emptyBar());
  };

  return { clipping, fillAt };
}

function BarView({ x, height, clipping, fill }: { x: number; height: number; clipping: boolean; fill(element: HTMLElement | null): void }) {
  const top = CLIP_LIGHT_HEIGHT + CLIP_LIGHT_GAP;

  return (
    <>
      <div
        className="absolute rounded-xs"
        style={{ left: x + 0.5, top: 0.5, width: BAR_WIDTH - 1, height: CLIP_LIGHT_HEIGHT, background: clipping ?'var(--color-clip)' : 'var(--color-line)' }}
      />
      <div
        className="absolute rounded-xs border"
        style={{ left: x, top, width: BAR_WIDTH, height: height - top, borderColor: 'var(--color-line)', background: 'var(--color-meter-background, var(--color-background))' }}
      >
        <div className="absolute inset-[0.5px] overflow-hidden rounded-[1.5px]">
          <div ref={fill} className="absolute inset-0 will-change-transform" style={{ background: 'var(--color-thumb)' }} />
        </div>
      </div>
    </>
  );
}

interface LevelMeterProps {
  backend: LevelSource;
  x: number;
  y: number;
  width: number;
  height: number;
  // Bars shown until the first level arrives
  channels?: number;
}

export function LevelMeter({ backend, x, y, width, height, channels = MAX_CHANNELS }: LevelMeterProps) {
  const { clipping, fillAt } = useBars(backend, channels);
  const start = centred(width, widthFor(clipping.length));

  return (
    <div className="absolute" style={{ left: x, top: y, width, height }} aria-hidden>
      {clipping.map((isLit, channel) => (
        <BarView key={channel} x={start + channel * (BAR_WIDTH + GAP)} height={height} clipping={isLit} fill={fillAt(channel)} />
      ))}
    </div>
  );
}
