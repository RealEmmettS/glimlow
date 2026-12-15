// One forward dolly through the glass. A point on a plane at depth z
// projects at z / (z - travel) as the lens moves toward it.
export async function openCamera() {
  const root = document.documentElement;
  const hero = document.querySelector('.hero');
  const shell = hero.querySelector('.spiral');
  const nearest = new Image();
  const animations = [];
  const events = new AbortController();
  const stop = () => {
    events.abort();
    root.classList.remove('opening');
    hero.classList.remove('rolling');
    nearest.remove();
    for (const animation of animations) animation.cancel();
  };
  for (const event of ['scroll', 'wheel', 'click', 'keydown', 'pagehide']) {
    window.addEventListener(event, stop, { signal: events.signal, passive: true });
  }
  matchMedia('(prefers-reduced-motion: reduce)').addEventListener('change', stop, { signal: events.signal });
  if (scrollY || document.hidden || navigator.connection?.saveData) return stop();

  nearest.className = 'aperture';
  nearest.alt = '';
  nearest.fetchPriority = 'high';
  nearest.src = 'assets/layers/aperture-' + (innerWidth > 1600 ? 3840 : 1600) + '.webp';
  // Don't hold the page for an extra image on slow connections.
  const timeout = setTimeout(stop, 1200);
  try {
    await Promise.all([shell, nearest, ...hero.querySelectorAll('.front img')].map(layer => layer.decode()));
  } catch { return stop(); }
  finally { clearTimeout(timeout); }
  if (events.signal.aborted || !root.classList.contains('opening')) return;
  hero.append(nearest);
  hero.classList.add('rolling');

  const box = shell.getBoundingClientRect();
  const dx = innerWidth * .505 - (box.left + box.width * .695);
  const dy = innerHeight * .49 - (box.top + box.height * .52);
  const animate = (element, frames, duration, delay = 0, easing = 'linear') => {
    const animation = element.animate(frames, { duration, delay, easing, fill: 'both' });
    animations.push(animation);
    return animation;
  };
  // Sample the projection once. The browser composites independent planes
  // between those points without a JavaScript render loop.
  const path = fn => Array.from({ length: 41 }, (_, i) => fn(i / 40));
  const ease = t => t * t * (3 - 2 * t);
  const project = (z, travel) => z / (z - travel);
  // Carry the portrait mask with its plane. As the lens widens, keep
  // enough glass beyond every edge until the final composition settles.
  const portrait = matchMedia('(max-aspect-ratio: 1/1), (max-width: 760px)').matches;
  const back = animate(shell.parentElement, path(t => {
    const pan = 1 - ease(Math.min(1, Math.max(0, (t - .08) / .6)));
    const scale = 1 + (portrait ? 1.56 : .84) * pan + .12 * (1 - t) ** 2;
    return {
      transform: 'translate(-50%, -50%) translate(' + dx * pan + 'px,' + dy * pan + 'px) rotate(' + (-9 * pan) + 'deg) scale(' + scale + ')',
      opacity: .53 + .47 * ease(Math.min(1, t * 1.85))
    };
  }), 3020);
  animate(nearest, path(t => ({
    transform: 'rotate(' + (16 * t - 2) + 'deg) scale(' + project(1.36, .96 * t ** 1.45) + ')',
    opacity: .86 + .14 * Math.sin(Math.PI * t)
  })), 1660);
  const settle = 'cubic-bezier(.22,.68,.15,1)';
  animate(hero.querySelector('.fins'), [
    { transform: 'scale(1.27) rotate(-9deg)', opacity: .44 },
    { transform: 'none', opacity: 1 }
  ], 2310, 390, settle);
  animate(hero.querySelector('.wave'), [
    { transform: 'scale(1.33) rotate(8deg)', opacity: .6 },
    { transform: 'none', opacity: 1 }
  ], 2380, 500, settle);
  const elements = hero.querySelectorAll('.hero-copy > img, h1 span, p, .actions, small');
  elements.forEach((element, i) => {
    // Keep the hit area still if someone clicks during the reveal.
    const start = element.matches('.actions') ? 'none' :
      i === 0 ? 'translateY(12px) rotate(-70deg) scale(.65)' : 'translateY(24px)';
    animate(element, [{ transform: start, opacity: 0, visibility: 'hidden' },
      { transform: 'none', opacity: 1, visibility: 'visible' }],
      840, 1320 + 105 * i, settle);
  });
  back.onfinish = stop;
}
