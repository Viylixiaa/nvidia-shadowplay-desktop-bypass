# qxndelle desktop

**Record your Windows desktop with NVIDIA ShadowPlay on hybrid-graphics laptops.**

qxndelle desktop mirrors the selected monitor into a NVIDIA-preferred Direct3D 11 preview. It is designed as a workaround for laptops where the desktop is connected to the integrated GPU and NVIDIA desktop capture is unavailable. The app does not encode or save videos; NVIDIA's own recording features handle that.

## Download

Get the Windows x64 executable from the [latest release](../../releases/latest).

- Windows 10/11, an NVIDIA GPU and current compatible drivers
- NVIDIA App or GeForce Experience with its overlay enabled
- Two monitors in **Extend** mode recommended
- No OBS, browser, installation or administrator privileges needed

> This is an independent utility, not affiliated with NVIDIA, Microsoft, or Roblox. ShadowPlay capture compatibility varies by system and driver. The original user confirmed the earlier build worked on their hybrid laptop; the v1.8 startup build has been compiled but not tested on physical NVIDIA hardware.

## How to use

1. Place `qxndelle desktop.exe` in a permanent folder and open it.
2. The preview appears on your second monitor, then enters nearly invisible click-through mode after a short successful rendering warm-up.
3. Start and stop recording yourself with the NVIDIA overlay (normally Alt+F9).
4. Restore the preview with **Ctrl+Alt+F12** or double-click the tray icon. If the overlay does not detect the background window, restore the preview and start recording from there.
5. Check a short recording before relying on it. If necessary, try the full-window click-through or compatible capture mode from the system tray.

### Launch at sign-in

Right-click the tray icon and enable **Start with Windows**. Future sign-ins launch quietly in click-through mode when two displays are available, or parked mode when only one is available. Startup never starts NVIDIA recording. The same tray option removes the entry; disable it before moving or deleting the EXE. Windows can also disable startup apps through Settings or Task Manager. If Windows has disabled this startup app, re-enable it there.

### Recommended NVIDIA capture settings

| Setting | Recommended |
| --- | --- |
| Resolution | 1920 × 1080 (1080p) |
| Frame rate | 60 FPS |
| Codec | H.264 |
| Bitrate | Around 50 Mbps, or High quality |

The app targets a fixed 1080p60 output, with GPU desktop duplication where supported and compatible GDI fallback. The extra mirrored pointer is disabled by default to avoid duplicate cursors. Disable Instant Replay if you don't use it, and test recording while gaming.

Actual video FPS, quality, resolution, encoder and recognition are controlled by NVIDIA. A slower desktop source or overloaded GPU may repeat/drop frames; 60 FPS is a target, not a guarantee. See [the detailed manual](README.txt) for capture modes and hotkeys.

## Privacy and Windows trust

- No networking, built-in video encoder, keystroke logging, input emulation, or NVIDIA process injection.
- No automatic recording. Exit from the tray to stop mirroring.
- Optional current-user startup only when explicitly enabled in the tray.
- The executable is **unsigned**. Windows may display Unknown publisher. The version-resource company name is `viylixia.lol`, not a verified signing identity.

Review the source, verify the release hash, and scan the downloaded EXE. Never disable security software. If incorrectly detected, the publisher can [submit the file to Microsoft for analysis](https://www.microsoft.com/en-us/wdsi/filesubmission).

Check the SHA-256 against the release's `SHA256SUMS.txt`:

```powershell
Get-FileHash ".\qxndelle desktop.exe" -Algorithm SHA256
```

## Building locally

Install a 64-bit MinGW-w64 GCC and windres toolchain and add it to PATH. From a Windows command prompt inside this repository, run:

```bat
build.bat
```

The build produces `qxndelle desktop.exe`. No additional application runtimes or downloaded build dependencies are required beyond the compiler and Windows SDK-compatible headers/libs supplied with MinGW-w64.

## Licence

Free to use, source-available, redistribution rights reserved. Read [LICENSE.txt](LICENSE.txt) for terms. This is **not** MIT-licensed or open source. Share the official release link rather than rehosting the EXE or source. Third-party artwork and trademarks remain subject to their own rights.
