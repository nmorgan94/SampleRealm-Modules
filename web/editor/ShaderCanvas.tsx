// Web only: a fragment shader drawn over its whole canvas, or over a mesh, behind or between the editor's parts
import { useEffect, useRef, useState } from 'react';
import { usePixelRatio } from './hooks.ts';
import { useStillUi } from './motion.ts';

// Two floats a texel, read with texelFetch
export interface DataTexture {
  width: number;
  height: number;
  data: Float32Array;
}

// A float, a vec2 to vec4, or a longer list for a float array. A texture needs a mesh, which is WebGL 2
export type UniformValue = number | readonly number[] | Float32Array | DataTexture;
export type Uniforms = Record<string, UniformValue>;
export type OnChange = (listener: () => void) => () => void;

// Triangles with depth, over a clear canvas. Both shaders are then GLSL ES 3.00, and the vertex shader places each
// vertex from its gl_VertexID
export interface Mesh {
  vertex: string;
  vertexCount: number;
}

interface ShaderCanvasProps {
  width: number;
  height: number;
  // GLSL ES 1.0, writing premultiplied alpha. Also given: vec2 resolution (canvas pixels), float pixelRatio, float time (seconds)
  fragment: string;
  mesh?: Mesh;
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

type Context = WebGLRenderingContext | WebGL2RenderingContext;

const ATTRIBUTES: WebGLContextAttributes = { alpha: true, premultipliedAlpha: true, antialias: false };

const contextOf = (canvas: HTMLCanvasElement, mesh?: Mesh): Context | null =>
  mesh ? canvas.getContext('webgl2', ATTRIBUTES) : canvas.getContext('webgl', ATTRIBUTES);

// Deleted with its program
function attach(gl: Context, program: WebGLProgram, type: number, source: string) {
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
function link(gl: Context, fragment: string, mesh?: Mesh): Linked | null {
  const program = gl.createProgram()!;
  attach(gl, program, gl.VERTEX_SHADER, mesh?.vertex ?? VERTEX);
  attach(gl, program, gl.FRAGMENT_SHADER, fragment);
  gl.linkProgram(program);

  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) {
    if (!gl.isContextLost()) console.warn('ShaderCanvas: the shader did not link.', gl.getProgramInfoLog(program));
    gl.deleteProgram(program);
    return null;
  }

  gl.useProgram(program);

  if (mesh) {
    gl.enable(gl.DEPTH_TEST);
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    return { program, release: () => gl.deleteProgram(program) };
  }

  const corners = gl.createBuffer();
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

function setUniform(gl: Context, location: WebGLUniformLocation | null, value: Exclude<UniformValue, DataTexture>) {
  if (typeof value === 'number') gl.uniform1f(location, value);
  else if (value.length === 2) gl.uniform2fv(location, value);
  else if (value.length === 3) gl.uniform3fv(location, value);
  else if (value.length === 4) gl.uniform4fv(location, value);
  else gl.uniform1fv(location, value);
}

// Each texture keeps the unit it first took
function textureUniforms(gl: Context) {
  const textures = new Map<string, { unit: number; texture: WebGLTexture | null }>();

  const create = (name: string) => {
    const made = { unit: textures.size, texture: gl.createTexture() };
    textures.set(name, made);
    gl.activeTexture(gl.TEXTURE0 + made.unit);
    gl.bindTexture(gl.TEXTURE_2D, made.texture);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.NEAREST);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.NEAREST);
    return made;
  };

  return {
    set: (name: string, location: WebGLUniformLocation | null, { width, height, data }: DataTexture) => {
      if (!(gl instanceof WebGL2RenderingContext)) return;
      const { unit } = textures.get(name) ?? create(name);
      gl.activeTexture(gl.TEXTURE0 + unit);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RG32F, width, height, 0, gl.RG, gl.FLOAT, data);
      gl.uniform1i(location, unit);
    },
    release: () => textures.forEach(({ texture }) => gl.deleteTexture(texture)),
  };
}

interface Drawing {
  canvas: HTMLCanvasElement;
  gl: Context;
  mesh: Mesh | undefined;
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

function startDrawing({ canvas, gl, mesh, pixelRatio, program, uniforms, onChange, framesPerSecond, animate, lastDrawn }: Drawing) {
  const locations = new Map<string, WebGLUniformLocation | null>();
  const locationOf = (name: string) => {
    if (!locations.has(name)) locations.set(name, gl.getUniformLocation(program, name));
    return locations.get(name)!;
  };

  const textures = textureUniforms(gl);

  gl.viewport(0, 0, canvas.width, canvas.height);
  gl.uniform2f(locationOf('resolution'), canvas.width, canvas.height);
  gl.uniform1f(locationOf('pixelRatio'), pixelRatio);

  const interval = 1000 / framesPerSecond;
  const startedAt = performance.now();
  let frame = 0;
  let timer = 0;
  let drawing = false;
  let started = false;
  let dueAt = -Infinity;
  let changedAt = -Infinity;
  let changeInterval = Infinity;

  const requestFrame = () => {
    timer = 0;
    frame = requestAnimationFrame(draw);
  };

  // About as often as frames are due. Slower ones would hold the frames between them back
  const isChanging = () => changeInterval < 1.75 * interval && performance.now() - changedAt < 2 * interval;

  // Only when one is due: every frame asked for updates the whole page. While changes keep coming it waits for the next
  // of them, so that what else they move is drawn in the same update
  const askForFrame = () => {
    const wait = dueAt + (isChanging() ? interval / 2 : -EARLY_MS) - performance.now();
    if (wait <= 1) requestFrame();
    else timer = window.setTimeout(requestFrame, wait);
  };

  const draw = (now: number) => {
    if (now < dueAt - (isChanging() ? interval / 2 : EARLY_MS)) {
      askForFrame();
      return;
    }

    dueAt = Math.max(dueAt, now) + interval;
    const asked = uniforms();
    drawing = animate && asked !== null;
    // A canvas that starts again, resized or with its context back, is empty: it repeats what it last showed
    const values = asked ?? (started ? null : lastDrawn.current);
    started = true;
    if (!values) return;
    // Not the still frame, or it would stay once the UI moves again
    if (animate) lastDrawn.current = values;

    gl.uniform1f(locationOf('time'), animate ? (now - startedAt) / 1000 : 0);
    for (const name in values) {
      const value = values[name]!;
      if (typeof value === 'object' && 'data' in value) textures.set(name, locationOf(name), value);
      else setUniform(gl, locationOf(name), value);
    }
    if (mesh) gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    gl.drawArrays(gl.TRIANGLES, 0, mesh?.vertexCount ?? 3);

    // The browser stops calling while the page is hidden
    if (drawing) askForFrame();
  };

  const wake = () => {
    const now = performance.now();
    // Several may come together
    if (now - changedAt > interval / 4) {
      changeInterval = now - changedAt;
      changedAt = now;
    }
    // A change comes early or late, but frames are no more often for it
    if (drawing && (timer === 0 || now < dueAt - interval / 2)) return;
    window.clearTimeout(timer);
    drawing = true;
    requestFrame();
  };

  wake();
  const stopListening = animate ? onChange(wake) : () => {};

  return {
    redraw: wake,
    stop: () => {
      stopListening();
      window.clearTimeout(timer);
      cancelAnimationFrame(frame);
      textures.release();
    },
  };
}

// Draws nothing where there is no WebGL, or no WebGL 2 for a mesh
export function ShaderCanvas({
  width,
  height,
  fragment,
  mesh,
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
  const redraw = useRef<(() => void) | null>(null);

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
    const gl = contextOf(canvas.current!, mesh);
    if (!gl || gl.isContextLost()) return;

    const made = link(gl, fragment, mesh);
    linked.current = made;

    return () => {
      linked.current = null;
      made?.release();
    };
  }, [fragment, mesh?.vertex, restoredContexts]);

  useEffect(() => {
    const element = canvas.current!;
    element.width = Math.round(width * pixelRatio);
    element.height = Math.round(height * pixelRatio);

    const gl = contextOf(element, mesh);
    if (!gl || !linked.current) return;

    const drawing = startDrawing({
      canvas: element,
      gl,
      mesh,
      pixelRatio,
      program: linked.current.program,
      uniforms: still ? () => latestResting.current : () => latestUniforms.current(),
      onChange,
      framesPerSecond,
      animate: !still,
      lastDrawn,
    });
    redraw.current = drawing.redraw;

    return () => {
      redraw.current = null;
      drawing.stop();
    };
  }, [width, height, fragment, mesh?.vertex, mesh?.vertexCount, onChange, framesPerSecond, still, restoredContexts, pixelRatio]);

  useEffect(() => {
    if (restingDrawn !== null) redraw.current?.();
  }, [restingDrawn]);

  return <canvas ref={canvas} className={`pointer-events-none ${className ?? ''}`} style={{ width, height }} aria-hidden />;
}
