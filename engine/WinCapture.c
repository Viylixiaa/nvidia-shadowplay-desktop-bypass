/* Capture a selected monitor using public Windows Graphics Capture APIs.
 * Adapted from the user's Qxndelle Roblox Preview capture path. No encoder,
 * private APIs, injection, network, or CPU pixel readback. */
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <d3d11_4.h>
#include <dxgi.h>
#include <roapi.h>
#include <winstring.h>
#include <inspectable.h>
#include <windows.graphics.capture.interop.h>
#include <wchar.h>
#include <string.h>
#include "WinCapture.h"
#include "WinCapturePolicy.h"
#define QI(p,iid,out) IUnknown_QueryInterface((IUnknown*)(p),(iid),(void**)(out))
#define RELEASE(p) do {if(p){IUnknown_Release((IUnknown*)(p));(p)=NULL;}}while(0)
typedef struct {INT32 Width,Height;} CaptureSize;
typedef struct {const struct ItemV *lpVtbl;} Item;
typedef struct {const struct PoolStaticsV *lpVtbl;} PoolStatics;
typedef struct {const struct PoolV *lpVtbl;} Pool;
typedef struct {const struct FrameV *lpVtbl;} Frame;
typedef struct {const struct SessionV *lpVtbl;} Session;
typedef struct {const struct Session2V *lpVtbl;} Session2;
typedef struct {const struct Session5V *lpVtbl;} Session5;
typedef struct {const struct SurfaceAccessV *lpVtbl;} SurfaceAccess;
typedef struct {const struct ClosableV *lpVtbl;} Closable;
struct ItemV {void *base[6];void *DisplayName;HRESULT (STDMETHODCALLTYPE *Size)(Item*,CaptureSize*);};
struct PoolStaticsV {void *base[6];HRESULT (STDMETHODCALLTYPE *CreateFreeThreaded)(PoolStatics*,IInspectable*,INT32,INT32,CaptureSize,Pool**);};
struct PoolV {void *base[6];void *Recreate;HRESULT (STDMETHODCALLTYPE *TryGetNextFrame)(Pool*,Frame**);void *FrameArrived,*RemoveFrameArrived;HRESULT (STDMETHODCALLTYPE *CreateCaptureSession)(Pool*,Item*,Session**);};
struct FrameV {void *base[6];HRESULT (STDMETHODCALLTYPE *Surface)(Frame*,IInspectable**);void *SystemRelativeTime;HRESULT (STDMETHODCALLTYPE *ContentSize)(Frame*,CaptureSize*);};
struct SessionV {void *base[6];HRESULT (STDMETHODCALLTYPE *StartCapture)(Session*);};
struct Session2V {void *base[6];HRESULT (STDMETHODCALLTYPE *GetCursor)(Session2*,BYTE*);HRESULT (STDMETHODCALLTYPE *SetCursor)(Session2*,BYTE);};
struct Session5V {void *base[6];void *MinUpdateInterval;HRESULT (STDMETHODCALLTYPE *SetMinUpdateInterval)(Session5*,INT64);};
struct SurfaceAccessV {void *base[3];HRESULT (STDMETHODCALLTYPE *GetInterface)(SurfaceAccess*,REFIID,void**);};
struct ClosableV {void *base[6];HRESULT (STDMETHODCALLTYPE *Close)(Closable*);};
static const GUID IID_Item={0x79c3f95b,0x31f7,0x4ec2,{0xa4,0x64,0x63,0x2e,0xf5,0xd3,0x07,0x60}};
static const GUID IID_PoolStatics={0x589b103f,0x6bbc,0x5df5,{0xa9,0x91,0x02,0xe2,0x8b,0x3b,0x66,0xd5}};
static const GUID IID_SurfaceAccess={0xa9b3d012,0x3df2,0x4ee3,{0xb8,0xd1,0x86,0x95,0xf4,0x57,0xd3,0xc1}};
static const GUID IID_Closable={0x30d5a829,0x7fa4,0x4026,{0x83,0xbb,0xd7,0x5b,0xae,0x4e,0xa9,0x9e}};
static const GUID IID_Session2={0x2c39ae40,0x7d2e,0x5044,{0x80,0x4e,0x8b,0x67,0x99,0xd4,0xcf,0x9e}};
static const GUID IID_Session5={0x67c0ea62,0x1f85,0x5061,{0x92,0x5a,0x23,0x9b,0xe0,0xac,0x09,0xcb}};
static const GUID IID_WinRTD3DDevice={0xa37624ab,0x8d5f,0x4650,{0x9d,0x3e,0x9e,0xae,0x3d,0x9b,0xc6,0x70}};
/* Interop header's GUID may not be exported by older MinGW UUID libraries. */
static const GUID IID_ItemInterop={0x3628e81b,0x3cac,0x4c60,{0xb7,0xf4,0x23,0xce,0x0e,0x0c,0x33,0x56}};
typedef HRESULT (WINAPI *WrapDeviceFn)(IDXGIDevice*,IInspectable**);
static BOOL runtimeInitialized,active,previousProtection;
static ID3D11Multithread *multithread;
static IInspectable *captureDevice;
static Item *item;
static Pool *pool;
static Session *session;
static ID3D11Device *rendererDevice;
static ID3D11DeviceContext *rendererContext;
static UINT sourceWidth,sourceHeight;
static DXGI_FORMAT captureFormat;
static HRESULT factory(const wchar_t *name,REFIID iid,void **result) {
    HSTRING str=NULL;HRESULT hr=WindowsCreateString(name,(UINT32)wcslen(name),&str);
    if(FAILED(hr))return hr;
    hr=RoGetActivationFactory(str,iid,result);WindowsDeleteString(str);return hr;
}
static void closeObject(void *object) {
    if(!object)return;
    Closable *c=NULL;
    if(SUCCEEDED(QI(object,&IID_Closable,&c))){c->lpVtbl->Close(c);RELEASE(c);}
    IUnknown_Release((IUnknown*)object);
}
#include "BorderAccess.inc"
BOOL winCaptureActive(void){return active;}
void winCaptureStop(void) {
    endPermission(TRUE);borderApplied=FALSE;
    active=FALSE;
    closeObject(session);session=NULL;
    closeObject(pool);pool=NULL;
    RELEASE(item);RELEASE(captureDevice);
    /* Restore prior locking only after WGC has closed its worker. */
    if(multithread){ID3D11Multithread_SetMultithreadProtected(multithread,previousProtection);RELEASE(multithread);}
    RELEASE(rendererContext);RELEASE(rendererDevice);
    sourceWidth=sourceHeight=0;
    if(runtimeInitialized){RoUninitialize();runtimeInitialized=FALSE;}
}
HRESULT winCaptureStart(HMONITOR monitor,ID3D11Device *device,ID3D11DeviceContext *context,
                        UINT width,UINT height,BOOL cursor,UINT fps,DXGI_FORMAT format) {
    winCaptureStop();
    if(!monitor||!device||!context||!width||!height||!fps)return E_INVALIDARG;
    HRESULT hr=RoInitialize(RO_INIT_MULTITHREADED);
    if(hr==RPC_E_CHANGED_MODE)hr=RoInitialize(RO_INIT_SINGLETHREADED);
    if(FAILED(hr))return hr;
    runtimeInitialized=TRUE;
    rendererDevice=device;ID3D11Device_AddRef(device);
    rendererContext=context;ID3D11DeviceContext_AddRef(context);
    sourceWidth=width;sourceHeight=height;captureFormat=format;
    hr=QI(context,&IID_ID3D11Multithread,&multithread);
    if(FAILED(hr))goto fail;
    previousProtection=ID3D11Multithread_SetMultithreadProtected(multithread,TRUE);
    HMODULE d3d=GetModuleHandleW(L"d3d11.dll");
    FARPROC symbol=d3d?GetProcAddress(d3d,"CreateDirect3D11DeviceFromDXGIDevice"):NULL;
    if(!symbol){hr=HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);goto fail;}
    WrapDeviceFn wrap=NULL;_Static_assert(sizeof(wrap)==sizeof(symbol),"function pointer size");
    memcpy(&wrap,&symbol,sizeof(wrap));
    IDXGIDevice *dxgi=NULL;IInspectable *wrapped=NULL;
    hr=QI(device,&IID_IDXGIDevice,&dxgi);
    if(SUCCEEDED(hr))hr=wrap(dxgi,&wrapped);
    if(SUCCEEDED(hr))hr=QI(wrapped,&IID_WinRTD3DDevice,&captureDevice);
    RELEASE(wrapped);RELEASE(dxgi);
    if(FAILED(hr))goto fail;
    IGraphicsCaptureItemInterop *interop=NULL;
    hr=factory(L"Windows.Graphics.Capture.GraphicsCaptureItem",&IID_ItemInterop,(void**)&interop);
    if(SUCCEEDED(hr))hr=IGraphicsCaptureItemInterop_CreateForMonitor(interop,monitor,&IID_Item,(void**)&item);
    RELEASE(interop);
    if(FAILED(hr))goto fail;
    CaptureSize size={0};
    hr=item->lpVtbl->Size(item,&size);
    if(FAILED(hr))goto fail;
    if(!winCaptureSizeValid(size.Width,size.Height,width,height)){hr=E_INVALIDARG;goto fail;}
    PoolStatics *statics=NULL;
    hr=factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool",&IID_PoolStatics,(void**)&statics);
    if(SUCCEEDED(hr))hr=statics->lpVtbl->CreateFreeThreaded(statics,captureDevice,captureFormat,2,size,&pool);
    RELEASE(statics);
    if(FAILED(hr))goto fail;
    hr=pool->lpVtbl->CreateCaptureSession(pool,item,&session);
    if(FAILED(hr))goto fail;
    /* ShadowPlay draws the user cursor. If Windows cannot honor cursor-off,
     * reject this backend instead of producing duplicate cursors. */
    Session2 *v2=NULL;hr=QI(session,&IID_Session2,&v2);
    if(SUCCEEDED(hr)){hr=v2->lpVtbl->SetCursor(v2,cursor?1:0);RELEASE(v2);}
    if(FAILED(hr)&&!cursor)goto fail;
    /* Optional Windows 11 capture cadence hint. If unavailable, bounded
     * polling still presents at 60 Hz. */
    Session5 *v5=NULL;
    if(SUCCEEDED(QI(session,&IID_Session5,&v5))) {
        (void)v5->lpVtbl->SetMinUpdateInterval(v5,(INT64)(10000000ULL/fps));
        RELEASE(v5);
    }
    /* Windows enforces current permission even after a prior approval. */
    if(borderPreference)(void)applyBorder(TRUE);
    hr=session->lpVtbl->StartCapture(session);
    if(FAILED(hr))goto fail;
    active=TRUE;return S_OK;
fail:
    winCaptureStop();return hr;
}
HRESULT winCapturePoll(ID3D11Texture2D *destination) {
    if(!active||!destination)return E_FAIL;
    Frame *latest=NULL,*next=NULL;
    HRESULT hr=pool->lpVtbl->TryGetNextFrame(pool,&latest);
    if(FAILED(hr))return hr;
    if(!latest)return S_FALSE;
    /* Two pool buffers: drain one additional ready frame, then copy only
     * the newest complete one. Never read or duplicate pixels in CPU RAM. */
    hr=pool->lpVtbl->TryGetNextFrame(pool,&next);
    if(FAILED(hr)){closeObject(latest);return hr;}
    if(next){closeObject(latest);latest=next;}
    CaptureSize size={0};
    IInspectable *surface=NULL;SurfaceAccess *access=NULL;ID3D11Texture2D *texture=NULL;
    ID3D11Device *sourceDevice=NULL;
    hr=latest->lpVtbl->ContentSize(latest,&size);
    if(FAILED(hr))goto done;
    if(!winCaptureSizeValid(size.Width,size.Height,sourceWidth,sourceHeight)){hr=E_INVALIDARG;goto done;}
    hr=latest->lpVtbl->Surface(latest,&surface);
    if(SUCCEEDED(hr))hr=QI(surface,&IID_SurfaceAccess,&access);
    if(SUCCEEDED(hr))hr=access->lpVtbl->GetInterface(access,&IID_ID3D11Texture2D,(void**)&texture);
    if(FAILED(hr))goto done;
    D3D11_TEXTURE2D_DESC td={0};
    ID3D11Texture2D_GetDesc(texture,&td);
    ID3D11Texture2D_GetDevice(texture,&sourceDevice);
    if(sourceDevice!=rendererDevice||td.Width!=sourceWidth||td.Height!=sourceHeight||
        td.Format!=captureFormat||td.SampleDesc.Count!=1||td.ArraySize!=1||td.MipLevels!=1){
        hr=DXGI_ERROR_UNSUPPORTED;goto done;
    }
    ID3D11DeviceContext_CopyResource(rendererContext,(ID3D11Resource*)destination,(ID3D11Resource*)texture);
    hr=S_OK;
done:
    RELEASE(sourceDevice);RELEASE(texture);RELEASE(access);RELEASE(surface);closeObject(latest);
    return hr;
}
