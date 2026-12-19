# Build Qxndelle Desktop v2.8.1

This project has two native x64 Windows executables:

- `engine/`: the existing C / Direct3D 11 renderer and optional clipboard watcher.
- `panel/`: a Rust Win32/GDI control panel with a native animated splash and tray icon.

## Windows build

Install a 64-bit MinGW-w64 GCC/windres toolchain and Rust using Rustup. Add both to PATH. From a command prompt in this source directory:

```bat
rustup target add x86_64-pc-windows-gnu
build.bat
```

The two EXEs are placed together under `dist/`. The Rust dependencies are locked in `panel/Cargo.lock`. MinGW-w64 and Rust are build-time dependencies only; users do not need them installed. The original Hello Kitty icon is embedded in both binaries. Build with a Windows x64 compiler; do not mix 32-bit and 64-bit tools.

## Renderer bridge

The panel queries a versioned, registered Windows message with integer-only commands. It can start/stop the renderer, restore preview, enter click-through, and invoke the existing startup/clipboard toggles and Gaming Priority. No command starts or stops NVIDIA recording. The older engine versions do not support the bridge; exit them before launching the new build.

## Previous release validation (2.7.5)

- Built C engine with MinGW GCC 14.2; built Rust panel with Rust stable 1.100.1 for x86_64-pc-windows-gnu.
- All ten capture filename tests, seventeen capture-region/patch tests, ten adaptive-priority tests, nine region-set checks and 20,000 randomized coverage/transfer cases passed. Ten detection warm-up checks and 239 presentation steps passed. Eighteen pause policy checks and twenty discovery-rule and manifest checks passed. 17,520 bounded easing samples passed. Ten GPU-direct fallback/size checks passed.
- The swap chain supports 1080p, 1440p and 2160p at a 60 Hz target. test_looks.c checks grade ranges, constant buffer layout and aspect ratios. The HLSL is compiled at Windows runtime and has not been GPU tested.
- Inspected both PE executables and resource metadata. Both are unsigned.
- No Windows runtime or NVIDIA integration test was possible in the Linux build environment. Verify both capture modes during gameplay, startup/preview mode, tray hide and reopen, clipboard and ShadowPlay recording before publishing.

## DXGI/D3D11 upload guidance

- https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgioutputduplication-releaseframe
- https://learn.microsoft.com/en-us/windows/win32/api/d3d11_1/nf-d3d11_1-id3d11devicecontext1-updatesubresource1
- https://learn.microsoft.com/en-us/windows/win32/api/d3d11_1/ne-d3d11_1-d3d11_copy_flags
- https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/ns-dxgi1_2-dxgi_outdupl_desc
- https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgioutputduplication-mapdesktopsurface

## Detection compatibility
Bridge command 7 requests the normal visible warm-up; command 8 returns
a capability marker for the matching panel. The previous status layout
and message identifier are unchanged. The renderer does not query any
private NVIDIA detection interfaces. Shader compatibility is a local
user preference, not an NVIDIA profile modification.

## Auto-pause
GameWatch.c is a local Toolhelp process-name watcher. GameDiscovery.c
checks foreground process paths against bounded local Steam/Epic manifests and
retains synchronization handles for discovered games until they exit.
DiscoveryRules.h is tested portably by test_game_discovery.c.
Toast.c creates a single transient native GDI popup on the renderer UI thread.
ToastMotion.h supplies a 220ms integer ease-out entrance; the motion timer
is stopped at the end of the animation. No additional GPU draw loop is used.
The purple-only path never sends NIF_INFO tray balloons. A failed animated
popup retries as a static purple card, with a primary-display fallback.
Bridge command 14 toggles notifications; extra bits 8 and 9 advertise
notification capability and enabled state, without changing old status bits.
The Win32 watcher worker sends only
integer observations to the renderer. PausePolicy.h is platform-independent
and tested with test_pause_policy.c. Bridge commands 10 and 11 toggle pause
and automatic pause; 12 and 13 edit/reload the list. Extended state is in
the high 32 bits of the existing x64 status reply. Old lower status bits
are unchanged. Distribute auto-pause-games.txt with the two EXEs.

## Optional Windows GPU-direct backend
WinCapture.c uses public Windows.Graphics.Capture interop, a frame pool on the
renderer D3D11 device, and a bounded newest-frame GPU copy. It requires WGC,
monitor interop and cursor-capture support; the original DXGI/GDI paths are
retained as fallback. It closes the frame pool/session and restores the
context's previous multithread protection when stopped. BorderAccess.inc handles Windows permission. No
recording encoder is implemented by this module. The runtimeobject library is
linked to access WinRT.
- https://learn.microsoft.com/windows/win32/api/windows.graphics.capture.interop/nf-windows-graphics-capture-interop-igraphicscaptureiteminterop-createformonitor
- https://learn.microsoft.com/en-us/uwp/api/windows.graphics.capture.direct3d11captureframepool.createfreethreaded

## Windows 11 border control
build.bat copies packaging/ alongside both release executables.
Use Register.cmd to register the loose layout on a developer PC. Launch
from Start. Test approval, denial, restoration and subsequent startup.
Simulate the permission results on Linux with
`gcc -DBORDER_TEST -std=c11 -Wall -Wextra -Werror tests/test_border.c -o /tmp/bordercheck && /tmp/bordercheck`.
This simulation does not validate Windows package deployment or driver behavior.
## 2.7.6 release review

The renderer owns the WGC session and the package identity. The Rust panel
sends commands and reads status. A saved request and a confirmed session
property now have separate UI states. Cancellation, denial or a rejected
property does not select a different backend. A real WGC error retains the
original recovery path with a persistent panel and tray warning. The
first-frame timeout is deferred while consent is pending. Other applications
capturing the same monitor may still require the Windows indicator.

### Performance review

- WGC uses two free-threaded pool buffers on the renderer device. Each tick
  takes the latest available frame, validates it and copies it into a retained
  GPU texture. An Intel-driven output can still incur an OS/driver transfer.
- The exact-size, ungraded fast path copies the retained image to the swap
  chain. Scaling, letterboxing and grading use a shader. At 1920 x 1080 BGRA8
  each full texture holds 8,294,400 bytes. Two full copies per fresh frame at
  60 Hz represent about 995 MB/s of logical payload, excluding driver work,
  reads and presentation. This is arithmetic, not measured bandwidth.
  The retained image permits repeat presentation when no new frame arrives.
- Cross-adapter DXGI can use system memory or staged readback and upload.
  GDI uses a CPU bitmap. Verify the backend before comparing performance.
- Presentation continues at the configured 60 Hz target when ShadowPlay is
  idle. The loop waits on a timer and messages. Pause releases GPU resources.
  Game detection checks every two seconds when enabled. The visible panel
  refreshes once per second and normally exits when hidden. The consent
  timer runs only for an outstanding request. Roblox remains excluded from
  auto-pause in the supplied list. No FPS, resolution or scheduling changes.

### Build and checks

Built on Windows x64 with GCC 16.2 (w64devkit 2.12.1), Rust 1.100.1 GNU
and the locked crates. This GCC folds unwind support into libgcc.a. In
the local build toolchain only, libgcc_eh.a was a GNU ld script containing
INPUT(-lgcc). Normal MinGW toolchains providing libgcc_eh need no alias.
All 13 engine test programs and the simulated border test passed. The
Windows Appx manifest reader accepted the manifest. A separate local probe
created the NVIDIA D3D11 device, frame pool and monitor session, queried
IGraphicsCaptureSession3 and obtained the access factory without calling
StartCapture or requesting permission. The two release executables are unsigned.

### Live acceptance checks still required

1. Register the extracted layout using Register.cmd and open from Start.
   Verify GPU direct (Windows), then grant permission. Check the actual
   monitor border with other capture sessions closed. Test restore and denial.
2. Pause and resume, change monitors and sign out and back in with startup
   enabled. Confirm restored settings and active preview unless auto-paused.
3. Record a short user-controlled Roblox clip. Compare 1080p60 output,
   frame pacing and CPU/GPU load with the previous build in the same scene.
   No live ShadowPlay, sign-in or performance result is implied by these tests.

[Microsoft capture border requirements](https://learn.microsoft.com/en-us/uwp/api/windows.graphics.capture.graphicscapturesession.isborderrequired)

## 2.7.7 detection change

Registered dual-display launches now use the foreground warm-up, including
activation via the registered Run entry. During warm-up the destination
window spans the monitor, independent of the D3D output buffer. This also
applies to manual Detect NVIDIA. The existing focus and presentation checks
and 15-second timeout remain. Single-display startup is unchanged.

All 14 test programs and the Windows manifest reader passed. During a live
registered launch on the RTX 3050 Laptop GPU with a 1920 x 1200 destination,
the NVIDIA CaptureCore log reported a game slot with a 1920 x 1080 surface.
The user confirmed recognition after returning to clipped mode. No reboot,
encoded frame-rate or performance benchmark was performed.

## 2.7.8 sign-in launch

Register.cmd creates a limited, interactive, SID-specific Task Scheduler
logon task with no configured delay or battery restriction. SignIn.inc
reads it once on registered startup, then changes and verifies its enabled
state on explicit toggle. The original Run value is retired when the task
is found. Unregister.cmd removes the task. Existing portable launches use
the Run path. Use the Qxndelle toggle to change the registered setting.

The native query, disable and re-enable checks passed, as did the 14
existing test programs and Windows manifest parsing. An on-demand task run
launched one registered renderer in the same clock second as the trigger.
Task Scheduler reported Explorer exit code 1 despite observed activation.
No actual reboot was performed. NVIDIA recognized the 1920 x 1080 session
after a manual Detect NVIDIA action with preview focus. If detection is
missed when the overlay starts later, select Detect NVIDIA and click the
preview for four seconds. This release adds no recording automation.

## 2.8.0 launcher panel

The Rust panel retains the existing command and status protocol. The
background in panel/src/night.bgr is an embedded top-down 1080 x 620
BGR24 raster derived from the supplied night.png master. All controls
are native Win32 GDI. No external fonts, browser or wallpaper process
are required. The settings transition timer ends after 220 ms.
For UI checks run cargo test --locked --target x86_64-pc-windows-gnu
in panel. The test paints four 1080 x 620 BGRA buffers into page0.bgra
through page3.bgra using a simulated active renderer and verifies center
hit targets and bounds. These generated buffers are not release assets.

## 2.8.1 window entrance

The dashboard replaces the earlier splash. The window uses temporary
layered opacity and a centered 91 to 100 percent zoom for 460 ms.
The timer ends and normal window styles return at full opacity.
Disabling Windows animation effects skips the transition. The renderer
and the sign-in task are independent of this effect.
The panel tests now render three pages and verify the easing function.
