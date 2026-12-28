# Qxndelle Desktop

**ShadowPlay records your games but misses your desktop?** On some gaming laptops, integrated graphics drive the screen while the NVIDIA GPU runs the game. Qxndelle mirrors your desktop in a Direct3D 11 preview on the NVIDIA GPU so ShadowPlay can capture it. You start and stop recording in NVIDIA’s overlay.

**[Download v2.8.1 for Windows 11 x64](https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass/releases/download/v2.8.1/qxndelle-desktop-v2.8.1-direct.zip)** · [Release notes and checksums](https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass/releases/tag/v2.8.1) · [Setup](#getting-started)

You’ll need an NVIDIA GPU with the NVIDIA overlay enabled. **Two displays in Extend mode work best.** The Windows build is unsigned. Capture support varies by driver, display setup and application.

![Qxndelle Desktop control panel with the Detect NVIDIA button, preview controls and capture status](docs/home.png)

## Getting started

Try a short recording before you rely on the setup. The portable version lets you test without registering the app.

1. **Extract the entire ZIP.** If you’re upgrading, finish any recording and exit the old renderer from the system tray first. Keep both executables, the Assets folder and the other files together.
2. **Open `qxndelle menu.exe`.** If the menu hides, right-click the Qxndelle tray icon and choose **Open control panel**.
3. **Check the preview.** With two extended displays, choose **Detect NVIDIA**, click the preview on the second screen and keep it focused for at least four seconds. The preview then returns to your saved mode. With one display, try **Restore preview** from the tray for a manual test. If the screen repeats inside itself, try a second display in Extend mode.
4. **Record ten seconds.** Put a stopwatch on the desktop you want to capture. Open the NVIDIA overlay with **Alt+Z** and start recording. Stop after ten seconds and play the clip back. Check that the right screen appears and the timer advances.

## If capture fails

| What you see | What to try |
| --- | --- |
| ShadowPlay misses the preview | Wait for the overlay to load, then repeat **Detect NVIDIA**. Try **Restore preview** from the tray and keep the preview in focus. |
| The clip is black or stutters | Turn off **Adaptive gaming priority** in the tray, restore the preview and repeat the same test. |
| The preview pauses when a game opens | Game auto-pause is on by default. Choose **Resume anyway** in the tray to override it until the games close. |

[Report your setup and result](https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass/issues/new?template=compatibility.yml) so others with similar hardware can see what worked. Both successful and unsuccessful tests are useful.

If Qxndelle helped you capture your desktop, **star this repository** to find it again.

## Capture and privacy

- **Recording quality.** The preview targets 60 FPS at 1080p, 1440p or 4K. NVIDIA controls the recording quality and frame rate. Performance depends on your hardware and workload.
- **Optional registration.** For border controls, review and run `Register.cmd` from a permanent folder, then launch Qxndelle Desktop from Start. Registration requires Windows Developer Mode and creates a per-user sign-in task. You can turn off **Start with Windows** in Settings.
- **Capture border.** Select **GPU-direct capture (Windows)** in the renderer tray menu. In the registered app, choose **Capture → Hide border** and approve the Windows prompt if you want to hide it. Windows or another capture session may still require the border.
- **Startup and clipboard.** Starting Qxndelle at sign-in launches the preview. You control recording separately. Optional clipboard copying can replace your clipboard contents with a new capture.

[Full usage and removal guide](README.txt) · [Build from source](BUILD.md) · [Changelog](CHANGELOG.md) · [License](LICENSE.txt)

Free to use and source-viewable under the included license. Redistribution requires permission from the rights holder. Third-party artwork and libraries retain their own rights. This independent project is unaffiliated with NVIDIA or Microsoft.
