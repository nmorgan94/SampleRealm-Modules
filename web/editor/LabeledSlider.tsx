// A rotary knob with its name, drawn as LookAndFeel_V4 does unless given a drawing of the plugin's own
import { useEffect, useRef, useState, type ComponentType, type PointerEvent as ReactPointerEvent } from 'react';
import type { EditorBackend, ParamInfo } from '../backend.ts';
import { juceHeight } from './fonts.ts';
import { useParam } from './hooks.ts';
import { layOutAboveLabel, layOutBelowLabel, type Rect } from './layout.ts';
import { useSpring } from './motion.ts';
import { formatValue, fromProportion, parseValue, snap, toProportion } from './params.ts';

// juce::Slider's defaults
export const ROTARY_START = 1.2 * Math.PI;
export const ROTARY_END = 2.8 * Math.PI;
const PIXELS_FOR_FULL_DRAG = 250;

const NAME_HEIGHT = 16;

// Angles run clockwise from 12 o'clock, as in juce::Path::addCentredArc
export const pointAt = (cx: number, cy: number, radius: number, angle: number) =>
  [cx + radius * Math.sin(angle), cy - radius * Math.cos(angle)] as const;

export const arcPath = (cx: number, cy: number, radius: number, from: number, to: number) => {
  const [x1, y1] = pointAt(cx, cy, radius, from);
  const [x2, y2] = pointAt(cx, cy, radius, to);
  return `M ${x1} ${y1} A ${radius} ${radius} 0 ${to - from > Math.PI ? 1 : 0} 1 ${x2} ${y2}`;
};

// What a plugin's LookAndFeel::drawRotarySlider draws, in the slider's bounds
export type RotaryProps = { width: number; height: number; proportion: number; value: number; param: ParamInfo };
export type Rotary = ComponentType<RotaryProps>;

// For a plugin's own drawing too: the knob's radius in its bounds, and where a proportion points
export const rotaryRadius = (width: number, height: number) => (Math.min(width, height) - 20) / 2;
export const rotaryAngle = (proportion: number) => ROTARY_START + proportion * (ROTARY_END - ROTARY_START);

function RotaryGraphic({ width, height, proportion }: RotaryProps) {
  const cx = width / 2;
  const cy = height / 2;
  const radius = rotaryRadius(width, height);
  const lineWidth = Math.min(8, radius * 0.5);
  const arcRadius = radius - lineWidth * 0.5;
  const toAngle = rotaryAngle(proportion);
  const [dotX, dotY] = pointAt(cx, cy, arcRadius, toAngle);

  return (
    <svg width={width} height={height} aria-hidden>
      <path d={arcPath(cx, cy, arcRadius, ROTARY_START, ROTARY_END)} stroke="var(--color-widget)" strokeWidth={lineWidth} strokeLinecap="round" fill="none" />
      {proportion > 0 && (
        <path d={arcPath(cx, cy, arcRadius, ROTARY_START, toAngle)} stroke="var(--color-thumb)" strokeWidth={lineWidth} strokeLinecap="round" fill="none" />
      )}
      <circle cx={dotX} cy={dotY} r={lineWidth * 0.35} fill="var(--color-fg)" />
    </svg>
  );
}

type DragStart = { x: number; y: number; proportion: number };

// How long the value stays after a move, before the name comes back
const NAME_DELAY_MS = 600;

// The props of the label's element
export const styleLabel = (box: Rect, nameHeight = NAME_HEIGHT) => ({
  className: 'absolute flex items-center justify-center text-center font-bold leading-none',
  style: { ...box, fontSize: juceHeight(nameHeight) },
});

interface LabeledSliderProps {
  backend: EditorBackend;
  id: string;
  label: string;
  width: number;
  height: number;
  // As Slider::setTextValueSuffix, where it isn't the parameter's own
  unit?: string;
  // LookAndFeel_V4's unless given
  rotary?: Rotary;
  // As the LookAndFeel's drawLabel: a box behind the name, say. The typing box keeps its own
  labelClassName?: string;
  // Above, the knob takes all the room under the name
  namePlacement?: 'below' | 'above';
  nameHeight?: number;
  labelHeight?: number;
  // As Slider::setMouseDragSensitivity
  pixelsForFullDrag?: number;
  // As Slider::textFromValueFunction, in place of the value and its unit
  valueText?: (param: ParamInfo, value: number) => string;
  // As Slider::valueFromTextFunction, for typed text: null leaves the value as it is
  parseText?: (param: ParamInfo, text: string) => number | null;
}

// A Slider::RotaryHorizontalVerticalDrag with its name below or above, which shows the value while it's being moved. Click the name to type a value.
export function LabeledSlider({
  backend,
  id,
  label,
  width,
  height,
  unit,
  rotary: Graphic = RotaryGraphic,
  labelClassName = '',
  namePlacement = 'below',
  nameHeight,
  labelHeight,
  pixelsForFullDrag = PIXELS_FOR_FULL_DRAG,
  valueText,
  parseText = parseValue,
}: LabeledSliderProps) {
  const { value, set, commit, param } = useParam(backend, id);
  const drag = useRef<DragStart | null>(null);
  const nameTimer = useRef<number>();
  const [showValue, setShowValue] = useState(false);
  const [editing, setEditing] = useState(false);
  const proportion = toProportion(param, value);
  const drawnProportion = useSpring(proportion, { immediate: drag.current !== null });
  const suffix = unit ?? param.unit;
  const text = valueText ? valueText(param, value) : suffix ? `${formatValue(param, value)} ${suffix}` : formatValue(param, value);

  const layout = namePlacement === 'above' ? layOutBelowLabel(width, height, labelHeight) : layOutAboveLabel(width, height, labelHeight);
  const nameLabel = styleLabel(layout.label, nameHeight);

  useEffect(() => () => clearTimeout(nameTimer.current), []);

  const holdValue = () => {
    clearTimeout(nameTimer.current);
    setShowValue(true);
  };

  const releaseValue = () => {
    clearTimeout(nameTimer.current);
    nameTimer.current = window.setTimeout(() => setShowValue(false), NAME_DELAY_MS);
  };

  const flashValue = () => {
    setShowValue(true);
    releaseValue();
  };

  const end = () => {
    if (!drag.current) return;
    drag.current = null;
    backend.endGesture(id);
    releaseValue();
  };

  const commitText = (typed: string) => {
    setEditing(false);
    const parsed = parseText(param, typed);
    // A plugin's own parser may answer outside the range or off the step
    if (parsed !== null && !Number.isNaN(parsed)) commit(snap(param, parsed));
    flashValue();
  };

  return (
    <div className="relative" style={{ width, height }}>
      <div
        className="absolute cursor-pointer touch-none"
        style={layout.control}
        role="slider"
        aria-label={param.name}
        aria-valuemin={param.min}
        aria-valuemax={param.max}
        aria-valuenow={value}
        aria-valuetext={text}
        onPointerDown={(e: ReactPointerEvent) => {
          if (e.button !== 0) return;
          e.currentTarget.setPointerCapture(e.pointerId);
          drag.current = { x: e.clientX, y: e.clientY, proportion };
          backend.beginGesture(id);
          holdValue();
        }}
        onPointerMove={(e: ReactPointerEvent) => {
          const start = drag.current;
          if (!start) return;
          const moved = e.clientX - start.x - (e.clientY - start.y);
          const next = fromProportion(param, start.proportion + moved / pixelsForFullDrag);
          if (next !== value) set(next);
        }}
        onPointerUp={end}
        onPointerCancel={end}
        // As SliderAttachment's setDoubleClickReturnValue
        onDoubleClick={() => commit(param.defaultValue)}
      >
        <Graphic width={layout.control.width} height={layout.control.height} proportion={drawnProportion} value={value} param={param} />
      </div>
      {editing ? (
        <input
          className={`${nameLabel.className} border border-line bg-widget text-fg outline-none`}
          style={nameLabel.style}
          autoFocus
          defaultValue={text}
          onFocus={(e) => e.currentTarget.select()}
          onBlur={(e) => commitText(e.currentTarget.value)}
          onKeyDown={(e) => {
            if (e.key === 'Enter') e.currentTarget.blur();
            if (e.key === 'Escape') {
              setEditing(false);
              releaseValue();
            }
          }}
        />
      ) : (
        <div
          className={`${nameLabel.className} cursor-text ${labelClassName}`}
          style={nameLabel.style}
          onClick={() => {
            clearTimeout(nameTimer.current);
            setEditing(true);
          }}
        >
          {showValue ? text : label}
        </div>
      )}
    </div>
  );
}
