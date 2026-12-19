Qxndelle Desktop 2.8.1 | Windows 11 x64

The panel fades and zooms into view over 460 ms. Windows animation
preferences are respected. This does not animate the capture surface.

The native control panel
Home shows the live renderer state, source backend and output target.
Select Detect NVIDIA to warm up ShadowPlay. The adjacent buttons show
the preview or pause capture. Capture holds click-through mode, color
presets, F3 replay, border permission and adaptive priority. Videos opens
the Windows Videos folder. Settings holds sign-in, auto-pause, clipboard,
notifications and Stop renderer. Advanced controls remain in the tray.
Use Tab and Enter to navigate, or Escape to hide the panel.

Start with Windows in 2.7.8
Register.cmd sets up a per-user Windows Task Scheduler logon trigger
with no added delay. It runs with normal permissions on battery or AC.
Use Start with Windows in the menu or tray to enable or disable it.
If the task is unavailable, the original Run entry is used. Portable
launches use the original startup method. Avoid mixing installations.
The desktop and GPU drivers must be available before preview can begin.

Detection update for 2.7.7
On registered launches, including sign-in, a two-monitor setup briefly
shows the preview across the entire destination display. If needed, click
the preview and keep focus for four seconds. The warm-up ends within
15 seconds and returns to your saved mode. A different display aspect
ratio may stretch the temporary preview. The recording surface retains
your selected resolution. Use Detect NVIDIA to repeat the warm-up.

1. Finish recording and exit the old Qxndelle renderer from the tray.
   Extract the full ZIP to a permanent folder. Keep the two EXEs together.
2. For the Windows permission prompt use Register.cmd. It registers
   the unsigned developer package for this account and opens it. Windows
   requires Developer Mode for loose registration. The script does not
   enable Developer Mode, change certificates or grant capture consent.
   If you prefer to stay portable, open qxndelle menu.exe. Windows may
   refuse the borderless permission without registration.
3. For registered use, launch Qxndelle Desktop from Start on later runs.
   The registered app opens its menu and restores your preview mode.
   Use Detect NVIDIA manually if needed. Avoid mixing old and new copies.
4. Right-click the renderer tray icon and select GPU-direct capture
   (Windows, experimental) if it is not already active. Resume if paused.
   Check the menu shows GPU direct (Windows). Re-enable HDR to SDR
   separately if you previously turned it off and use an HDR display.
5. Click Hide border in Capture or on the tray. Allow the Windows
   prompt if offered. The button changes to Restore yellow border after
   permission and session confirmation. The choice is saved per account.
   This control never switches to DXGI or GDI or changes your HDR setting.
   Windows controls the actual border. Other capture apps may require it.
   If a saved choice fails, click Retry borderless permission. To clear
   the saved choice without retrying, pause and click Clear saved preference.
   Check Windows privacy settings for screenshot borders if available.

If Windows declines, keep using GPU-direct with its indicator. The
existing capture fallback can still switch methods if capture itself
fails. Verify the backend label, then test a short ShadowPlay clip.
A desktop application with full trust runs in the current user context.
Registration keeps the existing per-user registry settings shared with
the portable build. Turn off Start with Windows and exit Qxndelle before
running Unregister.cmd to remove the registration. Do this before moving
the folder. For registered startup, launch once via Start and check
Start with Windows. Windows may delay startup.

Settings save as you change them under your Windows account. Choose
your preview mode and F6/F7 displays if upgrading from before 2.7.4. Preview and Restore preview select the visible mode.
Select Click-through to hide the preview after the sign-in warm-up.
Single-display setups use background mode when click-through is unavailable.
Display choices use Windows device names. Check the source if Windows
renumbers displays or a monitor is unplugged.

Quick check
1. Select the desired resolution, filter and capture method.
2. Select your preferred preview mode last. Finish any recordings.
3. Sign out and back in. Check the menu and the checked tray items.
   The same settings load if you exit the renderer and reopen the app.
   Manual pause resets on launch. Game auto-pause still follows its switch.
   NVIDIA recording and Instant Replay stay under your control.

At Windows sign-in the preview starts active, the menu opens and then
hides to the tray. Windows controls launch timing. If it does not open,
check Startup apps in Task Manager and the Start with Windows setting.
Game auto-pause is still independent. Disable Auto-pause if you also want
the preview running while a detected game is open.

The preview requests a one-frame render queue. It keeps the 60 FPS target
and your saved resolution (1080p by default). This change needs testing
on your displays. It does not change Windows refresh rate or NVIDIA settings.
Ctrl+Alt+F8 pauses or resumes capture if available. The tray displays the
shortcut when registered. Finish a clip before pausing. Recording remains
manual. Try Detect NVIDIA if ShadowPlay misses the background preview.

F3 HIGHLIGHT
Enable Instant Replay in the NVIDIA overlay (Alt+Z). Check the overlay's
keyboard shortcuts for Save Instant Replay. In the renderer tray choose
F3 highlight and select the matching shortcut (Alt+F10 by default or
Alt+Shift+F10). Choose Off to give the global F3 key back to other apps.
If another app owns F3, release it or use NVIDIA's shortcut directly.
You can also turn the bridge off and assign F3 in NVIDIA if supported.
Tap and release F3 without any modifiers. Keep the game focused.
The relay waits for release for up to two seconds. It sends the chosen keystrokes to Windows even while the renderer is
paused. The foreground app can receive them if the overlay ignores them.
The purple shortcut notice confirms sending only. Verify NVIDIA saved
the clip. This requires Instant Replay, and does not enable automatic
game-event Highlights. NVIDIA controls clip length and save location.

GAME FILTERS
Select Game filters in qxndelle. The NVIDIA tab has its own separate list.
Use Black and white for a visible test, then try Balanced. Adjust colors gives six independent offsets, each
with 11 positions. Choosing another look resets all offsets. Original SDR
with default adjustments and SDR input restores the fastest eligible copy
path. Looks affect the qxndelle preview and clips NVIDIA captures from it.
They do not change the game or apply to NVIDIA recording the game directly.
If auto-pause stops the preview, choose Resume anyway to use its filters.

INPUT COLOR RANGE
SDR is the default. HDR look is a creative SDR preset. For a Windows HDR
source, choose HDR to SDR to capture floating-point scRGB through Windows
Graphics Capture and compress highlights into SDR. Windows may show a
border. This does not create HDR10 video. A failed HDR capture restores
SDR. Switching back to SDR can leave Windows capture selected. Use
Automatic GPU capture (DXGI) to return to the original input backend.

RECORDING RESOLUTION
Finish your clip before changing sizes. Choose 1080p (default), 1440p
(2K / QHD) or 4K UHD. Set NVIDIA to In-game/native or match its resolution
and select 60 FPS. Test a short clip and check the file properties.
Upscaling does not add detail. Higher settings and active filters cost
GPU time. Use 1080p60 for the lowest overhead on a 1080p source.
Settings persist for this Windows user. No GPU runtime test was possible.

NOTIFICATION MONITOR
Right-click the qxndelle desktop tray icon and open Notification monitor.
Choose a display or Follow active window (default). The menu marks the
main screen and shows resolution. Selection persists by Windows display
device name. If disconnected, the main monitor is used until that device
returns. Windows may renumber devices after cabling changes. Switching
notification displays does not change capture, preview or NVIDIA popups.

HOW TO OPEN
1. Exit any currently running qxndelle desktop renderer
   from its notification-area icon.
2. Extract this entire ZIP as described above.
3. Open the registered app from Start or run the portable menu. Keep both EXEs and
   auto-pause-games.txt in the same folder.
4. The animated opening leads to the black-and-pink control panel. It
   starts the companion renderer. On manual portable launch with two extended displays, it shows
   the real Direct3D preview for a short detection warm-up, then returns
   to the saved preview mode. The menu hides after about eight seconds if you do
   not interact with it. When the renderer has a working
   tray icon, the panel process fully exits to free its RAM.
5. Right-click the qxndelle desktop renderer tray icon and choose
   Open control panel to reopen it. The separate panel tray is retained
   only if the renderer tray is unavailable. Running qxndelle desktop.exe normally
   opens the panel after the original preview has warmed up.
6. Start and stop NVIDIA recording yourself (Alt+Z / Alt+F9). If NVIDIA
   does not see the quiet background renderer, choose Restore preview,
   activate the preview, and use NVIDIA's overlay. Ctrl+Alt+F12 toggles
   its click-through mode when registered.

CONTROLS
- Pause / Resume: release or recreate the capture renderer. If a detected
  game is running, Resume overrides automatic pause until the games close.
- Auto-pause: toggles the local game-process watcher (ON by default).
  The tray also has Edit auto-pause games and Reload auto-pause games.
- Purple notifications: toggle the custom qxndelle popups from the renderer
  tray. Test purple notification displays an example without starting a recording.
- Restore preview / Start renderer: open the capture window or start the
  renderer when it is off.
- Detect NVIDIA: show a normal Direct3D preview for a bounded warm-up
  and then return to the saved preview mode. If focus was not granted, click the
  preview once. This does not start recording or prove recognition.
- Shader compatibility (renderer tray): optional fallback to a genuine
  shader draw on every frame; default OFF to minimize GPU load.
- Enter click-through: requests the original background capture mode.
- Adaptive Gaming Priority (ON by default): efficient copies and
  frame-pacing-aware scheduling. Turn it off for classic capture.
- Start with Windows: toggles the current user's sign-in entry.
  The renderer and dashboard open at sign-in.
- Copy recordings & screenshots: toggles the existing clipboard helper.
  Confirm the renderer's prompt when enabling. Watches the default Videos
  folder for new NVIDIA-style captures, replaces the clipboard after saving,
  and never uploads anything. Video files may require a manual attachment.
- Open Videos folder / View GitHub project.
- Stop renderer: confirm first; finish an active NVIDIA recording before
  stopping the renderer.
- Dash / X hide the dashboard and preserve the renderer. If the renderer
  tray is available, the dashboard process closes completely and can be
  opened again from the renderer tray. Otherwise its own tray remains;
  no refresh timers run while hidden.

GPU-DIRECT CAPTURE (2.7.5)
For hybrid/muxless laptops, try right-clicking the renderer tray icon and
selecting GPU-direct capture (Windows, experimental). Confirm the Windows
capture-border reminder. This starts Windows Graphics Capture for the
currently selected source monitor, requesting its frame pool on the same
NVIDIA Direct3D device as the ShadowPlay-compatible preview. A two-buffer
pool retains at most two frames; the renderer copies only the newest
available complete texture, at its existing 60Hz presentation rate.
No staging-buffer readback, CPU pixel upload, software encode or second
NVENC session is added. Windows/drivers may still transfer across adapters.
The optional Windows capture generation rate hint targets 60 FPS where
supported. NVIDIA continues handling recording/encoding; the selected render target uses a 60 FPS clock.
If the new backend cannot start, lacks cursor-off support, receives an
incompatible texture, fails, or does not produce a first frame within
3.5 seconds (excluding pending consent), qxndelle automatically reverts to DXGI/GDI. The actual
backend is shown in the title, tray and Rust menu. Windows may display
a capture indicator. Use Hide yellow border to request permission. Select
Automatic GPU capture (DXGI) to return to the original method anytime.
The Windows GPU-direct mode is opt-in and saved after selection. Failed
initialization falls back for this session and retries at next launch. Finish a clip before switching
methods, then test a short recording. Lower overhead is hardware/driver
dependent and cannot be guaranteed; actual recording smoothness depends
on NVIDIA, the game and available GPU resources.

AUTOMATIC GAME PAUSE (2.7.5)
Automatic pause is enabled by default and remembered in the existing
current-user settings. A below-normal-priority worker checks exact
executable names in the current Windows session every two seconds. It also
checks the active game-sized window for Steam/Epic install metadata and
tracks recognized processes until they exit, including when you Alt-Tab.
Steam discovery supports custom libraries with appmanifest files; Epic
uses local .item manifests. The watcher limits scans and retries. Standalone
games still use the optional name list. No fullscreen-only guesswork.
It does not inject into processes, read game memory, inspect NVIDIA
private APIs, upload anything, or try to control game recording.

- If a detected game starts, stop the capture loop, hide the renderer
  window, release desktop duplication, capture textures, D3D11 devices,
  shader resources and the DXGI swap chain. Cancel the frame timer.
  The tray, settings, menu bridge and optional clipboard watcher stay
  available. Driver-managed memory/power state is not guaranteed.
- If a named game is already running on startup, skip initializing D3D.
  Newly discovered Steam/Epic games pause capture once their window is active.
- After all detected games close, require two successful empty scans and
  rebuild the renderer in the saved preview mode. No
  foreground NVIDIA warm-up is forced; Detect NVIDIA remains available.
- Pause in the menu or tray manually pauses until you click Resume.
  Resume while a detected game is running overrides automatic pausing until
  all detected games close. Ctrl+Alt+F12 also resumes while paused, if registered.
  Turning off Auto-pause releases the automatic pause but not a manual one.
- The optional auto-pause-games.txt contains common candidate executables.
  Prefix a filename with ! to exclude it from both the manual list and
  automatic discovery. Roblox is excluded by default because direct
  ShadowPlay game capture may not work. Remove the ! and optionally add
  a positive entry only if direct NVIDIA recording works on your PC.
  Edit the list from the tray, save, then Reload auto-pause games.
  Generic launchers and javaw.exe are intentionally not listed.
- Game discovery does not verify ShadowPlay support. If a game is detected
  but NVIDIA cannot capture it, choose Resume anyway or add an exclusion.
- Failed scans preserve the previous game state; a failed D3D resume leaves
  the app paused and retryable. No device or capture resources are allocated
  during normal pause. The tiny worker and optional clipboard helper remain.

IMPORTANT: finish desktop recordings before manually pausing or opening
a detected game if you need the current clip. Releasing the desktop render
surface may interrupt an active ShadowPlay recording. qxndelle does not
inspect or control NVIDIA recording state; start/stop game recording
yourself. It does not automatically transfer active recordings between
applications. Disable Auto-pause for continued desktop recording while
launching a detected game. No Windows/NVIDIA runtime test was possible.

PURPLE NOTIFICATIONS (2.7.5)
A 356 x 88 DIP dark horizontal overlay with an inset purple accent,
a larger qxndelle icon and one short message appears near the top
right of the selected monitor with a 220ms slide/fade entrance, followed by
four seconds on screen. It respects the Windows reduced-animation setting.
It does not activate or
take keyboard focus. The popup reports desktop pause/resume, preview
warm-up, clipboard copy success and relevant errors. It reports actual
qxndelle events, not NVIDIA recording state. Enable clipboard copying
to receive saved-video/screenshot copy notifications. The renderer tray
has a remembered Purple notifications switch and Test purple notification.
The Rust control panel also has a Notifications: ON/OFF button. Switching
it off closes any visible popup and never disables clipboard copying.
Notifications default to on for new users and remember the previous
purple-only setting. Turning purple notifications off now
mutes popups instead of using Windows balloons. The test option enables
notifications if needed. If animation fails, the same card retries without
animation, then tries the primary display if needed. No Windows toast fallback.
No browser UI, additional process, persistent popup animation, or new
GPU rendering loop is used. Exclusive fullscreen may obscure the popup.

NVIDIA COMPATIBILITY (2.3.0, retained)
The renderer already explicitly creates a real NVIDIA Direct3D 11 hardware
device, a selectable-resolution DXGI swap chain, real vertex/pixel shaders and 60Hz
Present calls. The NvOptimusEnablement export remains in the renderer.
NVIDIA's own overlay handles graphics apps as well as games; no publicly
documented DLL/API was identified that registers arbitrary applications
as ShadowPlay games. No fake game profile, DLL injection, private driver
functions, game process hooks, anti-cheat changes or private recording APIs.
The menu is a native Rust GUI, not the Direct3D recording target.

- Interactive launches with two extended displays now show the normal,
  visible game-style shader renderer, including when started by the menu.
- Detection warm-up waits for at least 120 successful foreground
  presentations and four seconds of healthy focused rendering, up to 15
  seconds total; it then returns to the saved preview mode. It never repeatedly
  steals focus, recreates the swap chain or claims NVIDIA recognition.
- The tray and dashboard expose Detect NVIDIA so users can rerun warm-up.
  At sign-in the renderer restores your preview mode and opens the menu.
- Optional Shader compatibility in the renderer tray keeps the shader
  draw path even in background mode. It is off by default and may use
  more GPU than the fast copy path; the other lean optimizations remain.
- NVIDIA still determines capture recognition, frame rate and quality.

If the overlay does not detect it:
1. Ensure NVIDIA App's in-game overlay is enabled.
2. In NVIDIA App > Graphics > three-dot menu > Add a program, select
   qxndelle desktop.exe (not qxndelle menu.exe). This adds the application
   to NVIDIA graphics settings; it does not guarantee recording support.
3. Choose Detect NVIDIA, click the preview if necessary, then test
   Alt+Z/Alt+F9. If needed, use Restore preview for a manual test without
   automatic hiding.
4. If only the normal preview is detectable, try Shader compatibility
   (optional) or full-window click-through from the renderer tray.
   Switch the fallback off if it adds GPU load or does not help.
5. Keep the 1080p60 NVIDIA capture settings and check a short saved clip.
   On one display, automatic visible warm-up is not used to avoid
   recursive capture; two extended displays are recommended.

References:
https://www.nvidia.com/en-au/geforce/news/nvidia-app-download-and-features/
https://forums.developer.nvidia.com/t/how-to-prevent-in-game-overlay-for-my-glfw-opengl-application/276247

LEAN GAMEPLAY (2.2.0, retained)
- When a working renderer tray is confirmed, close the Rust panel process
  on hide, minimize or auto-hide. The renderer stays running and opens
  the panel on demand. This removes the panel's idle CPU and RAM footprint.
- Load the system shader compiler only at startup and release it after
  shader creation. The filter pass runs on the GPU.
- Track up to four separated dirty/move regions, merging cheap neighbors.
  Copy only their updated pixels instead of the large bounding rectangle.
  Fragmented metadata collapses to a safe bounding region; extensive
  changes use the full-frame path. Full motion may still require full copies.
- If DXGI reports the source desktop is already in system memory, map it
  directly and skip the two staging allocations, GPU readback copy, and
  explicit copy flush. At 1920x1080 this avoids two 7.91 MiB nominal
  staging textures (actual allocation varies with driver and row pitch).
  The usual two-slot asynchronous path remains on other drivers.
  If direct access fails or draw work is repeatedly too slow, fall back
  to the existing staging path; never reduce the capture rate or swap size.
- Coalesce clipboard stability checks at 500ms during bursts of file
  notifications without discarding changes or changing the quiet rule.
  Clipboard completion may be delayed by up to one check interval.
- The 1920x1080, 60 FPS target, source sampling, NVIDIA encoder settings,
  adaptive governor and all user controls are retained.

There is no guaranteed performance gain on all laptops: system-memory
mapping is hardware/driver-dependent and full-motion gameplay can still
need full frame transfers. Benchmark recording and game FPS on Windows.
Do not reduce resolution, bitrate or encoder settings to test this build.

LOWER OVERHEAD (2.1.2, retained)
- Keep the acquired DXGI frame until the next acquisition, including while
  readback slots are busy. This follows Microsoft's ReleaseFrame guidance
  to avoid repeated overlapping desktop-surface copies between captures.
- Full texture uploads can use the optional D3D11.1 discard flag. The
  driver may reuse or rename overwritten storage without preserving its
  old pixels. Partial updates never discard existing pixels; older
  interfaces and Classic mode use the original D3D11 upload.
- When a newer completed readback covers every pixel of an older pending
  patch, upload the newer patch alone. Otherwise maintain patch ordering.
- Avoid redundant shader-resource unbinding on the GPU copy path.
- Keep the same source sampling, 1920x1080 swap chain, 60Hz render clock,
  adaptive governor, quality controls, clipboard and startup features.

The optimizations remove potential redundant work, not capture quality
or intentional frame rate. Real game and encoded FPS must be measured on
Windows. No GPU runtime benchmark is available here; Classic mode is
still an option if a driver behaves differently.

ADAPTIVE SMOOTHNESS (2.1.1, retained)
The rendering resolution, 60 FPS presentation deadline and original
ShadowPlay-compatible swap chain stay unchanged. No resolution, capture
rate, or NVIDIA encoder setting is reduced intentionally.

With Gaming Priority enabled:
- Use DXGI desktop update regions (including moved pixels), when available.
  Copy only the bounding region into the existing GPU texture or staging
  slot and upload only that region across GPUs. If metadata is unavailable
  or most of the desktop changed, copy the complete frame instead.
- Partial asynchronous updates are applied in sequence. A newer complete
  frame may supersede older patches. Busy GPU reads never block the render
  thread through Map; the existing asynchronous approach is preserved.
- After the original shader warm-up, an unfiltered matching SDR input in background
  mode uses a Direct3D copy in place of a fullscreen shader draw. The
  shader/letterbox and compatible GDI paths remain available.
- Start with the renderer's original CPU/GPU priority. Request
  BELOW_NORMAL_PRIORITY_CLASS and a modestly lower NVIDIA GPU context
  priority (-1) only after four healthy one-second background pacing
  windows. Restore original priority after two consecutive late/busy
  frames or four bad samples within one window; wait at least 12 seconds
  and require healthy pacing again before trying the lower priority.
  Normal preview uses the original priority. No Roblox, driver or global
  setting is modified.
- If the render thread is more than one-third of a frame late, rebase
  the next 60Hz deadline rather than compressing the following interval
  into a burst. Preserve fractional clock ticks for ordinary timer jitter.
- If the full-HD copy presentation fails, automatically try the original
  shader path for the rest of the session.
- The Rust panel repaints only when status changes and has no refresh
  timers while hidden.

This reduces unnecessary work, especially for partially changing desktop
frames. Full-motion gameplay can still require full-resolution transfers,
and recording has an unavoidable cost on hybrid-GPU laptops. Actual
unique-frame rate can fall or repeat frames under load; the governor sees
the renderer cadence and readback pressure, not ShadowPlay encoded FPS. If capture is
stuttery, black, or not recognized, switch Gaming Priority off in the
panel or renderer tray and restore the preview. The setting is remembered.
Compare the same Roblox scene and recording settings between modes.
No Windows/NVIDIA benchmark or actual GPU runtime test was possible.

RENDERING AND COMPATIBILITY
The capture renderer is the v1.9 C/Direct3D 11 path with a small local message
bridge and an optional menu launch. The menu is a native Rust/Win32 GUI,
not a browser or another recording app. Both EXEs are required for all
control-panel functions. The old v2.3.0, v2.2.0, v2.1.2, v2.1.1, v2.1.0 and v2.0 builds remain available separately.
The dashboard and renderer are separate processes so closing or hiding the
menu does not add another recording workload. The capture target defaults to
1920x1080 at 60 FPS; actual output, quality and FPS are controlled by NVIDIA.
Two extended displays are recommended. No actual Windows/NVIDIA runtime
testing or CPU/GPU benchmark was possible for this preview; test it yourself
before publishing. Windows 10/11 x64 required; both EXEs are unsigned.
A CompanyName resource is not a trusted signature. Do not disable Defender.

PRIVACY
No program network requests or automatic recording are made. GitHub opens
only when you click its button. The menu reads its own renderer status and
sends only predefined local control messages; the renderer sends the chosen replay shortcut when F3 is pressed. The startup and clipboard controls remain
under your control. Third-party notices are in licenses/.

GitHub: https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass
