import { presets } from './presets.js';
const vertex = `#version 300 es
out vec2 coord;
void main() {
  coord = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  gl_Position = vec4(coord * 2. - 1., 0., 1.);
}`;

export async function renderer(canvas) {
  const gl = canvas.getContext('webgl2', { alpha: false, antialias: false, powerPreference: 'low-power' });
  if (!gl) return null;
  const response = await fetch('field.frag');
  if (!response.ok) throw new Error('Cannot load the artwork shader');
  const program = gl.createProgram();
  for (const [type, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, await response.text()]]) {
    const shader = gl.createShader(type);
    gl.shaderSource(shader, source);
    gl.compileShader(shader);
    if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(shader));
    gl.attachShader(program, shader);
    gl.deleteShader(shader);
  }
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(program));
  gl.useProgram(program);
  const uniform = name => gl.getUniformLocation(program, name);
  const view = uniform('view'), camera = uniform('camera'), waves = uniform('waves');
  const flow = uniform('flow'), tint = uniform('tint'), accents = uniform('accents');
  const groups = ['morph', 'extra', 'groupA', 'groupB', 'groupC'].map(uniform);
  const motion = uniform('motion'), theme = uniform('theme');

  return (seconds, mix, chaos = 0, color = '') => {
    const { clientWidth: w, clientHeight: h } = canvas.parentElement;
    if (!w || !h) return;
    const scale = Math.min(devicePixelRatio, Math.sqrt(1200000 / (w * h)));
    const width = Math.round(w * scale), height = Math.round(h * scale);
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
      gl.viewport(0, 0, width, height);
    }

    // src/scene.h, primary display. Keep each free-running clock bounded.
    const angle = period => 2 * Math.PI * ((seconds * .62) % period) / period;
    const wave = (period, offset = 0) => (1 + .72 * Math.min(0, chaos)) * Math.sin(angle(period) + offset);
    const detail = period => Math.sin(2 * Math.PI * (seconds % period) / period);
    gl.uniform4f(motion, chaos, detail(32), detail(19), detail(11));
    gl.uniform4f(theme, Number(color) / 360, Number(color !== ''), 0, 0);
    const spin = angle(497.17) + .37 * wave(179.8);
    const bend = .36 + .15 * wave(156.34, .52);
    const turn = angle(274.48);
    gl.uniform4f(view, w / h, 1, wave(129.13), wave(341.23, .8));
    gl.uniform4f(camera, Math.cos(spin), Math.sin(spin), .32 * wave(134.27, .34), .22 * wave(93.71, 1.9));
    gl.uniform4f(waves, wave(85.4, .4), wave(107.18, 1.7), wave(148.9, 1.3), wave(261.17, 3.4));
    gl.uniform4f(flow, Math.cos(bend), Math.sin(bend), Math.cos(turn), Math.sin(turn));
    gl.uniform4f(tint, .5 + .5 * wave(228.76, -1.05), .5 + .5 * wave(308.19, .8), .5 + .5 * wave(412.23), wave(75.71));
    gl.uniform4f(accents, wave(189.32, 1.6), wave(117.87, 3.2), wave(368.15, 2.5), wave(78.39, .8));
    groups.forEach((location, i) => gl.uniform4f(location, ...mix.slice(i * 3, i * 3 + 3), 0));
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  };
}

export function createDemo(reduced) {
  const canvas = document.querySelector('#live');
  const clip = document.querySelector('#fallback');
  const playback = document.querySelector('#playback');
  const styles = [...document.querySelectorAll('[data-mode]')];
  const tuning = document.querySelector('#tuning');
  const chaos = document.querySelector('#chaos'), palette = document.querySelector('#palette');
  let artTime = 40, level = 0;
  const target = () => (chaos.valueAsNumber - 50) / 50;
  const paint = () => draw(artTime, mix, level, palette.value);
  function tune() {
    document.querySelector('#level').value = chaos.value;
    if (paused) {
      level = target();
      if (active && draw) paint();
    }
  }
  chaos.addEventListener('input', tune);
  palette.addEventListener('change', tune);
  let active = false, paused = reduced, started = false, draw = null;
  let style = 2, mix = presets.map((_, i) => Number(i === 2)), from = mix;
  let seconds = 40, changed = 0, last = 0, request = 0;

  function frame(now) {
    request = requestAnimationFrame(frame);
    if (now - last < 1000 / 30 - .5) return;
    const dt = last ? Math.min(.1, (now - last) / 1000) : 0;
    seconds += dt;
    level += (target() - level) * (1 - Math.exp(-6 * dt));
    artTime += dt * (1 + (level < 0 ? .85 : .18) * level);
    last = now;
    if (mix[style] !== 1) {
      const t = Math.min(1, (seconds - changed) / 2.6);
      const amount = t * t * (3 - 2 * t);
      mix = from.map((value, i) => value + (Number(i === style) - value) * amount);
    }
    paint();
  }

  function loadPosters() {
    styles.forEach((button, i) => {
      button.style.setProperty('--poster', 'url("assets/' + presets[i].toLowerCase() + '.webp")');
    });
  }
  function sync() {
    cancelAnimationFrame(request);
    last = 0;
    if (!active || paused) clip.pause();
    if (!active) return;
    if (!started) {
      started = true;
      loadPosters();
      renderer(canvas).catch(error => console.warn(error.message)).then(result => {
        draw = result;
        if (!draw) useClips();
        else sync();
      });
    } else if (draw) {
      tuning.hidden = false;
      canvas.hidden = false;
      paint();
      clip.hidden = true;
      if (!paused) request = requestAnimationFrame(frame);
    } else if (clip.hasAttribute('src') && !paused) {
      clip.play().catch(() => {});
    }
  }

  function useClips() {
    draw = null;
    tuning.hidden = true;
    canvas.hidden = true;
    clip.hidden = false;
    document.querySelector('#caption').textContent = 'Watch recordings from Glimlow.';
    const name = presets[style].toLowerCase();
    clip.poster = 'assets/' + name + '.webp';
    clip.src = 'assets/' + name + '.mp4';
    sync();
  }
  canvas.addEventListener('webglcontextlost', useClips);
  new ResizeObserver(() => { if (active && draw && paused) paint(); }).observe(canvas.parentElement);

  function select(index) {
    if (index === style || !presets[index]) return;
    style = index;
    changed = seconds;
    from = mix;
    if (paused) mix = styles.map((_, i) => Number(i === style));
    styles.forEach((button, i) => button.setAttribute('aria-pressed', String(i === index)));
    const tile = styles[index], strip = tile.parentElement;
    const bounds = strip.getBoundingClientRect(), item = tile.getBoundingClientRect();
    if (item.left < bounds.left || item.right > bounds.right)
      strip.scrollLeft += item.left - bounds.left - (bounds.width - item.width) / 2;
    document.querySelector('#selected').textContent = styles[index].textContent + ' selected';
    if (clip.hasAttribute('src')) useClips();
    else sync();
  }
  function next() { select((style + 1) % presets.length); }
  function pause(value) {
    paused = value;
    playback.title = paused ? 'Play' : 'Pause';
    playback.setAttribute('aria-label', playback.title);
    playback.querySelector('use').setAttribute('href', paused ? '#play' : '#pause');
    sync();
  }
  styles.forEach((button, i) => {
    button.addEventListener('click', () => select(i));
    button.addEventListener('keydown', event => {
      const move = { ArrowRight: 1, ArrowLeft: -1 }[event.key];
      if (!move) return;
      event.preventDefault();
      const index = (i + move + styles.length) % styles.length;
      select(index);
      styles[index].focus({ preventScroll: true });
    });
  });
  document.querySelector('#next-preset').addEventListener('click', next);
  playback.addEventListener('click', () => pause(!paused));
  pause(paused);
  return {
    next, select, pause, loadPosters,
    visible(value) {
      if (value === active) return;
      active = value;
      sync();
    }
  };
}
