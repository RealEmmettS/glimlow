const duration = 5200;
const clamp = n => Math.min(1, Math.max(0, n));
function ramp(a, b, t) {
  const u = clamp((t - a) / (b - a));
  return u * u * (3 - 2 * u);
}

// The light follows logarithmic spirals around the projected shell center.
// Use the same clock as the camera so a stalled frame never separates them.
function traceLight(canvas, clock, pose) {
  const ctx = canvas.getContext('2d');
  if (!ctx) return () => {};
  const w = canvas.clientWidth, h = canvas.clientHeight;
  const res = Math.min(devicePixelRatio, 1920 / Math.max(w, h));
  canvas.width = Math.round(w * res);
  canvas.height = Math.round(h * res);
  ctx.scale(res, res);
  ctx.globalCompositeOperation = 'lighter';
  const gold = '#ffb267', lilac = '#c7acff';
  const unit = Math.min(w, h);
  let frame;
  function paint() {
    const t = clock.currentTime / duration;
    const { x, y, angle } = pose(t);
    ctx.clearRect(0, 0, w, h);
    if (t >= .83) return;
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(angle * Math.PI / 180);
    const pulse = ramp(0, .17, t) * (1 - ramp(.24, .65, t));
    const radius = unit * (.11 + .33 * pulse);
    const glow = ctx.createRadialGradient(0, 0, 0, 0, 0, radius);
    glow.addColorStop(0, '#ffebbc');
    glow.addColorStop(.22, '#ff8c3e66');
    glow.addColorStop(1, '#f8401400');
    ctx.globalAlpha = .7 * pulse;
    ctx.fillStyle = glow;
    ctx.fillRect(-radius, -radius, radius * 2, radius * 2);

    // Follow the leading edge with filaments of different lengths and widths.
    for (let i = 0; i < 14; i++) {
      const head = (t - .035 * (i % 5)) * 1.98;
      if (head <= 0 || head >= 1.28) continue;
      ctx.beginPath();
      for (let j = 0; j <= 60; j++) {
        const u = head - j * (.005 + .001 * (i % 3));
        const r = unit * .009 * Math.exp(4.96 * u);
        const a = u * 5.7 + i * 2.4 - t * 1.25;
        ctx.lineTo(r * Math.cos(a), r * Math.sin(a));
      }
      ctx.strokeStyle = i % 3 ? gold : lilac;
      const strength = ramp(0, .26, head) * (1 - ramp(.84, 1.28, head)) * (1 - ramp(.52, .69, t));
      const thickness = Math.max(.6, unit * .0017 * head);
      ctx.lineWidth = 6 * thickness;
      ctx.globalAlpha = .11 * strength;
      ctx.stroke();
      ctx.lineWidth = thickness;
      ctx.globalAlpha = .8 * strength;
      ctx.stroke();
    }
    // A moving front plane of glints passes the lens before the wordmark lands.
    for (let i = 0; i < 135; i++) {
      const z = (i * .618034 + t * 1.69) % 1;
      const r = unit * (.025 + (i % 17) * .019) / (1.06 - z);
      const a = i * 2.4 + t * .94 + z * .62;
      ctx.fillStyle = i % 4 ? '#fff1c4' : lilac;
      ctx.globalAlpha = ramp(0, .24, z) * (1 - ramp(.92, 1, z)) * (1 - ramp(.64, .83, t)) * (.58 + .4 * Math.cos(i + t * 22));
      const px = r * Math.cos(a), py = r * Math.sin(a);
      const size = .22 / (1.08 - z) * Math.max(1, unit / 640);
      ctx.beginPath();
      ctx.arc(px, py, size, 0, 2 * Math.PI);
      ctx.fill();
      ctx.globalAlpha *= .12;
      ctx.beginPath();
      ctx.arc(px, py, size * 3, 0, 2 * Math.PI);
      ctx.fill();
    }
    ctx.restore();
    frame = requestAnimationFrame(paint);
  }
  paint();
  return () => cancelAnimationFrame(frame);
}

export async function openCamera() {
  const root = document.documentElement;
  const hero = document.querySelector('.hero');
  const shell = hero.querySelector('.spiral');
  const title = hero.querySelector('h1');
  const words = Array.from(title.children, word => [word, word.textContent]);
  const name = title.textContent;
  const nearest = new Image();
  const inner = new Image();
  const light = document.createElement('canvas');
  const animations = [];
  const events = new AbortController();
  let stopLight;
  const stop = () => {
    events.abort();
    stopLight?.();
    root.classList.remove('opening');
    hero.classList.remove('rolling');
    for (const plane of [nearest, inner, light]) plane.remove();
    for (const animation of animations) animation.cancel();
    for (const [word, text] of words) word.textContent = text;
    title.removeAttribute('aria-label');
  };
  for (const event of ['scroll', 'wheel', 'click', 'keydown', 'pagehide', 'resize']) {
    window.addEventListener(event, stop, { signal: events.signal, passive: true });
  }
  matchMedia('(prefers-reduced-motion: reduce)').addEventListener('change', stop, { signal: events.signal });
  if (scrollY || document.hidden || navigator.connection?.saveData || !hero.animate) return stop();

  for (const pane of [nearest, inner]) {
    pane.className = 'aperture';
    pane.alt = '';
    pane.fetchPriority = 'high';
    pane.src = 'assets/layers/aperture-' + (innerWidth > 1600 ? 3840 : 1600) + '.webp';
  }
  const timeout = setTimeout(stop, 1200);
  try {
    await Promise.all([shell, nearest, inner, ...hero.querySelectorAll('.front img')].map(layer => layer.decode()));
  } catch { return stop(); }
  finally { clearTimeout(timeout); }
  if (events.signal.aborted || !root.classList.contains('opening')) return stop();
  light.className = 'light-trails';
  light.setAttribute('aria-hidden', 'true');
  hero.append(inner, nearest, light);
  hero.classList.add('rolling');

  const box = shell.getBoundingClientRect();
  const cx = box.left + box.width * .695, cy = box.top + box.height * .52;
  const dx = innerWidth * .5 - cx, dy = innerHeight * .5 - cy;
  const portrait = matchMedia('(max-aspect-ratio: 1/1), (max-width: 760px)').matches;
  const animate = (element, frames, ms, delay = 0, easing = 'linear') => {
    const animation = element.animate(frames, { duration: ms, delay, easing, fill: 'both' });
    animations.push(animation);
    return animation;
  };
  const path = fn => Array.from({ length: 81 }, (_, i) => fn(i / 80));
  function pose(t) {
    const pan = 1 - ramp(.29, .76, t);
    const dive = ramp(0, .32, t) * (1 - ramp(.32, .75, t));
    return {
      x: cx + dx * pan, y: cy + dy * pan,
      angle: -34 * (1 - ramp(0, .66, t)) - 6 * (1 - t) ** 2,
      scale: 1 + (portrait ? 1.8 : 1.03) * pan + .52 * dive + .18 * (1 - t) ** 2
    };
  }
  const back = animate(shell.parentElement, path(t => {
    const { x, y, angle, scale } = pose(t);
    return {
      transform: `translate(-50%, -50%) translate(${x - cx}px, ${y - cy}px) rotate(${angle}deg) scale(${scale})`,
      opacity: .28 + .72 * ramp(.04, .55, t)
    };
  }), duration);
  // Each ring grows by z / (z - travel) as the camera crosses its plane.
  // The two faces counter-rotate, revealing different edges of the glass.
  animate(nearest, path(t => ({
    transform: `rotate(${-4 + 53 * t}deg) scale(${1.14 / (1 - .76 * t)})`,
    opacity: (.68 + .32 * ramp(0, .62, t)) * (1 - ramp(.85, 1, t))
  })), 1770);
  animate(inner, path(t => ({
    transform: `rotate(${4 - 46 * t ** 1.6}deg) scaleX(-1) scale(${1.12 / (1 - .76 * t ** 2.4)})`,
    opacity: ramp(0, .47, t) * (1 - ramp(.8, 1, t))
  })), 2880);

  const settle = 'cubic-bezier(.22,.68,.15,1)';
  for (const [selector, angle, delay] of [['.fins', -23, 1740], ['.wave', 19, 2080]]) {
    animate(hero.querySelector(selector), [
      { transform: `scale(1.62) rotate(${angle}deg)`, opacity: 0 },
      { transform: 'none', opacity: 1 }
    ], 3000, delay, settle);
  }
  const reveal = (element, start, delay, ms) => animate(element, [
    { transform: start, opacity: 0, visibility: 'hidden' },
    { transform: 'none', opacity: 1, visibility: 'visible' }
  ], ms, delay, settle);
  reveal(hero.querySelector('.hero-copy > img'), 'translate(32px, 26px) rotate(-150deg) scale(.25)', 2760, 1430);
  title.setAttribute('aria-label', name);
  const stagger = 560 / name.replaceAll(' ', '').length;
  let order = 0;
  for (const [word, text] of words) {
    word.replaceChildren(...Array.from(text, letter => {
      const span = document.createElement('span');
      span.textContent = letter;
      reveal(span, 'perspective(7em) translate3d(.28em, .4em, -.85em) rotateX(-46deg)', 3040 + order++ * stagger, 1170);
      return span;
    }));
  }
  reveal(hero.querySelector('p'), 'translateY(22px)', 3580, 990);
  reveal(hero.querySelector('.actions'), 'none', 3830, 830);
  reveal(hero.querySelector('small'), 'translateY(10px)', 4030, 890);
  back.onfinish = stop;
  stopLight = traceLight(light, back, pose);
}
