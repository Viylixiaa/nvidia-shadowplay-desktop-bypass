#![windows_subsystem = "windows"]
// Native, dependency-light Rust control panel for the companion qxndelle renderer.
use std::{
    cell::RefCell,
    mem::{size_of, zeroed},
    path::PathBuf,
    process::Command,
    ptr::{null, null_mut},
    time::{Duration, Instant},
};
use windows_sys::Win32::{
    Foundation::*,
    Graphics::{
        Dwm::{DwmSetWindowAttribute, DWMWA_WINDOW_CORNER_PREFERENCE},
        Gdi::*,
    },
    System::{
        Com::{CoInitializeEx, CoTaskMemFree, CoUninitialize, COINIT_APARTMENTTHREADED},
        LibraryLoader::GetModuleHandleW,
        Threading::CreateMutexW,
    },
    UI::{
        HiDpi::GetDpiForSystem,
        Input::KeyboardAndMouse::*,
        Shell::{
            FOLDERID_Videos, SHGetKnownFolderPath, ShellExecuteW, Shell_NotifyIconW, NIF_ICON,
            NIF_MESSAGE, NIF_TIP, NIM_ADD, NIM_DELETE, NOTIFYICONDATAW,
        },
        WindowsAndMessaging::*,
    },
};

const WGC_FALLBACK: usize = 1 << 43;
const PORTABLE: usize = 1 << 42;
const BORDER_APPLIED: usize = 1 << 40;
const BORDER_CAP: usize = 1 << 41;
const BORDER_PENDING: usize = 1 << 39;
const BORDER_OPTION: usize = 1 << 38;
const STUDIO: usize = 1 << 29;
const PRESETS: [&str;10]=["Original SDR","Balanced","Vivid gameplay","Competitive - brighter shadows","High contrast","HDR look (SDR)","Warm cinematic","Cool tones","Soft pastel","Black and white"];
const W: i32 = 1080;
const H: i32 = 620;
const MSG_TRAY: u32 = WM_APP + 10;
const MSG_SHOW: u32 = WM_APP + 11;
const T_INTRO: usize = 1;
const T_STATUS: usize = 2;
const T_HIDE: usize = 3;
const MAGIC: usize = 0x51440000;
const PAUSE_CAP: usize = 1 << 16;
const PAUSED: usize = 1 << 17;
const AUTO_PAUSE: usize = 1 << 18;
const GAME_PRESENT: usize = 1 << 19;
const MANUAL_PAUSE: usize = 1 << 20;
const PAUSE_OVERRIDE: usize = 1 << 21;
const GAME_SCAN_ERROR: usize = 1 << 22;
const RESUME_FAILED: usize = 1 << 23;
const NOTIFICATION_CAP: usize = 1 << 24;
const NOTIFICATIONS_ON: usize = 1 << 25;
const WINDOWS_GPU_CAPTURE: usize = 1 << 26;
const BASE: u32 = rgb(12, 11, 16);
const WHITE: u32 = rgb(245, 239, 248);
const MUTED: u32 = rgb(170, 160, 177);
const PINK: u32 = rgb(249, 167, 208);
const GREEN: u32 = rgb(138, 220, 174);
const PANEL: u32 = rgb(24, 21, 31);
const EDGE: u32 = rgb(53, 44, 63);
const DARK_PINK: u32 = rgb(65, 36, 56);
const fn rgb(r: u32, g: u32, b: u32) -> u32 {
    r | g << 8 | b << 16
}
fn wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain(Some(0)).collect()
}
fn rect(x: i32, y: i32, w: i32, h: i32) -> RECT {
    RECT {
        left: x,
        top: y,
        right: x + w,
        bottom: y + h,
    }
}
fn inside(r: RECT, x: i32, y: i32) -> bool {
    x >= r.left && x < r.right && y >= r.top && y < r.bottom
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum Button {
    Home, Capture, Settings, Filters, Replay,
    Hide,
    Close,
    Preview,
    Detect,
    Ready,
    Pause,
    AutoPause,
    Notifications,
    Border,
    Startup,
    Clipboard,
    Gaming,
    Videos,
    GitHub,
    Stop,
}
#[derive(Clone, Copy, PartialEq, Eq)]
enum Engine {
    Offline,
    Legacy,
    Busy,
    Active(usize),
}
impl Engine {
    fn active(self) -> bool {
        matches!(self, Self::Active(_))
    }
    fn bit(self, flag: usize) -> bool {
        matches!(self,Self::Active(bits) if bits & flag != 0)
    }
}

struct App {
    hwnd: HWND,
    icon: HICON,
    control_msg: u32,
    taskbar_msg: u32,
    tray: bool,
    intro: Option<Entrance>,
    engine: Engine,
    launching: Option<Instant>,
    hover: Option<Button>,
    key_focus: Option<usize>,
    page:u8, slide:Option<Instant>,
    status: String,
}
unsafe fn state(hwnd: HWND) -> Option<&'static RefCell<App>> {
    let p = GetWindowLongPtrW(hwnd, GWLP_USERDATA) as *const RefCell<App>;
    p.as_ref()
}
unsafe fn engine_window() -> HWND {
    FindWindowW(wide("ScreenMirror_D3D11").as_ptr(), null())
}
unsafe fn read_engine(control: u32) -> Engine {
    let hwnd = engine_window();
    if hwnd.is_null() {
        return Engine::Offline;
    }
    let mut result = 0usize;
    if control == 0 {
        return Engine::Legacy;
    }
    if SendMessageTimeoutW(
        hwnd,
        control,
        0,
        0,
        SMTO_ABORTIFHUNG | SMTO_BLOCK,
        80,
        &mut result,
    ) == 0
    {
        return Engine::Busy;
    }
    if result & 0xffff0000 == MAGIC {
        Engine::Active((result & 0xffff) | ((result >> 32) << 16))
    } else {
        Engine::Legacy
    }
}
unsafe fn supports_detection(control: u32) -> bool {
    let hwnd=engine_window();
    if hwnd.is_null() || control==0 { return false; }
    let mut result=0usize;
    SendMessageTimeoutW(hwnd,control,8,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,80,&mut result)!=0 &&
        result==0x51440230
}
unsafe fn command_engine(app: &mut App, command: usize) -> bool {
    let hwnd = engine_window();
    if !app.engine.active() || hwnd.is_null() {
        app.status = "Start the renderer first.".into();
        return false;
    }
    if PostMessageW(hwnd, app.control_msg, command, 0) == 0 {
        app.status = "Could not reach the renderer.".into();
        false
    } else {
        true
    }
}
fn renderer_path() -> Option<PathBuf> {
    let exe = std::env::current_exe().ok()?;
    Some(exe.parent()?.join("qxndelle desktop.exe"))
}
unsafe fn launch_engine(app: &mut App, interactive: bool) {
    if !engine_window().is_null() {
        return;
    }
    let Some(path) = renderer_path() else {
        app.status = "Could not find the app folder.".into();
        return;
    };
    if !path.is_file() {
        app.status = "Keep the renderer EXE beside the menu.".into();
        return;
    }
    // Interactive launch starts the visible native graphics warm-up on
    // two displays. Windows logon startup still uses the quiet path.
    // Avoid relaunching the dashboard from the companion.
    let mut launch=Command::new(&path);
    if interactive {
        launch.arg("--detect").arg("--no-panel");
    } else {
        launch.arg("--startup");
    }
    match launch.current_dir(path.parent().unwrap()).spawn() {
        Ok(child) => {
            // Foreground permissions remain governed by Windows. Grant the
            // child only the ordinary one-time foreground permission that
            // a user-driven launch is eligible to grant.
            if interactive { AllowSetForegroundWindow(child.id()); }
            app.launching = Some(Instant::now());
            app.status = "Starting the desktop renderer…".into();
        }
        Err(err) => app.status = format!("Renderer could not start: {err}"),
    }
}
unsafe fn tray(app: &mut App, add: bool) {
    let mut nid: NOTIFYICONDATAW = zeroed();
    nid.cbSize = size_of::<NOTIFYICONDATAW>() as u32;
    nid.hWnd = app.hwnd;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    nid.uCallbackMessage = MSG_TRAY;
    nid.hIcon = app.icon;
    let tip = wide("qxndelle desktop • control panel");
    nid.szTip[..tip.len()].copy_from_slice(&tip);
    if add {
        app.tray = Shell_NotifyIconW(NIM_ADD, &nid) != 0;
    } else {
        Shell_NotifyIconW(NIM_DELETE, &nid);
        app.tray = false;
    }
}
unsafe fn hide_panel(app: &mut App) {
    // When the renderer has a working tray entry, it can reopen this
    // panel on demand. End the panel process instead of retaining a
    // second idle GUI, heaps, window and graphics resources in memory.
    if read_engine(app.control_msg).bit(16384) {
        DestroyWindow(app.hwnd);
        return;
    }
    // Older renderers, unavailable tray and offline startup keep the
    // normal panel tray fallback, so the controls are never stranded.
    if !app.tray {
        app.status = "Tray unavailable. Keep this panel open.".into();
        InvalidateRect(app.hwnd, null(), 0);
        return;
    }
    step_entrance(app,true);
    app.hover = None;
    app.key_focus = None;
    KillTimer(app.hwnd, T_INTRO);
    KillTimer(app.hwnd, T_HIDE);
    KillTimer(app.hwnd, T_STATUS);
    ShowWindow(app.hwnd, SW_HIDE);
}
unsafe fn refresh(app: &mut App) {
    let mut new = read_engine(app.control_msg);
    if app
        .launching
        .is_some_and(|t| t.elapsed() < Duration::from_secs(12))
        && !new.active()
    {
        new = Engine::Offline;
    }
    if new != app.engine {
        app.engine = new;
        if new.active() {
            app.launching = None;
            app.status = "Use Alt+Z / Alt+F9 to control NVIDIA recording.".into();
        } else if new == Engine::Legacy {
            app.launching = None;
            app.status = "Exit the old renderer from its tray, then start the current build.".into();
        } else if new == Engine::Busy {
            app.status = "Renderer is busy; waiting for a response.".into();
        } else {
            app.status = "Renderer is not running.".into();
        }
    }
    if app
        .launching
        .is_some_and(|t| t.elapsed() > Duration::from_secs(12))
    {
        app.launching = None;
        app.status = "Renderer did not become ready. Start it manually and check the tray.".into();
    }
}
unsafe fn show_panel(app: &mut App) {
    step_entrance(app,true);
    app.hover = None;
    app.key_focus = None;
    KillTimer(app.hwnd, T_INTRO);
    KillTimer(app.hwnd, T_HIDE);
    refresh(app);
    open_animated(app);
    SetTimer(app.hwnd, T_STATUS, 1000, None);
    InvalidateRect(app.hwnd, null(), 0);
}
unsafe fn open_link(hwnd: HWND, url: &str) {
    let verb = wide("open");
    let u = wide(url);
    ShellExecuteW(
        hwnd,
        verb.as_ptr(),
        u.as_ptr(),
        null(),
        null(),
        SW_SHOWNORMAL,
    );
}
unsafe fn open_videos(app: &mut App) {
    let mut path: *mut u16 = null_mut();
    let result = SHGetKnownFolderPath(&FOLDERID_Videos, 0, null_mut(), &mut path);
    if result >= 0 && !path.is_null() {
        ShellExecuteW(
            app.hwnd,
            wide("open").as_ptr(),
            path,
            null(),
            null(),
            SW_SHOWNORMAL,
        );
        CoTaskMemFree(path.cast());
    } else {
        app.status = "Could not find the Windows Videos folder.".into();
    }
}
unsafe fn message(hwnd: HWND, text: &str, flags: u32) -> i32 {
    MessageBoxW(
        hwnd,
        wide(text).as_ptr(),
        wide("qxndelle desktop").as_ptr(),
        flags,
    )
}
unsafe fn studio_picker(app: &mut App, filters: bool) {
    refresh(app);
    if !app.engine.bit(STUDIO) {
        message(app.hwnd,"Exit the old qxndelle desktop from its tray icon. Run both EXEs from the new folder.",MB_OK|MB_ICONINFORMATION);
        return;
    }
    let Engine::Active(bits)=app.engine else{return};
    let menu=CreatePopupMenu();
    if menu.is_null(){return;}
    let choices:&[&str]=if filters {&PRESETS} else {&["Off / bind F3 directly in NVIDIA","F3 sends Alt+F10","F3 sends Alt+Shift+F10"]};
    let current=if filters {(bits>>30)&15}else{(bits>>34)&3};
    let base=if filters {500usize}else{710usize};
    for (i,name) in choices.iter().enumerate(){
        AppendMenuW(menu,MF_STRING | if current==i {MF_CHECKED}else{0},base+i,wide(name).as_ptr());
    }
    AppendMenuW(menu,MF_SEPARATOR,0,null());
    AppendMenuW(menu,MF_STRING,720,wide(if filters{"Where do these filters apply?"}else{"Set up Instant Replay…"}).as_ptr());
    let r=button_rect(if filters{Button::Filters}else{Button::Replay});
    let mut bounds:RECT=zeroed();GetClientRect(app.hwnd,&mut bounds);
    let mut point=POINT{x:r.left*bounds.right/W,y:r.bottom*bounds.bottom/H};
    ClientToScreen(app.hwnd,&mut point);
    let choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,app.hwnd,null()) as usize;
    DestroyMenu(menu);
    if choice==720 {
        message(app.hwnd,if filters{
            "These presets color the qxndelle preview. Select Preview to see the result. If paused, select Resume. Direct game capture and NVIDIA's Game Filters tab are separate."
        }else{
            "Open Alt+Z and turn on Instant Replay. Check the keyboard shortcut for Save Instant Replay and try it directly in your game. Select the same combination here. If NVIDIA ignores forwarded keys, choose Off here and assign F3 to Save Instant Replay in NVIDIA if supported. Check the saved clip in NVIDIA Gallery."
        },MB_OK|MB_ICONINFORMATION);
    }else if (base..base+choices.len()).contains(&choice) {
        command_engine(app,choice);
    }
}
unsafe fn activate(app: &mut App, button: Button) {
    KillTimer(app.hwnd, T_HIDE);
    match button {
        Button::Home|Button::Capture|Button::Settings=>{
            app.page=if button==Button::Home{0}else if button==Button::Capture{1}else{2};
            app.key_focus=None;app.hover=None;
            app.slide=Some(Instant::now());
            SetTimer(app.hwnd,T_PAGE,16,None);
        }
        Button::Filters => studio_picker(app,true),
        Button::Replay => studio_picker(app,false),
        Button::Hide => hide_panel(app),
        Button::Close => {
            if app.tray {
                hide_panel(app);
            } else {
                DestroyWindow(app.hwnd);
            }
        }
        Button::Preview => {
            refresh(app);
            if app.engine.bit(PAUSED) {
                app.status = "Resume capture first.".into();
            } else if app.engine.active() {
                if command_engine(app, 1) {
                    hide_panel(app);
                }
            } else if app.engine == Engine::Offline {
                if app.launching.is_none() {
                    launch_engine(app,true);
                }
            } else if app.engine == Engine::Legacy {
                app.status = "Exit the old renderer from its tray first.".into();
            } else {
                app.status = "Renderer is busy. Wait a moment.".into();
            }
        }
        Button::Detect => {
            refresh(app);
            if app.engine==Engine::Offline{activate(app,Button::Preview);return;}
            if app.engine.bit(PAUSED){activate(app,Button::Pause);return;}
            if app.engine.active() && !app.engine.bit(PAUSED) {
                let command=if supports_detection(app.control_msg){7}else{1};
                if command_engine(app,command) {
                    hide_panel(app);
                }
            }
        }
        Button::Ready => {
            refresh(app);
            if !app.engine.bit(PAUSED) && command_engine(app, 2) {
                app.status = "Click-through mode requested.".into();
            }
        }
        Button::Pause => {
            refresh(app);
            if app.engine.bit(PAUSE_CAP) {
                let paused=app.engine.bit(PAUSED);
                if command_engine(app,10) {
                    app.status=if paused{"Resuming desktop capture…".into()}else{"Pausing desktop capture…".into()};
                }
            } else {
                app.status="Pause requires the matching updated renderer.".into();
            }
        }
        Button::AutoPause => {
            refresh(app);
            if app.engine.bit(PAUSE_CAP) && command_engine(app,11) {
                app.status="Updating automatic game pause…".into();
            }
        }
        Button::Notifications => {
            refresh(app);
            if app.engine.bit(NOTIFICATION_CAP) {
                let enabled = app.engine.bit(NOTIFICATIONS_ON);
                if command_engine(app, 14) {
                    app.status = if enabled {
                        "Purple notifications off. Clipboard copying unchanged."
                    } else {
                        "Purple notifications on."
                    }.into();
                }
            } else {
                app.status = "Notifications require the matching updated renderer.".into();
            }
        }
        Button::Border => {
            refresh(app);
            if app.engine.bit(BORDER_CAP) && !app.engine.bit(BORDER_PENDING) {
                if !app.engine.bit(WINDOWS_GPU_CAPTURE) && !app.engine.bit(BORDER_OPTION) {
                    message(app.hwnd,"Resume capture and select GPU-direct capture (Windows) in the Qxndelle tray menu first.",MB_OK|MB_ICONINFORMATION);
                } else if command_engine(app,16) {
                    app.status="Windows controls border permission. GPU-direct settings stay unchanged.".into();
                }
            }
        }
        Button::Startup => {
            refresh(app);
            if command_engine(app, 3) {
                app.status = "Updating Start with Windows…".into();
            }
        }
        Button::Clipboard => {
            refresh(app);
            if command_engine(app, 4) {
                app.status = "Confirm the clipboard setting in the renderer if prompted.".into();
            }
        }
        Button::Gaming => {
            refresh(app);
            if !app.engine.bit(2048) {
                app.status = "Gaming Priority needs the v2.1 renderer.".into();
            } else if command_engine(app, 6) {
                app.status = "Updating Gaming Priority…".into();
            }
        }
        Button::Videos => open_videos(app),
        Button::GitHub => open_link(
            app.hwnd,
            "https://github.com/Viylixiaa/nvidia-shadowplay-desktop-bypass",
        ),
        Button::Stop => {
            refresh(app);
            if app.engine.active()
                && message(
                    app.hwnd,
                    "Stop the desktop renderer? Finish any active NVIDIA recording first.",
                    MB_YESNO | MB_ICONWARNING,
                ) == IDYES
            {
                if command_engine(app, 5) {
                    app.status = "Stopping the renderer…".into();
                }
            }
        }
    }
    InvalidateRect(app.hwnd, null(), 0);
}

unsafe fn round(dc: HDC, r: RECT, color: u32, border: u32, radius: i32) {
    let brush = CreateSolidBrush(color);
    let pen = CreatePen(PS_SOLID, 1, border);
    let b = SelectObject(dc, brush);
    let p = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, b);
    SelectObject(dc, p);
    DeleteObject(brush);
    DeleteObject(pen);
}
unsafe fn circle(dc: HDC, x: i32, y: i32, r: i32, color: u32) {
    let brush = CreateSolidBrush(color);
    let pen = CreatePen(PS_SOLID, 1, color);
    let b = SelectObject(dc, brush);
    let p = SelectObject(dc, pen);
    Ellipse(dc, x - r, y - r, x + r, y + r);
    SelectObject(dc, b);
    SelectObject(dc, p);
    DeleteObject(brush);
    DeleteObject(pen);
}
unsafe fn text(dc: HDC, s: &str, r: RECT, size: i32, weight: i32, color: u32, align: u32) {
    let font = CreateFontW(
        -size,
        0,
        0,
        0,
        weight,
        0,
        0,
        0,
        DEFAULT_CHARSET as u32,
        OUT_DEFAULT_PRECIS as u32,
        CLIP_DEFAULT_PRECIS as u32,
        CLEARTYPE_QUALITY as u32,
        DEFAULT_PITCH as u32,
        wide("Segoe UI").as_ptr(),
    );
    if font.is_null() {
        return;
    }
    let old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT as i32);
    SetTextColor(dc, color);
    let mut area = r;
    let chars = wide(s);
    DrawTextW(
        dc,
        chars.as_ptr(),
        (chars.len() - 1) as i32,
        &mut area,
        align | DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS,
    );
    SelectObject(dc, old);
    DeleteObject(font);
}
include!("launcher.rs");
unsafe fn paint(hwnd: HWND, app: &App) {
    let mut ps: PAINTSTRUCT = zeroed();
    let dc = BeginPaint(hwnd, &mut ps);
    if dc.is_null() {
        return;
    }
    let mut r: RECT = zeroed();
    GetClientRect(hwnd, &mut r);
    let cw = r.right.max(1);
    let ch = r.bottom.max(1);
    let mem = CreateCompatibleDC(dc);
    let bmp = CreateCompatibleBitmap(dc, cw, ch);
    if !mem.is_null() && !bmp.is_null() {
        let old = SelectObject(mem, bmp);
        SetMapMode(mem, MM_ANISOTROPIC);
        SetWindowExtEx(mem, W, H, null_mut());
        SetViewportExtEx(mem, cw, ch, null_mut());
        dashboard(mem,app);
        SetMapMode(mem, MM_TEXT);
        BitBlt(dc, 0, 0, cw, ch, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
    }
    if !bmp.is_null() {
        DeleteObject(bmp);
    }
    if !mem.is_null() {
        DeleteDC(mem);
    }
    EndPaint(hwnd, &ps);
}
unsafe fn mouse_pos(hwnd: HWND, lp: LPARAM) -> (i32, i32) {
    let x = (lp as i16) as i32;
    let y = ((lp >> 16) as i16) as i32;
    let mut r: RECT = zeroed();
    GetClientRect(hwnd, &mut r);
    (x * W / r.right.max(1), y * H / r.bottom.max(1))
}
unsafe fn tray_menu(app: &mut App) {
    let menu = CreatePopupMenu();
    if menu.is_null() {
        return;
    }
    AppendMenuW(menu, MF_STRING, 1, wide("Open control panel").as_ptr());
    AppendMenuW(menu, MF_STRING, 2, wide("Hide control panel").as_ptr());
    AppendMenuW(menu, MF_SEPARATOR, 0, null());
    AppendMenuW(
        menu,
        MF_STRING,
        3,
        wide("Exit control panel (keep renderer)").as_ptr(),
    );
    SetForegroundWindow(app.hwnd);
    let mut p: POINT = zeroed();
    GetCursorPos(&mut p);
    let picked = TrackPopupMenu(
        menu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
        p.x,
        p.y,
        0,
        app.hwnd,
        null(),
    );
    DestroyMenu(menu);
    PostMessageW(app.hwnd, WM_NULL, 0, 0);
    match picked {
        1 => show_panel(app),
        2 => hide_panel(app),
        3 => {
            DestroyWindow(app.hwnd);
        }
        _ => {}
    }
}
unsafe extern "system" fn wndproc(hwnd: HWND, msg: u32, wp: WPARAM, lp: LPARAM) -> LRESULT {
    if msg == WM_NCCREATE {
        let cs = &*(lp as *const CREATESTRUCTW);
        let app = cs.lpCreateParams.cast::<RefCell<App>>();
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, app as isize);
        (*app).borrow_mut().hwnd = hwnd;
        return 1;
    }
    // DestroyWindow, modal prompts, drag handling and popup menus may call
    // this procedure recursively. Never create aliased &mut references.
    if msg == WM_DESTROY {
        KillTimer(hwnd, T_INTRO);
        KillTimer(hwnd, T_PAGE);
        KillTimer(hwnd, T_STATUS);
        KillTimer(hwnd, T_HIDE);
        let mut nid: NOTIFYICONDATAW = zeroed();
        nid.cbSize = size_of::<NOTIFYICONDATAW>() as u32;
        nid.hWnd = hwnd;
        nid.uID = 1;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        PostQuitMessage(0);
        return 0;
    }
    let Some(cell) = state(hwnd) else {
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    let Ok(mut guard) = cell.try_borrow_mut() else {
        return DefWindowProcW(hwnd, msg, wp, lp);
    };
    let app = &mut *guard;
    if msg == app.taskbar_msg && msg != 0 {
        tray(app, true);
        if !app.tray && IsWindowVisible(hwnd) == 0 {
            show_panel(app);
        }
        return 0;
    }
    match msg {
        WM_PAINT => {
            paint(hwnd, app);
            0
        }
        WM_ERASEBKGND => 1,
        WM_DPICHANGED => {
            let r = &*(lp as *const RECT);
            SetWindowPos(
                hwnd,
                null_mut(),
                r.left,
                r.top,
                r.right - r.left,
                r.bottom - r.top,
                SWP_NOZORDER | SWP_NOACTIVATE,
            );
            InvalidateRect(hwnd, null(), 0);
            0
        }
        WM_TIMER => {
            match wp {
                T_INTRO => {
                    step_entrance(app,false);
                    if app.intro.is_none() && app.tray{SetTimer(hwnd,T_HIDE,8000,None);}
                }
                T_PAGE=>{
                    if app.slide.map_or(true,|t|t.elapsed()>=Duration::from_millis(220)){
                        app.slide=None;KillTimer(hwnd,T_PAGE);
                    }
                    InvalidateRect(hwnd,null(),0);
                }
                T_STATUS => {
                    let before=app.engine;
                    let was_launching=app.launching.is_some();
                    let previous_status=app.status.clone();
                    refresh(app);
                    if app.engine!=before || app.launching.is_some()!=was_launching || app.status!=previous_status {
                        InvalidateRect(hwnd,null(),0);
                    }
                }
                T_HIDE => hide_panel(app),
                _ => {}
            }
            0
        }
        WM_MOUSEMOVE => {
            let (x, y) = mouse_pos(hwnd, lp);
            if app.intro.is_none(){KillTimer(hwnd,T_HIDE);}
            let hover = if app.intro.is_none() { hit(app.page,x, y) } else { None };
            if app.hover != hover {
                app.hover = hover;
                InvalidateRect(hwnd, null(), 0);
            }
            SetCursor(LoadCursorW(
                null_mut(),
                if hover.is_some() { IDC_HAND } else { IDC_ARROW },
            ));
            0
        }
        WM_LBUTTONDOWN => {
            KillTimer(hwnd, T_HIDE);
            app.key_focus = None;
            let (x, y) = mouse_pos(hwnd, lp);
            if app.intro.is_none() && hit(app.page,x, y).is_none() && y < 69 {
                ReleaseCapture();
                SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION as usize, 0);
            }
            0
        }
        WM_LBUTTONUP => {
            let (x, y) = mouse_pos(hwnd, lp);
            if app.intro.is_none() {
                if let Some(b) = hit(app.page,x, y) {
                    activate(app, b);
                }
            }
            0
        }
        WM_KEYDOWN => {
            KillTimer(hwnd, T_HIDE);
            if app.intro.is_some() && wp as u16 != VK_ESCAPE {return 0;}
            match wp as u16 {
                VK_ESCAPE => hide_panel(app),
                VK_TAB => {
                    app.key_focus = Some((app.key_focus.map_or(0, |i| i + 1)) % buttons(app.page).count());
                    InvalidateRect(hwnd, null(), 0);
                }
                VK_RETURN | VK_SPACE => {
                    if let Some(i) = app.key_focus {
                        if let Some(b)=buttons(app.page).nth(i){activate(app,b);}
                    }
                }
                _ => {}
            }
            0
        }
        MSG_TRAY => {
            match lp as u32 {
                WM_LBUTTONUP | WM_LBUTTONDBLCLK => show_panel(app),
                WM_RBUTTONUP | WM_CONTEXTMENU => tray_menu(app),
                _ => {}
            }
            0
        }
        MSG_SHOW => {
            show_panel(app);
            0
        }
        WM_SYSCOMMAND if wp & 0xfff0 == SC_MINIMIZE as usize => {
            hide_panel(app);
            0
        }
        WM_CLOSE => {
            if app.tray {
                hide_panel(app);
            } else {
                DestroyWindow(hwnd);
            }
            0
        }
        _ => DefWindowProcW(hwnd, msg, wp, lp),
    }
}
fn main() {
    unsafe {
        let class = wide("qxndelle_RustControlPanel_v2");
        let mutex = CreateMutexW(
            null(),
            0,
            wide("Local\\viylixia.qxndelle.menu.Instance.v2").as_ptr(),
        );
        let already = GetLastError() == ERROR_ALREADY_EXISTS;
        if !mutex.is_null() && already {
            for _ in 0..20 {
                let hwnd = FindWindowW(class.as_ptr(), null());
                if !hwnd.is_null() {
                    PostMessageW(hwnd, MSG_SHOW, 0, 0);
                    break;
                }
                std::thread::sleep(Duration::from_millis(50));
            }
            CloseHandle(mutex);
            return;
        }
        let inst = GetModuleHandleW(null());
        let mut icon = LoadIconW(inst, 101usize as *const u16);
        if icon.is_null() {
            icon = LoadIconW(null_mut(), IDI_APPLICATION);
        }
        let mut wc: WNDCLASSEXW = zeroed();
        wc.cbSize = size_of::<WNDCLASSEXW>() as u32;
        wc.hInstance = inst;
        wc.lpszClassName = class.as_ptr();
        wc.lpfnWndProc = Some(wndproc);
        wc.hIcon = icon;
        wc.hIconSm = icon;
        wc.hCursor = LoadCursorW(null_mut(), IDC_ARROW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        if RegisterClassExW(&wc) == 0 {
            message(
                null_mut(),
                "Could not create the control panel.",
                MB_OK | MB_ICONERROR,
            );
            return;
        }
        let control = RegisterWindowMessageW(wide("viylixia.qxndelle.desktop.Control.v2").as_ptr());
        let quiet = std::env::args().any(|a| a == "--startup");
        let com = CoInitializeEx(null(), COINIT_APARTMENTTHREADED as u32);
        let app = Box::new(RefCell::new(App {
            hwnd: null_mut(),
            icon,
            control_msg: control,
            taskbar_msg: RegisterWindowMessageW(wide("TaskbarCreated").as_ptr()),
            tray: false,
            intro: None,
            engine: read_engine(control),
            launching: None,
            hover: None,
            key_focus: None,
            page:0,slide:None,
            status: "Use Alt+Z / Alt+F9 to control NVIDIA recording.".into(),
        }));
        let mut work: RECT = zeroed();
        SystemParametersInfoW(SPI_GETWORKAREA, 0, (&mut work as *mut RECT).cast(), 0);
        let dpi = GetDpiForSystem().max(96) as i32;
        let width = (W * dpi / 96).min((work.right - work.left - 20).max(480));
        let height = (width * H / W).min((work.bottom - work.top - 20).max(320));
        let width=height*W/H;
        let x = work.left + (work.right - work.left - width) / 2;
        let y = work.top + (work.bottom - work.top - height) / 2;
        let hwnd = CreateWindowExW(
            WS_EX_APPWINDOW,
            class.as_ptr(),
            wide("qxndelle desktop • Control panel").as_ptr(),
            WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
            x,
            y,
            width,
            height,
            null_mut(),
            null_mut(),
            inst,
            (&*app as *const RefCell<App>).cast(),
        );
        if hwnd.is_null() {
            message(
                null_mut(),
                "Could not open the control panel.",
                MB_OK | MB_ICONERROR,
            );
            return;
        }
        let corner = 2u32;
        DwmSetWindowAttribute(
            hwnd,
            DWMWA_WINDOW_CORNER_PREFERENCE as u32,
            (&corner as *const u32).cast(),
            size_of::<u32>() as u32,
        );
        {
            let mut state = app.borrow_mut();
            tray(&mut state, true);
            if !quiet || !state.tray {
                open_animated(&mut state);
                SetTimer(hwnd, T_STATUS, 1000, None);
            }
            // Show/focus the menu before launching the companion. This
            // avoids taking foreground back from the new renderer after
            // it has begun the detection warm-up.
            if state.engine == Engine::Offline {
                launch_engine(&mut state,!quiet);
            } else if state.engine == Engine::Legacy {
                state.status = "Exit the old renderer from its tray first.".into();
            }
        }
        let mut msg: MSG = zeroed();
        while GetMessageW(&mut msg, null_mut(), 0, 0) > 0 {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if !mutex.is_null() {
            CloseHandle(mutex);
        }
        if com >= 0 {
            CoUninitialize();
        }
    }
}
