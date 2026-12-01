// A bar per channel, with a clip light above it
import { useEffect, useRef, useState } from 'react';
import type { PluginBackend } from '../backend.ts';
import { centred } from './layout.ts';
import { LOW_POWER_TICKS_PER_DRAW, useLowPowerUi } from './lowPower.ts';
import { barChanged, emptyBar, FLOOR_DB, isClipping, updateBarAfter, UPDATE_HZ, type Bar } from './meter.ts';

export const BAR_WIDTH = 12;
const GAP = 3;
const MAX_CHANNELS = 2;

const widthFor = (numChannels: number) => BAR_WIDTH * numChannels + GAP * (numChannels - 1);
export const PREFERRED_WIDTH = widthFor(MAX_CHANNELS);

type LevelSource = Pick<PluginBackend, 'onLevel'>;

function useBars(backend: LevelSource, channels: number) {
  const [bars, setBars] = useState<Bar[]>(() => Array.from({ length: channels }, emptyBar));
  // The loudest peak per channel since the last tick
  const pending = useRef<number[]>(new Array(channels).fill(0));
  const ticksPerDraw = useLowPowerUi() ? LOW_POWER_TICKS_PER_DRAW : 1;

  useEffect(
    () =>
      backend.onLevel(({ peaks }) => {
        const next = peaks.slice(0, MAX_CHANNELS).map((peak, channel) => Math.max(peak, pending.current[channel] ?? 0));
        pending.current = next;
      }),
    [backend]
  );

  useEffect(() => {
    const timer = window.setInterval(() => {
      const peaks = pending.current;
      pending.current = new Array(peaks.length).fill(0);
      setBars((current) => {
        const next = peaks.map((peak, channel) => updateBarAfter(current[channel] ?? emptyBar(), peak, ticksPerDraw));
        const changed = next.length !== current.length || next.some((bar, channel) => barChanged(current[channel], bar));
        return changed ? next : current;
      });
    }, (1000 * ticksPerDraw) / UPDATE_HZ);
    return () => window.clearInterval(timer);
  }, [ticksPerDraw]);

  return bars;
}

function BarView({ x, height, bar }: { x: number; height: number; bar: Bar }) {
  const left = x + 0.5;
  const width = BAR_WIDTH - 1;
  const top = 0.5 + 6 + 3;
  const bodyHeight = height - 1 - 6 - 3;
  const fraction = (bar.levelDb - FLOOR_DB) / -FLOOR_DB;
  const fillHeight = (bodyHeight - 2) * fraction;

  return (
    <g>
      <rect x={left} y={0.5} width={width} height={6} rx={2} fill={isClipping(bar) ? 'var(--color-clip)' : 'var(--color-line)'} />
      <rect x={left} y={top} width={width} height={bodyHeight} rx={2} fill="var(--color-meter-background, var(--color-background))" />
      {fillHeight > 0 && <rect x={left + 1} y={top + 1 + bodyHeight - 2 - fillHeight} width={width - 2} height={fillHeight} rx={1.5} fill="var(--color-thumb)" />}
      <rect x={left} y={top} width={width} height={bodyHeight} rx={2} fill="none" stroke="var(--color-line)" strokeWidth={1} />
    </g>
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
  const bars = useBars(backend, channels);
  const start = centred(width, widthFor(bars.length));

  return (
    <svg className="absolute" style={{ left: x, top: y }} width={width} height={height} aria-hidden>
      {bars.map((bar, channel) => (
        <BarView key={channel} x={start + channel * (BAR_WIDTH + GAP)} height={height} bar={bar} />
      ))}
    </svg>
  );
}
