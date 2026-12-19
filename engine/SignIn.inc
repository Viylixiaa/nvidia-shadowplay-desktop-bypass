/* Registered layout only. Query once at startup and on explicit changes,
   never from the panel status timer or render loop. -1 means read only. */
#include <initguid.h>
#include <taskschd.h>
#include <sddl.h>
static BOOL taskKnown,taskOn;
static HRESULT signInTask(int requested){
    HANDLE token=NULL;
    union { TOKEN_USER alignment; BYTE bytes[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]; } user;
    DWORD size=0;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return HRESULT_FROM_WIN32(GetLastError());
    BOOL ok=GetTokenInformation(token,TokenUser,&user,sizeof(user),&size);
    DWORD error=GetLastError();
    CloseHandle(token);
    if(!ok)return HRESULT_FROM_WIN32(error);
    LPWSTR sid=NULL;
    if(!ConvertSidToStringSidW(user.alignment.User.Sid,&sid))return HRESULT_FROM_WIN32(GetLastError());
    wchar_t name[256];
    int n=swprintf(name,256,L"Qxndelle Desktop - %ls",sid);
    LocalFree(sid);
    if(n<1||n>=256)return E_INVALIDARG;
    HRESULT init=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return init;
    ITaskService *service=NULL;
    ITaskFolder *folder=NULL;
    IRegisteredTask *task=NULL;
    BSTR root=SysAllocString(L"\\"),path=SysAllocString(name);
    VARIANT empty;VariantInit(&empty);
    VARIANT_BOOL enabled=VARIANT_FALSE;
    HRESULT hr=(!root||!path)?E_OUTOFMEMORY:CoCreateInstance(&CLSID_TaskScheduler,NULL,
        CLSCTX_INPROC_SERVER,&IID_ITaskService,(void**)&service);
    if(SUCCEEDED(hr))hr=ITaskService_Connect(service,empty,empty,empty,empty);
    if(SUCCEEDED(hr))hr=ITaskService_GetFolder(service,root,&folder);
    if(SUCCEEDED(hr))hr=ITaskFolder_GetTask(folder,path,&task);
    if(SUCCEEDED(hr)&&requested>=0)
        hr=IRegisteredTask_put_Enabled(task,requested?VARIANT_TRUE:VARIANT_FALSE);
    if(SUCCEEDED(hr))hr=IRegisteredTask_get_Enabled(task,&enabled);
    if(SUCCEEDED(hr)){
        taskKnown=TRUE;taskOn=enabled!=VARIANT_FALSE;
        if(requested>=0 && taskOn!=!!requested)hr=E_FAIL;
    }
    if(task)IRegisteredTask_Release(task);
    if(folder)ITaskFolder_Release(folder);
    if(service)ITaskService_Release(service);
    SysFreeString(path);SysFreeString(root);
    if(SUCCEEDED(init))CoUninitialize();
    return hr;
}
