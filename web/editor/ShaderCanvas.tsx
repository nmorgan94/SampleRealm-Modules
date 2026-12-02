// Web only: a fragment shader drawn over its whole canvas, behind or between the editor's parts
import { useEffect, useRef, useState } from 'react';
import { useStillUi } from './motion.ts';

// A float, a vec2 to vec4, or a longer list for a float array
export type UniformValue = number | readonly number[] | Float32Array;
export type Uniforms = Record<string, UniformValue>;
export type OnChange = (listener: () => void) => () => void;

interface ShaderCanvasProps {
  width: number;
  height: number;
  // GLSL ES 1.0, writing premultiplied alpha. Also given: vec2 resolution (canvas pixels), float pixelRatio, float time (seconds)
  fragment: string;
  // Asked each frame. Null keeps the frame already drawn and stops asking, until onChange's listener is called.
  // The first answer is the first frame: null then leaves the canvas empty
  uniforms: () => Uniforms | null;
  onChange: OnChange;
  // The one frame shown, at time 0, while the UI keeps still: uniforms and onChange are then left alone
  restingUniforms: Uniforms;
  // Drawn no more often than this, whatever the screen's rate. 30 unless given
  framesPerSecond?: number;
  className?: string;
}

const FRAMES_PER_SECOND = 30;
// A frame this much early still counts: the screen's frames don't arrive evenly
const EARLY_MS = 4;

const VERTEX = 'attribute vec2 corner; void main() { gl_Position = vec4(corner, 0.0, 1.0); }';

// One triangle that covers the canvas
const CORNERS = new Float32Array([-1, -1, 3, -1, -1, 3]);

const contextOf = (canvas: HTMLCanvasElement) => canvas.getContext('webgl', { alpha: true, premultipliedAlpha: true, antialias: false });

// Deleted with its program
function attach(gl: WebGLRenderingContext, program: WebGLProgram, type: number, source: string) {
  const shader = gl.createShader(type)!;
  gl.shaderSource(shader, source);
  gl.compileShader(shader);
  gl.attachShader(program, shader);
  gl.deleteShader(shader);
}

interface Linked {
  program: WebGLProgram;
  release: () => void;
}

// Null, with the reason logged, for a shader this GPU won't take: the editor goes without its decoration
function link(gl: WebGLRenderingContext, fragment: string): Linked | null {
  const program = gl.createProgram()!;
  attach(gl, program, gl.VERTEX_SHADER, VERTEX);
  attach(gl, program, gl.FRAGMENT_SHADER, fragment);
  gl.linkProgram(program);

  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
    if (!gl.isContextLost()) console.warn('ShaderCanvas: the shader did not link.', gl.getProgramInfoLog(program));
    gl.deleteProgram(program);
    return null;
  }

  const corners = gl.createBuffer();
  gl.useProgram(program);
  gl.bindBuffer(gl.ARRAY_BUFFER, corners);
  gl.bufferData(gl.ARRAY_BUFFER, CORNERS, gl.STATIC_DRAW);
  const corner = gl.getAttribLocation(program, 'corner');
  gl.enableVertexAttribArray(corner);
  gl.vertexAttribPointer(corner, 2, gl.FLOAT, false, 0, 0);

  return {
    program,
    release: () => {
      gl.deleteBuffer(corners);
      gl.deleteProgram(program);
    },
  };
}

function setUniform(gl: WebGLRenderingContext, location: WebGLUniformLocation | null, value: UniformValue) {
  if (typeof value === 'number') gl.uniform1f(location, value);
  else if (value.length === 2) gl.uniform2fv(location, value);
  else if (value.length === 3) gl.uniform3fv(location, value);
  else if (value.length === 4) gl.uniform4fv(location, value);
  else gl.uniform1fv(location, value);
}

interface Drawing {
  canvas: HTMLCanvasElement;
  gl: WebGLRenderingContext;
  // The scale the canvas was sized for
  pixelRatio: number;
  program: WebGLProgram;
  uniforms: () => Uniforms | null;
  onChange: OnChange;
  framesPerSecond: number;
  animate: boolean;
  // Outlives the drawing, for the one that follows it
  lastDrawn: { current: Uniforms | null };
}

function startDrawing({ canvas, gl, pixelRatio, program, uniforms, onChange, framesPerSecond, animate, lastDrawn }: Drawing) {
  const locations = new Map<string, WebGLUniformLocation | null>();
  const locationOf = (name: string) => {
    if (!locations.has(name)) locations.set(name, gl.getUniformLocation(program, name));
    return locations.get(name)!;
  };

  gl.viewport(0, 0, canvas.width, canvas.height);
  gl.uniform2f(locationOf('resolution'), canvas.width, canvas.height);
  gl.uniform1f(locationOf('pixelRatio'), pixelRatio);

  const startedAt = performance.now();
  let frame = 0;
  let timer = 0;
  let drawing = false;
  let started = false;
  let drawnAt = -Infinity;

  // Only when one is due: every frame asked for updates the whole page
  const askForFrame = () => {
    const wait = drawnAt + 1000 / framesPerSecond - EARLY_MS - performance.now();
    if (wait <= 1) frame = requestAnimationFrame(draw);
    else timer = window.setTimeout(() => (frame = requestAnimationFrame(draw)), wait);
  };

  const draw = (now: number) => {
    if (now - drawnAt < 1000 / framesPerSecond - EARLY_MS) {
      askForFrame();
      return;
    }

    drawnAt = now;
    const asked = uniforms();
    drawing = animate && asked !== null;
    // A canvas that starts again, resized or with its context back, is empty: it repeats what it last showed
    const values = asked ?? (started ? null : lastDrawn.current);
    started = true;
    if (!values) return;
    lastDrawn.current = values;

    gl.uniform1f(locationOf('time'), animate ? (now - startedAt) / 1000 : 0);
    for (const name in values) setUniform(gl, locationOf(name), values[name]!);
    gl.drawArrays(gl.TRIANGLES, 0, 3);

    // The browser stops calling while the page is hidden
    if (drawing) askForFrame();
  };

  const wake = () => {
    if (drawing) return;
    drawing = true;
    frame = requestAnimationFrame(draw);
  };

  wake();
  const stopListening = animate ? onChange(wake) : () => {};

  return () => {
    stopListening();
    window.clearTimeout(timer);
    cancelAnimationFrame(frame);
  };
}

// The display's scale, which changes as the window moves to another screen
function usePixelRatio() {
  const [pixelRatio, setPixelRatio] = useState(window.devicePixelRatio);

  useEffect(() => {
    const thisScale = window.matchMedia(`(resolution: ${pixelRatio}dppx)`);
    const scaleChanged = () => setPixelRatio(window.devicePixelRatio);
    thisScale.addEventListener('change', scaleChanged);
    return () => thisScale.removeEventListener('change', scaleChanged);
  }, [pixelRatio]);

  return pixelRatio;
}

// Draws nothing where there is no WebGL
export function ShaderCanvas({
  width,
  height,
  fragment,
  uniforms,
  onChange,
  restingUniforms,
  framesPerSecond = FRAMES_PER_SECOND,
  className,
}: ShaderCanvasProps) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const still = useStillUi();
  const pixelRatio = usePixelRatio();
  const [restoredContexts, setRestoredContexts] = useState(0);
  const latestUniforms = useRef(uniforms);
  latestUniforms.current = uniforms;
  const latestResting = useRef(restingUniforms);
  latestResting.current = restingUniforms;
  // Drawn again when its values change, not when the caller makes a new object of the same ones
  const restingDrawn = still ? JSON.stringify(restingUniforms) : null;
  const lastDrawn = useRef<Uniforms | null>(null);
  const linked = useRef<Linked | null>(null);

  useEffect(() => {
    const element = canvas.current!;
    const lost = (event: Event) => event.preventDefault();
    const restored = () => setRestoredContexts((count) => count + 1);
    element.addEventListener('webglcontextlost', lost);
    element.addEventListener('webglcontextrestored', restored);

    return () => {
      element.removeEventListener('webglcontextlost', lost);
      element.removeEventListener('webglcontextrestored', restored);
    };
  }, []);

  // Before the drawing below, which uses it. A new size keeps the program
  useEffect(() => {
    const gl = contextOf(canvas.current!);
    if (!gl || gl.isContextLost()) return;

    const made = link(gl, fragment);
    linked.current = made;

    return () => {
      linked.current = null;
      made?.release();
    };
  }, [fragment, restoredContexts]);

  useEffect(() => {
    const element = canvas.current!;
    element.width = Math.round(width * pixelRatio);
    element.height = Math.round(height * pixelRatio);

    const gl = contextOf(element);
    if (!gl || !linked.current) return;

    return startDrawing({
      canvas: element,
      gl,
      pixelRatio,
      program: linked.current.program,
      uniforms: still ? () => latestResting.current : () => latestUniforms.current(),
      onChange,
      framesPerSecond,
      animate: !still,
      lastDrawn,
    });
  }, [width, height, fragment, onChange, framesPerSecond, still, restingDrawn, restoredContexts, pixelRatio]);

  return <canvas ref={canvas} className={`pointer-events-none ${className ?? ''}`} style={{ width, height }} aria-hidden />;
}
