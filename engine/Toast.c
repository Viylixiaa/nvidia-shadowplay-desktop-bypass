/* One transient native GDI notification with a bounded compositor entrance. */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wchar.h>
#include "Toast.h"
#include <shellscalingapi.h>
#include "ToastRoute.h"
#define ROUTE_CAP 32
#define ROUTE_MENU 340
typedef struct {
    wchar_t names[ROUTE_CAP][32];
    HMONITOR handles[ROUTE_CAP];
    RECT rects[ROUTE_CAP];
    int count,primary;
} ToastDisplays;
static wchar_t selectedDevice[32];
static ToastDisplays menuDisplays;
static BOOL CALLBACK addDisplay(HMONITOR monitor,HDC dc,LPRECT bounds,LPARAM data) {
    (void)dc;(void)bounds;
    ToastDisplays *list=(ToastDisplays*)data;
    MONITORINFOEXW info={.cbSize=sizeof(info)};
    if(!GetMonitorInfoW(monitor,(MONITORINFO*)&info))return TRUE;
    int i=list->count++;
    list->handles[i]=monitor;list->rects[i]=info.rcMonitor;
    wcscpy(list->names[i],info.szDevice);
    if(info.dwFlags&MONITORINFOF_PRIMARY)list->primary=i;
    return list->count<ROUTE_CAP;
}
static void displays(ToastDisplays *list) {
    *list=(ToastDisplays){0};
    EnumDisplayMonitors(NULL,NULL,addDisplay,(LPARAM)list);
}
void toastLoadDisplay(const wchar_t *key) {
    DWORD bytes=sizeof(selectedDevice);
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"NotificationDisplay",RRF_RT_REG_SZ,NULL,selectedDevice,&bytes)!=ERROR_SUCCESS)
        selectedDevice[0]=0;
    selectedDevice[31]=0;
}
void toastDisplayMenu(HMENU parent) {
    HMENU choices=CreatePopupMenu();if(!choices)return;
    displays(&menuDisplays);
    AppendMenuW(choices,MF_STRING|(!selectedDevice[0]?MF_CHECKED:0),ROUTE_MENU,L"Follow active window");
    BOOL found=!selectedDevice[0];
    for(int i=0;i<menuDisplays.count;i++) {
        const wchar_t *name=menuDisplays.names[i];
        const wchar_t *number=name+wcslen(name);
        while(number>name&&number[-1]>=L'0'&&number[-1]<=L'9')number--;
        RECT r=menuDisplays.rects[i];
        wchar_t labelText[112];
        swprintf(labelText,112,L"Monitor %ls%ls  (%ld x %ld)",*number?number:name,
            i==menuDisplays.primary?L" - main":L"",r.right-r.left,r.bottom-r.top);
        BOOL checked=!wcscmp(selectedDevice,name);
        if(checked)found=TRUE;
        AppendMenuW(choices,MF_STRING|(checked?MF_CHECKED:0),ROUTE_MENU+1+i,labelText);
    }
    if(!found)AppendMenuW(choices,MF_GRAYED|MF_CHECKED,0,L"Saved display disconnected - using main");
    if(!AppendMenuW(parent,MF_POPUP,(UINT_PTR)choices,L"Notification monitor"))DestroyMenu(choices);
}
BOOL toastSelectDisplay(UINT command,const wchar_t *key,HWND owner) {
    if(command<ROUTE_MENU||command>ROUTE_MENU+(UINT)menuDisplays.count)return FALSE;
    toastClose();
    if(command==ROUTE_MENU)selectedDevice[0]=0;
    else wcscpy(selectedDevice,menuDisplays.names[command-ROUTE_MENU-1]);
    if(RegSetKeyValueW(HKEY_CURRENT_USER,key,L"NotificationDisplay",REG_SZ,selectedDevice,
            (DWORD)((wcslen(selectedDevice)+1)*sizeof(wchar_t)))!=ERROR_SUCCESS)
        MessageBoxW(owner,L"The monitor changed for this session only. Windows could not save the choice.",L"qxndelle desktop",MB_OK|MB_ICONWARNING);
    return TRUE;
}
static HMONITOR notificationMonitor(HWND foreground) {
    HMONITOR focus=MonitorFromWindow(foreground,MONITOR_DEFAULTTOPRIMARY);
    if(!selectedDevice[0])return focus;
    ToastDisplays list;displays(&list);
    int i=toastRoute(selectedDevice,(const wchar_t (*)[32])list.names,list.count,-1,list.primary);
    return i>=0?list.handles[i]:MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY);
}

#include "ToastMotion.h"
#define TOAST_LIFETIME_TIMER 1
#define TOAST_MOTION_TIMER 2
#define TOAST_HOLD_MS 4000
#define TOAST_OPACITY 245
static HWND toast;
static HICON toastIcon;
static wchar_t titleText[96];
static UINT dpi=96;
static int toastX,toastY,slideDistance;
static ULONGLONG motionStart;
static DWORD lastToastError;
DWORD toastLastError(void){return lastToastError;}
static int px(int n){return MulDiv(n,(int)dpi,96);}
static void fill(HDC dc,RECT r,COLORREF color) {
    HBRUSH b=CreateSolidBrush(color);if(b){FillRect(dc,&r,b);DeleteObject(b);}
}
static void label(HDC dc,const wchar_t *text,RECT rect,int size,int weight,COLORREF color,UINT flags) {
    HFONT font=CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HGDIOBJ old=font?SelectObject(dc,font):NULL;
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,text,-1,&rect,flags|DT_NOPREFIX);
    if(font){SelectObject(dc,old);DeleteObject(font);}
}
static LRESULT CALLBACK toastProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    switch(msg) {
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_NCHITTEST:return HTTRANSPARENT;
    case WM_ERASEBKGND:return 1;
    case WM_TIMER:
        if(wp==TOAST_LIFETIME_TIMER){DestroyWindow(hwnd);return 0;}
        if(wp==TOAST_MOTION_TIMER) {
            ULONGLONG elapsed=GetTickCount64()-motionStart;
            ToastMotion m=toastMotion(elapsed>=TOAST_ENTER_MS?TOAST_ENTER_MS:(unsigned)elapsed,slideDistance);
            BOOL moved=SetWindowPos(hwnd,NULL,toastX+m.offset,toastY,0,0,
                                    SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOOWNERZORDER);
            BOOL faded=SetLayeredWindowAttributes(hwnd,0,(BYTE)(m.alpha<24?24:(m.alpha*TOAST_OPACITY/255u)),LWA_ALPHA);
            if(m.finished||!moved||!faded) {
                KillTimer(hwnd,TOAST_MOTION_TIMER);
                SetWindowPos(hwnd,NULL,toastX,toastY,0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
                SetLayeredWindowAttributes(hwnd,0,TOAST_OPACITY,LWA_ALPHA);
            }
            return 0;
        }
        break;
    case WM_DESTROY:
        KillTimer(hwnd,TOAST_LIFETIME_TIMER);KillTimer(hwnd,TOAST_MOTION_TIMER);
        if(toast==hwnd)toast=NULL;
        return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
        RECT r;GetClientRect(hwnd,&r);fill(dc,r,RGB(14,13,17));
        /* Larger single-line overlay: inset purple rail, original artwork,
         * and readable text. No extra labels or fake close control. */
        RECT stripe={px(5),px(9),px(9),r.bottom-px(9)};
        fill(dc,stripe,RGB(169,105,255));
        if(toastIcon)DrawIconEx(dc,px(25),(r.bottom-px(56))/2,toastIcon,px(56),px(56),0,NULL,DI_NORMAL);
        label(dc,titleText,(RECT){px(96),0,r.right-px(15),r.bottom},17,FW_MEDIUM,
              RGB(250,246,252),DT_SINGLELINE|DT_END_ELLIPSIS|DT_VCENTER);
        EndPaint(hwnd,&ps);return 0;}
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void toastClose(void){if(toast)DestroyWindow(toast);}
/* Try a no-activate layered tool window. If animation
 * setup fails, retry the same styled card without movement/opacity changes. */
static BOOL showCard(HINSTANCE inst,const wchar_t *className,RECT work,UINT requestedDpi,BOOL animate) {
    int availableW=work.right-work.left,availableH=work.bottom-work.top;
    if(availableW<252||availableH<100){lastToastError=ERROR_INVALID_PARAMETER;return FALSE;}
    int fitW=MulDiv(availableW,96,384),fitH=MulDiv(availableH,96,116);
    dpi=requestedDpi<96?96:requestedDpi>288?288:requestedDpi;
    if(fitW<(int)dpi)dpi=(UINT)fitW;
    if(fitH<(int)dpi)dpi=(UINT)fitH;
    if(dpi<60)dpi=60;
    int w=px(356),h=px(88);
    if(w>availableW-px(14)||h>availableH-px(14)){lastToastError=ERROR_INVALID_PARAMETER;return FALSE;}
    toastX=work.right-w-px(14);toastY=work.top+px(14);
    slideDistance=animate?px(14):0;
    toast=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_LAYERED,
        className,L"qxndelle notification",WS_POPUP,
        toastX+slideDistance,toastY,w,h,NULL,NULL,inst,NULL);
    if(!toast){lastToastError=GetLastError();return FALSE;}
    HRGN round=CreateRoundRectRgn(0,0,w+1,h+1,px(10),px(10));
    if(round&&!SetWindowRgn(toast,round,FALSE))DeleteObject(round);
    if(!SetLayeredWindowAttributes(toast,0,animate?24:TOAST_OPACITY,LWA_ALPHA)||
        !SetTimer(toast,TOAST_LIFETIME_TIMER,TOAST_HOLD_MS+(animate?TOAST_ENTER_MS:0),NULL)){
        lastToastError=GetLastError();toastClose();return FALSE;
    }
    motionStart=GetTickCount64();
    if(animate&&!SetTimer(toast,TOAST_MOTION_TIMER,16,NULL)) {
        lastToastError=GetLastError();toastClose();return FALSE;
    }
    if(!SetWindowPos(toast,HWND_TOPMOST,toastX+slideDistance,toastY,0,0,
        SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOOWNERZORDER)){
        lastToastError=GetLastError();toastClose();return FALSE;
    }
    RedrawWindow(toast,NULL,NULL,RDW_INVALIDATE|RDW_UPDATENOW);
    lastToastError=0;
    return TRUE;
}
BOOL toastShow(HICON icon,const wchar_t *title) {
    toastClose();
    lastToastError=0;
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSW cls={0};cls.lpfnWndProc=toastProc;cls.hInstance=inst;cls.lpszClassName=L"QxndellePurpleNotification";
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){lastToastError=GetLastError();return FALSE;}
    HWND foreground=GetForegroundWindow();
    HMONITOR mon=notificationMonitor(foreground);
    if(!mon){POINT pt={0};GetCursorPos(&pt);mon=MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY);}
    MONITORINFO mi={.cbSize=sizeof(mi)};
    RECT work;
    if(mon&&GetMonitorInfoW(mon,&mi))work=mi.rcWork;
    else if(!SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0)){lastToastError=GetLastError();return FALSE;}
    UINT requestedDpi=96,yDpi=96;
    if(!mon||FAILED(GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&requestedDpi,&yDpi)))requestedDpi=96;
    wcsncpy(titleText,title,95);titleText[95]=0;
    toastIcon=icon;
    BOOL animate=TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
    if(showCard(inst,cls.lpszClassName,work,requestedDpi,animate))return TRUE;
    if(animate&&showCard(inst,cls.lpszClassName,work,requestedDpi,FALSE))return TRUE;
    /* If the active monitor is unsuitable, try the primary work area. */
    RECT primary;
    if(SystemParametersInfoW(SPI_GETWORKAREA,0,&primary,0)&&
        !EqualRect(&primary,&work)&&showCard(inst,cls.lpszClassName,primary,96,FALSE))return TRUE;
    if(!lastToastError)lastToastError=ERROR_GEN_FAILURE;
    return FALSE;
}
