import { createDemo } from './demo.js';
import { setupDownloads } from './downloads.js';
import { openCamera } from './camera.js';

const $ = selector => document.querySelector(selector);
const root = document.documentElement;
const header = $('header');
const steps = [...document.querySelectorAll('.step')];
const panels = steps.map(step => step.querySelector('.panel'));
const layers = [...document.querySelectorAll('.layer')];
const videos = [...document.querySelectorAll('[data-clip]')];
const params = new URLSearchParams(location.search);
const capture = params.has('screenshot');
const motion = matchMedia('(prefers-reduced-motion: reduce)');
const compact = matchMedia('(max-height: 580px), (max-width: 355px)');
const reduced = () => motion.matches || params.has('reducedMotion');
const demo = createDemo(reduced());
setupDownloads();
const clamp = x => Math.min(1, Math.max(0, x));
const ease = x => x * x * (3 - 2 * x);
let current = 0, expanded = false, story = false, queued = false;
let x = 0, y = 0;

// Movement is tied to document scroll. Only the current scene and its incoming
// neighbor are painted. The aperture opens at the center of the glass spiral.
function scene(index, distance, amount) {
  const panel = panels[index];
  const incoming = distance < 0;
  const remaining = incoming ? 1 - amount : 0;
  const leaving = incoming ? 0 : amount;
  const copy = panel.querySelector('.copy, .console');
  copy.style.translate = '0 ' + ((remaining - leaving) * 10) + 'vh';
  copy.style.opacity = clamp(1 - leaving * 2.3 - remaining * 1.7);
  let mask = '';
  if (index === 0) {
    const zoom = 1 + distance * .22 + leaving * .65;
    $('.spiral').style.transform = 'translate(' + x + 'px,' + y + 'px) scale(' + zoom + ')';
    $('.fins').style.translate = (7 + distance * 28) + '% ' + (-10 - distance * 35) + '%';
    $('.wave').style.translate = (11 + distance * 27) + '% ' + (12 + distance * 27) + '%';
    $('.front').style.translate = -3 * x + 'px ' + -3 * y + 'px';
  } else if (index === 1) {
    if (incoming) {
      const shell = $('.spiral').getBoundingClientRect();
      const cx = shell.left + shell.width * .695, cy = shell.top + shell.height * .52;
      const radius = Math.hypot(Math.max(cx, innerWidth - cx), Math.max(cy, innerHeight - cy));
      mask = 'circle(' + ((radius + 2) * amount) + 'px at ' + cx + 'px ' + cy + 'px)';
    }
    $('.artwork').style.transform = 'scale(' + (1 + remaining * .34 + leaving * .1) + ')';
  } else if (index === 2) {
    if (incoming) mask = 'inset(' + remaining * 100 + '% 0 0)';
    $('.room .world').style.translate = x + 'px ' + (y + innerHeight * remaining * .17) + 'px';
    $('.leaves').style.translate = (5 + distance * 14) + '% ' + (6 + distance * 12) + '%';
  } else if (index === 3) {
    if (incoming) mask = 'inset(0 ' + remaining * 100 + '% 0 0)';
    $('.night-art').style.transform = 'translateX(' + (-remaining * 18) + '%) scale(' + (1 + Math.abs(distance) * .14) + ')';
  } else {
    if (incoming) mask = 'inset(' + remaining * 100 + '% 0 0)';
    $('.horizon').style.translate = x + 'px ' + (y + remaining * innerHeight * .12) + 'px';
    $('.crest').style.translate = (-9 - distance * 9) + '% ' + (6 + distance * 27) + '%';
    $('.finale .wave').style.translate = (17 + distance * 12) + '% ' + (18 + distance * 34) + '%';
  }
  panel.style.clipPath = mask;
}

function media(visible) {
  const enabled = !document.hidden && !$('dialog[open]') && !capture;
  demo.visible(enabled && visible[1]);
  for (const video of videos) {
    const play = enabled && !reduced() && visible[video.classList.contains('monitor') ? 2 : 3];
    if (play === (video.dataset.playing === 'true')) continue;
    video.dataset.playing = play;
    if (!play) video.pause();
    else {
      if (!video.src) video.src = 'assets/' + video.dataset.clip + '.mp4';
      video.play().catch(() => {}); // Keep the native frame as a poster if autoplay is blocked.
    }
  }
}

function paint() {
  queued = false;
  const progress = clamp(scrollY / Math.max(1, root.scrollHeight - innerHeight)) * (steps.length - 1);
  const point = expanded ? 1 : progress;
  const base = Math.floor(point);
  const amount = ease(clamp((point - base - .1) / .8));
  current = Math.round(point);
  const visible = panels.map((panel, i) => {
    if (!story && !expanded) {
      const box = panel.getBoundingClientRect();
      if (box.top <= innerHeight / 2 && box.bottom >= innerHeight / 2) current = i;
      return box.top < innerHeight && box.bottom > 0;
    }
    const show = (i === base && amount < 1) || (i === base + 1 && amount > 0);
    panel.style.visibility = show ? 'visible' : 'hidden';
    panel.inert = i !== current;
    if (show && !expanded) scene(i, point - i, amount);
    return show;
  });
  header.hidden = current === 0 || expanded;
  media(visible);
}
function update() {
  if (!queued) requestAnimationFrame(paint);
  queued = true;
}
function layout() {
  story = !reduced() && !compact.matches;
  root.classList.toggle('story', story);
  if (!story) {
    for (const node of [...panels, ...layers, ...document.querySelectorAll('.world,.copy,.console,.artwork,.night-art')]) {
      node.removeAttribute('style');
      node.inert = false;
    }
  }
  paint();
}
motion.addEventListener('change', () => { demo.pause(reduced()); layout(); });
compact.addEventListener('change', layout);
// Let the browser handle wheel, trackpad and touch movement. Finish the
// reveal after scrolling stops so the page never rests on a half-open scene.
let settling, previousY = scrollY;
addEventListener('scroll', () => {
  update();
  clearTimeout(settling);
  const direction = Math.sign(scrollY - previousY);
  previousY = scrollY;
  if (!story || capture || params.has('p') || !direction) return;
  settling = setTimeout(() => {
    if (!story || expanded || $('dialog[open]')) return;
    const position = scrollY / (root.scrollHeight - innerHeight) * (steps.length - 1);
    const nearest = Math.round(position);
    const gap = position - nearest;
    if (Math.abs(gap) < .002) return;
    const target = Math.abs(gap) < .04 || Math.sign(gap) !== direction ? nearest : nearest + direction;
    steps[target]?.scrollIntoView({ behavior: 'smooth' });
  }, 220);
}, { passive: true });
addEventListener('resize', update);
document.addEventListener('visibilitychange', update);
document.addEventListener('pointermove', event => {
  if (!story || event.pointerType !== 'mouse' || expanded || capture || current === 1 || current === 3 || root.classList.contains('opening')) return;
  x = 8 * (event.clientX / innerWidth - .5);
  y = 8 * (event.clientY / innerHeight - .5);
  update();
});

const range = $('#minutes');
function dim() {
  const t = (range.valueAsNumber - 20) / 10;
  $('.dimmer output').value = range.value + ' min';
  range.setAttribute('aria-valuetext', range.value + ' minutes');
  range.style.setProperty('--fill', t * 100 + '%');
  $('.night video').style.filter = 'brightness(' + (1 - .78 * ease(t)) + ')';
}
range.addEventListener('input', dim);
dim();

for (const button of document.querySelectorAll('[data-dialog]')) {
  const dialog = document.getElementById(button.dataset.dialog);
  button.addEventListener('click', () => {
    dialog.showModal();
    dialog.scrollTop = 0;
    update();
  });
  if (dialog.dataset.wired) continue;
  dialog.dataset.wired = "true";
  dialog.addEventListener('close', update);
  dialog.querySelector('.dismiss').addEventListener('click', () => dialog.close());
  dialog.addEventListener('click', event => {
    const r = dialog.getBoundingClientRect();
    if (event.clientX < r.left || event.clientX > r.right || event.clientY < r.top || event.clientY > r.bottom) dialog.close();
  });
}

const theatre = $('.theatre');
const exit = $('.exit');
let idle;
function reveal() {
  theatre.classList.remove('rest');
  clearTimeout(idle);
  if (expanded) idle = setTimeout(() => theatre.classList.add('rest'), 2500);
}
function expand(value) {
  expanded = value;
  root.classList.toggle('expanded', value);
  exit.hidden = !value;
  reveal();
  layout();
  if (!value) steps[1].scrollIntoView({ behavior: 'instant' });
  (value ? exit : $('#expand-demo')).focus({ preventScroll: true });
}
$('#expand-demo').addEventListener('click', () => expand(true));
exit.addEventListener('click', () => expand(false));
theatre.addEventListener('pointermove', reveal);
theatre.addEventListener('pointerdown', reveal);
// WebKit doesn't always focus a clicked button. Let the demo receive F even
// before the first scroll frame updates the active section.
theatre.addEventListener('click', event => {
  event.target.closest('[data-mode], #next-preset')?.focus({ preventScroll: true });
});
document.addEventListener('keydown', event => {
  if ($('dialog[open]') || event.ctrlKey || event.metaKey || event.altKey) return;
  if (expanded && event.key === 'Escape') expand(false);
  if (event.target.closest('input, select') && event.key !== 'Tab') return;
  if ((expanded || current === 1 || (!story && theatre.contains(document.activeElement))) && !event.repeat) {
    if (event.key.toLowerCase() === 'f') demo.next();
    if (/^[1-9]$/.test(event.key)) demo.select(Number(event.key) - 1);
  }
  if (event.key !== 'Tab') return;
  if (expanded) { reveal(); return; }
  if (!story) return;
  // Keep the next section reachable by Tab even when fixed panels are inert.
  const controls = i => [...panels[i].querySelectorAll('a, button:not([hidden]), input, select')];
  const direction = event.shiftKey ? -1 : 1;
  const next = current + direction;
  if (panels[next] && event.target === controls(current).at(direction === 1 ? -1 : 0)) {
    event.preventDefault();
    steps[next].scrollIntoView({ behavior: 'instant' });
    paint();
    controls(next).at(direction === 1 ? 0 : -1).focus({ preventScroll: true });
  }
});

layout();
if (root.classList.contains('opening')) openCamera();
if (params.has('p')) scrollTo({ top: clamp(Number(params.get('p'))) * (root.scrollHeight - innerHeight), behavior: 'instant' });
if (capture) {
  demo.loadPosters();
  await document.fonts.ready;
  await Promise.all([...document.images].map(image => image.decode().catch(() => {})));
  paint();
  requestAnimationFrame(() => requestAnimationFrame(() => { document.body.id = 'screenshot-ready'; }));
}
