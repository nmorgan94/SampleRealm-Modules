// A rotary knob with its name, drawn as LookAndFeel_V4 does unless given a drawing of the plugin's own
import { useEffect, useRef, useState, type ComponentType, type PointerEvent as ReactPointerEvent } from 'react';
import type { EditorBackend, ParamInfo } from '../backend.ts';
import { juceHeight } from './fonts.ts';
import { useParam } from './hooks.ts';
import { layOutAboveLabel, layOutBelowLabel, type Rect } from './layout.ts';
import { useSpring } from './motion.ts';
import { formatValue, fromProportion, nudged, parseValue, snap, toProportion } from './params.ts';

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

// Where the pointer last was, and the knob's position, which may be past an end
type Drag = { x: number; y: number; proportion: number };

// With Cmd or Ctrl held, a drag moves the knob this much of its usual distance
const FINE_DRAG = 0.1;

// juce::Slider's mouse wheel: this much of the travel for a notch, which is about this many pixels of scrolling
const WHEEL_PROPORTION = 0.15;
const WHEEL_NOTCH_PIXELS = 100;
const WHEEL_NOTCH_LINES = 3;
// Scrolling this long after the last is another gesture
const WHEEL_QUIET_MS = 250;

// The arrow keys' share of the travel, and Page Up and Down's
const KEY_PROPORTION = 0.01;
const PAGE_PROPORTION = 0.1;
const KEY_STEPS: Record<string, number> = {
  ArrowUp: KEY_PROPORTION, ArrowRight: KEY_PROPORTION, ArrowDown: -KEY_PROPORTION, ArrowLeft: -KEY_PROPORTION,
  PageUp: PAGE_PROPORTION, PageDown: -PAGE_PROPORTION, Home: -1, End: 1,
};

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
  // The value in place of the name while the mouse is over the knob too
  valueOnHover?: boolean;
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
  valueOnHover = false,
  pixelsForFullDrag = PIXELS_FOR_FULL_DRAG,
  valueText,
  parseText = parseValue,
}: LabeledSliderProps) {
  const { value, set, commit, param } = useParam(backend, id);
  const drag = useRef<Drag | null>(null);
  const control = useRef<HTMLDivElement>(null);
  const nameTimer = useRef<number>();
  // Scrolling not yet worth a step, and the value it has reached while its gesture is open
  const wheel = useRef<{ notches: number; value?: number; timer?: number }>({ notches: 0 });
  const editedByKey = useRef(false);
  const [showValue, setShowValue] = useState(false);
  const [hovered, setHovered] = useState(false);
  // What the typing box opened with, while it's open
  const [openedWith, setOpenedWith] = useState<string | null>(null);
  const proportion = toProportion(param, value);
  const drawnProportion = useSpring(proportion, { immediate: drag.current !== null });
  const suffix = unit ?? param.unit;
  const text = valueText ? valueText(param, value) : suffix ? `${formatValue(param, value)} ${suffix}` : formatValue(param, value);

  const layout = namePlacement === 'above' ? layOutBelowLabel(width, height, labelHeight) : layOutAboveLabel(width, height, labelHeight);
  const nameLabel = styleLabel(layout.label, nameHeight);

  useEffect(
    () => () => {
      clearTimeout(nameTimer.current);
      clearTimeout(wheel.current.timer);
      if (wheel.current.value !== undefined) backend.endGesture(id);
    },
    [backend, id]
  );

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

  const closeText = (typed: string) => {
    setOpenedWith(null);
    if (typed === openedWith) return releaseValue();
    const parsed = parseText(param, typed);
    // A plugin's own parser may answer outside the range or off the step
    if (parsed !== null && !Number.isNaN(parsed)) commit(snap(param, parsed));
    flashValue();
  };

  // A gesture of its own, showing the value as a drag does
  const move = (next: number) => {
    commit(next);
    flashValue();
  };

  const endWheel = () => {
    const { timer, value: moved } = wheel.current;
    clearTimeout(timer);
    wheel.current = { notches: 0 };
    if (moved === undefined) return;
    backend.endGesture(id);
    releaseValue();
  };

  // A trackpad sends many small scrolls: they add up until they're worth a step, and all of them are one gesture
  const onWheel = useRef<(e: WheelEvent) => void>();
  onWheel.current = (e) => {
    e.preventDefault();
    if (drag.current) return;

    const scroll = wheel.current;
    scroll.notches -= e.deltaY / (e.deltaMode === WheelEvent.DOM_DELTA_PIXEL ? WHEEL_NOTCH_PIXELS : WHEEL_NOTCH_LINES);
    clearTimeout(scroll.timer);
    scroll.timer = window.setTimeout(endWheel, WHEEL_QUIET_MS);

    const from = scroll.value ?? value;
    const travel = scroll.notches * WHEEL_PROPORTION;
    // A whole notch moves a step at least, as juce::Slider's does
    const next = Math.abs(scroll.notches) >= 1 ? nudged(param, from, travel) : fromProportion(param, toProportion(param, from) + travel);
    if (next === from) {
      // Nothing adds up past an end, so scrolling back moves at once
      if (from === fromProportion(param, travel > 0 ? 1 : 0)) scroll.notches = 0;
      return;
    }

    if (scroll.value === undefined) {
      backend.beginGesture(id);
      holdValue();
    }
    scroll.value = next;
    scroll.notches = 0;
    set(next);
  };

  // React's own wheel listener is passive, so the page around the editor would scroll too
  useEffect(() => {
    const element = control.current;
    const listener = (e: WheelEvent) => onWheel.current?.(e);
    element?.addEventListener('wheel', listener, { passive: false });
    return () => element?.removeEventListener('wheel', listener);
  }, []);

  return (
    <div className="relative" style={{ width, height }}>
      <div
        ref={control}
        className="absolute cursor-pointer touch-none rounded-sm outline-none focus-visible:outline-1 focus-visible:outline-solid focus-visible:outline-[color:var(--color-input-focus,var(--color-thumb))]"
        style={layout.control}
        role="slider"
        tabIndex={0}
        aria-label={param.name}
        aria-valuemin={param.min}
        aria-valuemax={param.max}
        aria-valuenow={value}
        aria-valuetext={text}
        onPointerDown={(e: ReactPointerEvent) => {
          if (e.button !== 0) return;
          endWheel();
          // As juce::Slider's Alt+click
          if (e.altKey && !e.ctrlKey && !e.metaKey && !e.shiftKey) return move(param.defaultValue);
          e.currentTarget.setPointerCapture(e.pointerId);
          drag.current = { x: e.clientX, y: e.clientY, proportion };
          backend.beginGesture(id);
          holdValue();
        }}
        onPointerMove={(e: ReactPointerEvent) => {
          const last = drag.current;
          if (!last) return;
          const moved = e.clientX - last.x - (e.clientY - last.y);
          const travel = (moved * (e.metaKey || e.ctrlKey ? FINE_DRAG : 1)) / pixelsForFullDrag;
          drag.current = { x: e.clientX, y: e.clientY, proportion: last.proportion + travel };
          const next = fromProportion(param, drag.current.proportion);
          if (next !== value) set(next);
        }}
        onPointerUp={end}
        onPointerCancel={end}
        onPointerEnter={() => valueOnHover && setHovered(true)}
        onPointerLeave={() => setHovered(false)}
        onKeyDown={(e) => {
          // A drag or a scroll has the gesture
          if (drag.current) return;
          if (e.key === 'Enter') {
            editedByKey.current = true;
            return setOpenedWith(text);
          }
          const step = KEY_STEPS[e.key];
          if (step === undefined) return;
          e.preventDefault();
          endWheel();
          move(nudged(param, value, step));
        }}
        // As SliderAttachment's setDoubleClickReturnValue
        onDoubleClick={() => commit(param.defaultValue)}
      >
        <Graphic width={layout.control.width} height={layout.control.height} proportion={drawnProportion} value={value} param={param} />
      </div>
      {openedWith !== null ? (
        <input
          className={`${nameLabel.className} border border-line bg-widget text-fg outline-none`}
          style={nameLabel.style}
          autoFocus
          defaultValue={openedWith}
          onFocus={(e) => e.currentTarget.select()}
          onBlur={(e) => closeText(e.currentTarget.value)}
          onKeyDown={(e) => {
            if (e.key !== 'Enter' && e.key !== 'Escape') return;
            if (e.key === 'Escape') e.currentTarget.value = openedWith;
            e.currentTarget.blur();
            // Back to the knob the keys came from
            if (editedByKey.current) control.current?.focus();
          }}
        />
      ) : (
        <div
          className={`${nameLabel.className} cursor-text ${labelClassName}`}
          style={nameLabel.style}
          onClick={() => {
            clearTimeout(nameTimer.current);
            editedByKey.current = false;
            setOpenedWith(text);
          }}
        >
          {showValue || hovered ? text : label}
        </div>
      )}
    </div>
  );
}
