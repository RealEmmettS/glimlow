const repo = 'https://github.com/RealEmmettS/glimlow/releases';
const platforms = { windows: 'Windows', mac: 'macOS', linux: 'Linux' };
const formats = { msi: 'Installer (.msi)', exe: 'Portable (.exe)', pkg: 'Installer (.pkg)',
  AppImage: 'Portable (.AppImage)', deb: 'Debian / Ubuntu (.deb)', rpm: 'Fedora (.rpm)' };
const cpus = { universal: 'Apple Silicon + Intel', x64: 'x64', arm64: 'ARM64' };
const $ = id => document.getElementById(id);

export function detect(nav) {
  const ua = nav.userAgent || '';
  const platform = nav.userAgentData?.platform || nav.platform || ua;
  if (nav.userAgentData?.mobile || /Android|iPhone|iPad|iPod|CrOS|Windows Phone/i.test(ua)
      || (/Mac/i.test(platform) && nav.maxTouchPoints > 1)) return '';
  if (/Windows|^Win/i.test(platform)) return 'windows';
  if (/Mac/i.test(platform)) return 'mac';
  if (/Linux/i.test(platform)) return 'linux';
  return '';
}

function help(os, format, version) {
  if (os === 'windows' && version === '1.1.0') return format === 'exe'
    ? 'Run the portable app on Windows 10 or 11 x64.'
    : 'Run the MSI on Windows 10 or 11 x64, then select Glimlow in Screen Saver Settings.';
  const settings = 'Press C for Settings. Choose Activate Glimlow unless it already shows Selected. Configure Timer changes the start delay. Restore Previous Saver switches back. If there’s no saved choice, use Choose Saver.';
  if (os === 'windows') return format === 'exe'
    ? 'Run the portable app on Windows 10 or 11 x64. To use Glimlow as the system screensaver, install the MSI.'
    : 'Run the MSI as administrator on Windows 10 (1703 or newer) or Windows 11 x64 with Direct3D 11. Open Glimlow from Start. ' + settings;
  if (os === 'mac') return 'Run the universal PKG on macOS 13 or later with Metal. Open Glimlow in Applications. ' + settings + ' Allow System Events if prompted. On macOS 26 or later, find Start Screen Saver under Wallpaper → Screen Saver. On older versions, use Lock Screen for timing.';
  return (format === 'AppImage' ? 'Mark the AppImage as executable in Properties, then open it. Keep it in a stable location for automatic startup.'
    : 'Open the package in your software installer, then launch Glimlow from Applications.')
    + ' Requires a compatible Linux desktop and OpenGL 3.3. Press C for Settings. Choose Configure Timer, set the minutes, click Done, then Activate Glimlow. Once active, use Save Timer to change the delay. Disable Autostart stops playback. Your desktop controls locking.';
}

function options(select, values, labels, initial) {
  select.replaceChildren(...values.map(value => new Option(labels[value], value)));
  if (values.includes(initial)) select.value = initial;
  select.disabled = values.length === 1;
}

export async function setupDownloads() {
  const buttons = [...document.querySelectorAll('[data-download]')];
  const chooser = $('downloads');
  const manual = () => document.querySelector('[data-dialog="downloads"]').click();
  const os = $('os'), arch = $('arch'), format = $('format');
  let selected = null, touched = false;
  function suggest(event) { if (!selected) { event.preventDefault(); manual(); } }
  buttons.forEach(b => b.addEventListener('click', suggest));
  const install = document.querySelector('[data-dialog="install"]');
  install.addEventListener('click', e => {
    if (!selected) { e.stopImmediatePropagation(); manual(); }
  });
  const detected = detect(navigator);
  let catalog;
  try {
    const response = await fetch('releases.json', { cache: 'no-cache' });
    if (!response.ok) throw Error();
    catalog = await response.json();
    if (!/^v\d+\.\d+\.\d+$/.test(catalog.tag)) throw Error();
  } catch {
    $('choice').textContent = 'Open the release history for available downloads.';
    chooser.querySelector('.chooser').hidden = $('chosen').hidden = true;
    return;
  }
  const links = catalog.platforms;
  let preferred = /aarch64|arm64/i.test(navigator.platform + navigator.userAgent) ? 'arm64' :
    /x86_64|amd64/i.test(navigator.platform + navigator.userAgent) ? 'x64' : '';
  const available = Object.keys(platforms).filter(id => links[id]?.files?.length);
  options(os, available, platforms, detected);
  const fileArch = file => file.includes('universal') ? 'universal' : file.includes('arm64') ? 'arm64' : 'x64';
  const fileType = file => file.split('.').at(-1);
  function refresh(change) {
    const { files, version } = links[os.value];
    if (change === 'os') options(arch, [...new Set(files.map(fileArch))], cpus, preferred);
    const matches = files.filter(file => fileArch(file) === arch.value);
    if (change !== 'format') options(format, matches.map(fileType), formats, os.value === 'linux' ? 'AppImage' : 'msi');
    const file = matches.find(file => fileType(file) === format.value);
    $('choice').textContent = file + ' · ' + version;
    $('chosen').href = repo + '/download/' + catalog.tag + '/' + encodeURIComponent(file);
    $('chosen').textContent = 'Download for ' + platforms[os.value];
  }
  function apply() {
    selected = os.value;
    for (const button of buttons) {
      button.href = $('chosen').href;
      button.querySelector('span').textContent = $('chosen').textContent;
      button.querySelector('use').setAttribute('href', '#' + selected);
    }
    document.querySelector('[data-platform]').textContent =
      [links[selected].version, cpus[arch.value], format.value].join(' · ');
    $('instructions').textContent = help(selected, format.value, links[selected].version);
  }
  if (!available.length) return;
  refresh('os');
  for (const field of [os, arch, format]) field.addEventListener('change', () => {
    touched = true; refresh(field.id); apply();
  });
  $('chosen').addEventListener('click', () => { touched = true; apply(); });
  if (detected === 'linux' && navigator.userAgentData?.getHighEntropyValues) {
    try {
      const info = await navigator.userAgentData.getHighEntropyValues(['architecture','bitness']);
      if (info.bitness === '64' && ['arm','x86'].includes(info.architecture))
        preferred = info.architecture === 'arm' ? 'arm64' : 'x64';
    } catch { /* Use the manual selection when hints are unavailable. */ }
  }
  if (!touched && available.includes(detected) && (detected !== 'linux' || preferred)) {
    refresh('os'); apply();
  }
}
