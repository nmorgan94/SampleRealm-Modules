// How a meter's bar rises, falls and holds its clip light
// As WebViewEditor::updateHz
export const UPDATE_HZ = 30;
export const CLIP_HOLD_TICKS = 2 * UPDATE_HZ;
export const FLOOR_DB = -60;
export const FALL_DB_PER_TICK = 20 / UPDATE_HZ;

export interface Bar {
  levelDb: number;
  clipTicks: number;
}

export const emptyBar = (): Bar => ({ levelDb: FLOOR_DB, clipTicks: 0 });

export const isClipping = (bar: Bar) => bar.clipTicks > 0;

// Nothing left to fall or to hold: silence leaves it as it is
export const isAtRest = (bar: Bar) => bar.levelDb <= FLOOR_DB && !isClipping(bar);
const gainToDecibels = (gain: number) => (gain > 0 ? Math.max(FLOOR_DB, 20 * Math.log10(gain)) : FLOOR_DB);

// Loud enough to lift a bar off the bottom of the scale
export const isOnScale = (peak: number) => gainToDecibels(peak) > FLOOR_DB;

// Takes the peak since the last tick, as linear gain
export const updateBar = (bar: Bar, peak: number): Bar => {
  const clipTicks = peak > 1 ? CLIP_HOLD_TICKS : Math.max(0, bar.clipTicks - 1);
  // Capped at the top of the scale, so even an infinite peak can still fall away
  const levelDb = Math.min(0, Math.max(gainToDecibels(peak), bar.levelDb - FALL_DB_PER_TICK));
  return { levelDb, clipTicks };
};

// For a meter drawn every few ticks: the ticks it skipped pass first, then the peak since it was last drawn
export const updateBarAfter = (bar: Bar, peak: number, ticks: number): Bar => {
  let updated = bar;
  for (let skipped = 1; skipped < ticks; skipped++) updated = updateBar(updated, 0);
  return updateBar(updated, peak);
};
