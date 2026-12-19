/*
 * qxndelle desktop 2.8.1 - Windows desktop-to-Direct3D 11 preview with click-through mode
 * No encoder, background service, network, admin access, or NVIDIA injection.
 * ShadowPlay compatibility must be tested on the user's actual NVIDIA driver.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <appmodel.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <d3d11.h>
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <stdio.h>
#include <wchar.h>
#include <stdint.h>
#include <string.h>
#include "CaptureClipboard.h"
#include "CaptureRegionSet.h"
#include "FrameGovernor.h"
#include "DetectionWarmup.h"
#include "PausePolicy.h"
#include "GameWatch.h"
#include "Toast.h"
#include "WinCapture.h"
#include "WinCapturePolicy.h"

__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;

#define MAX_MONITORS 32
#include "Looks.h"
static unsigned resolution,look;
static int pendingResolution=-1,adjust[6];
static BOOL hdrInput,gradeDirty=TRUE;
static ID3D11Buffer *gradeBuffer;
#define OUTPUT_WIDTH (widths[resolution])
#define OUTPUT_HEIGHT (heights[resolution])
#define OUTPUT_FPS 60
#define IDR_SHARING_LICENCE 102
#define IDI_QXNDELLE 101
#define DUP_STAGE_SLOTS 2
#define RELEASE(p) do { if (p) { (p)->lpVtbl->Release(p); (p) = NULL; } } while (0)
typedef struct { HMONITOR h; RECT rect; BOOL primary; wchar_t name[CCHDEVICENAME]; } Monitor;
static Monitor monitors[MAX_MONITORS];
static int count, source, destination;
/* ShadowPlay generally composites the system cursor itself. Don't draw a
 * duplicate into the mirrored frame unless the user explicitly requests it. */
static BOOL fullscreen = TRUE, showCursor = FALSE, running = TRUE;
static BOOL resizePending = TRUE, displaysChanged = FALSE, captureWarning = FALSE;
static BOOL preferDuplication=TRUE,preferWinCapture=FALSE,captureReinit=FALSE;
static BOOL wgcFallbackActive=FALSE;
static ULONGLONG winCaptureStarted=0;
static BOOL gamingMode=TRUE,shaderCompatibility=FALSE;
static PausePolicy pausePolicy={.automatic=1};
static BOOL capturePaused=FALSE,resumeFailed=FALSE,purpleNotifications=TRUE;
static FrameGovernor frameGovernor;
static BOOL readbackSaturated=FALSE,fastCopyDisabled=FALSE;
static DWORD originalCpuPriority=0;
static INT originalGpuPriority=0;
static BOOL gpuPriorityKnown=FALSE;
static BOOL frameAvailable=FALSE,duplicateSameAdapter=FALSE,renderLuidValid=FALSE;
static LUID renderLuid;
static ULONGLONG duplicateStarted=0, frameSerial=0;
static IDXGIOutputDuplication *duplication;
static BOOL duplicationFrameHeld=FALSE,duplicateSystemMemory=FALSE;
static BOOL directMemoryRejected=FALSE,directFallbackRequested=FALSE;
static unsigned directSlowFrames=0;
static ID3D11Device *dupDevice;
static ID3D11DeviceContext *dupContext;
typedef struct { ID3D11Texture2D *texture; ULONGLONG serial; BOOL pending; CaptureRegionSet boxes; } StageSlot;
static StageSlot stageSlots[DUP_STAGE_SLOTS];
static HICON appIconLarge,appIconSmall,appIconToast;
static BOOL captureExcluded = FALSE, excludeSupported = FALSE;
static HWND window;
static IDXGIFactory1 *factory;
static IDXGISwapChain *swap;
static ID3D11Device *device;
static ID3D11DeviceContext *context;
static ID3D11DeviceContext1 *context1;
static BOOL sourceViewBound=FALSE;
static ID3D11RenderTargetView *target;
static ID3D11Texture2D *backBuffer;
static BOOL pipelineConfigured=FALSE;
static unsigned shaderWarmupFrames=0;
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
#include "RestorePolicy.h"
static enum PreviewMode preferredMode=PREVIEW_READY;
static BOOL wantFullscreen=TRUE, wantExclusion=FALSE;
static enum PreviewMode previewMode=PREVIEW_NORMAL;
static BOOL occluded=FALSE, trayReady=FALSE, hotkeyReady=FALSE;
static BOOL readyLayered=FALSE, readyClipped=FALSE, startupReady=FALSE;
static LONG_PTR previousExStyle;
static DetectionWarmup warmup;
static UINT taskbarCreated;
#define WM_TRAY (WM_APP+1)
#define GLOBAL_TOGGLE_HOTKEY 101
#define PAUSE_HOTKEY 104
static BOOL pauseHotkeyReady;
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
#define MENU_CAPTURE_CLIPBOARD 216
#define MENU_OPEN_VIDEOS 217
#define MENU_CONTROL_PANEL 218
#define MENU_GAMING_PRIORITY 219
#define MENU_DETECT_NVIDIA 220
#define MENU_SHADER_COMPAT 221
#define MENU_PAUSE 222
#define MENU_AUTO_PAUSE 223
#define MENU_EDIT_GAMES 224
#define MENU_RELOAD_GAMES 225
#define MENU_PURPLE_NOTIFICATIONS 226
#define MENU_TEST_NOTIFICATION 227
#define MENU_WIN_CAPTURE 228
#define MENU_NO_BORDER 229
static UINT panelMessage;
static BOOL panelPending=FALSE;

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
    if(capturePaused)return L"Paused";
    if(winCaptureActive())return L"GPU direct (Windows)";
    if(duplication)return duplicateSameAdapter?L"GPU direct":duplicateSystemMemory?L"Direct memory":L"GPU async";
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
    if(capturePaused)
        swprintf(nid.szTip,128,L"qxndelle desktop | %ls",resumeFailed?L"Resume failed - retry":
            pausePolicy.manual?L"Manually paused":L"Paused for game");
    else
        swprintf(nid.szTip,128,L"qxndelle desktop | %dp60 | %ls | %ls%ls",OUTPUT_HEIGHT,
           gamingMode?(frameGovernor.reduced?L"Gaming priority":L"Smoothness priority"):L"Classic priority",captureName(),occluded?L" | Occluded":L"");
    BOOL result=Shell_NotifyIconW(operation,&nid);
    if(operation==NIM_ADD)trayReady=result;
    if(operation==NIM_DELETE)trayReady=FALSE;
}
static HRESULT releaseDesktopFrame(void);
static void setMode(enum PreviewMode mode);
static void beginDetection(void);
static void togglePause(void);
static void toggleAutoPause(void);
static void reloadGameWatch(void);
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
/* First interactive launch registers this build once per Windows user. */
static const wchar_t startupKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t startupValue[]=L"qxndelle desktop";
#include "SignIn.inc"
static BOOL startupEnabled(void) {
    if(taskKnown)return taskOn;
    HKEY key;
    LONG result=RegOpenKeyExW(HKEY_CURRENT_USER,startupKey,0,KEY_QUERY_VALUE,&key);
    if(result!=ERROR_SUCCESS)return FALSE;
    result=RegQueryValueExW(key,startupValue,NULL,NULL,NULL,NULL);
    RegCloseKey(key);
    return result==ERROR_SUCCESS;
}
static wchar_t packageFamily[128];
static BOOL setStartup(BOOL enable) {
    if(taskKnown){
        HRESULT hr=signInTask(enable);
        if(FAILED(hr)){
            wchar_t msg[144];
            swprintf(msg,144,L"Windows could not update the sign-in task (0x%08lX).",(unsigned long)hr);
            MessageBoxW(window,msg,titleBase,MB_OK|MB_ICONERROR);
        }
        return SUCCEEDED(hr);
    }
    HKEY key;
    LONG result;
    if(!enable) {
        result=RegOpenKeyExW(HKEY_CURRENT_USER,startupKey,0,KEY_SET_VALUE,&key);
        if(result==ERROR_SUCCESS) {
            result=RegDeleteValueW(key,startupValue);
            RegCloseKey(key);
        }
        if(result==ERROR_SUCCESS || result==ERROR_FILE_NOT_FOUND) return TRUE;
    } else {
        /* Run commands have a documented 260-character limit. */
        wchar_t path[MAX_PATH],command[MAX_PATH];
        DWORD length=packageFamily[0]?GetWindowsDirectoryW(path,MAX_PATH):GetModuleFileNameW(NULL,path,MAX_PATH);
        int written=-1;
        if(length&&length<MAX_PATH) {
            written=packageFamily[0]?
                swprintf(command,MAX_PATH,L"\"%ls\\explorer.exe\" \"shell:AppsFolder\\%ls!Desktop\"",path,packageFamily):
                swprintf(command,MAX_PATH,L"\"%ls\" --startup",path);
        }
        if(written<0||written>=MAX_PATH-1) {
            MessageBoxW(window,L"Move the EXE to a shorter permanent folder and try again.",
                titleBase,MB_OK|MB_ICONWARNING);
            return FALSE;
        }
        result=RegCreateKeyExW(HKEY_CURRENT_USER,startupKey,0,NULL,REG_OPTION_NON_VOLATILE,
            KEY_SET_VALUE,NULL,&key,NULL);
        if(result==ERROR_SUCCESS) {
            result=RegSetValueExW(key,startupValue,0,REG_SZ,(const BYTE*)command,
                (DWORD)((wcslen(command)+1)*sizeof(wchar_t)));
            RegCloseKey(key);
        }
        if(result==ERROR_SUCCESS) return TRUE;
    }
    wchar_t error[160];
    swprintf(error,160,L"Could not change Start with Windows (Windows error %ld).",result);
    MessageBoxW(window,error,titleBase,MB_OK|MB_ICONERROR);
    return FALSE;
}
static void toggleStartup(void) { (void)setStartup(!startupEnabled()); }
/* Purple-only notifications: off means silent; never send a legacy
 * Windows tray balloon if the custom notification cannot be displayed. */
static void notifyUser(const wchar_t *message) {
    if(purpleNotifications)toastShow(appIconToast?appIconToast:appIconLarge,message);
}
static void clipboardNotice(unsigned notice) {
    switch(notice) {
        case COPY_VIDEO:notifyUser(L"Video copied - Ctrl+V");break;
        case COPY_IMAGE:notifyUser(L"Screenshot copied - Ctrl+V");break;
        case COPY_IMAGE_FILE:notifyUser(L"Screenshot file copied");break;
        case COPY_WATCH_ERROR:notifyUser(L"Capture folder unavailable");break;
        case COPY_CLIPBOARD_ERROR:notifyUser(L"Capture saved; clipboard failed");break;
    }
}
static void toggleCaptureClipboard(void) {
    if(captureClipboardEnabled()) {
        captureClipboardStop();
        if(!captureClipboardSavePreference(FALSE))
            MessageBoxW(window,L"Clipboard copying is stopped for now, but Windows could not save the setting.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    if(MessageBoxW(window,L"Automatically copy newly saved NVIDIA-style videos and screenshots from your Videos folder? This replaces your clipboard when a capture finishes. Nothing is uploaded or deleted.",
        titleBase,MB_YESNO|MB_ICONINFORMATION)!=IDYES)return;
    if(!captureClipboardStart(window)) {
        MessageBoxW(window,L"Could not start monitoring the Videos folder.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    if(!captureClipboardSavePreference(TRUE))
        MessageBoxW(window,L"Clipboard copying is enabled for this session, but Windows could not save the setting.",titleBase,MB_OK|MB_ICONWARNING);
}
/* The native Rust menu is a separate, optional process. No pointers or
 * arbitrary commands are accepted by the control protocol. */
static void openControlPanel(BOOL reportMissing) {
    wchar_t path[MAX_PATH];
    DWORD length=GetModuleFileNameW(NULL,path,MAX_PATH);
    if(!length||length>=MAX_PATH)return;
    wchar_t *slash=wcsrchr(path,L'\\');
    const wchar_t panelName[]=L"qxndelle menu.exe";
    if(!slash || (size_t)(slash-path+1)+wcslen(panelName)>=MAX_PATH)return;
    wcscpy(slash+1,panelName);
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES) {
        if(reportMissing)MessageBoxW(window,L"The Rust menu was not found. Keep qxndelle menu.exe beside this renderer.",titleBase,MB_OK|MB_ICONINFORMATION);
        return;
    }
    HINSTANCE result=ShellExecuteW(window,L"open",path,NULL,NULL,SW_SHOWNORMAL);
    if((INT_PTR)result<=32 && reportMissing)
        MessageBoxW(window,L"Could not open the control panel.",titleBase,MB_OK|MB_ICONWARNING);
}
/* Lower only this application's scheduling priority. The GPU setting
 * is best-effort and drivers can reject it. No game/system tweaks. */
static const wchar_t gamingSettingsKey[]=L"Software\\viylixia.lol\\qxndelle desktop";
static void registerFirstLaunch(void) {
    DWORD configured=0,size=sizeof(configured);
    const wchar_t flag[]=L"StartupConfigured272";
    LONG result=RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,flag,RRF_RT_REG_DWORD,NULL,&configured,&size);
    if(result==ERROR_SUCCESS){
        /* An update may have moved the app. Preserve an explicit opt-out. */
        if(startupEnabled())(void)setStartup(TRUE);
        return;
    }
    if(result!=ERROR_FILE_NOT_FOUND)return;
    configured=1;
    /* Mark before configuring so a later manual opt-out always sticks. */
    if(RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,flag,REG_DWORD,&configured,sizeof(configured))==ERROR_SUCCESS)
        (void)setStartup(TRUE);
    else MessageBoxW(window,L"Could not save startup settings. Check Start with Windows in the tray.",titleBase,MB_OK|MB_ICONWARNING);
}
static void loadGamingMode(void) {
    toastLoadDisplay(gamingSettingsKey);
    DWORD value=1,size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GamingMode",RRF_RT_REG_DWORD,NULL,&value,&size)==ERROR_SUCCESS)
        gamingMode=value!=0;
    value=0;size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"ShaderCompatibility",RRF_RT_REG_DWORD,NULL,&value,&size)==ERROR_SUCCESS)
        shaderCompatibility=value!=0;
    value=1;size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"AutoPause",RRF_RT_REG_DWORD,NULL,&value,&size)==ERROR_SUCCESS)
        pausePolicy.automatic=value!=0;
    value=1;size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"PurpleOnlyNotifications",RRF_RT_REG_DWORD,NULL,&value,&size)==ERROR_SUCCESS)
        purpleNotifications=value!=0;
    value=0;size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GPUWindowsCapture",RRF_RT_REG_DWORD,NULL,&value,&size)==ERROR_SUCCESS)
        preferWinCapture=value!=0;
}
static void setWinCapturePreference(BOOL enabled) {
    wgcFallbackActive=FALSE;
    preferWinCapture=enabled;
    DWORD compatible=0;
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"CompatibleCapture",REG_DWORD,&compatible,sizeof(compatible));
    if(!enabled&&hdrInput){
        hdrInput=FALSE;gradeDirty=TRUE;DWORD off=0;
        RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"HdrToSdr",REG_DWORD,&off,sizeof(off));
    }
    DWORD value=enabled?1:0;
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GPUWindowsCapture",REG_DWORD,&value,sizeof(value));
}
static void setPurpleNotifications(BOOL enabled) {
    purpleNotifications=enabled;
    DWORD value=enabled?1:0;
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"PurpleOnlyNotifications",REG_DWORD,&value,sizeof(value));
    if(!enabled)toastClose();
}
static void toggleShaderCompatibility(void) {
    shaderCompatibility=!shaderCompatibility;
    DWORD value=shaderCompatibility?1:0;
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"ShaderCompatibility",REG_DWORD,&value,sizeof(value));
    updateTitle();
}
static void applyGamingPriority(void) {
    if(!originalCpuPriority) originalCpuPriority=GetPriorityClass(GetCurrentProcess());
    if(originalCpuPriority)
        SetPriorityClass(GetCurrentProcess(),(gamingMode&&frameGovernor.reduced)?BELOW_NORMAL_PRIORITY_CLASS:originalCpuPriority);
    if(device) {
        IDXGIDevice *dxDevice=NULL;
        if(SUCCEEDED(ID3D11Device_QueryInterface(device,&IID_IDXGIDevice,(void**)&dxDevice))) {
            if(!gpuPriorityKnown && SUCCEEDED(IDXGIDevice_GetGPUThreadPriority(dxDevice,&originalGpuPriority)))
                gpuPriorityKnown=TRUE;
            if(gpuPriorityKnown) {
                INT desired=(gamingMode&&frameGovernor.reduced)?(originalGpuPriority<-1?originalGpuPriority:-1):originalGpuPriority;
                IDXGIDevice_SetGPUThreadPriority(dxDevice,desired);
            }
            RELEASE(dxDevice);
        }
    }
}
static void toggleGamingPriority(void) {
    gamingMode=!gamingMode;
    if(!gamingMode && FAILED(releaseDesktopFrame()))captureReinit=TRUE;
    if(!gamingMode && duplicateSystemMemory)captureReinit=TRUE;
    governorReset(&frameGovernor,GetTickCount64());
    DWORD value=gamingMode?1:0;
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GamingMode",REG_DWORD,&value,sizeof(value));
    applyGamingPriority();
    /* Queued partial patches are still valid when changing modes;
     * drain them in sequence or supersede them with a full frame. */
    updateTitle();
}
#include "Studio.inc"
#define BORDER_TIMER 417
static void borderError(HRESULT hr){
    wchar_t text[600];
    const wchar_t *reason=L"Windows could not confirm the capture border setting.";
    switch(borderConsentStatus()){
    case 0:reason=L"Windows policy or system settings blocked borderless capture.";break;
    case 1:reason=L"Windows did not find the borderless capability for this copy.";break;
    case 2:reason=L"Borderless capture was declined. Check Screenshot borders in Windows privacy settings.";break;
    case 3:reason=L"Windows still requires consent. Retry from the registered app.";break;
    case 4:reason=L"Permission was granted, but the live session did not confirm the change.";break;
    }
    swprintf(text,600,L"%ls (0x%08lX)\n\n%ls\nGPU-direct and HDR settings are unchanged.",reason,(unsigned long)hr,packageFamily[0]?L"Check Settings > Privacy & security > Screenshot borders.":L"This renderer has no package identity. After recording, exit it, run Register.cmd and launch Qxndelle Desktop from Start.");
    MessageBoxW(window,text,titleBase,MB_OK|MB_ICONINFORMATION);
}
static void toggleBorder(void){
    if(borderPending())return;
    if(borderRequested() && (!winCaptureActive() || borderAccepted())){
        HRESULT hr=borderRestore();
        if(SUCCEEDED(hr))saveOption(L"HideWgcBorder",0);
        if(FAILED(hr))MessageBoxW(window,L"Windows could not restore the border live. Restart Qxndelle after finishing your clip.",titleBase,MB_OK|MB_ICONINFORMATION);
        else notifyUser(L"Windows capture border requested");
        return;
    }
    if(!winCaptureActive()){
        MessageBoxW(window,L"Resume capture and select GPU-direct capture (Windows) from the tray first.",titleBase,MB_OK|MB_ICONINFORMATION);
        return;
    }
    if(!SetTimer(window,BORDER_TIMER,150,NULL)){borderError(E_FAIL);return;}
    HRESULT hr=borderBegin();
    if(FAILED(hr)){KillTimer(window,BORDER_TIMER);borderError(hr);}
}
static void pollBorder(void){
    if(!borderPending()){KillTimer(window,BORDER_TIMER);return;}
    HRESULT hr=borderPoll();
    if(hr==E_PENDING && borderPending())return;
    KillTimer(window,BORDER_TIMER);
    if(FAILED(hr)){borderError(hr);return;}
    saveOption(L"HideWgcBorder",1);
    notifyUser(L"Borderless request accepted");
}

static void fallbackSDR(void){
    /* Never overwrite a user choice because a device is temporarily unavailable. */
    wgcFallbackActive=TRUE;
    preferWinCapture=FALSE;hdrInput=FALSE;gradeDirty=TRUE;preferDuplication=TRUE;
}
static enum PreviewMode restoredMode(void){
    return restoreMode(preferredMode,count,trayReady||hotkeyReady);
}
static void chooseMode(enum PreviewMode mode){
    if(capturePaused)return;
    setMode(mode);
    if(previewMode==mode){
        preferredMode=mode;
        saveOption(L"PreviewMode",mode);
    }
}
static void rememberDisplays(void){
    const wchar_t *keys[]={L"CaptureDisplay",L"PreviewDisplay"};
    const int indices[]={source,destination};
    for(int i=0;i<2;i++){
        const wchar_t *name=monitors[indices[i]].name;
        RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,keys[i],REG_SZ,name,(DWORD)((wcslen(name)+1)*sizeof(*name)));
    }
}
static int savedDisplay(const wchar_t *key){
    wchar_t name[CCHDEVICENAME]={0};DWORD bytes=sizeof(name);
    if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,key,RRF_RT_REG_SZ,NULL,name,&bytes)!=ERROR_SUCCESS)return -1;
    for(int i=0;i<count;i++)if(!lstrcmpiW(name,monitors[i].name))return i;
    return -1;
}
static void trayMenu(void) {
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    AppendMenuW(menu,MF_STRING,MENU_CONTROL_PANEL,L"Open control panel");
    studioMenu(menu);
    wchar_t pauseLabel[80];
    swprintf(pauseLabel,80,L"%ls%ls",capturePaused?(pausePolicy.manual?L"Resume capture":L"Resume anyway"):L"Pause capture",
        pauseHotkeyReady?L"\tCtrl+Alt+F8":L"");
    AppendMenuW(menu,MF_STRING,MENU_PAUSE,pauseLabel);
    AppendMenuW(menu,MF_STRING|(pausePolicy.automatic?MF_CHECKED:0),MENU_AUTO_PAUSE,L"Auto-pause for detected games");
    AppendMenuW(menu,MF_STRING,MENU_EDIT_GAMES,L"Edit auto-pause games");
    AppendMenuW(menu,MF_STRING,MENU_RELOAD_GAMES,L"Reload auto-pause games");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(capturePaused?MF_GRAYED:0),MENU_DETECT_NVIDIA,L"Detect NVIDIA (visible warm-up)");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_NORMAL?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_RESTORE,L"Restore preview");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_READY?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_READY,L"Click-through (recommended)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_READY_FULL?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_READY_FULL,L"Full-window click-through (fallback)");
    if(startupReady)AppendMenuW(menu,MF_STRING,MENU_CANCEL_READY,L"Cancel automatic Ready mode");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_PARKED?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_PARK,L"Background mode (F12)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_COMPACT?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_COMPACT,L"Compact preview (96 x 54)");
    AppendMenuW(menu,MF_STRING|(previewMode==PREVIEW_HIDDEN?MF_CHECKED:0)|(capturePaused?MF_GRAYED:0),MENU_HIDDEN,L"Fully off-screen (experimental)");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(gamingMode?MF_CHECKED:0),MENU_GAMING_PRIORITY,L"Adaptive gaming priority (smooth capture)");
    AppendMenuW(menu,MF_STRING|(shaderCompatibility?MF_CHECKED:0),MENU_SHADER_COMPAT,L"Shader compatibility (optional, extra GPU work)");
    if(wgcFallbackActive)AppendMenuW(menu,MF_GRAYED,0,L"Windows capture failed - fallback active");
    if(winCaptureActive()&&!packageFamily[0])AppendMenuW(menu,MF_GRAYED,0,L"Portable mode - use Register.cmd for border permission");
    AppendMenuW(menu,MF_STRING|(borderPending()?MF_GRAYED:0),MENU_NO_BORDER,
        borderPending()?L"Waiting for Windows permission...":borderRequested()?(winCaptureActive()?(borderAccepted()?L"Restore yellow border":L"Retry borderless permission"):L"Clear saved borderless preference"):L"Hide yellow border (keep GPU-direct)");
    AppendMenuW(menu,MF_STRING|(preferWinCapture?MF_CHECKED:0),MENU_WIN_CAPTURE,L"GPU-direct capture (Windows, experimental)");
    AppendMenuW(menu,MF_STRING|((preferDuplication&&!preferWinCapture)?MF_CHECKED:0),MENU_GPU_CAPTURE,L"Automatic GPU capture (DXGI)");
    AppendMenuW(menu,MF_STRING|((!preferDuplication&&!preferWinCapture)?MF_CHECKED:0),MENU_GDI_CAPTURE,L"Compatible capture (GDI)");
    AppendMenuW(menu,MF_STRING|(showCursor?MF_CHECKED:0),MENU_CURSOR,L"Draw extra mirrored cursor (normally OFF)");
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|(startupEnabled()?MF_CHECKED:0),MENU_START_WITH_WINDOWS,L"Start with Windows");
    AppendMenuW(menu,MF_STRING|(captureClipboardEnabled()?MF_CHECKED:0),MENU_CAPTURE_CLIPBOARD,L"Copy new NVIDIA captures to clipboard");
    AppendMenuW(menu,MF_STRING|(purpleNotifications?MF_CHECKED:0),MENU_PURPLE_NOTIFICATIONS,L"Purple notifications (on/off)");
    toastDisplayMenu(menu);
    AppendMenuW(menu,MF_STRING,MENU_TEST_NOTIFICATION,purpleNotifications?L"Test purple notification":L"Enable & test purple notification");
    AppendMenuW(menu,MF_STRING,MENU_OPEN_VIDEOS,L"Open Videos folder");
    AppendMenuW(menu,MF_STRING,MENU_HELP,L"Help");
    AppendMenuW(menu,MF_STRING,MENU_LICENCE,L"Sharing licence & Windows trust");
    AppendMenuW(menu,MF_STRING,MENU_EXIT,L"Exit qxndelle desktop");
    POINT point;GetCursorPos(&point);
    SetForegroundWindow(window);
    UINT selected=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,window,NULL);
    PostMessageW(window,WM_NULL,0,0);
    DestroyMenu(menu);
    if(studioAction(selected))return;
    if(toastSelectDisplay(selected,gamingSettingsKey,window)){
        notifyUser(L"Notification monitor updated");return;
    }
    switch(selected) {
    case MENU_PURPLE_NOTIFICATIONS:
    case MENU_TEST_NOTIFICATION:{
        if(selected==MENU_PURPLE_NOTIFICATIONS) {
            setPurpleNotifications(!purpleNotifications);
            if(!purpleNotifications)break;
        } else if(!purpleNotifications) {
            setPurpleNotifications(TRUE);
        }
        if(!toastShow(appIconToast?appIconToast:appIconLarge,L"Notifications enabled")) {
            wchar_t detail[192];
            swprintf(detail,192,L"Could not display the purple notification (Windows error %lu). Clipboard copying is still available.",(unsigned long)toastLastError());
            MessageBoxW(window,detail,titleBase,MB_OK|MB_ICONWARNING);
        }
        break;}
    case MENU_CONTROL_PANEL:openControlPanel(TRUE);break;
    case MENU_PAUSE:togglePause();break;
    case MENU_AUTO_PAUSE:toggleAutoPause();break;
    case MENU_EDIT_GAMES:
        if(!gameWatchEdit(window))MessageBoxW(window,L"Could not open auto-pause-games.txt. Check the app folder.",titleBase,MB_OK|MB_ICONWARNING);
        break;
    case MENU_RELOAD_GAMES:reloadGameWatch();break;
    case MENU_DETECT_NVIDIA:beginDetection();break;
    case MENU_SHADER_COMPAT:toggleShaderCompatibility();break;
    case MENU_GAMING_PRIORITY:toggleGamingPriority();break;
    case MENU_RESTORE:startupReady=FALSE;chooseMode(PREVIEW_NORMAL);break;
    case MENU_READY:startupReady=FALSE;chooseMode(PREVIEW_READY);break;
    case MENU_READY_FULL:startupReady=FALSE;chooseMode(PREVIEW_READY_FULL);break;
    case MENU_CANCEL_READY:chooseMode(PREVIEW_NORMAL);break;
    case MENU_PARK:startupReady=FALSE;chooseMode(PREVIEW_PARKED);break;
    case MENU_COMPACT:startupReady=FALSE;chooseMode(PREVIEW_COMPACT);break;
    case MENU_HIDDEN:startupReady=FALSE;chooseMode(PREVIEW_HIDDEN);break;
    case MENU_CURSOR:showCursor=!showCursor;saveOption(L"ExtraCursor",showCursor);captureReinit=TRUE;updateTitle();break;
    case MENU_LICENCE:showLicence();break;
    case MENU_START_WITH_WINDOWS:toggleStartup();break;
    case MENU_CAPTURE_CLIPBOARD:toggleCaptureClipboard();break;
    case MENU_OPEN_VIDEOS:captureClipboardOpenVideos(window);break;
    case MENU_NO_BORDER:toggleBorder();break;
    case MENU_WIN_CAPTURE:
        if(!preferWinCapture&&MessageBoxW(window,L"Try Windows Graphics Capture on the NVIDIA device? This can avoid application-side CPU readback on hybrid laptops. Windows may show a capture border. If unavailable, qxndelle returns to DXGI/GDI. Finish any active recording before changing capture methods.",titleBase,MB_YESNO|MB_ICONINFORMATION)!=IDYES)break;
        preferDuplication=TRUE;setWinCapturePreference(TRUE);captureReinit=TRUE;break;
    case MENU_GPU_CAPTURE:setWinCapturePreference(FALSE);preferDuplication=TRUE;captureReinit=TRUE;break;
    case MENU_GDI_CAPTURE:setWinCapturePreference(FALSE);preferDuplication=FALSE;saveOption(L"CompatibleCapture",1);captureReinit=TRUE;break;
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
        MONITORINFOEXW mi = {0}; mi.cbSize = sizeof(mi);
        if(GetMonitorInfoW(mon, (MONITORINFO*)&mi)) {
            lstrcpynW(monitors[count].name,mi.szDevice,CCHDEVICENAME);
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
    restorePair(count,savedDisplay(L"CaptureDisplay"),savedDisplay(L"PreviewDisplay"),&source,&destination);
    return TRUE;
}

static void updateTitle(void) {
    if(!window) return;
    wchar_t title[512];
    swprintf(title, 512,
        L"qxndelle desktop | %dx%d | %ls | %ls | Display %d%ls -> %d | 60 FPS target | F1 Help | %ls%ls%ls",
        OUTPUT_WIDTH,OUTPUT_HEIGHT,gpuName, captureName(), source+1, monitors[source].primary ? L" (main)" : L"",
        destination+1, startupReady?L"Warming up":modeName(), captureExcluded ? L" | Self-exclusion ON" : L"",
        captureWarning ? L" | Capture unavailable" : L"");
    SetWindowTextW(window, title);
    trayIcon(NIM_MODIFY);
}
static void help(void) {
    MessageBoxW(window,
        L"qxndelle desktop displays your chosen desktop in a Direct3D 11 window.\n\n"
        L"Choose resolution and color presets from the tray. F3 sends the selected replay shortcut.\n"
        L"Set NVIDIA Video Capture resolution to In-game/native. NVIDIA controls the saved file resolution.\n"
        L"Start with separate monitors in Windows Extend mode.\n"
        L"Click this preview, press Alt+Z for NVIDIA overlay, then Alt+F9 to record.\n"
        L"Detect NVIDIA shows a normal Direct3D preview for a short warm-up, then returns to click-through. Click the preview if it is not focused. This does not confirm NVIDIA recognition.\n"
        L"Shader compatibility (tray, off by default) uses a real shader draw every frame instead of the optimized copy path. Try only if regular capture is not recognized.\n"
        L"Start and stop recording yourself with the NVIDIA overlay. qxndelle desktop never sends recording commands.\n"
        L"Auto-pause releases the renderer when a detected game is running. Pause/Resume is available in the menu and tray. Finish any desktop recording first; pausing may interrupt that clip.\n"
        L"Use Ctrl+Alt+F12 or double-click the tray icon to restore it. Right-click the tray icon for alternate modes.\n"
        L"Click-through capture is experimental. NVIDIA may still require an active foreground application.\n"
        L"Start with Windows opens the menu at sign-in. Toggle it in the tray. Recording stays manual.\n"
        L"Enable Copy new NVIDIA captures to clipboard to paste newly saved Videos-folder captures. It replaces the clipboard after saving.\n\n"
        L"Automatic GPU capture attempts desktop duplication and falls back to GDI.\n"
        L"Adaptive gaming priority keeps the selected 60 FPS target and uses efficient copies. It requests lower scheduling priority only during healthy frame pacing, restores original priority if deadlines are missed, and never lowers the frame-rate target. Turn it off for classic capture.\n"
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
/* Keep the actual borderless preview at the output size when the destination
 * monitor has enough pixels. On smaller displays, fit the preview window
 * while retaining the selected D3D back buffer. */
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
    if(capturePaused || !window || count < 1) return;
    RECT r=monitors[destination].rect;
    int previewW,previewH;
    fitPreviewSize(&r,&previewW,&previewH);
    /* Cover the full destination only for recognition. The swap chain
       and capture texture retain their configured pixel dimensions. */
    if(startupReady && previewMode==PREVIEW_NORMAL && count>1){
        previewW=r.right-r.left;
        previewH=r.bottom-r.top;
    }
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
    if(fullscreen || startupReady) {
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
    if(capturePaused)return; /* Resume is an explicit separate action. */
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
/* Only explicit launch/detection actions show a foreground window.
 * Never steal focus repeatedly, manipulate NVIDIA, or start recording. */
static void beginDetection(void) {
    if(capturePaused)return;
    if(count<2 || (!trayReady&&!hotkeyReady)) {
        MessageBoxW(window,L"Automatic detection warm-up needs two extended displays and a working tray or restore shortcut. Use Restore preview for a manual test on one display.",titleBase,MB_OK|MB_ICONINFORMATION);
        return;
    }
    startupReady=TRUE;
    previewMode=PREVIEW_NORMAL;
    occluded=FALSE;
    if(IsIconic(window))ShowWindow(window,SW_RESTORE);
    positionWindow();
    ShowWindow(window,SW_SHOW);
    SetForegroundWindow(window);
    if(GetForegroundWindow()!=window) {
        FLASHWINFO info={sizeof(info),window,FLASHW_TRAY,3,0};
        FlashWindowEx(&info);
    }
    detectReset(&warmup,GetTickCount64());
    updateTitle();
}
static void toggleBackground(void) {
    chooseMode(previewMode==PREVIEW_NORMAL?(count>1?PREVIEW_READY:PREVIEW_PARKED):PREVIEW_NORMAL);
}
/* Hold the acquired desktop surface until the next acquisition, rather
 * than letting Windows repeatedly copy overlapping display updates while
 * the renderer sleeps. Release exactly once; never use the old surface
 * after releasing ownership. */
static HRESULT releaseDesktopFrame(void) {
    if(!duplicationFrameHeld)return S_OK;
    duplicationFrameHeld=FALSE;
    return duplication ? IDXGIOutputDuplication_ReleaseFrame(duplication) : E_FAIL;
}
static void unbindSourceView(void) {
    if(context && sourceViewBound) {
        ID3D11ShaderResourceView *nil=NULL;
        ID3D11DeviceContext_PSSetShaderResources(context,0,1,&nil);
        sourceViewBound=FALSE;
    }
}
/* Full overwrites never need old texture contents. D3D11.1 can let the
 * driver discard/rename busy storage instead of preserving overwritten
 * pixels. Older runtimes and classic mode keep the original upload. */
static void uploadCompleteFrame(const void *data,UINT pitch) {
    unbindSourceView();
    if(gamingMode && context1)
        ID3D11DeviceContext1_UpdateSubresource1(context1,(ID3D11Resource*)texture,
            0,NULL,data,pitch,0,D3D11_COPY_DISCARD);
    else
        ID3D11DeviceContext_UpdateSubresource(context,(ID3D11Resource*)texture,0,NULL,data,pitch,0);
}
static void freeDuplication(void) {
    (void)releaseDesktopFrame();
    for(int i=0;i<DUP_STAGE_SLOTS;i++) {
        RELEASE(stageSlots[i].texture);
        stageSlots[i].pending=FALSE;
        stageSlots[i].serial=0;
    }
    RELEASE(duplication);
    RELEASE(dupContext);
    RELEASE(dupDevice);
    duplicateSameAdapter=FALSE;duplicateSystemMemory=FALSE;
    directFallbackRequested=FALSE;directSlowFrames=0;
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
    winCaptureStop();winCaptureStarted=0;
    freeDuplication();
    freeGdiCapture();
    unbindSourceView();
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
/* Keep both non-blocking readback slots when needed. Never reduce queue
 * depth to save RAM; only skip allocating them when DXGI has already
 * placed the desktop in CPU-accessible system memory. */
static HRESULT allocateStaging(void) {
    D3D11_TEXTURE2D_DESC td={0};
    td.Width=(UINT)capW;td.Height=(UINT)capH;td.MipLevels=1;td.ArraySize=1;
    td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;td.SampleDesc.Count=1;
    td.Usage=D3D11_USAGE_STAGING;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    for(int i=0;i<DUP_STAGE_SLOTS;i++)if(!stageSlots[i].texture) {
        HRESULT hr=ID3D11Device_CreateTexture2D(dupDevice,&td,NULL,&stageSlots[i].texture);
        if(FAILED(hr))return hr;
    }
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
    duplicateSystemMemory=gamingMode&&!directMemoryRejected&&!duplicateSameAdapter&&dd.DesktopImageInSystemMemory;
    if(!duplicateSameAdapter&&!duplicateSystemMemory) {
        hr=allocateStaging();
        if(FAILED(hr))goto done;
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
    td.Format=hdrInput?DXGI_FORMAT_R16G16B16A16_FLOAT:DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count=1;td.Usage=D3D11_USAGE_DEFAULT;
    td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr=ID3D11Device_CreateTexture2D(device,&td,NULL,&texture);
    if(FAILED(hr)){
        if(hdrInput){fallbackSDR();notifyUser(L"HDR unavailable - SDR restored");return initCapture();}
        return hr;
    }
    hr=ID3D11Device_CreateShaderResourceView(device,(ID3D11Resource*)texture,NULL,&view);
    if(FAILED(hr)){
        if(hdrInput){fallbackSDR();notifyUser(L"HDR unavailable - SDR restored");return initCapture();}
        return hr;
    }
    if(preferWinCapture) {
        hr=winCaptureStart(monitors[source].h,device,context,(UINT)capW,(UINT)capH,showCursor,OUTPUT_FPS,td.Format);
        if(SUCCEEDED(hr)) {
            winCaptureStarted=GetTickCount64();captureWarning=FALSE;updateTitle();
            if(borderRequested()&&!borderAccepted())notifyUser(L"Border still required - retry in Settings");
            return S_OK;
        }
        BOOL wasHdr=hdrInput;
        fallbackSDR();
        notifyUser(L"GPU direct unavailable - DXGI fallback");
        if(wasHdr)return initCapture();
    }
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
    uploadCompleteFrame(pixels,capW*4);
    frameAvailable=TRUE;
    return TRUE;
}
/* Region metadata describes the desktop changes since the prior
 * successful acquisition, including coalesced frames. Include both ends
 * of moves conservatively. Any uncertainty falls back to a full copy. */
static CaptureRegionSet desktopRegions(const DXGI_OUTDUPL_FRAME_INFO *info) {
    CaptureRegionSet full=regionSetFull(capW,capH);
    if(!gamingMode || !frameAvailable || !info->TotalMetadataBufferSize)return full;
    RECT dirty[256];
    DXGI_OUTDUPL_MOVE_RECT moves[256];
    UINT bytes=0;
    CaptureRegionSet regions={0};
    HRESULT hr=IDXGIOutputDuplication_GetFrameDirtyRects(duplication,sizeof(dirty),dirty,&bytes);
    if(FAILED(hr)||bytes>sizeof(dirty)||bytes%sizeof(dirty[0]))return full;
    for(UINT i=0;i<bytes/sizeof(dirty[0]);i++) {
        RECT d=dirty[i];
        regionSetAdd(&regions,d.left,d.top,d.right,d.bottom,capW,capH);
    }
    if(regions.count && regionSetIsFull(regionSetFinish(regions,capW,capH),capW,capH))return full;
    bytes=0;
    hr=IDXGIOutputDuplication_GetFrameMoveRects(duplication,sizeof(moves),moves,&bytes);
    if(FAILED(hr)||bytes>sizeof(moves)||bytes%sizeof(moves[0]))return full;
    for(UINT i=0;i<bytes/sizeof(moves[0]);i++) {
        RECT d=moves[i].DestinationRect;
        regionSetAdd(&regions,d.left,d.top,d.right,d.bottom,capW,capH);
        LONG l=moves[i].SourcePoint.x,t=moves[i].SourcePoint.y;
        LONG w=d.right-d.left,h=d.bottom-d.top;
        if(w<=0||h<=0||l<0||t<0||l>capW-w||t>capH-h)return full;
        regionSetAdd(&regions,l,t,l+w,t+h,capW,capH);
    }
    return regionSetFinish(regions,capW,capH);
}
static D3D11_BOX toD3DBox(CaptureRegion r) {
    return (D3D11_BOX){(UINT)r.left,(UINT)r.top,0,(UINT)r.right,(UINT)r.bottom,1};
}
static void copyDesktopRegions(ID3D11DeviceContext *ctx,ID3D11Texture2D *dst,
        ID3D11Texture2D *src,CaptureRegionSet boxes) {
    if(regionSetIsFull(boxes,capW,capH)) {
        ID3D11DeviceContext_CopyResource(ctx,(ID3D11Resource*)dst,(ID3D11Resource*)src);
    } else for(unsigned i=0;i<boxes.count;i++) {
        D3D11_BOX box=toD3DBox(boxes.rect[i]);
        ID3D11DeviceContext_CopySubresourceRegion(ctx,(ID3D11Resource*)dst,0,box.left,box.top,0,
             (ID3D11Resource*)src,0,&box);
    }
}
static void uploadRegions(const void *pixels,UINT pitch,CaptureRegionSet boxes) {
    if(regionSetIsFull(boxes,capW,capH)) {
        uploadCompleteFrame(pixels,pitch);
    } else {
        unbindSourceView();
        for(unsigned i=0;i<boxes.count;i++) {
            D3D11_BOX box=toD3DBox(boxes.rect[i]);
            const BYTE *data=(const BYTE*)pixels+(size_t)box.top*pitch+(size_t)box.left*4;
            ID3D11DeviceContext_UpdateSubresource(context,(ID3D11Resource*)texture,
                0,&box,data,pitch,0);
        }
    }
}
/* A staging slot contains only the copied pixels. Newer overlapping plans
 * supersede older ones only if they cover every older rectangle. */
static HRESULT uploadStage(StageSlot *slot) {
    D3D11_MAPPED_SUBRESOURCE mapped={0};
    HRESULT hr=ID3D11DeviceContext_Map(dupContext,(ID3D11Resource*)slot->texture,
        0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&mapped);
    if(hr==DXGI_ERROR_WAS_STILL_DRAWING)return S_FALSE;
    if(FAILED(hr))return hr;
    uploadRegions(mapped.pData,mapped.RowPitch,slot->boxes);
    ID3D11DeviceContext_Unmap(dupContext,(ID3D11Resource*)slot->texture,0);
    frameAvailable=TRUE;
    slot->pending=FALSE;
    return S_OK;
}
static HRESULT drainStaging(void) {
    int older=0,newer=1;
    if(stageSlots[0].serial>stageSlots[1].serial){older=1;newer=0;}
    StageSlot *first=&stageSlots[older],*last=&stageSlots[newer];
    /* A newer complete frame or a newer patch covering the entire older
     * patch can replace that upload without losing any changed pixels. */
    if(last->pending && (regionSetIsFull(last->boxes,capW,capH) ||
        (gamingMode && first->pending && regionSetCovers(last->boxes,first->boxes)))) {
        HRESULT hr=uploadStage(last);
        if(FAILED(hr))return hr;
        if(hr==S_OK) {
            /* The newer pixels subsume the older pending patch. */
            if(first->pending && first->serial<last->serial)first->pending=FALSE;
            return S_OK;
        }
        if(!first->pending)return S_OK;
    }
    if(first->pending) {
        HRESULT hr=uploadStage(first);
        if(FAILED(hr))return hr;
        if(hr==S_FALSE)return S_OK;
    }
    if(last->pending) {
        HRESULT hr=uploadStage(last);
        if(FAILED(hr))return hr;
    }
    return S_OK;
}
static HRESULT captureDupFrame(void) {
    int freeSlot=-1;
    if(duplicateSystemMemory && directFallbackRequested) {
        directFallbackRequested=FALSE;
        directMemoryRejected=TRUE;
        /* In a congested driver, try the proven non-blocking staging
         * pipeline once. If allocation fails, retain direct access. Do
         * not recreate the duplication or NVIDIA presentation surface. */
        if(SUCCEEDED(allocateStaging())) {
            duplicateSystemMemory=FALSE;updateTitle();
        } else for(int i=0;i<DUP_STAGE_SLOTS;i++)RELEASE(stageSlots[i].texture);
    }
    if(!duplicateSameAdapter&&!duplicateSystemMemory) {
        HRESULT hr=drainStaging();
        if(FAILED(hr))return hr;
        for(int i=0;i<DUP_STAGE_SLOTS;i++)if(!stageSlots[i].pending){freeSlot=i;break;}
        /* Never block the rendering thread on a busy readback GPU. */
        if(freeSlot<0){readbackSaturated=TRUE;return S_FALSE;}
    }
    /* Release immediately before acquisition, after testing staging
     * availability, so a busy readback does not trigger wasted OS copies. */
    HRESULT hr=releaseDesktopFrame();
    if(FAILED(hr))return hr;
    DXGI_OUTDUPL_FRAME_INFO info={0};
    IDXGIResource *resource=NULL;
    ID3D11Texture2D *surface=NULL;
    hr=IDXGIOutputDuplication_AcquireNextFrame(duplication,0,&info,&resource);
    if(hr==DXGI_ERROR_WAIT_TIMEOUT)return S_FALSE;
    if(FAILED(hr))return hr;
    duplicationFrameHeld=TRUE;
    /* Pointer-only changes don't require another full desktop copy when the
     * app is leaving cursor compositing to ShadowPlay. */
    if(info.LastPresentTime.QuadPart!=0 || !frameAvailable) {
        CaptureRegionSet boxes=desktopRegions(&info);
        BOOL uploaded=FALSE;
        if(duplicateSystemMemory) {
            /* The OS already owns a CPU-accessible desktop buffer.
             * Avoid the GPU copy, flush, two staging allocations and
             * readback delay. Map is legal only for the advertised mode. */
            DXGI_MAPPED_RECT mapped={0};
            hr=IDXGIOutputDuplication_MapDesktopSurface(duplication,&mapped);
            if(SUCCEEDED(hr)) {
                if(mapped.pBits&&mapped.Pitch>=capW*4) {
                    uploadRegions(mapped.pBits,(UINT)mapped.Pitch,boxes);
                    frameAvailable=TRUE;uploaded=TRUE;
                }
                HRESULT unmapped=IDXGIOutputDuplication_UnMapDesktopSurface(duplication);
                if(FAILED(unmapped)){hr=unmapped;goto capture_done;}
            }
            if(!uploaded) {
                if(hr==DXGI_ERROR_ACCESS_LOST)goto capture_done;
                /* A driver that rejects direct access gets the existing
                 * two-slot asynchronous pipeline for this session. */
                duplicateSystemMemory=FALSE;directMemoryRejected=TRUE;
                hr=allocateStaging();
                if(FAILED(hr))goto capture_done;
                freeSlot=0;updateTitle();
                boxes=regionSetFull(capW,capH);
            }
        }
        if(!uploaded) {
            hr=IDXGIResource_QueryInterface(resource,&IID_ID3D11Texture2D,(void**)&surface);
            if(SUCCEEDED(hr)) {
                D3D11_TEXTURE2D_DESC td={0};
                ID3D11Texture2D_GetDesc(surface,&td);
                if(td.Width!=(UINT)capW||td.Height!=(UINT)capH||td.Format!=DXGI_FORMAT_B8G8R8A8_UNORM)
                    hr=DXGI_ERROR_UNSUPPORTED;
                else if(duplicateSameAdapter) {
                    unbindSourceView();
                    copyDesktopRegions(context,texture,surface,boxes);
                    frameAvailable=TRUE;
                } else {
                    StageSlot *slot=&stageSlots[freeSlot];
                    copyDesktopRegions(dupContext,slot->texture,surface,boxes);
                    slot->boxes=boxes;
                    slot->pending=TRUE;slot->serial=++frameSerial;
                    ID3D11DeviceContext_Flush(dupContext);
                }
            }
        }
    }
capture_done:
    RELEASE(surface);RELEASE(resource);
    /* Classic mode keeps the previous release timing. Errors always
     * release ownership before switching capture backends. */
    if(!gamingMode || FAILED(hr)) {
        HRESULT releaseHr=releaseDesktopFrame();
        if(SUCCEEDED(hr))hr=releaseHr;
    }
    return hr;
}
static BOOL captureFrame(void) {
    if(!gamingMode)unbindSourceView();
    BOOL ok=FALSE;
    if(winCaptureActive()) {
        unbindSourceView();
        HRESULT hr=winCapturePoll(texture);
        if(hr==S_OK)frameAvailable=TRUE;
        if(!FAILED(hr) && !frameAvailable && borderPending()){
            /* A consent dialog is not a capture timeout. */
            winCaptureStarted=GetTickCount64();
            return FALSE;
        }
        if(!winCaptureFallback(FAILED(hr),frameAvailable,GetTickCount64()-winCaptureStarted))return frameAvailable;
        /* Return to the original input method without touching the
         * 1080p60 swapchain or the NVIDIA encoding session. Force a full
         * first DXGI frame because its dirty history is unrelated to WGC. */
        winCaptureStop();winCaptureStarted=0;frameAvailable=FALSE;
        BOOL wasHdr=hdrInput;
        fallbackSDR();preferDuplication=TRUE;
        if(wasHdr){notifyUser(L"HDR unavailable - SDR restored");captureReinit=TRUE;return FALSE;}
        hr=showCursor?DXGI_ERROR_UNSUPPORTED:initDuplication();
        if(FAILED(hr))hr=initGdiCapture();
        updateTitle();notifyUser(L"GPU direct unavailable - capture fallback");
        if(FAILED(hr)){captureWarning=TRUE;return FALSE;}
    }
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
    "Texture2D frame:register(t0);\n"
    "SamplerState smp:register(s0);\n"
    "cbuffer GradeParams:register(b0){float4 grade;float4 tone;};\n"
    "float4 main(float4 p:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET {\n"
    " float3 c=frame.Sample(smp,uv).rgb;\n"
    " if(tone.z>0.5){\n"
    "   c=max(c,0.0);\n"
    "   float peak=max(c.r,max(c.g,c.b));\n"
    "   float roll=max(peak-0.65,0.0);\n"
    "   if(peak>0.65)c*=(0.65+0.35*roll/(0.35+roll))/max(peak,0.0001);\n"
    "   c=lerp(12.92*c,1.055*pow(max(c,0.0000001),1.0/2.4)-0.055,step(0.0031308,c));\n"
    " }\n"
    " float l=dot(c,float3(0.2126,0.7152,0.0722));\n"
    " c=lerp(float3(l,l,l),c,grade.y);\n"
    " c=(c-0.5)*grade.x+0.5+grade.z;\n"
    " c+=grade.w*float3(1.0,0.1,-1.0);\n"
    " c+=tone.x*(1.0-l)*(1.0-l)-tone.y*l*l;\n"
    " return float4(saturate(c),1.0);\n"
    "}\n";
/* The compiler is needed only during startup. Load the same system
 * D3DCompiler_47 used before, then release it after creating both shaders.
 * No external shader files, driver modifications or bytecode changes. */
static HRESULT compileShaders(void) {
    HMODULE compiler=LoadLibraryExW(L"d3dcompiler_47.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!compiler)return HRESULT_FROM_WIN32(GetLastError());
    FARPROC symbol=GetProcAddress(compiler,"D3DCompile");
    if(!symbol){HRESULT hr=HRESULT_FROM_WIN32(GetLastError());FreeLibrary(compiler);return hr;}
    pD3DCompile compile=NULL;
    _Static_assert(sizeof(compile)==sizeof(symbol),"Windows function pointer size");
    memcpy(&compile,&symbol,sizeof(compile));
    ID3DBlob *code=NULL,*errors=NULL;
    HRESULT hr=compile(vertexCode,sizeof(vertexCode)-1,NULL,NULL,NULL,"main","vs_4_0",
        D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    if(FAILED(hr))goto done;
    hr=ID3D11Device_CreateVertexShader(device,ID3D10Blob_GetBufferPointer(code),
        ID3D10Blob_GetBufferSize(code),NULL,&vs);
    RELEASE(code);RELEASE(errors);
    if(FAILED(hr))goto done;
    hr=compile(pixelCode,sizeof(pixelCode)-1,NULL,NULL,NULL,"main","ps_4_0",
        D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors);
    if(FAILED(hr))goto done;
    hr=ID3D11Device_CreatePixelShader(device,ID3D10Blob_GetBufferPointer(code),
        ID3D10Blob_GetBufferSize(code),NULL,&ps);
done:
    RELEASE(code);RELEASE(errors);
    FreeLibrary(compiler);
    return hr;
}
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
    /* Limit only the preview device queue. Keep the existing 60 Hz
     * scheduling and leave system and game presentation settings alone. */
    IDXGIDevice1 *queueDevice=NULL;
    if(SUCCEEDED(ID3D11Device_QueryInterface(device,&IID_IDXGIDevice1,(void**)&queueDevice))) {
        (void)IDXGIDevice1_SetMaximumFrameLatency(queueDevice,1);
        RELEASE(queueDevice);
    }
    /* Optional interface: if unavailable, uploadCompleteFrame uses D3D11.0. */
    (void)ID3D11DeviceContext_QueryInterface(context,&IID_ID3D11DeviceContext1,(void**)&context1);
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
    D3D11_BUFFER_DESC cb={0};cb.ByteWidth=sizeof(Grade);cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    hr=ID3D11Device_CreateBuffer(device,&cb,NULL,&gradeBuffer);
    if(FAILED(hr))return hr;
    gradeDirty=TRUE;
    hr=compileShaders();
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
    /* The swap chain uses the selected recording size. Never resize it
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
        if(actual.Width!=(UINT)OUTPUT_WIDTH || actual.Height!=(UINT)OUTPUT_HEIGHT)hr=E_FAIL;
        else {
            hr=ID3D11Device_CreateRenderTargetView(device,(ID3D11Resource*)back,NULL,&target);
            if(SUCCEEDED(hr)){backBuffer=back;back=NULL;}
        }
    }
    RELEASE(back);
    if(SUCCEEDED(hr)){outW=OUTPUT_WIDTH;outH=OUTPUT_HEIGHT;resizePending=FALSE;}
    return hr;
}

static HRESULT drawFrame(void) {
    readbackSaturated=FALSE;
    if(resizePending || !target) {
        HRESULT hr=ensureTarget();
        if(hr!=S_OK)return hr;
    }
    if(!target) return S_FALSE;
    BOOL haveFrame=captureFrame();
    BOOL graded=look||hdrInput||adjust[0]||adjust[1]||adjust[2]||adjust[3]||adjust[4]||adjust[5];
    if(gradeDirty){
        Grade g=makeGrade(look,adjust,hdrInput);
        ID3D11DeviceContext_UpdateSubresource(context,(ID3D11Resource*)gradeBuffer,0,NULL,&g,0,0);
        gradeDirty=FALSE;
    }
    /* Exact-size GPU desktop: use a copy instead of issuing a full-screen
     * raster draw. Keep the shader path for GDI, scaling and letterboxing. */
    if(!graded && gamingMode && !shaderCompatibility && !fastCopyDisabled && previewMode!=PREVIEW_NORMAL && shaderWarmupFrames>=60 && haveFrame && (duplication||winCaptureActive()) && backBuffer && capW==outW && capH==outH) {
        unbindSourceView();
        ID3D11DeviceContext_OMSetRenderTargets(context,0,NULL,NULL);
        ID3D11DeviceContext_CopyResource(context,(ID3D11Resource*)backBuffer,(ID3D11Resource*)texture);
        HRESULT fastPresent=IDXGISwapChain_Present(swap,0,0);
        if(SUCCEEDED(fastPresent))return fastPresent;
        /* A driver that rejects the copy presentation gets the original
         * shader path immediately, without changing resolution or window. */
        fastCopyDisabled=TRUE;
    }
    FLOAT clear[4]={0,0,0,1};
    ID3D11DeviceContext_OMSetRenderTargets(context,1,&target,NULL);
    if(!haveFrame || (LONGLONG)capW*outH!=(LONGLONG)capH*outW)
        ID3D11DeviceContext_ClearRenderTargetView(context,target,clear);
    if(haveFrame) {
        float sx=(float)outW/capW, sy=(float)outH/capH, scale=sx<sy?sx:sy;
        D3D11_VIEWPORT vp={(outW-capW*scale)*0.5f,(outH-capH*scale)*0.5f,
          capW*scale,capH*scale,0,1};
        ID3D11DeviceContext_RSSetViewports(context,1,&vp);
        if(!pipelineConfigured) {
            ID3D11DeviceContext_IASetPrimitiveTopology(context,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            ID3D11DeviceContext_VSSetShader(context,vs,NULL,0);
            ID3D11DeviceContext_PSSetShader(context,ps,NULL,0);
            ID3D11DeviceContext_PSSetSamplers(context,0,1,&sampler);
            ID3D11DeviceContext_PSSetConstantBuffers(context,0,1,&gradeBuffer);
            pipelineConfigured=TRUE;
        }
        ID3D11DeviceContext_PSSetShaderResources(context,0,1,&view);
        sourceViewBound=TRUE;
        ID3D11DeviceContext_Draw(context,3,0);
        if(shaderWarmupFrames<60)shaderWarmupFrames++;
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
    if(panelMessage && msg==panelMessage) {
        if((wp>=500&&wp<500+LOOK_COUNT)||(wp>=710&&wp<=712))return studioAction((UINT)wp);
        switch(wp) {
        case 0: { /* query state; magic marker identifies bridge v2 */
            unsigned status=1;
            if(!capturePaused&&isClickThrough())status|=2;
            if(captureClipboardEnabled())status|=4;
            if(startupEnabled())status|=8;
            if(captureWarning)status|=16;
            if(!capturePaused&&previewMode==PREVIEW_NORMAL)status|=32;
            if(!capturePaused) {
                if(winCaptureActive())status|=64;
                else if(duplication)status|=duplicateSameAdapter?64:128;
                else status|=256;
            }
            if(startupReady)status|=512;
            if(gamingMode)status|=1024;
            status|=2048;
            if(gamingMode&&frameGovernor.reduced)status|=4096;
            status|=8192;
            if(trayReady)status|=16384;
            if(duplicateSystemMemory)status|=32768;
            uint64_t extra=1u;
            if(capturePaused)extra|=2u;
            if(pausePolicy.automatic)extra|=4u;
            if(pausePolicy.gamePresent)extra|=8u;
            if(pausePolicy.manual)extra|=16u;
            if(pausePolicy.override)extra|=32u;
            if(pausePolicy.scanError)extra|=64u;
            if(resumeFailed)extra|=128u;
            extra|=256u; /* notification toggle capability */
            if(purpleNotifications)extra|=512u;
            if(winCaptureActive())extra|=1024u;
            extra|=(uint64_t)resolution<<11;
            extra|=1ull<<13;
            extra|=(uint64_t)look<<14;
            extra|=(uint64_t)replayMode<<18;
            extra|=1ull<<25; /* native border permission control */
            if(!packageFamily[0])extra|=1ull<<26;
            if(wgcFallbackActive)extra|=1ull<<27;
            if(borderRequested())extra|=1ull<<22;
            if(borderPending())extra|=1ull<<23;
            if(borderAccepted())extra|=1ull<<24;
            if(replayRegistered)extra|=1ull<<20;
            return (LRESULT)((extra<<32)|(0x51440000u|status));
        }
        case 1:chooseMode(PREVIEW_NORMAL);return 1;
        case 2:chooseMode(PREVIEW_READY);return 1;
        case 3:toggleStartup();return 1;
        case 4:toggleCaptureClipboard();return 1;
        case 5:DestroyWindow(hwnd);return 1;
        case 6:toggleGamingPriority();return 1;
        case 7:beginDetection();return 1;
        case 8:return 0x51440230u; /* optional detection capability marker */
        case 10:togglePause();return 1;
        case 11:toggleAutoPause();return 1;
        case 12:return gameWatchEdit(window)?1:0;
        case 13:reloadGameWatch();return 1;
        case 16:toggleBorder();return 1;
        case 14:
            setPurpleNotifications(!purpleNotifications);
            if(purpleNotifications)notifyUser(L"Notifications enabled");
            return 1;
        default:return 0;
        }
    }
    if(taskbarCreated && msg==taskbarCreated) {trayIcon(NIM_ADD);return 0;}
    switch(msg) {
    case WM_GAME_WATCH:
        if(pausePolicy.automatic&&(ULONG_PTR)lp==gameWatchGeneration()) {
            int before=pauseWanted(&pausePolicy);
            pauseObserve(&pausePolicy,(int)(INT_PTR)wp);
            if(before!=pauseWanted(&pausePolicy))updateTitle();
        }
        return 0;
    case WM_CAPTURE_CLIPBOARD:clipboardNotice((unsigned)wp);return 0;
    case WM_TRAY:
        if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU)trayMenu();
        else if(lp==WM_LBUTTONDBLCLK) {
            if(capturePaused)openControlPanel(TRUE);else setMode(PREVIEW_NORMAL);
        }
        return 0;
    case WM_TIMER:
        if(wp==BORDER_TIMER){pollBorder();return 0;}
        if(wp==416){
            static unsigned attempts;
            if(!trayReady){trayIcon(NIM_ADD);if(trayReady)registerReplay();}
            if(trayReady || ++attempts>=30)KillTimer(hwnd,416);
            return 0;
        }
        if(wp==REPLAY_TIMER){replayTick();return 0;}break;
    case WM_HOTKEY:
        if(wp==PAUSE_HOTKEY){togglePause();return 0;}
        if(wp==F3_ID){replayRequest();return 0;}
        if(wp==GLOBAL_TOGGLE_HOTKEY) {
            if(capturePaused)togglePause();else toggleBackground();
        }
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
        if(capturePaused || (lp&(1L<<30)))return 0;
        switch(wp) {
        case VK_F1:help();return 0;
        case VK_F6:
            if(count>1) {
                source=(source+1)%count;
                if(source==destination){destination=(source+1)%count;positionWindow();}
                rememberDisplays();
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
                destination=next;rememberDisplays();positionWindow();updateTitle();
            }
            return 0;
        case VK_F8:
            if(count>1) {
                MessageBoxW(hwnd,L"Self-exclusion is only needed for a single display.\nUse F6/F7 to choose different monitors.",titleBase,MB_OK|MB_ICONINFORMATION);
            } else {
                if(!captureExcluded) {
                    if(MessageBoxW(hwnd,L"Experimental: hiding the preview from screen capture may also prevent ShadowPlay from seeing it.\n\nEnable anyway?",titleBase,MB_YESNO|MB_ICONWARNING)==IDYES)setExclusion(TRUE);
                } else setExclusion(FALSE);
                wantExclusion=captureExcluded;saveOption(L"SelfExclusion",wantExclusion);
            }
            return 0;
        case VK_F10:showCursor=!showCursor;saveOption(L"ExtraCursor",showCursor);captureReinit=TRUE;updateTitle();return 0;
        case VK_F11:
            startupReady=FALSE;updateTitle();
            if(previewMode!=PREVIEW_NORMAL)chooseMode(PREVIEW_NORMAL);
            else {wantFullscreen=fullscreen=!fullscreen;saveOption(L"Fullscreen",fullscreen);positionWindow();}
            return 0;
        case VK_F12:toggleBackground();return 0;
        case VK_ESCAPE:
            startupReady=FALSE;updateTitle();
            if(previewMode!=PREVIEW_NORMAL)chooseMode(PREVIEW_NORMAL);
            else if(fullscreen){wantFullscreen=fullscreen=FALSE;saveOption(L"Fullscreen",0);positionWindow();}
            else DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_DESTROY:
        toastClose();
        gameWatchStop();
        captureClipboardStop();
        if(trayReady)trayIcon(NIM_DELETE);
        cancelReplay();
        if(replayRegistered)UnregisterHotKey(hwnd,F3_ID);
        if(pauseHotkeyReady)UnregisterHotKey(hwnd,PAUSE_HOTKEY);
        if(hotkeyReady)UnregisterHotKey(hwnd,GLOBAL_TOGGLE_HOTKEY);
        running=FALSE;PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

static void cleanup(void) {
    if(context) ID3D11DeviceContext_ClearState(context);
    freeCapture(); RELEASE(target);RELEASE(backBuffer); RELEASE(sampler); RELEASE(gradeBuffer); RELEASE(ps); RELEASE(vs);
    RELEASE(swap);
    if(context)ID3D11DeviceContext_Flush(context);
    RELEASE(context1); RELEASE(context); RELEASE(device); RELEASE(factory);
    pipelineConfigured=FALSE;sourceViewBound=FALSE;shaderWarmupFrames=0;
    renderLuidValid=FALSE;gpuPriorityKnown=FALSE;outW=outH=0;resizePending=TRUE;
}
static void reloadGameWatch(void) {
    if(pausePolicy.automatic) {
        int result=gameWatchStart(window);
        pauseObserve(&pausePolicy,result);
        if(result<0)notifyUser(L"Game detection unavailable");
    }
    updateTitle();
}
static void toggleAutoPause(void) {
    if(!pausePolicy.automatic&&!trayReady&&!hotkeyReady) {
        MessageBoxW(window,L"Automatic pause needs a working tray or restore shortcut.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    DWORD enabled=!pausePolicy.automatic;
    pauseAutoSet(&pausePolicy,enabled);
    RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"AutoPause",REG_DWORD,&enabled,sizeof(enabled));
    if(enabled)reloadGameWatch();else gameWatchStop();
    updateTitle();
}
static void togglePause(void) {
    if(!capturePaused&&!trayReady&&!hotkeyReady) {
        MessageBoxW(window,L"Pause needs a working tray or restore shortcut so you can resume.",titleBase,MB_OK|MB_ICONWARNING);
        return;
    }
    pauseManualRequest(&pausePolicy,capturePaused);
    updateTitle();
}
static void suspendCapture(void) {
    capturePaused=TRUE;resumeFailed=FALSE;startupReady=FALSE;
    ShowWindow(window,SW_HIDE);
    disableReadyLayer();
    governorReset(&frameGovernor,GetTickCount64());
    applyGamingPriority();
    cleanup();captureWarning=FALSE;occluded=FALSE;
    updateTitle();
    notifyUser(pausePolicy.manual?L"Desktop capture paused":L"Game detected: capture paused");
}
static BOOL resumeCapture(void) {
    /* Recreate the original 1080p60 renderer, but do not steal focus or
     * restart the companion panel. A failed initialization remains paused. */
    BOOL displays=refreshMonitors();
    HRESULT hr=displays?initD3D():E_FAIL;
    if(SUCCEEDED(hr)) {
        governorReset(&frameGovernor,GetTickCount64());applyGamingPriority();
        hr=initCapture();
    }
    if(FAILED(hr)) {
        cleanup();pausePolicy.manual=1;resumeFailed=TRUE;captureWarning=TRUE;
        updateTitle();notifyUser(L"Could not resume capture");
        return FALSE;
    }
    capturePaused=FALSE;resumeFailed=FALSE;captureWarning=FALSE;
    captureReinit=FALSE;displaysChanged=FALSE;
    fullscreen=count>1&&wantFullscreen;
    if(captureExcluded!=(count==1&&wantExclusion))setExclusion(count==1&&wantExclusion);
    previewMode=PREVIEW_NORMAL; /* force positioning after hidden state */
    setMode(restoredMode());
    notifyUser(L"Desktop capture resumed");
    return TRUE;
}
int WINAPI WinMain(HINSTANCE instance,HINSTANCE previous,LPSTR cmd,int show) {
    (void)previous;(void)show;
    UINT32 familyLen=128;
    if(GetCurrentPackageFamilyName(&familyLen,packageFamily)!=ERROR_SUCCESS)packageFamily[0]=0;
    BOOL launchAtStartup=strstr(cmd,"--startup")!=NULL;
    BOOL launchFromPanel=strstr(cmd,"--detect")!=NULL;
    BOOL manual=strstr(cmd,"--manual")!=NULL;
    HANDLE instanceMutex=CreateMutexW(NULL,FALSE,L"Local\\viylixia.qxndelle.desktop.Instance");
    if(instanceMutex && GetLastError()==ERROR_ALREADY_EXISTS) {
        CloseHandle(instanceMutex);
        if(!launchAtStartup)MessageBoxW(NULL,L"qxndelle desktop is already running. Use the tray icon or Ctrl+Alt+F12 to restore the preview.",
            titleBase,MB_OK|MB_ICONINFORMATION);
        return 0;
    }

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
    /* Load the larger resource once; scale this rather than the tiny tray icon. */
    appIconToast=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(IDI_QXNDELLE),IMAGE_ICON,64,64,LR_SHARED);
    if(!appIconToast)appIconToast=appIconLarge;
    wc.hIcon=appIconLarge;wc.hIconSm=appIconSmall;
    wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);
    if(!RegisterClassExW(&wc)){report(L"Could not register the preview window.",HRESULT_FROM_WIN32(GetLastError()));return 1;}
    window=CreateWindowExW(0,wc.lpszClassName,titleBase,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,960,540,NULL,NULL,instance,NULL);
    if(!window){report(L"Could not create the preview window.",HRESULT_FROM_WIN32(GetLastError()));return 1;}
    loadGamingMode();loadStudio();
    if(hdrInput)preferWinCapture=TRUE;
    borderLoad(readOption(L"HideWgcBorder",0,1));
    preferDuplication=preferWinCapture||!readOption(L"CompatibleCapture",0,1);
    showCursor=readOption(L"ExtraCursor",0,1);
    preferredMode=(enum PreviewMode)readOption(L"PreviewMode",PREVIEW_READY,PREVIEW_READY_FULL);
    wantFullscreen=readOption(L"Fullscreen",1,1);
    fullscreen=count>1&&wantFullscreen;
    wantExclusion=readOption(L"SelfExclusion",0,1);
    if(count==1&&wantExclusion)setExclusion(TRUE);
    governorReset(&frameGovernor,GetTickCount64());
    HRESULT hr=S_OK;
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    panelMessage=RegisterWindowMessageW(L"viylixia.qxndelle.desktop.Control.v2");
    pauseHotkeyReady=RegisterHotKey(window,PAUSE_HOTKEY,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F8);
    hotkeyReady=RegisterHotKey(window,GLOBAL_TOGGLE_HOTKEY,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F12);
    trayIcon(NIM_ADD);
    if(packageFamily[0] && SUCCEEDED(signInTask(-1))){
        /* Retire only our legacy Run entry after confirming the task exists. */
        RegDeleteKeyValueW(HKEY_CURRENT_USER,startupKey,startupValue);
        DWORD configured=1;
        RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"StartupConfigured272",REG_DWORD,&configured,sizeof(configured));
    }else if(!launchAtStartup)registerFirstLaunch();
    if(!trayReady)SetTimer(window,416,1000,NULL);
    if(trayReady)registerReplay();
    if(captureClipboardPreference() && !captureClipboardStart(window))clipboardNotice(COPY_WATCH_ERROR);
    if(pausePolicy.automatic && (trayReady||hotkeyReady))reloadGameWatch();
    else if(!trayReady&&!hotkeyReady)pauseAutoSet(&pausePolicy,0);
    if(pauseWanted(&pausePolicy)) {
        capturePaused=TRUE;
        previewMode=restoredMode();
        updateTitle();notifyUser(L"Desktop capture paused");
    } else {
        hr=initD3D();
        if(FAILED(hr)){report(L"Could not initialize Direct3D 11 on the NVIDIA GPU. Make sure your NVIDIA driver is installed and the GPU is enabled.",hr);cleanup();DestroyWindow(window);return 1;}
        applyGamingPriority();
        hr=initCapture();
        if(FAILED(hr)){report(L"Could not start desktop capture.",hr);cleanup();DestroyWindow(window);return 1;}
        if((launchAtStartup || packageFamily[0] || (count<2&&(launchFromPanel||preferredMode!=PREVIEW_READY))) && (trayReady||hotkeyReady)) {
            previewMode=restoredMode();
            positionWindow();updateTitle();
        } else {
            positionWindow();updateTitle();ShowWindow(window,SW_SHOW);SetForegroundWindow(window);
        }
        if(count==1 && !launchAtStartup && !packageFamily[0] && !launchFromPanel) {
            MessageBoxW(window,L"Only one display was detected. The preview will normally capture itself.\n\nFor the best results use an extended second screen.",titleBase,MB_OK|MB_ICONWARNING);
        }
        if(!launchAtStartup && count>1 && (trayReady||hotkeyReady) && !manual)beginDetection();
    }
    panelPending=strstr(cmd,"--no-panel")==NULL;
    LARGE_INTEGER frequency,now,nextFrame;
    QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&nextFrame);
    /* Windows 10+ high-resolution waitable timer for consistent 60 FPS
     * scheduling without constant 1ms polling. Use the existing message-aware
     * timing path if the high-resolution timer is unsupported. */
    HANDLE frameTimer=CreateWaitableTimerExW(NULL,NULL,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
        TIMER_MODIFY_STATE|SYNCHRONIZE);
    BOOL timerPeriodSet=FALSE;
    if(!frameTimer&&!capturePaused)timerPeriodSet=timeBeginPeriod(1)==TIMERR_NOERROR;
    LONGLONG period=frequency.QuadPart/OUTPUT_FPS;
    LONGLONG fractionalPeriod=frequency.QuadPart%OUTPUT_FPS;
    LONGLONG fraction=0,previousFrameStart=0;
    while(running) {
        MSG m;
        while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)) {
            if(m.message==WM_QUIT){running=FALSE;break;}
            TranslateMessage(&m);DispatchMessageW(&m);
        }
        if(!running)break;
        if(pendingResolution>=0){
            unsigned next=(unsigned)pendingResolution;pendingResolution=-1;
            HRESULT changed=S_OK;
            if(swap){
                ID3D11DeviceContext_ClearState(context);sourceViewBound=FALSE;pipelineConfigured=FALSE;
                RELEASE(target);RELEASE(backBuffer);resizePending=TRUE;
                changed=IDXGISwapChain_ResizeBuffers(swap,2,widths[next],heights[next],DXGI_FORMAT_B8G8R8A8_UNORM,0);
            }
            if(SUCCEEDED(changed)){
                resolution=next;saveOption(L"Resolution",resolution);shaderWarmupFrames=0;
                if(!capturePaused)positionWindow();
                updateTitle();notifyUser(sizes[resolution]);
            }else notifyUser(L"Resolution change failed");
        }
        if(!capturePaused&&pauseWanted(&pausePolicy)&&(trayReady||hotkeyReady)) {
            if(frameTimer)CancelWaitableTimer(frameTimer);
            if(timerPeriodSet){timeEndPeriod(1);timerPeriodSet=FALSE;}
            suspendCapture();
        }
        if(capturePaused) {
            if(!pauseWanted(&pausePolicy)) {
                if(resumeCapture()) {
                    if(!frameTimer&&!timerPeriodSet)timerPeriodSet=timeBeginPeriod(1)==TIMERR_NOERROR;
                    QueryPerformanceCounter(&nextFrame);fraction=0;previousFrameStart=0;
                    continue;
                }
            }
            if(panelPending){panelPending=FALSE;openControlPanel(FALSE);}
            MsgWaitForMultipleObjectsEx(0,NULL,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
            continue;
        }
        if(displaysChanged) {
            displaysChanged=FALSE;
            if(!refreshMonitors()) {report(L"No connected displays.",E_FAIL);break;}
            fullscreen=count>1&&wantFullscreen;
            if(captureExcluded!=(count==1&&wantExclusion))setExclusion(count==1&&wantExclusion);
            if(!startupReady)previewMode=restoredMode();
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
        /* Fixed 60Hz deadlines with fractional QPC ticks carried forward.
         * If more than a third-frame late, rebase to avoid a short catch-up
         * burst. Ordinary small timer jitter does not change the cadence. */
        LONGLONG lateness=now.QuadPart-nextFrame.QuadPart;
        LONGLONG start=now.QuadPart;
        LONGLONG gap=previousFrameStart?start-previousFrameStart:period;
        previousFrameStart=start;
        if(lateness>period/3){nextFrame=now;fraction=0;}
        nextFrame.QuadPart+=period;
        fraction+=fractionalPeriod;
        if(fraction>=OUTPUT_FPS){nextFrame.QuadPart++;fraction-=OUTPUT_FPS;}
        hr=drawFrame();
        LARGE_INTEGER finished;
        QueryPerformanceCounter(&finished);
        /* Prefer smooth capture when congested. Only apply the lower
         * priority after healthy background frame pacing, then immediately
         * restore the original priority after repeated misses or readback
         * saturation. We cannot directly inspect NVIDIA's encoded FPS. */
        ULONGLONG tickNow=GetTickCount64();
        if(duplicateSystemMemory&&!directMemoryRejected) {
            if(finished.QuadPart-start>period*9/10) {
                if(++directSlowFrames>=3)directFallbackRequested=TRUE;
            } else directSlowFrames=0;
        }
        BOOL priorityChanged=FALSE;
        if(gamingMode && previewMode!=PREVIEW_NORMAL) {
            BOOL bad=lateness>period/3 || gap>period*5/4 ||
                finished.QuadPart-start>period*9/10 || readbackSaturated || FAILED(hr);
            priorityChanged=governorTick(&frameGovernor,tickNow,bad);
        } else {
            priorityChanged=frameGovernor.reduced!=0;
            governorReset(&frameGovernor,tickNow);
        }
        if(priorityChanged){applyGamingPriority();trayIcon(NIM_MODIFY);}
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
            if(count<2 || previewMode!=PREVIEW_NORMAL || (!trayReady&&!hotkeyReady)) {
                startupReady=FALSE;updateTitle();
            } else {
                /* Present() must actually succeed on the visible shader
                 * renderer. A timer alone is not evidence of valid rendering
                 * and none of these signals proves ShadowPlay recognized us. */
                BOOL good=hr==S_OK && !captureWarning && frameAvailable && target &&
                    GetForegroundWindow()==window;
                enum DetectionOutcome outcome=detectTick(&warmup,tickNow,good);
                if(outcome!=DETECT_WAIT) {
                    startupReady=FALSE;
                    setMode(restoredMode());
                    if(outcome==DETECT_TIMEOUT)
                        notifyUser(L"NVIDIA warm-up timed out");
                    else
                        notifyUser(L"Preview ready");
                }
            }
        }
        if(panelPending && !startupReady) {
            panelPending=FALSE;
            openControlPanel(FALSE);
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
