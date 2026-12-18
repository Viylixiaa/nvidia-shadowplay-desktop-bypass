qxndelle desktop 1.8.0 - Windows 10/11 x64
==================================================

START
1. Close any previously running versions of ScreenMirror.
2. Run qxndelle desktop.exe with two extended displays.
3. The normal Direct3D preview opens on the second display. After about 2.5
   seconds of successful focused rendering, the app automatically enters the
   recommended click-through mode.
4. Use the second monitor normally. Manually start/stop NVIDIA recording.
   Check a short saved test video before relying on this mode.
5. Restore the normal preview with Ctrl+Alt+F12 or by double-clicking the
   qxndelle desktop icon in the system tray (look in hidden icons if needed).

START WITH WINDOWS (1.8)
Move the EXE to a permanent folder. Open it, right-click the tray icon,
and enable Start with Windows. The standard current-user Windows Run entry
launches the EXE approximately three seconds after sign-in. It starts in
click-through mode on two displays (parked on one), without stealing focus.
It never starts NVIDIA recording. If ShadowPlay does not detect it, restore
the preview using Ctrl+Alt+F12, then start recording yourself.
Uncheck Start with Windows to remove its startup entry before moving or
deleting the EXE. You can also disable startup in Windows Settings or
Task Manager. Only one instance of version 1.8 can run per Windows session.

GAMING PERFORMANCE UPDATE (1.6)
The supplied pixel-art image is embedded as a multi-size transparent Windows
icon (16, 24, 32, 48, 64, 128 and 256 px). This is used in Explorer, the
preview window and the notification tray.

Automatic GPU capture (default) attempts DXGI Desktop Duplication on the GPU
physically connected to the captured monitor:
- Same adapter as the renderer: GPU-to-GPU desktop texture copy.
- Different adapter (Optimus/hybrid laptops): two asynchronous staging
  textures transfer the latest completed frame, without waiting on a busy
  GPU from the rendering thread. The app skips idle and pointer-only texture
  updates where possible, reusing the last image for presentation.
- If duplication is not supported, becomes inaccessible or cannot acquire
  its initial frame, it automatically switches to the compatible GDI path.
  An optional extra mirrored cursor also uses the GDI backend.

The NVIDIA render target is still fixed at 1920x1080. The tray tooltip shows
the current capture backend (GPU direct / GPU async / Compatible GDI).
Select Compatible capture manually if GPU duplication shows a black screen,
embedded duplicate pointer, stutter, or behaves worse with Roblox.
No second recording encoder, overlay injection, or background recording is
added. The app uses message-aware deadline pacing rather than a 1 ms polling
loop, and skips redundant full-frame clears for 16:9 desktop frames.

60 FPS LOCK (1.7)
The 30 FPS option and F5 frame-rate toggle have been removed. The renderer
always targets 60 FPS with a high-resolution waitable timer when Windows
supports it, fractional clock-tick pacing, and the previous GPU capture
optimization. A slow or unchanged desktop frame may be repeated: real 60
unique frames/second cannot be guaranteed during heavy game loads. NVIDIA
controls the encoded video FPS; select 60 FPS in the NVIDIA overlay.

Performance depends on the laptop, driver, GPU topology, desktop updates,
and Roblox workload. Actual CPU/GPU usage and capture quality have not been
benchmarked on Windows/NVIDIA hardware. There is no guaranteed performance
improvement on every machine. The original compatible backend is preserved.

RECOMMENDED NVIDIA VIDEO CAPTURE
Open Alt+Z > Settings > Video Capture. Use:
- Resolution: 1080p
- Frame rate: 60 FPS
- Codec: H.264 (broad editor compatibility)
- Bitrate: approximately 50 Mbps, or High quality if custom bitrate is
  unavailable
- Instant Replay off when not using it, to avoid background recording load
These are suggested settings, not changes made by this utility. NVIDIA
controls encoding, bitrate, quality, actual recorded FPS and output file.

1080P OUTPUT LOCK (1.5)
The Direct3D swap chain and render target are explicitly created at 1920x1080.
The app checks the actual back-buffer dimensions before rendering and never
resizes it to match the preview or source display. When the destination
display is 1920x1200 (as in the supplied clip), the physical borderless
preview is also 1920x1080. On smaller displays the preview window scales,
while the actual rendered frame remains 1920x1080. Other source aspect ratios
are aspect-fitted with black bars instead of distorted; a 1920x1080 source
fills the whole frame. The 1.4 native-resolution toggle is removed so the
output cannot accidentally change.

Set NVIDIA Video Capture resolution to 1080p (or In-game/native). The utility
always renders 1080p; NVIDIA controls the dimensions of the encoded file.
Make a short test and verify the MP4 dimensions in Windows file properties.

CURSOR FIX (1.4, retained)
The supplied clip showed two identical offset cursors. The app now leaves
its extra mirrored cursor off by default, allowing ShadowPlay to capture
its own pointer. The tray option and F10 still toggle the extra cursor if
needed. NVIDIA's own cursor compositing is driver-controlled.

CLICK-THROUGH MODE
The recommended click-through mode keeps the same full-size HWND and Direct3D
11 render buffer, but limits the Windows window region to an 8x8 pixel corner.
It also sets layered, transparent, and no-activate window styles, and uses
transparent hit testing / no mouse activation. The 8x8 corner is composited
at 1/255 opacity, so it is nearly imperceptible. The remainder of the monitor
is outside the window region rather than just hidden by opacity. ScreenMirror
does not intercept or emulate keyboard or mouse input.
A full-window click-through mode (no clipping) remains accessible from the
system tray as a fallback if NVIDIA does not like the small window region.

TRAY
- Restore preview: regular tested-in-principle rendering mode.
- Click-through (recommended): clipped, nearly invisible, no activation.
- Full-window click-through (fallback): retains the complete window region,
  strengthened click-through/no-activation flags, 1/255 opacity.
- Background: park most of the full-size window off-screen.
- Compact: 96x54 preview with the existing full-size render buffer.
- Fully off-screen: experimental completely off-screen mode.
- Exit qxndelle desktop: stops mirroring.

KEYS
Ctrl+Alt+F12 toggles click-through/normal globally if available.
F12 does the same while qxndelle desktop is focused.
F1 help; F6/F7 monitor selection; F10 extra cursor (off by default);
F11 normal fullscreen/windowed toggle; Esc restore/leave fullscreen/exit.
Alt+F4 exits. NVIDIA shortcuts remain your own controls and are untouched.
--manual disables the automatic mode transition if passed on command line.

LIMITATIONS
This version was compiled and inspected but cannot be tested with actual
Windows/NVIDIA hardware here. NVIDIA may not record a background, layered,
clipped, or occluded window. If the image is black/frozen/cropped, choose
Full-window click-through or Restore preview. If clicking is still blocked,
use Ctrl+Alt+F12 or the tray to restore the normal preview and exit. The
original normal preview renderer remains the same as the user's previously
successful ScreenMirror. ShadowPlay still decides which app is captured.
No guaranteed way to force its background recognition is provided.

SHARING AND WINDOWS TRUST
The Windows CompanyName version-resource metadata is now viylixia.lol.
This is the requested publisher branding, not an Authenticode identity.
Windows may still show Unknown publisher until the EXE is cryptographically
signed using a valid certificate from a trusted provider. The publisher shown
by Windows security is determined by the verified signer, not this field.
A domain name alone does not establish a verified signing identity.

The file includes a free-use/source-available licence in the tray. This
permits private use and viewing/building the source, not redistribution
without permission. Share links to the official releases. The licence is
separate from digital signing and excludes third-party rights.
No trusted code-signing certificate has been issued or used for this build.
Do not claim that Windows has verified the publisher or that the file has
passed an antivirus scan. For an incorrectly classified file, use Microsoft's
official software-developer submission page:
https://www.microsoft.com/en-us/wdsi/filesubmission
For a trusted publisher identity, follow Microsoft's official code signing
guidance and obtain a legitimate certificate via a verified publisher:
https://learn.microsoft.com/windows/apps/package-and-deploy/code-signing-options
Even code signing does not guarantee SmartScreen reputation or prevent all
security detections. Do not disable Defender or install an untrusted
self-signed certificate. Share the source for review and scan the final file.

PRIVACY
The utility is unsigned. No video file is written; NVIDIA handles recording
and saving. No network activity, driver modifications, process injection, keyboard
emulation, or monitoring of typed input. The optional Start with Windows
setting registers only the current user's logon startup, when explicitly
enabled; it can be removed from the tray.
Mirroring is only active while this app is open. Exit it when finished.
Source is included for review; build.bat uses a 64-bit MinGW-w64 compiler.
