# How Glimlow works

All desktop hosts use C++20. The platform boundary covers windowing, graphics presentation, power events, installer integration and system settings. No web runtime is required on the desktop.

## One artwork source

The preset registry in `src/presets.def` controls ordering. The first three maps act on a common orbit. Silk inverts a softened folded point about a circle. Prism folds a point into a wedge and rotates it. Abyss iterates a quadratic Julia map. Bloom follows Newton iteration toward the four roots of a rotating complex number. Ember explores a folded Burning Ship escape set. Echo uses the previous complex point in a Phoenix recurrence.

Aurora layers pleats of light. Tide bends bright caustics across moving cells. Nebula combines distant grains and two concentrations of rotating dust. Mercury shades merging drops, Atlas draws changing elevation contours and Grove builds illuminated forks. Eclipse traces a corona, Ink curls pigment through a pale background and Chime places grains along standing waves. The shared frame carries five triples of transition weights, a signed Chaos level with three continuous waves and four values for the audio response. Keep host upload order and the shader translator in sync.

The native hosts share the clocks in `src/scene.h` and the bounded transition state in `src/journey.h`. F advances the target even during an interrupted blend. Each display samples its current mixture before blending for 2.6 seconds. In automatic mode the first F advances from the dominant style on the primary display. Each style normally develops for about six minutes before a three-minute morph. Screen offsets and double-precision phase reduction keep clocks distinct over long sessions.

Edit `src/art.hlsl`, then run `python3 tools/shaders.py`. Windows compiles HLSL with FXC. The translator emits Metal and desktop GLSL headers at build time, plus checked-in WebGL and preset files for the static site. Keep the shader within the supported subset. Compare all 15 reference frames on every renderer with `tests/visual.py`. It checks mean and 95th-percentile deviation in spatial color averages because individual escape-time pixels can vary across GPUs. Review motion before replacing a reference.

Ember’s straight boundary lies at `k.y = 0`. In `emberCamera`, the vertical reach of the rotated screen is its half-width times the absolute sine plus its half-height times the absolute cosine. Dividing the animated half-span by that reach scales both axes equally. The center reaches at most −0.027 and the half-span at most 0.025, so even the nearest corner stays at or below −0.002. These bounds hold for every display and Chaos level. The Chromium check in `tests/web.py` samples the generated shader at the four corners with extreme pan and zoom values.

## Artwork preferences

The shared `Preferences` record stores the style name, palette name and Chaos from 0 to 100 in steps of 5. It accepts the legacy three-field record and appends a shuffle flag and an inclusion mask on save. For example, `Prism Teal 75 0 32767` keeps Prism as the favorite with all styles in Sequential. Append new registry entries to preserve the mask bit positions. The first display starts fresh each session. Shuffle constructs permutations from a session seed, never repeating across a cycle boundary when at least two are included. A missing or malformed record falls back to Automatic, Auto and 50. Windows uses the Playback value under `HKCU\Software\Glimlow`. The native Mac app and the separately hosted saver read `~/Library/Application Support/Glimlow/playback` using the account’s actual home directory. Linux uses `$XDG_CONFIG_HOME/glimlow/playback` or the default under `~/.config`. Keep the playback record separate from system saver activation and the timer.

Each new `Journey` starts with the saved target already selected. Only explicit changes in Settings update the record. Copy the active journey when adding a screen. Check the desktop, idle playback and preview, including a second start with the Linux watcher already running. Test a temporary keyboard choice, change color and motion, then restart and confirm the saved style. Verify that failures to save are visible.

In Settings, swipe both ways over the gallery and check a vertical gesture on a short window. A single horizontal gesture should advance one page even with momentum. Verify the buttons still work, the current choice stays selected and browsing writes nothing. The shared `GalleryScroll` accepts logical pixels and treats a wheel detent as a page. AppKit and GTK supply gesture boundaries. Windows uses a pause between horizontal wheel events.

Choose **Preview** with a favorite, Automatic and a subset in **Edit rotation**. Check every display, the palette, Chaos and an already active audio response. Move the pointer, then exit once by clicking and once with Escape. Verify the same Settings page and editing state, a resumed temporary style or interrupted transition, and unchanged sleep, lock and saver settings. Windows CI also exercises the standalone `/c` dialog separately from the system's embedded `/p` preview. Linux smoke tests cover both exits on X11 and Wayland.

`Appearance` blends hues across the shorter arc of the color wheel and integrates speed as Chaos changes. Its clock only drives the artwork. Check `build-mac/GlimlowLab 960 540 90 2 40 5 75` for 90 BGRA frames of Prism with Teal and Chaos 75. Omit the two trailing arguments for the original reference frames. Check light and dark regions and detail across all 15 styles, including rapid slider changes.

Run `python3 tools/gallery.py --refresh` with FFmpeg to update the native 240 × 108 previews from the HLSL artwork posters. CMake embeds the checked-in PPM files in registry order without a runtime image codec or network request.

Run `script/capture.sh build-mac/GlimlowLab Aurora Tide Nebula` to refresh those three posters and 15-second recordings, or omit the preset names for the full set. Install FFmpeg and cwebp for capture. The script also produces a transition movie and a Metal benchmark in dist/. Review motion before updating references. Preserve the six original fingerprints when adding artwork.

## Audio response

Only an explicit selection in the desktop app starts system audio. The automatic saver and browser never request capture. The Mac app uses a ScreenCaptureKit stream configured with an audio output only. On first use, macOS may request [Screen & System Audio Recording permission](https://support.apple.com/guide/mac-help/mchld6aa7d23/mac). The Windows app reads the render endpoint via [WASAPI loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording). Linux uses the output monitor through libpulse. `AudioMeter` separates low, middle and high frequencies and estimates onsets from rising energy over 10 ms windows. It retains four smoothed levels and discards PCM. The renderer reads these levels without blocking and fades them when callbacks stop. Ambient scales the response to 22 percent. The session ends on Off, quit or a lock notification. Test with synthetic signals first, then opt in on a test desktop and check denial, interrupted start, silence, output changes and teardown. Never use a microphone as a fallback. The Debian CI job runs a private PulseAudio server with a null output. A generated 780 Hz tone must register in the middle band through the real monitor, attenuate in Ambient and return to zero on Off.

Run `ctest --test-dir build-mac -R audio-response` and `python3 tests/motion.py`. The last optional lab parameter injects a synthetic response from 0 to 1. This exercises every preset without requesting system permissions.

## macOS

Use Xcode with the macOS SDK, CMake 3.23+ and Python 3.10+. The local build targets macOS 13+, arm64 and x86_64. It uses AppKit, Metal, IOKit and a separate ScreenSaverView plug-in.

```sh
script/build-macos.sh
script/build_and_run.sh --smoke-test
python3 tests/visual.py
build-mac/GlimlowLab
script/package-macos.sh
```

The smoke test needs an unlocked visible session. It exercises fullscreen and rapid style changes on all displays, then quits. Run `script/build_and_run.sh --smoke-test --steady` for a steady playback baseline. The canvas test forces several quality changes and verifies that the drawable stabilizes at each resolution and returns to full size. The saver test loads preview and full-size views, resizes them and exercises start, stop and restart without selecting a system screen saver. The local PKG uses ad-hoc app and saver signatures and has no Developer ID installer signature. Only the protected signing job creates public Mac installers. See [signing and release setup](releasing.md).

In Settings, **Activate Glimlow** and **Restore Previous Saver** are the only actions that request System Events access. Keep the saved name as Apple event data. Confirm two consecutive reads before reporting success, allowing for delayed updates. Repeated activation must preserve the saved choice. Restore must leave a newer choice alone. **Configure Timer** opens the Screen Saver sheet under Wallpaper on macOS 26 and later. On macOS 13–15 it opens Lock Screen. Check for the actual start timer in the destination, since display sleep is a separate setting.

The nonmodal Glimlow Settings window checks for existing Automation permission before reading the current saver. Keep permission preflight off the main thread and never request access on open. The `settings-window` test lays out the AppKit controls without contacting System Events. It checks light and dark appearance, the action column, long names, an absent backup and whether Glimlow is selected. On a Mac, verify C and ⌘, reuse the window, Esc and ⌘W dismiss only Settings, and the timer refreshes when you return from System Settings.

The `screen-saver-settings` test covers both routes, delayed confirmation, unknown current saver, repeated activation and restore guards without changing user preferences. For local testing use the installed signed app, note the original selection and delay, and verify the buttons in Settings. On a disposable account test activation, reactivation and restoration, then verify the original saver and timing.

### Apple M6 measurements

Each 1080p result below at Chaos 50 in silence sums Metal GPU time for two views. GlimlowLab rendered 30 warmup frames followed by 300 samples per row. These measurements exclude display composition.

| Preset | Median | 95th percentile |
| --- | ---: | ---: |
| Auto | 2.422 ms | 3.642 ms |
| Silk | 2.421 ms | 3.564 ms |
| Prism | 2.422 ms | 3.616 ms |
| Abyss | 3.368 ms | 4.546 ms |
| Bloom | 2.141 ms | 3.202 ms |
| Ember | 3.539 ms | 4.637 ms |
| Echo | 1.479 ms | 2.537 ms |
| Aurora | 1.658 ms | 2.867 ms |
| Tide | 1.920 ms | 3.124 ms |
| Nebula | 0.927 ms | 1.519 ms |
| Mercury | 1.075 ms | 2.355 ms |
| Atlas | 0.352 ms | 0.733 ms |
| Grove | 1.604 ms | 2.856 ms |
| Eclipse | 0.593 ms | 1.014 ms |
| Ink | 0.888 ms | 1.475 ms |
| Chime | 0.418 ms | 0.797 ms |
| Transitions | 2.754 ms | 5.901 ms |

A prior unlocked run recorded 492 draws across two displays in 8.16 seconds. That is about 30 draws per second per display. A locked session produced zero frames and no display wake assertion.

## Linux

Use the native x64 or ARM64 host. The Debian 12 and Fedora 43 jobs in [linux.yml](../.github/workflows/linux.yml) list the complete build and runtime packages. Install CMake, Python 3.10+, a C++20 compiler, pkg-config and development packages for GTK 4, libcurl, libpulse, libepoxy, libX11, libXss and Wayland including its protocols and scanner. Build RPMs on Fedora to use its libcurl ABI. Use Debian for DEB and AppImage.

```sh
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --parallel
ctest --test-dir build-linux --output-on-failure
build-linux/glimlow --smoke-test
script/package-linux.sh          # Debian and portable AppImage
# On a separate Fedora build use script/package-linux.sh --rpm
```

With a display available, run `(cd build-linux && ./SettingsWindowCheck)`. It drives GTK with in-memory settings and captures the inactive, active, timer and download states. Compare the full window with `linux-short.png` at 480 pixels tall. The lower settings should scroll into view without moving the download bar or Cancel. CI runs the test after package installation on both architectures and retains the x64 PNGs for review.

GTK presents the GL scene through X11 or Wayland. Automatic playback creates a per-user XDG autostart file and starts the watcher immediately. It uses ext-idle-notify, Mutter idle information or XScreenSaver. Removing the entry stops the watcher. Some compositors reserve idle handling or fullscreen placement. Use the desktop's own idle configuration with `glimlow --saver` in that case. XScreenSaver can embed `glimlow --root` in its own GLX window. Glimlow never replaces the session locker.

## Windows

Install Visual Studio 2022 or 2026 with Desktop development with C++, CMake tools and the Windows SDK including FXC. Catalog tests require Python 3.10+. Run these commands from the repository root in PowerShell.

```powershell
.\build.ps1 -Package
.\build\Release\FractalLab.exe verify
.\build\Release\PreviewCheck.exe "$PWD\dist\Glimlow.scr"
```

The Windows `settings-window` test checks the real dialog resource, row order, button fit and saved selection states. It substitutes sample names and writes two BMP previews without selecting a saver. Compare the `settings-windows` artifact with the Mac window and the Linux previews. Keep UI previews separate from the downloads and update catalog.

The package step downloads WiX 3.14.1 into the ignored `.tools` directory and checks its SHA-256. To use an existing toolset, pass `-WixBin` with the folder containing candle.exe and light.exe. Outputs are in `dist`. The GitHub Windows workflow runs installation, upgrade from the checksum-verified Screen Fractal 1.0.1 and Glimlow 1.1.0 MSIs, repair and removal in a disposable VM. The installer test intentionally removes the screen saver file to exercise repair and is restricted to hosted runners.

## Local graphics tests

These commands require a hardware graphics driver. They draw offscreen and do not request changes to power settings.

```powershell
.\build\Release\FractalLab.exe bench
.\build\Release\FractalLab.exe soak --fast
.\build\Release\FractalLab.exe soak
```

The accelerated test renders 864,000 frames at 160 × 90. The paced test schedules the same number over eight hours at 640 × 360. Both print memory use and process handle count periodically. The accelerated test checks the animation timeline and rendering path. It cannot establish eight hours of real-time stability by itself.

To record 15 seconds of the default scene using FFmpeg, run the following commands. The raw intermediate takes about 1.66 GB.

```powershell
.\build\Release\FractalLab.exe capture build\preview.rgba 1280 720 0 0 450 0.033333333333 0
ffmpeg -f rawvideo -pixel_format rgba -video_size 1280x720 -framerate 30 -i build\preview.rgba -c:v libx264 -crf 18 -pix_fmt yuv420p build\preview.mp4
```

After the filename, arguments are width, height, mode, starting time in seconds, frame count, seconds per frame, and display index. Modes 0–6 follow the keyboard controls. The raw output contains only the artwork.

## Upgrade compatibility

The Glimlow installer keeps the previous UpgradeCode and the installed `System32\ScreenFractal.scr` path. Windows stores that path in each user's profile. The screensaver resource, program name, and Start menu shortcut all say Glimlow. The app now installs under `Program Files\Glimlow` with a new component GUID.

### Historical Windows 1.1 measurements

These are development measurements on Windows 11, Intel Core Ultra 7 155H and Intel Arc integrated graphics. Each offscreen trial timed 300 frames after 30 warmup frames. Each view was 1920 × 1080. GPU timestamps include the draws for all views in the trial. The 30 fps cap gives each frame 33.3 ms. This test advances the scene clock faster than real time to sample more shapes.

| Shader | One view median | Two views median | Two views 95th percentile |
| --- | ---: | ---: | ---: |
| Silk | 1.05 ms | 6.17 ms | 8.86 ms |
| Prism | 1.16 ms | 2.44 ms | 7.37 ms |
| Abyss | 2.72 ms | 10.53 ms | 13.29 ms |
| Silk to Prism | 2.46 ms | 10.74 ms | 12.59 ms |
| Prism to Abyss | 4.31 ms | 11.28 ms | 17.14 ms |
| Abyss to Silk | 4.24 ms | 6.72 ms | 14.38 ms |

The harness produced 29.95–29.99 fps, excluding window composition and presentation. A separate six-second sample of the desktop app during development, driving 1920 × 1080 and 2560 × 1600 displays, used 0.19% of total CPU and about 137 MiB of working memory. Other applications, power modes, display routing, and clock speeds affect performance.

## Website and CI

Run `python3 -m http.server 8124 --bind 127.0.0.1 --directory public` from the repository root and open [localhost](http://127.0.0.1:8124/). Use `?screenshot=1&p=0.25` to inspect the demo chapter. Reduced motion skips the introduction. The WebGL 2 demo falls back to local recordings. The checked-in bootstrap catalog only offers published Windows 1.1.0 files. Deployment uses the verified release catalog. The selector exposes only valid OS, CPU and format combinations. With a complete test set, releases.json and SHA256SUMS.txt in dist/, use `python3 script/preview.py` to try local downloads on the same port. This checks every file and serves an isolated copy over loopback.

```sh
python3 ci/test_policy.py
python3 tools/shaders.py --check
python3 -m pip install playwright==1.66.0
python3 -m playwright install chromium firefox webkit
python3 tests/web.py
```

The browser suite simulates all download targets and mobile browsers, exercises the keyboard and checks rendered output. Native CTest uses the actual publishing code to generate isolated patch catalogs, then verifies every update choice with the same C++ parser used by all apps. Downloading and launching an installer require user confirmation. Each updater checks SHA-256 over the exact downloaded bytes. The Mac also checks Gatekeeper. On Linux, an AppImage replacement uses a same-filesystem rename.

`ci/scope.py` selects the union of changed consumers. For a new topic branch the base is its unique merge base with main. A forced push, missing or ambiguous history or an empty diff runs the full suite. Changes to the scope planner, its tests and the release publisher run the full suite during development. The release planner excludes these files when determining which installers actually changed.

Documentation runs policy checks. Web-only changes run the browser suite. An isolated platform change runs that platform. Shared artwork, unknown inputs, changed CI policy, scheduled runs and manual runs select the full matrix. GitHub Actions checks installation, legacy Windows upgrades, repair, removal, native Mac saver loading, Debian and Fedora packages, AppImage extraction, X11 and Wayland. The weekly run also exercises 18,000 accelerated Metal frames. The aggregate Glimlow CI check verifies expected skips and fails if a required job failed or was skipped. Publication and deployment are described in [the release guide](releasing.md).

### Download progress

Use the final response length after GitHub redirects. The shared formatter reports received and expected bytes in decimal units. When no total is available, show only the downloaded amount. Test a slow transfer, an unknown length, a partial response and Cancel. Verify that a cancelled download cannot reach the installer or replace an AppImage. The Mac `update-progress` test serves in-memory responses to the production URL session delegate. Keep its parent and sheet invisible and ignore mouse events so local test runs leave the desktop alone. The GTK and Windows settings tests drive the live controls and export download previews alongside their other screenshots. To inspect the Mac sheet locally run `(cd build-mac && GLIMLOW_CAPTURE_SETTINGS=1 ./DownloadCheck)`.

### App and site icons

Keep a square, full-bleed 1024-pixel PNG at `docs/icon-source.png`. Run `swift tools/icons.swift` on macOS to export the inset Mac artwork for the ICNS, the Linux PNG, the Windows ICO with ten native sizes and the web icons. Check in the exports with the source. Change the icon URLs in `public/index.html` with each redesign to refresh browser caches.

[Return to Glimlow](../README.md)
