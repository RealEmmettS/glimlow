<p align="center"><img src="docs/icon.png" width="90" alt=""></p>
<h1 align="center">Glimlow</h1>
<p align="center"><strong>Slowly evolving art for the Windows PC you leave on.</strong></p>
<p align="center">
  <a href="https://github.com/RealEmmettS/Screen-Fractal/releases/latest/download/Glimlow-x64.msi"><strong>Download the latest Windows installer</strong></a>
  &nbsp;·&nbsp;
  <a href="https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/Glimlow-x64.msi">Version 1.1.0 MSI</a>
  &nbsp;·&nbsp;
  <a href="https://github.com/RealEmmettS/Screen-Fractal/releases/latest">Release notes</a>
</p>

![Teal threads of Silk, violet geometry of Prism and the gold-edged spirals of Abyss](docs/gallery.jpg)

Leave your PC running a build, hosting a remote session, or playing music. Glimlow fills each monitor with its own slowly changing pattern. The controls disappear in fullscreen, and the artwork dims as the room goes quiet.

**Watch the shapes change.** Threads of light fold into glassy tiles, curl into spirals, and stretch back into silk. Your GPU draws every frame from a changing equation. Even as familiar shapes return, the palette, viewpoint, and fine details keep moving. Everything runs offline.

[Download a 36-second time-lapse of the evolution](https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/Evolution.mp4) or see the real pace in three 15-second clips — [Silk](https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/Silk.mp4) · [Prism](https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/Prism.mp4) · [Abyss](https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/Abyss.mp4).

## Install on Windows

You need **Windows 10 version 1703 or later, or Windows 11**, a 64-bit x64 PC, and a Direct3D 11 graphics driver with feature level 10 or higher.

1. Download [Glimlow-x64.msi](https://github.com/RealEmmettS/Screen-Fractal/releases/latest/download/Glimlow-x64.msi) and run it. The installer needs administrator access to add the Windows screen saver. This release is unsigned. [SHA-256 checksums](https://github.com/RealEmmettS/Screen-Fractal/releases/download/v1.1.0/SHA256SUMS.txt) are available for version 1.1.0.
2. Open **Glimlow** from Start and click the fullscreen icon in the upper right. To keep it handy, right-click the running app on the taskbar and choose **Pin to taskbar**.
3. For automatic startup when idle, search Start for **Change screen saver**. Choose **Glimlow**, set your wait time, then select **Apply**. Installation leaves your current choice in place. [Windows screen saver help](https://support.microsoft.com/en-us/windows/experience/configure-a-screen-saver-in-windows)

**Upgrading from Screen Fractal?** Close the app and run the Glimlow installer. It replaces the previous version and keeps your Windows screensaver choice and wait time. If you pinned the old shortcut, you may need to pin Glimlow again.

Just trying it out? [Download the standalone app](https://github.com/RealEmmettS/Screen-Fractal/releases/latest/download/Glimlow.exe). The installer adds the Start menu shortcut and Windows screen saver integration.

## One button, a few shortcuts

| In the app | What happens |
| --- | --- |
| Click the fullscreen icon or press **F11** | Fill every monitor. Each gets its own variation. |
| **F** | Shuffle all displays. The current shapes flow into new ones in about 2.6 seconds, then keep evolving. |
| **1**, **2**, **3** | Stay with Silk, Prism, or Abyss. Motion continues within that style. |
| **0** | Return to automatic evolution. |
| **Esc** | Leave fullscreen and restore the window. |
| **Alt + F4** | Close the app. |

Drag the artwork to move the window, or drag an edge to resize it. When Windows starts Glimlow as a screen saver, a keypress, click, or deliberate mouse movement dismisses it.

## When you leave the desk

- **After 20 minutes** without input in either fullscreen mode, the picture starts dimming. At 30 minutes it settles at 22% of its original RGB values. The animation continues. Hardware brightness stays untouched.
- **On AC power**, active fullscreen asks Windows to keep the PC and displays awake. On battery, in a window, or when minimized or locked, regular power rules apply. Closing the lid, manual sleep, and Windows security policies still take precedence.
- **For remote work**, your usual SSH and remote tools continue independently. Glimlow doesn't provide remote access or keep your computer awake after you close it. Moving, dimmer imagery reduces prolonged static exposure, but cannot guarantee protection against display burn-in.

## How it performs

Glimlow targets **30 fps** even on high-refresh displays. It prefers integrated graphics and reduces rendering resolution if the GPU needs more time. There's no browser, video player, network account, or background service.

On a Windows 11 laptop with Intel Arc integrated graphics, the renderer averaged **29.95–29.99 fps** across tests with one and two 1080p views. A separate live, two-monitor app sample used **0.19% of total CPU**. Your results will vary with the scene, graphics driver, and displays.

[Performance measurements and build instructions](docs/engineering.md) · [MIT license](LICENSE)

To remove Glimlow, choose another screen saver if needed, close the app, and uninstall **Glimlow** in Windows Settings under **Apps**.

