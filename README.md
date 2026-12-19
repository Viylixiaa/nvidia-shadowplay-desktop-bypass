# NVIDIA ShadowPlay Desktop Bypass

**Qxndelle Desktop** helps you record a Windows desktop on hybrid-graphics laptops where the integrated GPU drives the display. It mirrors your chosen monitor into a Direct3D 11 preview on the NVIDIA GPU. You control recording and encoding through NVIDIA ShadowPlay.

[Download Qxndelle Desktop v2.8.1 for Windows x64](https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass/releases/download/v2.8.1/qxndelle-desktop-v2.8.1-direct.zip) · [Release notes and checksums](https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass/releases/tag/v2.8.1)

![Qxndelle Desktop control panel preview](docs/home.png)

## Getting started

Use Windows 11 x64 with an NVIDIA GPU and the NVIDIA overlay enabled. Two displays in Extend mode work best. Capture support varies by driver, system and application.

1. Finish any recording and exit the old renderer from the tray. Extract the **entire** Windows ZIP to a permanent folder. Keep both executables and the Assets folder together.
2. For portable use, open **qxndelle menu.exe**. For registered use, review and run **Register.cmd**, then launch Qxndelle Desktop from Start. This unsigned developer package requires Windows Developer Mode. Registration sets up a per-user sign-in task. You can turn it off under Settings.
3. Choose **Detect NVIDIA**. Click the preview on the second screen and keep it focused for at least four seconds. The preview returns to the saved mode after warm-up.
4. Open the NVIDIA overlay with **Alt+Z**. Use your configured NVIDIA shortcut to record. Check a short clip before relying on the setup.

## Capture and privacy

- For GPU-direct capture, select **GPU-direct capture (Windows)** in the renderer tray menu. In the registered app, choose **Capture → Hide border** and approve Windows consent if prompted. Windows or another capture session can still require the border.
- The app targets 60 FPS at 1080p, 1440p or 4K. Actual recording performance depends on NVIDIA and the available GPU resources.
- Start with Windows launches the preview at sign-in. Recording remains under your control. Optional clipboard copying can replace the current clipboard with a new capture.
- If the overlay misses the preview, repeat **Detect NVIDIA** after the overlay has loaded. See the [usage guide](README.txt) for pause rules, filters, shortcuts, capture fallbacks and removal instructions.

## Development

[Build instructions](BUILD.md) · [Changes](CHANGELOG.md) · [License](LICENSE.txt)

Free to use and source-viewable under the included license. Redistribution requires permission from the rights holder. Third-party artwork and libraries retain their own rights. This independent project is unaffiliated with NVIDIA or Microsoft.
