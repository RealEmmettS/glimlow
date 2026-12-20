<p align="center"><img src="docs/icon.png" width="90" alt=""></p>
<h1 align="center">Glimlow</h1>

**Slowly evolving art for every display.** Open Glimlow in a window, fill every monitor, or let it start when you leave your desk. Each display gets its own composition, colors and rhythm. Rendering runs offline. Glimlow only contacts GitHub when you check for an update or choose to download one.

[Try the interactive demo](https://glimlow.vercel.app) · [Latest published downloads and checksums](https://github.com/RealEmmettS/glimlow/releases/latest) · [Release history](https://github.com/RealEmmettS/glimlow/releases)

![Silk, Prism and Abyss](docs/gallery.jpg)

## Installation

The release page lists the current installers for Glimlow. The website recommends an installer for your device. Use **Other downloads** to choose another operating system, architecture or format.

| Platform | Installer | System requirements |
| --- | --- | --- |
| Windows | Glimlow-x64.msi or portable Glimlow.exe | Windows 10 version 1703 or later, or Windows 11 x64. Direct3D 11, feature level 10 or higher |
| macOS | Glimlow-macOS-universal.pkg | macOS 13 or later, Apple Silicon or Intel, Metal |
| Linux | DEB, RPM or AppImage for x64 and ARM64 | A modern X11 or Wayland desktop with OpenGL 3.3. GTK 4.8+ for native packages |

Press **C** in the app to open Settings. **Check for Updates** is beside the version. The three Screen Saver rows show automatic playback, the start delay and how to switch back or stop automatic playback. Press **Esc** to close Settings.

### Install on Windows

Run the MSI as administrator and open Glimlow from Start. In Settings, choose **Activate Glimlow** to make it your Windows screen saver. A green **Selected** checkmark confirms it is enabled. **Configure Timer** opens Windows Screen Saver Settings, where you can change the wait time. **Restore Previous Saver** returns to your earlier choice, including disabled playback, while keeping Glimlow installed. When there’s no selection to restore, **Choose Saver** opens the Windows picker. Upgrades preserve existing Screen Fractal screen saver paths. The portable EXE runs without installation. Windows screen saver integration and managed upgrades require the MSI.

### Install on macOS

Run the PKG to install the app and screen saver. Press **C** or **⌘,** to open Glimlow Settings. The window shows the version and update check at the top, followed by artwork controls and the three Screen Saver rows. Choose **Activate Glimlow** unless the window already shows **Selected**. Allow access to System Events if prompted. Glimlow asks macOS to select the saver and confirms the result. If macOS needs a manual choice, select **Open Screen Saver**, then choose **Custom** if shown and select **Glimlow**.

**Configure Timer** opens **Wallpaper → Screen Saver** on macOS 26 and later. Set **Start Screen Saver** to the delay you want. On macOS 13–15 the timer is in **Lock Screen**. Choose a delay shorter than your display sleep interval so the artwork can appear. **Restore Previous Saver** returns to the saved selection and keeps Glimlow installed. If there’s no saved selection, **Choose Saver** opens the macOS picker. Close Settings with **Esc** or **⌘W** to return to the artwork.

### Install on Linux

Open the DEB with your Debian or Ubuntu package manager, or the RPM with Fedora Software. For AppImage, make it executable, keep it in a stable location and launch it. On systems without FUSE, use the AppImage's `--appimage-extract-and-run` option.

On smaller Linux displays, scroll through Settings to reach the Screen Saver section. Download progress and **Cancel** stay visible at the top.

Choose **Configure Timer**, enter the idle time in minutes, click **Done**, then choose **Activate Glimlow**. This starts a monitor for your desktop session and adds it to your account’s autostart entries. Once playback is **Active**, choose **Configure Timer** and **Save Timer** to change the interval. **Disable Autostart** stops the monitor and removes the entry. Glimlow leaves your existing desktop saver and screen lock in place.

Automatic playback works with XScreenSaver idle reporting on X11, Wayland idle notifications or GNOME Mutter's idle monitor. For XScreenSaver itself, use `glimlow --root` as a custom program. Other desktop idle tools can launch `glimlow --saver`. Desktop policy controls locking, idle events and fullscreen placement.

## Make Glimlow yours

Press **C** to open Settings. Your style, rotation, palette and Chaos settings take effect immediately. Your app and screen saver share those choices on this computer.

- **Preferred style** shows 15 styles. Swipe sideways with two fingers on your trackpad over the gallery or use the page buttons. Browsing leaves your selection alone. Pick one style to keep it moving on every display. Each screen has its own view. Choose **Automatic** to bring back the rotation.
- **Preview** fills every display with your saved style or rotation, colors and Chaos. In **Edit rotation**, it plays the included styles in the chosen order even if you have a favorite. Any active desktop audio response continues. Click or press **Escape** to return to the same page in Settings and resume your session. Preview leaves your screen saver and timer alone.
- **Sequential** follows gallery order. **Shuffle** starts a fresh random order each session and plays each included style once per cycle. Both share one list with all 15 enabled by default. Choose **Edit rotation**, select the styles to include across the three pages and click **Done**. Keep at least one style enabled. **Include all** restores the full list. Choosing a favorite preserves your list.
- **Color Preferences** centers the palette on Red, Orange, Gold, Green, Teal, Blue, Violet or Pink while keeping variations in hue, shadow and light. **Auto** keeps each style’s original colors.
- **Chaos** moves in steps of 5 from 0 to 100. Choose 0 for a gentle drift and **50** for the original motion. Raise it toward 100 to see branches divide, currents cross and star fields curl. Style timing stays the same.

**System audio** starts off each time the app opens. Select **Ambient** for subtle changes or **Visualizer** for stronger movement with the beat. System sound can include calls and notifications. Glimlow processes it locally, never stores it and never uses the microphone. Choose **Off** to stop. The automatic screen saver, preview and website never listen.

On macOS, allow system audio access if prompted. If permission was denied, check **System Settings → Privacy & Security → Screen & System Audio Recording** (called Screen Recording on older versions). Windows uses the current playback device. On Linux, use a PulseAudio output monitor or PipeWire with PulseAudio support. If you change audio devices, switch the response off and back on.

### Explore the collection

| Styles | What to watch for |
| --- | --- |
| Silk · Prism · Abyss | Braided strands, folding facets and curls inside a spiral |
| Bloom · Ember · Echo | Opening petals, light across fiery ridges and paired ripples |
| Aurora · Tide · Nebula | Curtains of light, pools of refracted color and clouds of stars |
| Mercury · Atlas · Grove | Liquid metal, shifting contour lines and luminous branches |
| Eclipse · Ink · Chime | A solar corona, blue pigment in a pale field and grains tracing standing waves |

For example, save Prism, then press **4** in the app to explore Bloom. The next launch opens directly on Prism. Changing the color or Chaos while you explore keeps Prism as your favorite. The browser demo lets you try the styles without saving a choice.

Press **5** to try Ember. Its camera follows the glowing branches and adjusts to each display’s shape as it rotates, keeping the straight edge of the fractal offscreen.

## Controls

| In the app | What happens |
| --- | --- |
| Fullscreen icon, F11 or ⌃⌘F on Mac | Fill every connected display |
| F | Advance one style for this session, wrapping from Chime to Silk |
| 1–9 | Temporarily pick Silk through Nebula in gallery order |
| 0 | Resume automatic evolution for this session |
| C | Open artwork and screen saver settings and check for updates |
| Esc | Leave fullscreen |

Press F, use the arrow keys on a thumbnail or choose **Next style** in the website demo. Try a color and adjust Chaos in browsers with WebGL 2. Other browsers can play recordings of each style. The apps blend between styles over 2.6 seconds, even if you advance again mid-transition. Automatic evolution gives each style about six minutes to develop and three minutes to transform.

Fullscreen targets 30 fps and adapts shading resolution to GPU time. After 20 idle minutes the artwork dims gradually to 22% at 30 minutes. Hardware brightness stays unchanged. On external power, manual fullscreen requests wakefulness while active. System policies, screen locking, lid closure and manual sleep take precedence. Moving artwork cannot guarantee protection against burn-in.

## Updates and removal

Press **C** and choose **Check for Updates**. Glimlow compares your installed version with the version available for your platform. After you approve a download, the progress bar shows the percentage and the amount received. If the server omits the file size, Glimlow shows the amount downloaded until the transfer finishes. Choose **Cancel** to stop the download. Glimlow verifies the SHA-256 checksum before installation. Update checks require a published release with an update catalog, starting with Glimlow 2.0. Finish installation in the system installer. Linux AppImage updates replace the existing image after verification and take effect when you restart.

Restore your previous screen saver or remove automatic startup before uninstalling. On Windows use Installed Apps. On macOS remove Glimlow.app from Applications and Glimlow.saver from /Library/Screen Savers. On Linux remove the package with your software manager or delete the AppImage.

## Releases and development

All three apps maintain **full feature parity**. They share major and minor versions. An isolated patch can update one platform. For example, a Mac-only v2.0.1 keeps Windows and Linux at 2.0.0. A Windows-only v2.0.2 then keeps Mac at 2.0.1 and Linux at 2.0.0. The next shared release reunites all three. Downloads and update checks use the actual version of each installer.

Use one increasing release number in `VERSION`. Commit the functional changes and fetch tags first. If the file still matches the latest published version, run one command to prepare the next release and commit the changed file.

| Release | When | Example from 2.4.9 |
| --- | --- | --- |
| `python3 ci/prepare.py --bump major` | Incompatible changes | 3.0.0 |
| `python3 ci/prepare.py --bump minor` | Compatible features on all platforms | 2.5.0 |
| `python3 ci/prepare.py --bump patch` | Compatible bug fixes | 2.4.10 |

If the number is already prepared, just run `python3 ci/prepare.py` to preview the release. The planner compares committed changes with the latest published tag and shows which platforms will build. Website and documentation changes need no version bump.

CI runs the checks affected by each change. The first push of a branch includes every change since it split from main. If CI cannot establish the scope, it runs all platforms. Changes to the release planner and publisher get full validation and require no app version bump on their own.

Release notes cover changes since the last published version. Website-only changes deploy automatically after checks on main without a tag. Mixed website and app changes ship with the app release. Pushing a stable `vMAJOR.MINOR.PATCH` tag matching VERSION on main automatically publishes the verified installers and deploys the website once all required checks pass. For a Mac build, the protected job automatically signs the app, screen saver and installer, requests notarization, staples the ticket and verifies Gatekeeper. Unchanged installers retain their original bytes and versions. A notary client crash before a result can retry once with the same installer. Failed checks stop publication. If a tagged build needs a source fix, the corrected version gets a fresh patch number. Ordinary builds and pull requests run without signing or deployment credentials.

After verification, GitHub Actions updates the `site-production` branch with the static website and published catalog. Vercel automatically deploys this branch through its GitHub integration. CI verifies the live site and restores the previous files if verification fails. The workflow needs no Vercel access token.

[Build and test instructions](docs/engineering.md) · [Apple signing, deployment and releases](docs/releasing.md) · [MIT license](LICENSE)
