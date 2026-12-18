/*
 * qxndelle desktop 1.8.0 - Windows desktop-to-Direct3D 11 preview with click-through mode
 * No encoder, background service, network, admin access, or NVIDIA injection.
 * ShadowPlay compatibility must be tested on the user's actual NVIDIA driver.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include <stdint.h>
#include <string.h>

__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;

#define MAX_MONITORS 32
#define OUTPUT_WIDTH 1920
#define OUTPUT_HEIGHT 1080
#define OUTPUT_FPS 60
#define IDR_SHARING_LICENCE 102
#define IDI_QXNDELLE 101
#define DUP_STAGE_SLOTS 2
#define RELEASE(p) do { if (p) { (p)->lpVtbl->Release(p); (p) = NULL; } } while (0)
typedef struct { HMONITOR h; RECT rect; BOOL primary; } Monitor;
static Monitor monitors[MAX_MONITORS];
static int count, source, destination;
/* ShadowPlay generally composites the system cursor itself. Don't draw a
 * duplicate into the mirrored frame unless the user explicitly requests it. */
static BOOL fullscreen = TRUE, showCursor = FALSE, running = TRUE;
static BOOL resizePending = TRUE, displaysChanged = FALSE, captureWarning = FALSE;
static BOOL preferDuplication=TRUE,captureReinit=FALSE;
static BOOL frameAvailable=FALSE,duplicateSameAdapter=FALSE,renderLuidValid=FALSE;
static LUID renderLuid;
static ULONGLONG duplicateStarted=0, frameSerial=0;
static IDXGIOutputDuplication *duplication;
static ID3D11Device *dupDevice;
static ID3D11DeviceContext *dupContext;
typedef struct { ID3D11Texture2D *texture; ULONGLONG serial; BOOL pending; } StageSlot;
static StageSlot stageSlots[DUP_STAGE_SLOTS];
static HICON appIconLarge,appIconSmall;
static BOOL captureExcluded = FALSE, excludeSupported = FALSE;
static HWND window;
static IDXGIFactory1 *factory;
static IDXGISwapChain *swap;
static ID3D11Device *device;
static ID3D11DeviceContext *context;
static ID3D11RenderTargetView *target;
static ID3D11Texture2D *texture;
static ID3D11ShaderResourceView *view;
static ID3D11VertexShader *vs;
static ID3D11PixelShader *ps;
static ID3D11SamplerState *sampler;
static HDC screenDC, memoryDC;
static HBITMAP bitmap, oldBitmap;
static void *pixels;
static int capW, capH, outW, outH;
static wchar_t gpuName[128] = L"Unknown GPU";
static const wchar_t *titleBase = L"qxndelle desktop";
enum PreviewMode { PREVIEW_NORMAL, PREVIEW_PARKED, PREVIEW_COMPACT, PREVIEW_HIDDEN, PREVIEW_READY, PREVIEW_READY_FULL };
static enum PreviewMode previewMode=PREVIEW_NORMAL;
static BOOL occluded=FALSE, trayReady=FALSE, hotkeyReady=FALSE;
static BOOL readyLayered=FALSE, readyClipped=FALSE, startupReady=FALSE;
static LONG_PTR previousExStyle;
static ULONGLONG startupDeadline=0, warmupStarted=0;
static const ULONGLONG READY_WARMUP_MS=2500, READY_DEADLINE_MS=12000;
static UINT taskbarCreated;
#define WM_TRAY (WM_APP+1)
#define GLOBAL_TOGGLE_HOTKEY 101
#define MENU_RESTORE 201
#define MENU_PARK 202
#define MENU_COMPACT 203
#define MENU_HIDDEN 204
#define MENU_HELP 205
#define MENU_EXIT 206
#define MENU_READY 207
#define MENU_CANCEL_READY 208
#define MENU_READY_FULL 209
#define MENU_CURSOR 210
#define MENU_LICENCE 211
#define MENU_GPU_CAPTURE 213
#define MENU_GDI_CAPTURE 214
#define MENU_START_WITH_WINDOWS 215

static BOOL isClickThrough(void) {
    return previewMode==PREVIEW_READY || previewMode==PREVIEW_READY_FULL;
}
static const wchar_t *modeName(void) {
    switch(previewMode) {
    case PREVIEW_PARKED: return L"Background";
    case PREVIEW_COMPACT: return L"Compact";
    case PREVIEW_HIDDEN: return L"Off-screen";
    case PREVIEW_READY: return L"Clipped click-through";
    case PREVIEW_READY_FULL: return L"Full window click-through";
    default: return L"Normal";
    }
}
static const wchar_t *captureName(void) {
    if(duplication)return duplicateSameAdapter?L"GPU direct":L"GPU async";
    return L"Compatible (GDI)";
}
static void trayIcon(DWORD operation) {
    if(!window) return;
    if(operation==NIM_MODIFY && !trayReady) return;
    NOTIFYICONDATAW nid={0};
    nid.cbSize=sizeof(nid);nid.hWnd=window;nid.uID=1;
    nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;
    nid.uCallbackMessage=WM_TRAY;
    nid.hIcon=appIconSmall?appIconSmall:LoadIconW(NULL,IDI_APPLICATION);
    swprintf(nid.szTip,128,L"qxndelle desktop | 1080p60 | %ls | %ls%ls",
       captureName(),startupReady?L"Warming up":modeName(),occluded?L" | Occluded":L"");
    BOOL result=Shell_NotifyIconW(operation,&nid);
    if(operation==NIM_ADD)trayReady=result;
    if(operation==NIM_DELETE)trayReady=FALSE;
}
static void setMode(enum PreviewMode mode);
static void updateTitle(void);
static void help(void);
static void showLicence(void) {
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(IDR_SHARING_LICENCE),RT_RCDATA);
    if(!res)return;
    HGLOBAL data=LoadResource(NULL,res);
    const char *bytes=data?(const char*)LockResource(data):NULL;
    DWORD size=SizeofResource(NULL,res);
    wchar_t text[2048];
    if(!bytes||size==0||size>4096)return;
    int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes,(int)size,text,2047);
    if(count<=0)return;
    text[count]=L'\0';
    MessageBoxW(window,text,L"qxndelle desktop - Sharing licence",MB_OK|MB_ICONINFORMATION);
}
/* Opt-in, current-user Windows logon startup. Never write the Run entry
 * unless the user selects the visible tray setting. No elevation needed. */
static const wchar_t startupKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t startupValue[]=L"qxndelle desktop";
static BOOL startupEnabled(void) {
    HKEY key;
    LONG result=RegOpenKeyExW(HKEY_CURRENT_USER,startupKey,0,KEY_QUERY_VALUE,&key);
    if(result!=ERROR_SUCCESS)return FALSE;
    result=RegQueryValueExW(key,startupValue,NULL,NULL,NULL,NULL);
    RegCloseKey(key);
    return result==ERROR_SUCCESS;
}
static void toggleStartup(void) {
    HKEY key;
    LONG result;
    if(startupEnabled()) {
        result=RegOpenKeyExW(HKEY_CURRENT_USER,startupKey,0,KEY_SET_VALUE,&key);
        if(result==ERROR_SUCCESS) {
            result=RegDeleteValueW(key,startupValue);
            RegCloseKey(key);
        }
        if(result==ERROR_SUCCESS || result==ERROR_FILE_NOT_FOUND) return;
    } else {
        /* Run commands have a documented 260-character limit. */
        wchar_t path[MAX_PATH],command[MAX_PATH];
        DWORD length=GetModuleFileNameW(NULL,path,MAX_PATH);
        if(!length || length>=MAX_PATH ||
           swprintf(command,MAX_PATH,L"\"%ls\" --startup",path)<0 ||
           wcslen(command)>=MAX_PATH-1) {
            MessageBoxW(window,L"Move the EXE to a shorter permanent folder and try again.",
                titleBase,MB_OK|MB_ICONWARNING);
            return;
        }
        result=RegCreateKeyExW(HKEY_CURRENT_USER,startupKey,0,NULL,REG_OPTION_NON_VOLATILE,
            KEY_SET_VALUE,NULL,&key,NULL);
        if(result==ERROR_SUCCESS) {
            result=RegSetValueExW(key,startupValue,0,REG_SZ,(const BYTE*)command,
                (DWORD)((wcslen(command)+1)*sizeof(wchar_t)));
            RegCloseKey(key);
        }
        if(result==ERROR_SUCCESS) return;
    }
    wchar_t error[160];
    swprintf(error,160,L"Could not change Start with Windows (Windows error %ld).",result);
    MessageBoxW(window,error,titleBase,MB_OK|MB_ICONERROR);
}
static void trayMenu(void) {
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_NORMAL?MF_CHECKED:0),MENU_RESTORE,L"Restore preview");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_READY?MF_CHECKED:0),MENU_READY,L"Click-through (recommended)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_READY_FULL?MF_CHECKED:0),MENU_READY_FULL,L"Full-window click-through (fallback)");
    if(startupReady)AppendMenuW(menu,MF_STRING,MENU_CANCEL_READY,L"Cancel automatic Ready mode");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_PARKED?MF_CHECKED:0),MENU_PARK,L"Background mode (F12)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_COMPACT?MF_CHECKED:0),MENU_COMPACT,L"Compact preview (96 x 54)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_HIDDEN?MF_CHECKED:0),MENU_HIDDEN,L"Fully off-screen (experimental)");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(preferDuplication?MF_CHECKED:0),MENU_GPU_CAPTURE,L"Automatic GPU capture (recommended)");
    AppendMenuW(menu,MF_STRING|(!preferDuplication?MF_CHECKED:0),MENU_GDI_CAPTURE,L"Compatible capture (GDI)");
    AppendMenuW(menu,MF_STRING|(showCursor?MF_CHECKED:0),MENU_CURSOR,L"Draw extra mirrored cursor (normally OFF)");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(startupEnabled()?MF_CHECKED:0),MENU_START_WITH_WINDOWS,L"Start with Windows");
    AppendMenuW(menu,MF_STRING,MENU_HELP,L"Help");
    AppendMenuW(menu,MF_STRING,MENU_LICENCE,L"Sharing licence & Windows trust");
    AppendMenuW(menu,MF_STRING,MENU_EXIT,L"Exit qxndelle desktop");
    POINT point;GetCursorPos(&point);
    SetForegroundWindow(window);
    UINT selected=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,window,NULL);
    PostMessageW(window,WM_NULL,0,0);
    DestroyMenu(menu);
    switch(selected) {
    case MENU_RESTORE:startupReady=FALSE;setMode(PREVIEW_NORMAL);break;
    case MENU_READY:startupReady=FALSE;setMode(PREVIEW_READY);break;
    case MENU_READY_FULL:startupReady=FALSE;setMode(PREVIEW_READY_FULL);break;
    case MENU_CANCEL_READY:startupReady=FALSE;updateTitle();break;
    case MENU_PARK:startupReady=FALSE;setMode(PREVIEW_PARKED);break;
    case MENU_COMPACT:startupReady=FALSE;setMode(PREVIEW_COMPACT);break;
    case MENU_HIDDEN:startupReady=FALSE;setMode(PREVIEW_HIDDEN);break;
    case MENU_CURSOR:showCursor=!showCursor;captureReinit=TRUE;updateTitle();break;
    case MENU_LICENCE:showLicence();break;
    case MENU_START_WITH_WINDOWS:toggleStartup();break;
    case MENU_GPU_CAPTURE:preferDuplication=TRUE;captureReinit=TRUE;break;
    case MENU_GDI_CAPTURE:preferDuplication=FALSE;captureReinit=TRUE;break;
    case MENU_HELP:startupReady=FALSE;setMode(PREVIEW_NORMAL);help();break;
    case MENU_EXIT:DestroyWindow(window);break;
    }
}


static void report(const wchar_t *msg, HRESULT hr) {
    wchar_t result[600];
    swprintf(result, 600, L"%ls\n\nError: 0x%08lX", msg, (unsigned long)hr);
    MessageBoxW(window, result, titleBase, MB_OK | MB_ICONERROR);
}

static BOOL CALLBACK enumMon(HMONITOR mon, HDC dc, LPRECT rect, LPARAM param) {
    (void)dc; (void)rect; (void)param;
    if (count < MAX_MONITORS) {
        MONITORINFO mi = {0}; mi.cbSize = sizeof(mi);
        if(GetMonitorInfoW(mon, &mi)) {
            monitors[count].h = mon; monitors[count].rect = mi.rcMonitor;
            monitors[count].primary = !!(mi.dwFlags & MONITORINFOF_PRIMARY);
            count++;
        }
    }
    return TRUE;
}

static BOOL refreshMonitors(void) {
    HMONITOR oldSrc = count > 0 ? monitors[source].h : NULL;
    HMONITOR oldDest = count > 0 ? monitors[destination].h : NULL;
    count=0; EnumDisplayMonitors(NULL, NULL, enumMon, 0);
    if (!count) return FALSE;
    source=0;
    for (int i=0;i<count;i++) if (monitors[i].primary) source=i;
    destination = count > 1 ? (source+1)%count : source;
    for (int i=0;i<count;i++) if (monitors[i].h == oldSrc) source=i;
    for (int i=0;i<count;i++) if (monitors[i].h == oldDest) destination=i;
    if (count>1 && destination==source) destination=(source+1)%count;
    return TRUE;
}

static void updateTitle(void) {
    if(!window) return;
    wchar_t title[512];
    swprintf(title, 512,
        L"qxndelle desktop | 1920x1080 | %ls | %ls | Display %d%ls -> %d | 60 FPS target | F1 Help | %ls%ls%ls",
        gpuName, captureName(), source+1, monitors[source].primary ? L" (main)" : L"",
        destination+1, startupReady?L"Warming up":modeName(), captureExcluded ? L" | Self-exclusion ON" : L"",
        captureWarning ? L" | Capture unavailable" : L"");
    SetWindowTextW(window, title);
    trayIcon(NIM_MODIFY);
}
static void help(void) {
    MessageBoxW(window,
        L"qxndelle desktop displays your chosen desktop in a Direct3D 11 window.\n\n"
        L"The app always renders 1920x1080, independent of source or preview display size.\n"
        L"Set NVIDIA Video Capture resolution to 1080p or In-game/native. NVIDIA controls the saved file resolution.\n"
        L"Start with separate monitors in Windows Extend mode.\n"
        L"Click this preview, press Alt+Z for NVIDIA overlay, then Alt+F9 to record.\n"
        L"Click-through starts after 2.5 seconds of active rendering. The full-size DirectX window is clipped to a tiny 8x8 pixel corner, with mouse and activation disabled.\n"
        L"Start and stop recording yourself with the NVIDIA overlay. qxndelle desktop never sends recording commands.\n"
        L"Use Ctrl+Alt+F12 or double-click the tray icon to restore it. Right-click the tray icon for alternate modes.\n"
        L"Click-through capture is experimental. NVIDIA may still require an active foreground application.\n"
        L"Enable Start with Windows in the tray to launch quietly at sign-in. It never starts recording.\n\n"
        L"Automatic GPU capture attempts desktop duplication and falls back to GDI.\n"
        L"Rendering targets 60 FPS at all times. NVIDIA controls the recording FPS; choose 60 FPS there.\n"
        L"F6   Change the source monitor\n"
        L"F7   Move the preview to the next monitor\n"
        L"F8   Toggle experimental preview self-exclusion (single-screen only)\n"
        L"F10 Toggle extra mirrored cursor (off by default; NVIDIA records its own cursor)\n"
        L"F11 Toggle borderless full screen\n"
        L"F12 Toggle click-through mode (when focused)\n"
        L"Ctrl+Alt+F12 Toggle click-through from anywhere (if available)\n"
        L"Esc  Leave full screen (then Esc again to close)\n"
        L"Alt+F4  Quit\n\n"
        L"No recording is made by this app itself.\n"
        L"ShadowPlay recognition is experimental. Keep sensitive content off the captured screen.",
        titleBase, MB_OK | MB_ICONINFORMATION);
}

/* Keep the same HWND, D3D device, and full-size swap chain when parking.
 * Find an outer monitor corner where a full-size window exposes the fewest
 * pixels. The tiny visible fragment keeps the present target on a display.
 */
static LONGLONG visibleArea(int x,int y,int w,int h) {
    RECT wanted={x,y,x+w,y+h}, intersection;
    LONGLONG total=0;
    for(int i=0;i<count;i++) {
        if(IntersectRect(&intersection,&wanted,&monitors[i].rect))
            total+=(LONGLONG)(intersection.right-intersection.left)*(intersection.bottom-intersection.top);
    }
    return total;
}
static void parkedPosition(int w,int h,int *x,int *y) {
    /* Prefer the destination monitor, but consider all display corners.
     * Each candidate intersects its selected monitor by a 12x12 patch. */
    const int edge=12;
    LONGLONG best=INT64_MAX;
    for(int k=0;k<count;k++) {
        int i=(destination+k)%count;
        if(i==source && count>1)continue;
        RECT r=monitors[i].rect;
        int xs[2]={r.right-edge,r.left-w+edge};
        int ys[2]={r.bottom-edge,r.top-h+edge};
        for(int a=0;a<2;a++) for(int b=0;b<2;b++) {
            LONGLONG score=visibleArea(xs[a],ys[b],w,h);
            if(score<best){best=score;*x=xs[a];*y=ys[b];}
        }
    }
    if(best>(LONGLONG)edge*edge) {
        /* Source monitor's outer corner may be preferable to exposing a large
         * strip on both screens. Its tiny patch can appear in the recording. */
        for(int i=0;i<count;i++) {
            RECT r=monitors[i].rect;
            int xs[2]={r.right-edge,r.left-w+edge};
            int ys[2]={r.bottom-edge,r.top-h+edge};
            for(int a=0;a<2;a++) for(int b=0;b<2;b++) {
                LONGLONG score=visibleArea(xs[a],ys[b],w,h);
                if(score<best){best=score;*x=xs[a];*y=ys[b];}
            }
        }
    }
}
/* The normal renderer and swap chain remain unchanged. The shell's
 * actual window region is reduced, not the Direct3D render buffer. Even if
 * a GPU driver ignores layered-window mouse transparency, the clipped
 * portion no longer covers the desktop. */
static BOOL setReadyClip(BOOL clip) {
    if(clip==readyClipped)return TRUE;
    if(clip) {
        HRGN region=CreateRectRgn(0,0,8,8);
        if(!region)return FALSE;
        if(!SetWindowRgn(window,region,TRUE)) {
            DeleteObject(region);
            return FALSE;
        }
        /* Windows owns the region handle after successful SetWindowRgn. */
        readyClipped=TRUE;
    } else {
        if(!SetWindowRgn(window,NULL,TRUE))return FALSE;
        readyClipped=FALSE;
    }
    return TRUE;
}
static void disableReadyLayer(void) {
    if(readyClipped)setReadyClip(FALSE);
    if(!readyLayered)return;
    SetWindowLongPtrW(window,GWL_EXSTYLE,previousExStyle);
    readyLayered=FALSE;
    SetWindowPos(window,NULL,0,0,0,0,
       SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    RedrawWindow(window,NULL,NULL,RDW_INVALIDATE|RDW_FRAME|RDW_ALLCHILDREN);
}
static BOOL enableReadyLayer(BOOL clip) {
    if(!readyLayered) {
        previousExStyle=GetWindowLongPtrW(window,GWL_EXSTYLE);
        SetLastError(0);
        LONG_PTR old=SetWindowLongPtrW(window,GWL_EXSTYLE,
            previousExStyle|WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE);
        if(!old && GetLastError()!=0)return FALSE;
        readyLayered=TRUE;
        /* Apply the extended styles before changing alpha or clipping. */
        SetWindowPos(window,NULL,0,0,0,0,
            SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    }
    /* A nonzero alpha may be preferable for DWM and game capture;
     * clipped mode still leaves only an almost imperceptible 8x8 patch. */
    if(!SetLayeredWindowAttributes(window,0,1,LWA_ALPHA) || !setReadyClip(clip)) {
        disableReadyLayer();
        return FALSE;
    }
    SetWindowPos(window,NULL,0,0,0,0,
        SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    return TRUE;
}
/* Keep the actual borderless preview at 1920x1080 when the destination
 * monitor has enough pixels. On smaller displays, fit the preview window
 * while retaining the fixed 1920x1080 D3D back buffer. */
static void fitPreviewSize(const RECT *r,int *w,int *h) {
    int availableW=r->right-r->left, availableH=r->bottom-r->top;
    *w=OUTPUT_WIDTH;*h=OUTPUT_HEIGHT;
    if(availableW<*w || availableH<*h) {
        if((LONGLONG)availableW*OUTPUT_HEIGHT <= (LONGLONG)availableH*OUTPUT_WIDTH) {
            *w=availableW;
            *h=(int)((LONGLONG)availableW*OUTPUT_HEIGHT/OUTPUT_WIDTH);
        } else {
            *h=availableH;
            *w=(int)((LONGLONG)availableH*OUTPUT_WIDTH/OUTPUT_HEIGHT);
        }
    }
    if(*w<1)*w=1;
    if(*h<1)*h=1;
}
static void positionWindow(void) {
    if(!window || count < 1) return;
    RECT r=monitors[destination].rect;
    int previewW,previewH;
    fitPreviewSize(&r,&previewW,&previewH);
    if(isClickThrough()) {
        if(count>1 && (trayReady||hotkeyReady)) {
            SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
            SetWindowPos(window,HWND_TOPMOST,r.left,r.top,previewW,previewH,
                SWP_FRAMECHANGED|SWP_NOOWNERZORDER|SWP_SHOWWINDOW|SWP_NOACTIVATE);
            if(enableReadyLayer(previewMode==PREVIEW_READY)) {
                /* Do not resize or replace the active swap chain. */
                if(!target)resizePending=TRUE;else resizePending=FALSE;
                return;
            }
        }
        /* If layering is unavailable, preserve the normal tested renderer
         * using the earlier parking mechanism instead. */
        disableReadyLayer();
        previewMode=PREVIEW_PARKED;
    }
    disableReadyLayer();
    if(previewMode!=PREVIEW_NORMAL) {
        /* If a recording already started, never resize its render buffer
         * just because the physical preview window becomes tiny/off-screen. */
        int w=OUTPUT_WIDTH, h=OUTPUT_HEIGHT;
        int x=r.left,y=r.top;
        RECT work=r;
        MONITORINFO mi={0};mi.cbSize=sizeof(mi);
        if(GetMonitorInfoW(monitors[destination].h,&mi)) work=mi.rcWork;
        if(previewMode==PREVIEW_PARKED) {
            parkedPosition(w,h,&x,&y);
            /* Very unusual monitor layout: do not cover a large part of
             * the desktop; instead use the compact surface. */
            if(visibleArea(x,y,w,h)>576) {
                previewMode=PREVIEW_COMPACT;
            }
        }
        if(previewMode==PREVIEW_COMPACT) {
            w=96;h=54;x=work.right-w-4;y=work.bottom-h-4;
        } else if(previewMode==PREVIEW_HIDDEN) {
            int right=r.right;
            for(int i=0;i<count;i++) if(monitors[i].rect.right>right)right=monitors[i].rect.right;
            x=right+64;y=r.top;
        }
        SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
        SetWindowPos(window,HWND_TOPMOST,x,y,w,h,
            SWP_FRAMECHANGED|SWP_NOOWNERZORDER|SWP_SHOWWINDOW|SWP_NOACTIVATE);
        if(!target)resizePending=TRUE;else resizePending=FALSE;
        return;
    }
    if(fullscreen) {
        SetWindowLongPtrW(window, GWL_STYLE, WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
        SetWindowPos(window, HWND_NOTOPMOST, r.left, r.top, previewW, previewH,
          SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
    } else {
        SetWindowLongPtrW(window, GWL_STYLE, WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN);
        int w=(r.right-r.left)*3/4, h=(r.bottom-r.top)*3/4;
        SetWindowPos(window, HWND_NOTOPMOST, r.left+(r.right-r.left-w)/2,
          r.top+(r.bottom-r.top-h)/2, w, h,
          SWP_FRAMECHANGED|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
    }
    resizePending=!target;
}
static void setMode(enum PreviewMode mode) {
    startupReady=FALSE;
    if((mode==PREVIEW_READY || mode==PREVIEW_READY_FULL) && (count<2 || (!trayReady && !hotkeyReady))) {
        MessageBoxW(window,L"Click-through needs a second extended display and an available tray icon or global restore shortcut.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    if(mode==PREVIEW_HIDDEN && !trayReady && !hotkeyReady) {
        MessageBoxW(window,L"Cannot use fully off-screen mode without the tray icon or global restore shortcut.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    if(mode==previewMode && mode!=PREVIEW_NORMAL)return;
    previewMode=mode;
    occluded=FALSE;
    if(IsIconic(window))ShowWindow(window,SW_RESTORE);
    positionWindow();
    updateTitle();
    if(mode==PREVIEW_NORMAL) {
        ShowWindow(window,SW_SHOW);
        SetForegroundWindow(window);
    }
}
static void toggleBackground(void) {
    setMode(previewMode==PREVIEW_NORMAL?PREVIEW_READY:PREVIEW_NORMAL);
}
static void freeDuplication(void) {
    for(int i=0;i<DUP_STAGE_SLOTS;i++) {
        RELEASE(stageSlots[i].texture);
        stageSlots[i].pending=FALSE;
        stageSlots[i].serial=0;
    }
    RELEASE(duplication);
    RELEASE(dupContext);
    RELEASE(dupDevice);
    duplicateSameAdapter=FALSE;
    duplicateStarted=0;
}
static void freeGdiCapture(void) {
    if(memoryDC) {
        if(oldBitmap)SelectObject(memoryDC,oldBitmap);
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(memoryDC);
    }
    if(screenDC)ReleaseDC(NULL,screenDC);
    memoryDC=NULL;screenDC=NULL;bitmap=NULL;oldBitmap=NULL;pixels=NULL;
}
static void freeCapture(void) {
    freeDuplication();
    freeGdiCapture();
    if(context) {
        ID3D11ShaderResourceView *nil=NULL;
        ID3D11DeviceContext_PSSetShaderResources(context,0,1,&nil);
    }
    RELEASE(view);RELEASE(texture);
    capW=0;capH=0;frameAvailable=FALSE;
}
static HRESULT initGdiCapture(void) {
    freeGdiCapture();
    screenDC=GetDC(NULL);
    if(!screenDC)return E_FAIL;
    memoryDC=CreateCompatibleDC(screenDC);
    if(!memoryDC)return E_FAIL;
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=capW;
    bi.bmiHeader.biHeight=-capH;
    bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;
    bi.bmiHeader.biCompression=BI_RGB;
    bitmap=CreateDIBSection(screenDC,&bi,DIB_RGB_COLORS,&pixels,NULL,0);
    if(!bitmap||!pixels)return E_OUTOFMEMORY;
    oldBitmap=(HBITMAP)SelectObject(memoryDC,bitmap);
    if(!oldBitmap||(HGDIOBJ)oldBitmap==HGDI_ERROR){oldBitmap=NULL;return E_FAIL;}
    return S_OK;
}
static HRESULT initDuplication(void) {
    freeDuplication();
    IDXGIAdapter1 *adapter=NULL;
    IDXGIOutput *output=NULL;
    IDXGIOutput1 *output1=NULL;
    HRESULT hr=DXGI_ERROR_NOT_FOUND;
    DXGI_ADAPTER_DESC1 adesc={0};
    DXGI_OUTPUT_DESC odesc={0};
    BOOL found=FALSE;
    /* Duplication must be created on the adapter physically owning the
     * source monitor. On an Optimus laptop this can be the integrated GPU. */
    for(UINT ai=0;IDXGIFactory1_EnumAdapters1(factory,ai,&adapter)==S_OK;ai++) {
        for(UINT oi=0;IDXGIAdapter1_EnumOutputs(adapter,oi,&output)==S_OK;oi++) {
            if(SUCCEEDED(IDXGIOutput_GetDesc(output,&odesc)) &&
               odesc.AttachedToDesktop && odesc.Monitor==monitors[source].h) {
                found=TRUE;break;
            }
            RELEASE(output);
        }
        if(found)break;
        RELEASE(adapter);
    }
    if(!found)goto done;
    if(odesc.Rotation!=DXGI_MODE_ROTATION_IDENTITY &&
       odesc.Rotation!=DXGI_MODE_ROTATION_UNSPECIFIED) {
        hr=DXGI_ERROR_UNSUPPORTED;goto done;
    }
    hr=IDXGIAdapter1_GetDesc1(adapter,&adesc);
    if(FAILED(hr))goto done;
    duplicateSameAdapter=renderLuidValid &&
        adesc.AdapterLuid.LowPart==renderLuid.LowPart &&
        adesc.AdapterLuid.HighPart==renderLuid.HighPart;
    hr=IDXGIOutput_QueryInterface(output,&IID_IDXGIOutput1,(void**)&output1);
    if(FAILED(hr))goto done;
    if(duplicateSameAdapter) {
        /* No readback is needed if the source monitor is wired to NVIDIA. */
        dupDevice=device;ID3D11Device_AddRef(dupDevice);
        dupContext=context;ID3D11DeviceContext_AddRef(dupContext);
    } else {
        D3D_FEATURE_LEVEL request[]={D3D_FEATURE_LEVEL_11_0},actual;
        hr=D3D11CreateDevice((IDXGIAdapter*)adapter,D3D_DRIVER_TYPE_UNKNOWN,NULL,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,request,1,D3D11_SDK_VERSION,
            &dupDevice,&actual,&dupContext);
        if(FAILED(hr))goto done;
    }
    hr=IDXGIOutput1_DuplicateOutput(output1,(IUnknown*)dupDevice,&duplication);
    if(FAILED(hr))goto done;
    DXGI_OUTDUPL_DESC dd={0};
    IDXGIOutputDuplication_GetDesc(duplication,&dd);
    if(dd.ModeDesc.Width!=(UINT)capW||dd.ModeDesc.Height!=(UINT)capH||
       dd.ModeDesc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM) {
        hr=DXGI_ERROR_UNSUPPORTED;goto done;
    }
    if(!duplicateSameAdapter) {
        D3D11_TEXTURE2D_DESC td={0};
        td.Width=(UINT)capW;td.Height=(UINT)capH;td.MipLevels=1;td.ArraySize=1;
        td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;td.SampleDesc.Count=1;
        td.Usage=D3D11_USAGE_STAGING;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        for(int i=0;i<DUP_STAGE_SLOTS;i++) {
            hr=ID3D11Device_CreateTexture2D(dupDevice,&td,NULL,&stageSlots[i].texture);
            if(FAILED(hr))goto done;
        }
    }
    duplicateStarted=GetTickCount64();frameSerial=0;
    hr=S_OK;
done:
    RELEASE(output1);RELEASE(output);RELEASE(adapter);
    if(FAILED(hr))freeDuplication();
    return hr;
}
static HRESULT initCapture(void) {
    freeCapture();
    RECT r=monitors[source].rect;
    capW=r.right-r.left;capH=r.bottom-r.top;
    if(capW<1||capH<1||capW>16384||capH>16384)return E_INVALIDARG;
    D3D11_TEXTURE2D_DESC td={0};
    td.Width=capW;td.Height=capH;td.MipLevels=1;td.ArraySize=1;
    td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;
    td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr=ID3D11Device_CreateTexture2D(device,&td,NULL,&texture);
    if(FAILED(hr))return hr;
    hr=ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)texture,NULL,&view);
    if(FAILED(hr))return hr;
    /* The optional manually drawn cursor uses the proven GDI path. */
    if(preferDuplication&&!showCursor)hr=initDuplication();
    else hr=DXGI_ERROR_UNSUPPORTED;
    if(FAILED(hr))hr=initGdiCapture();
    captureWarning=FAILED(hr);
    updateTitle();
    return hr;
}
static BOOL captureGdiFrame(void) {
    if(!memoryDC||!screenDC||!pixels)return FALSE;
    RECT r=monitors[source].rect;
    if(!BitBlt(memoryDC,0,0,capW,capH,screenDC,r.left,r.top,SRCCOPY|CAPTUREBLT))return FALSE;
    if(showCursor) {
        CURSORINFO ci={0};ci.cbSize=sizeof(ci);
        if(GetCursorInfo(&ci)&&(ci.flags&CURSOR_SHOWING)) {
            ICONINFO ii={0};
            if(GetIconInfo(ci.hCursor,&ii)) {
                DrawIconEx(memoryDC,ci.ptScreenPos.x-r.left-(int)ii.xHotspot,
                    ci.ptScreenPos.y-r.top-(int)ii.yHotspot,ci.hCursor,0,0,0,NULL,DI_NORMAL);
                if(ii.hbmMask)DeleteObject(ii.hbmMask);
                if(ii.hbmColor)DeleteObject(ii.hbmColor);
            }
        }
    }
    GdiFlush();
    ID3D11DeviceContext_UpdateSubresource(context,(ID3D11Resource*)texture,0,NULL,pixels,capW*4,0);
    frameAvailable=TRUE;
    return TRUE;
}
/* Read the newest completed cross-GPU copy without waiting for the integrated
 * GPU. If newest is busy, try the older copy. Old frames are discarded.
 * Each successful upload is made directly from the mapped staging surface. */
static HRESULT drainStaging(void) {
    int order[DUP_STAGE_SLOTS]={0,1};
    if(stageSlots[1].serial>stageSlots[0].serial){order[0]=1;order[1]=0;}
    for(int n=0;n<DUP_STAGE_SLOTS;n++) {
        StageSlot *slot=&stageSlots[order[n]];
        if(!slot->pending)continue;
        D3D11_MAPPED_SUBRESOURCE mapped={0};
        HRESULT hr=ID3D11DeviceContext_Map(dupContext,(ID3D11Resource*)slot->texture,
             0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&mapped);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING)continue;
        if(FAILED(hr))return hr;
        ID3D11DeviceContext_UpdateSubresource(context,(ID3D11Resource*)texture,
             0,NULL,mapped.pData,mapped.RowPitch,0);
        ID3D11DeviceContext_Unmap(dupContext,(ID3D11Resource*)slot->texture,0);
        frameAvailable=TRUE;
        ULONGLONG newest=slot->serial;
        for(int i=0;i<DUP_STAGE_SLOTS;i++) {
            if(stageSlots[i].pending&&stageSlots[i].serial<=newest)stageSlots[i].pending=FALSE;
        }
        break;
    }
    return S_OK;
}
static HRESULT captureDupFrame(void) {
    int freeSlot=-1;
    if(!duplicateSameAdapter) {
        HRESULT hr=drainStaging();
        if(FAILED(hr))return hr;
        for(int i=0;i<DUP_STAGE_SLOTS;i++)if(!stageSlots[i].pending){freeSlot=i;break;}
        /* Never block the rendering thread on a busy readback GPU. */
        if(freeSlot<0)return S_FALSE;
    }
    DXGI_OUTDUPL_FRAME_INFO info={0};
    IDXGIResource *resource=NULL;
    ID3D11Texture2D *surface=NULL;
    HRESULT hr=IDXGIOutputDuplication_AcquireNextFrame(duplication,0,&info,&resource);
    if(hr==DXGI_ERROR_WAIT_TIMEOUT)return S_FALSE;
    if(FAILED(hr))return hr;
    /* Pointer-only changes don't require another full desktop copy when the
     * app is leaving cursor compositing to ShadowPlay. */
    if(info.LastPresentTime.QuadPart!=0 || !frameAvailable) {
        hr=IDXGIResource_QueryInterface(resource,&IID_ID3D11Texture2D,(void**)&surface);
        if(SUCCEEDED(hr)) {
            D3D11_TEXTURE2D_DESC td={0};
            ID3D11Texture2D_GetDesc(surface,&td);
            if(td.Width!=(UINT)capW||td.Height!=(UINT)capH||td.Format!=DXGI_FORMAT_B8G8R8A8_UNORM)
                hr=DXGI_ERROR_UNSUPPORTED;
            else if(duplicateSameAdapter) {
                ID3D11DeviceContext_CopyResource(context,(ID3D11Resource*)texture,(ID3D11Resource*)surface);
                frameAvailable=TRUE;
            } else {
                StageSlot *slot=&stageSlots[freeSlot];
                ID3D11DeviceContext_CopyResource(dupContext,(ID3D11Resource*)slot->texture,(ID3D11Resource*)surface);
                slot->pending=TRUE;slot->serial=++frameSerial;
                /* Submit the copy; the next render tick maps it only if ready. */
                ID3D11DeviceContext_Flush(dupContext);
            }
        }
    }
    RELEASE(surface);RELEASE(resource);
    HRESULT releaseHr=IDXGIOutputDuplication_ReleaseFrame(duplication);
    return FAILED(hr)?hr:releaseHr;
}
static BOOL captureFrame(void) {
    ID3D11ShaderResourceView *nil=NULL;
    ID3D11DeviceContext_PSSetShaderResources(context,0,1,&nil);
    BOOL ok=FALSE;
    if(duplication) {
        HRESULT hr=captureDupFrame();
        if(FAILED(hr) || (!frameAvailable&&GetTickCount64()-duplicateStarted>1500)) {
            /* Preserve the application's NVIDIA renderer, switch only the
             * input backend when duplication is unsupported or access is lost. */
            freeDuplication();
            hr=initGdiCapture();
            updateTitle();
            if(SUCCEEDED(hr))ok=captureGdiFrame();
        } else {
            ok=frameAvailable;
        }
    } else {
        ok=captureGdiFrame();
    }
    /* No new frame is normal for duplication when the screen is static.
     * Keep presenting the latest frame to maintain ShadowPlay compatibility. */
    BOOL warningNow=!ok&&!duplication;
    if(captureWarning!=warningNow){captureWarning=warningNow;updateTitle();}
    return ok;
}
static const char vertexCode[] =
    "struct V { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };"
    "V main(uint id:SV_VertexID) { V o;"
    "float2 uv=float2((id<<1)&2,id&2);"
    "o.pos=float4(uv*float2(2,-2)+float2(-1,1),0,1); o.uv=uv; return o; }";
static const char pixelCode[] =
    "Texture2D frame:register(t0); SamplerState smp:register(s0);"
    "float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET {"
    "return float4(frame.Sample(smp,uv).rgb,1); }";

static HRESULT initD3D(void) {
    HRESULT hr=CreateDXGIFactory1(&IID_IDXGIFactory1,(void**)&factory);
    if(FAILED(hr)) return hr;
    IDXGIAdapter1 *chosen=NULL, *ad=NULL;
    DXGI_ADAPTER_DESC1 desc;
    /* Explicitly request a hardware NVIDIA adapter if present. */
    for(UINT i=0; IDXGIFactory1_EnumAdapters1(factory,i,&ad)==S_OK;i++) {
        if(SUCCEEDED(IDXGIAdapter1_GetDesc1(ad,&desc)) &&
           desc.VendorId==0x10DE && !(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)) {
            chosen=ad; ad=NULL; break;
        }
        RELEASE(ad);
    }
    if(!chosen) return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    D3D_FEATURE_LEVEL requested[]={D3D_FEATURE_LEVEL_11_0}, actual;
    if(SUCCEEDED(IDXGIAdapter1_GetDesc1(chosen,&desc))) {
        wcsncpy(gpuName,desc.Description,127);gpuName[127]=0;
        renderLuid=desc.AdapterLuid;renderLuidValid=TRUE;
    }
    hr=D3D11CreateDevice((IDXGIAdapter*)chosen,D3D_DRIVER_TYPE_UNKNOWN,NULL,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
      requested,1,D3D11_SDK_VERSION,&device,&actual,&context);
    RELEASE(chosen);
    if(FAILED(hr)) return hr;
    DXGI_SWAP_CHAIN_DESC sd={0};
    sd.BufferDesc.Width=OUTPUT_WIDTH;
    sd.BufferDesc.Height=OUTPUT_HEIGHT;
    sd.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.SampleDesc.Count=1; sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount=2; sd.OutputWindow=window; sd.Windowed=TRUE;
    sd.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    hr=IDXGIFactory1_CreateSwapChain(factory,(IUnknown*)device,&sd,&swap);
    if(FAILED(hr)) return hr;
    IDXGIFactory1_MakeWindowAssociation(factory,window,DXGI_MWA_NO_ALT_ENTER);
    ID3DBlob *code=NULL,*errors=NULL;
    hr=D3DCompile(vertexCode,sizeof(vertexCode)-1,NULL,NULL,NULL,"main","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    RELEASE(errors);
    if(FAILED(hr)){RELEASE(code);return hr;}
    hr=ID3D11Device_CreateVertexShader(device,ID3D10Blob_GetBufferPointer(code),ID3D10Blob_GetBufferSize(code),NULL,&vs);
    RELEASE(code);
    if(FAILED(hr))return hr;
    hr=D3DCompile(pixelCode,sizeof(pixelCode)-1,NULL,NULL,NULL,"main","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    RELEASE(errors);
    if(FAILED(hr)){RELEASE(code);return hr;}
    hr=ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code),ID3D10Blob_GetBufferSize(code),NULL,&ps);
    RELEASE(code);
    if(FAILED(hr))return hr;
    D3D11_SAMPLER_DESC ss={0};
    ss.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    ss.AddressU=ss.AddressV=ss.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    ss.ComparisonFunc=D3D11_COMPARISON_NEVER;
    ss.MaxAnisotropy=1;
    ss.MaxLOD=D3D11_FLOAT32_MAX;
    return ID3D11Device_CreateSamplerState(device,&ss,&sampler);
}

static HRESULT ensureTarget(void) {
    /* The swap chain was created explicitly at 1920x1080. Never resize it
     * because the source monitor, preview window, or background mode changes. */
    if(target) {
        resizePending=FALSE;
        return (outW==OUTPUT_WIDTH && outH==OUTPUT_HEIGHT)?S_OK:E_FAIL;
    }
    ID3D11Texture2D *back=NULL;
    HRESULT hr=IDXGISwapChain_GetBuffer(swap,0,&IID_ID3D11Texture2D,(void**)&back);
    if(SUCCEEDED(hr)) {
        D3D11_TEXTURE2D_DESC actual={0};
        ID3D11Texture2D_GetDesc(back,&actual);
        if(actual.Width!=OUTPUT_WIDTH || actual.Height!=OUTPUT_HEIGHT)hr=E_FAIL;
        else hr=ID3D11Device_CreateRenderTargetView(device,(ID3D11Resource*)back,NULL,&target);
    }
    RELEASE(back);
    if(SUCCEEDED(hr)){outW=OUTPUT_WIDTH;outH=OUTPUT_HEIGHT;resizePending=FALSE;}
    return hr;
}

static HRESULT drawFrame(void) {
    if(resizePending || !target) {
        HRESULT hr=ensureTarget();
        if(hr!=S_OK)return hr;
    }
    if(!target) return S_FALSE;
    FLOAT clear[4]={0,0,0,1};
    ID3D11DeviceContext_OMSetRenderTargets(context,1,&target,NULL);
    BOOL haveFrame=captureFrame();
    if(!haveFrame || (LONGLONG)capW*outH!=(LONGLONG)capH*outW)
        ID3D11DeviceContext_ClearRenderTargetView(context,target,clear);
    if(haveFrame) {
        float sx=(float)outW/capW, sy=(float)outH/capH, scale=sx<sy?sx:sy;
        D3D11_VIEWPORT vp={(outW-capW*scale)*0.5f,(outH-capH*scale)*0.5f,
          capW*scale,capH*scale,0,1};
        ID3D11DeviceContext_RSSetViewports(context,1,&vp);
        ID3D11DeviceContext_IASetPrimitiveTopology(context,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_VSSetShader(context,vs,NULL,0);
        ID3D11DeviceContext_PSSetShader(context,ps,NULL,0);
        ID3D11DeviceContext_PSSetShaderResources(context,0,1,&view);
        ID3D11DeviceContext_PSSetSamplers(context,0,1,&sampler);
        ID3D11DeviceContext_Draw(context,3,0);
    }
    return IDXGISwapChain_Present(swap,0,0);
}

static void setExclusion(BOOL enable) {
    if(SetWindowDisplayAffinity(window,enable?0x11:WDA_NONE)) {
        captureExcluded=enable;excludeSupported=TRUE;
    } else {
        captureExcluded=FALSE;
        if(enable) MessageBoxW(window,L"Windows could not exclude this preview from capture. Use separate monitors.",titleBase,MB_OK|MB_ICONWARNING);
    }
    updateTitle();
}
static LRESULT CALLBACK wndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    if(taskbarCreated && msg==taskbarCreated) {trayIcon(NIM_ADD);return 0;}
    switch(msg) {
    case WM_TRAY:
        if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU)trayMenu();
        else if(lp==WM_LBUTTONDBLCLK)setMode(PREVIEW_NORMAL);
        return 0;
    case WM_HOTKEY:
        if(wp==GLOBAL_TOGGLE_HOTKEY)toggleBackground();
        return 0;
    case WM_SYSCOMMAND:
        if((wp&0xfff0)==SC_MINIMIZE){setMode(PREVIEW_PARKED);return 0;}
        if((wp&0xfff0)==SC_RESTORE && previewMode!=PREVIEW_NORMAL){setMode(PREVIEW_NORMAL);return 0;}
        break;
    case WM_NCHITTEST:if(isClickThrough())return HTTRANSPARENT;break;
    case WM_MOUSEACTIVATE:if(isClickThrough())return MA_NOACTIVATE;break;
    case WM_ERASEBKGND:return 1;
    case WM_SIZE:if(previewMode==PREVIEW_NORMAL || !target)resizePending=TRUE;return 0;
    case WM_DISPLAYCHANGE:displaysChanged=TRUE;return 0;
    case WM_KEYDOWN:
        if(lp&(1L<<30))return 0;
        switch(wp) {
        case VK_F1:help();return 0;
        case VK_F6:
            if(count>1) {
                source=(source+1)%count;
                if(source==destination){destination=(source+1)%count;positionWindow();}
                if(captureExcluded)setExclusion(FALSE);
                HRESULT hr=initCapture();if(FAILED(hr)){report(L"Could not switch source monitor.",hr);DestroyWindow(hwnd);}
            }
            return 0;
        case VK_F7:
            if(count>1) {
                int next=(destination+1)%count;
                if(next==source) {
                    source=destination;
                    HRESULT hr=initCapture();if(FAILED(hr)){report(L"Could not switch source monitor.",hr);DestroyWindow(hwnd);return 0;}
                }
                destination=next;positionWindow();updateTitle();
            }
            return 0;
        case VK_F8:
            if(count>1) {
                MessageBoxW(hwnd,L"Self-exclusion is only needed for a single display.\nUse F6/F7 to choose different monitors.",titleBase,MB_OK|MB_ICONINFORMATION);
            } else {
                if(!captureExcluded) {
                    if(MessageBoxW(hwnd,L"Experimental: hiding the preview from screen capture may also prevent ShadowPlay from seeing it.\n\nEnable anyway?",titleBase,MB_YESNO|MB_ICONWARNING)==IDYES)setExclusion(TRUE);
                } else setExclusion(FALSE);
            }
            return 0;
        case VK_F10:showCursor=!showCursor;captureReinit=TRUE;updateTitle();return 0;
        case VK_F11:
            startupReady=FALSE;updateTitle();
            if(previewMode!=PREVIEW_NORMAL)setMode(PREVIEW_NORMAL);
            else {fullscreen=!fullscreen;positionWindow();}
            return 0;
        case VK_F12:toggleBackground();return 0;
        case VK_ESCAPE:
            startupReady=FALSE;updateTitle();
            if(previewMode!=PREVIEW_NORMAL)setMode(PREVIEW_NORMAL);
            else if(fullscreen){fullscreen=FALSE;positionWindow();}
            else DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_DESTROY:
        if(trayReady)trayIcon(NIM_DELETE);
        if(hotkeyReady)UnregisterHotKey(hwnd,GLOBAL_TOGGLE_HOTKEY);
        running=FALSE;PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

static void cleanup(void) {
    if(context) ID3D11DeviceContext_ClearState(context);
    freeCapture(); RELEASE(target); RELEASE(sampler); RELEASE(ps); RELEASE(vs);
    RELEASE(swap); RELEASE(context); RELEASE(device); RELEASE(factory);
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE previous,LPSTR cmd,int show) {
    (void)previous;(void)show;
    BOOL launchAtStartup=strstr(cmd,"--startup")!=NULL;
    HANDLE instanceMutex=CreateMutexW(NULL,FALSE,L"Local\\viylixia.qxndelle.desktop.Instance");
    if(instanceMutex && GetLastError()==ERROR_ALREADY_EXISTS) {
        CloseHandle(instanceMutex);
        if(!launchAtStartup)MessageBoxW(NULL,L"qxndelle desktop is already running. Use the tray icon or Ctrl+Alt+F12 to restore the preview.",
            titleBase,MB_OK|MB_ICONINFORMATION);
        return 0;
    }
    if(launchAtStartup)Sleep(3000); /* give Explorer and displays time to initialize */
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(!refreshMonitors()) {report(L"No Windows display was found.",E_FAIL);return 1;}
    fullscreen=count>1;
    WNDCLASSEXW wc={0};
    wc.cbSize=sizeof(wc);wc.lpfnWndProc=wndProc;wc.hInstance=instance;
    wc.lpszClassName=L"ScreenMirror_D3D11";wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    appIconLarge=LoadIconW(instance,MAKEINTRESOURCEW(IDI_QXNDELLE));
    appIconSmall=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(IDI_QXNDELLE),IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
    if(!appIconLarge)appIconLarge=LoadIconW(NULL,IDI_APPLICATION);
    if(!appIconSmall)appIconSmall=appIconLarge;
    wc.hIcon=appIconLarge;wc.hIconSm=appIconSmall;
    wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
    if(!RegisterClassExW(&wc)){report(L"Could not register the preview window.",HRESULT_FROM_WIN32(GetLastError()));return 1;}
    window=CreateWindowExW(0,wc.lpszClassName,titleBase,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,960,540,NULL,NULL,instance,NULL);
    if(!window){report(L"Could not create the preview window.",HRESULT_FROM_WIN32(GetLastError()));return 1;}
    HRESULT hr=initD3D();
    if(FAILED(hr)){report(L"Could not initialize Direct3D 11 on the NVIDIA GPU. Make sure your NVIDIA driver is installed and the GPU is enabled.",hr);cleanup();DestroyWindow(window);return 1;}
    hr=initCapture();
    if(FAILED(hr)){report(L"Could not start desktop capture.",hr);cleanup();DestroyWindow(window);return 1;}
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    hotkeyReady=RegisterHotKey(window,GLOBAL_TOGGLE_HOTKEY,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F12);
    trayIcon(NIM_ADD);
    if(launchAtStartup && (trayReady||hotkeyReady)) {
        previewMode=count>1?PREVIEW_READY:PREVIEW_PARKED;
        positionWindow();updateTitle();
    } else {
        positionWindow();updateTitle();ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
    }
    if(count==1 && !launchAtStartup) {
        MessageBoxW(window,L"Only one display was detected. The preview will normally capture itself.\n\nFor the best results use an extended second screen. You can experiment with F8 self-exclusion, but it may also interfere with NVIDIA capture.",titleBase,MB_OK|MB_ICONWARNING);
    }
    if(!launchAtStartup && count>1 && (trayReady||hotkeyReady) && strstr(cmd,"--manual")==NULL) {
        startupReady=TRUE;
        startupDeadline=GetTickCount64()+READY_DEADLINE_MS;
        updateTitle();
    }
    LARGE_INTEGER frequency,now,nextFrame;
    QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&nextFrame);
    /* Windows 10+ high-resolution waitable timer for consistent 60 FPS
     * scheduling without constant 1ms polling. Use the existing message-aware
     * timing path if the high-resolution timer is unsupported. */
    HANDLE frameTimer=CreateWaitableTimerExW(NULL,NULL,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
        TIMER_MODIFY_STATE|SYNCHRONIZE);
    BOOL timerPeriodSet=FALSE;
    if(!frameTimer)timerPeriodSet=timeBeginPeriod(1)==TIMERR_NOERROR;
    LONGLONG period=frequency.QuadPart/OUTPUT_FPS;
    LONGLONG fractionalPeriod=frequency.QuadPart%OUTPUT_FPS;
    LONGLONG fraction=0;
    while(running) {
        MSG m;
        while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)) {
            if(m.message==WM_QUIT){running=FALSE;break;}
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        if(!running)break;
        if(displaysChanged) {
            displaysChanged=FALSE;
            if(!refreshMonitors()) {report(L"No connected displays.",E_FAIL);break;}
            if(count==1)fullscreen=FALSE;
            else if(captureExcluded)setExclusion(FALSE);
            positionWindow();
            hr=initCapture();
            if(FAILED(hr)){report(L"Could not restart capture after display changed.",hr);break;}
        }
        if(captureReinit) {
            captureReinit=FALSE;
            hr=initCapture();
            if(FAILED(hr)){report(L"Could not switch desktop capture mode.",hr);break;}
        }
        if(IsIconic(window)) {
            if(previewMode==PREVIEW_NORMAL)setMode(PREVIEW_PARKED);
            else ShowWindow(window,SW_RESTORE);
        }
        QueryPerformanceCounter(&now);
        LONGLONG remaining=nextFrame.QuadPart-now.QuadPart;
        if(remaining>0) {
            BOOL usedTimer=FALSE;
            if(frameTimer) {
                LARGE_INTEGER due;
                due.QuadPart=-(remaining*10000000+frequency.QuadPart-1)/frequency.QuadPart;
                if(due.QuadPart>=0)due.QuadPart=-1;
                if(SetWaitableTimer(frameTimer,&due,0,NULL,NULL,FALSE)) {
                    DWORD result=MsgWaitForMultipleObjectsEx(1,&frameTimer,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    usedTimer=result!=WAIT_FAILED;
                }
                if(!usedTimer) {
                    CancelWaitableTimer(frameTimer);
                    CloseHandle(frameTimer);frameTimer=NULL;
                    timerPeriodSet=timeBeginPeriod(1)==TIMERR_NOERROR;
                }
            }
            if(!usedTimer) {
                DWORD wait=(DWORD)((remaining*1000+frequency.QuadPart-1)/frequency.QuadPart);
                MsgWaitForMultipleObjectsEx(0,NULL,wait,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            }
            continue;
        }
        /* Fixed 60Hz deadlines with fractional QPC ticks carried forward, so
         * schedules don't drift. Never catch up in a burst after a slow frame. */
        if(now.QuadPart-nextFrame.QuadPart>=period){nextFrame=now;fraction=0;}
        nextFrame.QuadPart+=period;
        fraction+=fractionalPeriod;
        if(fraction>=OUTPUT_FPS){nextFrame.QuadPart++;fraction-=OUTPUT_FPS;}
        hr=drawFrame();
        if(FAILED(hr) && isClickThrough()) {
            /* The blt-model swap chain can be incompatible with layered
             * composition on some drivers. Undo the experiment immediately. */
            setMode(PREVIEW_NORMAL);
            MessageBoxW(window,L"Click-through mode was not compatible with this Direct3D presentation. The normal preview has been restored. Try Background or Compact mode from the tray.",titleBase,MB_OK|MB_ICONWARNING);
            hr=drawFrame();
        }
        if(FAILED(hr)) {report(L"Direct3D preview stopped. Reopen qxndelle desktop and try again.",hr);break;}
        BOOL nowOccluded=hr==DXGI_STATUS_OCCLUDED;
        if(occluded!=nowOccluded){occluded=nowOccluded;trayIcon(NIM_MODIFY);}
        if(startupReady) {
            ULONGLONG tick=GetTickCount64();
            if(tick>startupDeadline || count<2 || previewMode!=PREVIEW_NORMAL) {
                startupReady=FALSE;updateTitle();
            } else if(hr==S_OK && !captureWarning && target && GetForegroundWindow()==window) {
                if(!warmupStarted)warmupStarted=tick;
                if(tick-warmupStarted>=READY_WARMUP_MS) {
                    startupReady=FALSE;
                    setMode(PREVIEW_READY);
                }
            } else warmupStarted=0;
        }
        /* In parked/off-screen mode keep calling Present even if Windows marks
         * it occluded. NVIDIA may hook Present before Windows composites it. */
    }
    if(frameTimer){CancelWaitableTimer(frameTimer);CloseHandle(frameTimer);}
    if(timerPeriodSet)timeEndPeriod(1);
    cleanup(); if(IsWindow(window))DestroyWindow(window);
    if(instanceMutex)CloseHandle(instanceMutex);
    return 0;
}
