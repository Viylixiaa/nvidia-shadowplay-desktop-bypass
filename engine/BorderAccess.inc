/* Included by WinCapture.c. Poll only while a user-requested Windows consent
 * operation is outstanding. No frame processing or worker thread needed. */
#ifndef BORDER_TEST
#include <asyncinfo.h>
#endif
typedef struct {const struct BorderV *lpVtbl;} BorderSession;
struct BorderV {void *base[6];HRESULT (STDMETHODCALLTYPE *Get)(BorderSession*,BYTE*);HRESULT (STDMETHODCALLTYPE *Set)(BorderSession*,BYTE);};
typedef struct {const struct ResultV *lpVtbl;} PermissionResult;
struct ResultV {void *base[6];void *putCompleted,*getCompleted;HRESULT (STDMETHODCALLTYPE *GetResults)(PermissionResult*,INT32*);};
typedef struct {const struct AccessV *lpVtbl;} BorderAccess;
struct AccessV {void *base[6];HRESULT (STDMETHODCALLTYPE *Request)(BorderAccess*,INT32,PermissionResult**);};
static const GUID iidBorder={0xf2cdd966,0x22ae,0x5ea1,{0x95,0x96,0x3a,0x28,0x93,0x44,0xc3,0xbe}};
static const GUID iidAccess={0x743ed370,0x06ec,0x5040,{0xa5,0x8a,0x90,0x1f,0x0f,0x75,0x70,0x95}};
static const GUID iidAsync={0x36,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static PermissionResult *permission;
static IAsyncInfo *infoAsync;
static BOOL borderPreference, borderApplied;
static INT32 lastConsent=-1;
int borderConsentStatus(void){return lastConsent;}
BOOL borderPending(void){return infoAsync!=NULL;}
BOOL borderRequested(void){return borderPreference;}
BOOL borderAccepted(void){return borderApplied;}
void borderLoad(BOOL enabled){borderPreference=enabled;}
static HRESULT applyBorder(BOOL hide){
    BorderSession *v3=NULL;
    if(!session)return E_PENDING;
    HRESULT hr=QI(session,&iidBorder,&v3);
    if(FAILED(hr))return hr;
    BYTE required=hide?1:0;
    hr=v3->lpVtbl->Set(v3,hide?0:1);
    if(SUCCEEDED(hr))hr=v3->lpVtbl->Get(v3,&required);
    RELEASE(v3);
    if(SUCCEEDED(hr)&&!!required==!!hide)hr=E_ACCESSDENIED;
    if(SUCCEEDED(hr))borderApplied=hide;
    return hr;
}
static void endPermission(BOOL cancel){
    if(infoAsync && cancel)(void)IAsyncInfo_Cancel(infoAsync);
    RELEASE(infoAsync);RELEASE(permission);
}
HRESULT borderBegin(void){
    if(!active||infoAsync)return E_PENDING;
    lastConsent=-1;
    BorderAccess *access=NULL;
    HRESULT hr=factory(L"Windows.Graphics.Capture.GraphicsCaptureAccess",&iidAccess,(void**)&access);
    if(SUCCEEDED(hr))hr=access->lpVtbl->Request(access,0 /* Borderless */,&permission);
    RELEASE(access);
    if(SUCCEEDED(hr))hr=permission?QI(permission,&iidAsync,&infoAsync):E_FAIL;
    if(FAILED(hr))endPermission(TRUE);
    return hr;
}
HRESULT borderPoll(void){
    if(!infoAsync)return E_ABORT;
    AsyncStatus status=Started;
    HRESULT hr=IAsyncInfo_get_Status(infoAsync,&status);
    if(SUCCEEDED(hr)&&status==Started)return E_PENDING;
    INT32 result=-1;
    if(SUCCEEDED(hr)){
        if(status==Completed)hr=permission->lpVtbl->GetResults(permission,&result);
        else if(status==Error){
            HRESULT error=E_FAIL;
            if(FAILED(IAsyncInfo_get_ErrorCode(infoAsync,&error))||SUCCEEDED(error))error=E_FAIL;
            hr=error;
        }else hr=E_ABORT;
    }
    endPermission(FALSE);
    if(FAILED(hr))return hr;
    lastConsent=result;
    if(result!=4 /* AppCapabilityAccessStatus.Allowed */)return E_ACCESSDENIED;
    hr=applyBorder(TRUE);
    if(SUCCEEDED(hr))borderPreference=TRUE;
    return hr;
}
HRESULT borderRestore(void){
    endPermission(TRUE);
    HRESULT hr=active?applyBorder(FALSE):S_OK;
    if(SUCCEEDED(hr))borderPreference=FALSE;
    return hr;
}
