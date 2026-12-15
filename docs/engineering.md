# How Glimlow works

The C++20 app and Windows screen saver share the same Win32 host and Direct3D 11 renderer. The executable contains the compiled HLSL shaders. Installation also puts a copy with the `.scr` extension in System32 so Windows can discover it.

## From one shape to the next

Each pixel starts with a position on the image plane. At each iteration, the shader updates that position using the weighted sum of three maps.

- Silk inverts a softened, folded point about a circle.
- Prism folds a point into a wedge, then rotates and scales it.
- Abyss follows the quadratic Julia map, squaring a complex number and adding a slowly changing constant.

All active maps act on the **same orbit**. As their weights change, each step changes the input to the next. Distance to a ring, hexagonal contour, or Julia orbit trap determines the illumination. The GPU draws a single triangle per view. There is no previous-frame texture. Separate compiled shaders let the GPU skip the maps with zero weight.

A style develops for roughly six minutes, then morphs for about three minutes. Independent clocks change each display's composition, timing and color. To avoid precision loss over long sessions the CPU reduces each clock to a bounded phase in double precision. Shuffling samples the current weights, picks a different dominant map and moves there over 2.6 seconds. An interrupted shuffle starts from that exact mixture.

## Measurements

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

The live renderer caps shading at about 2.07 million pixels per display, keeps the physical aspect ratio, and uses measured GPU time to adjust the resolution with hysteresis. It pauses on minimize, session lock, suspend, and display-off notifications. The Windows preview is limited to 15 fps.

## Build from source

Install Visual Studio 2022 or 2026 with Desktop development with C++, CMake tools and the Windows SDK including FXC. Run these commands from the repository root in PowerShell.

```powershell
.\build.ps1 -Package
.\build\Release\FractalLab.exe verify
.\build\Release\PreviewCheck.exe "$PWD\dist\Glimlow.scr"
```

The package step downloads WiX 3.14.1 into the ignored `.tools` directory and checks its SHA-256. To use an existing toolset, pass `-WixBin` with the folder containing candle.exe and light.exe. Outputs are in `dist`. The GitHub Windows workflow runs installation, upgrade from the checksum-verified Screen Fractal 1.0.1 MSI, repair and removal in a disposable VM. The installer test intentionally removes the screen saver file to exercise repair and is restricted to hosted runners.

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

After the filename, arguments are width, height, mode, starting time in seconds, frame count, seconds per frame, and display index. Modes 0–3 follow the keyboard controls. The raw output contains only the artwork.

## Upgrade compatibility

The Glimlow installer keeps the previous UpgradeCode and the installed `System32\ScreenFractal.scr` path. Windows stores that path in each user's profile. The screensaver resource, program name, and Start menu shortcut all say Glimlow. The app now installs under `Program Files\Glimlow` with a new component GUID.

## Website

The repository root contains `vercel.json`. It serves only `public/` and skips installation and compilation. The website needs no API keys, package manager, or Windows build. For a local preview, run `python -m http.server 8124 --bind 127.0.0.1 --directory public` from the repository root and open [localhost](http://127.0.0.1:8124/). The shader loads over HTTP.

- `camera.js` opens with a 5.2-second camera move through two counter-rotating glass rings. Both use one image. A temporary canvas traces logarithmic spirals around the moving center, then disappears with the rings. Click, scroll, or press a key to skip. Reduced motion skips the opening, disables automatic playback, and switches to a normal page layout.
- `demo.js` and `field.frag` mirror the primary display's clocks and orbit from `src/scene.h` and `src/art.hlsl`. Check both versions together when changing the math. The interactive preview uses WebGL 2 and falls back to local recordings on unsupported browsers.
- `app.js` handles the scroll transitions, playback, and dimming preview. To inspect each chapter without animation, use `?screenshot=1&p=0` and change `p` to `0.25`, `0.5`, `0.75`, or `1`.
- The download links follow the latest GitHub release. Keep the filenames `Glimlow-x64.msi`, `Glimlow.exe`, and `SHA256SUMS.txt` stable across releases. The package script also creates identical copies under the three old ScreenFractal filenames for existing download links. Publish those alongside the Glimlow files.

[Return to Glimlow](../README.md)
