/*
 * Optional local NVIDIA capture clipboard helper.
 * Only watches the user's Videos folder while explicitly enabled.
 * No recording control, network, polling existing files, or key emulation.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <wincodec.h>
#include <stdint.h>
#include <stddef.h>
#include <wchar.h>
#include <string.h>
#include "CaptureClipboard.h"
#include "CaptureName.h"

#define PATH_CAP 1024
#define QUEUE_CAP 32
#define QUIET_MS 1500ULL
#define CHECK_MS 500
#define EVENT_BYTES 65536
#define MAX_DIB_BYTES (128U*1024U*1024U)

typedef struct {
    wchar_t path[PATH_CAP];
    enum CaptureKind kind;
    ULONGLONG changed;
    ULONGLONG observedSize;
    FILETIME observedWrite;
    BOOL sampled;
} Pending;
typedef struct {
    HWND notify;
    HANDLE stop;
    wchar_t folder[PATH_CAP];
} WatchContext;
static HANDLE watcherThread,stopEvent;
static WatchContext watch;
static const wchar_t settingsKey[]=L"Software\\viylixia.lol\\qxndelle desktop";
static const wchar_t preferenceName[]=L"CaptureClipboard";

static BOOL videosPath(wchar_t *out,size_t cap) {
    PWSTR path=NULL;
    HRESULT hr=SHGetKnownFolderPath(&FOLDERID_Videos,0,NULL,&path);
    if(FAILED(hr)||!path)return FALSE;
    size_t length=wcslen(path);
    BOOL ok=length>0 && length<cap;
    if(ok)memcpy(out,path,(length+1)*sizeof(wchar_t));
    CoTaskMemFree(path);
    return ok;
}
BOOL captureClipboardPreference(void) {
    DWORD value=0,bytes=sizeof(value),type=0;
    HKEY key;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,settingsKey,0,KEY_QUERY_VALUE,&key)!=ERROR_SUCCESS)
        return FALSE;
    LONG result=RegQueryValueExW(key,preferenceName,NULL,&type,(BYTE*)&value,&bytes);
    RegCloseKey(key);
    return result==ERROR_SUCCESS && type==REG_DWORD && value!=0;
}
BOOL captureClipboardSavePreference(BOOL enabled) {
    HKEY key;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,settingsKey,0,NULL,REG_OPTION_NON_VOLATILE,KEY_SET_VALUE,NULL,&key,NULL)!=ERROR_SUCCESS)
        return FALSE;
    DWORD value=enabled?1:0;
    LONG result=RegSetValueExW(key,preferenceName,0,REG_DWORD,(const BYTE*)&value,sizeof(value));
    RegCloseKey(key);
    return result==ERROR_SUCCESS;
}
BOOL captureClipboardEnabled(void) {
    return watcherThread && WaitForSingleObject(watcherThread,0)==WAIT_TIMEOUT;
}
void captureClipboardStop(void) {
    if(!watcherThread)return;
    SetEvent(stopEvent);
    WaitForSingleObject(watcherThread,INFINITE);
    CloseHandle(watcherThread);CloseHandle(stopEvent);
    watcherThread=NULL;stopEvent=NULL;
}
void captureClipboardOpenVideos(HWND owner) {
    wchar_t path[PATH_CAP];
    if(!videosPath(path,PATH_CAP))return;
    ShellExecuteW(owner,L"open",path,NULL,NULL,SW_SHOWNORMAL);
}
static HGLOBAL fileDrop(const wchar_t *path) {
    size_t length=wcslen(path);
    size_t total=sizeof(DROPFILES)+(length+2)*sizeof(wchar_t);
    HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,total);
    if(!memory)return NULL;
    DROPFILES *drop=(DROPFILES*)GlobalLock(memory);
    if(!drop){GlobalFree(memory);return NULL;}
    drop->pFiles=sizeof(DROPFILES);drop->fWide=TRUE;
    memcpy((BYTE*)drop+sizeof(DROPFILES),path,(length+1)*sizeof(wchar_t));
    GlobalUnlock(memory);
    return memory;
}
/* Decode screenshots only. Videos are represented as file paths, never
 * read or duplicated in RAM. WIC decoding is bounded and off the renderer. */
static HGLOBAL imageDib(const wchar_t *path) {
    IWICImagingFactory *factory=NULL;
    IWICBitmapDecoder *decoder=NULL;
    IWICBitmapFrameDecode *frame=NULL;
    IWICFormatConverter *convert=NULL;
    HGLOBAL result=NULL;
    HRESULT hr=CoCreateInstance(&CLSID_WICImagingFactory,NULL,CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory,(void**)&factory);
    if(FAILED(hr))goto done;
    hr=IWICImagingFactory_CreateDecoderFromFilename(factory,path,NULL,GENERIC_READ,
        WICDecodeMetadataCacheOnDemand,&decoder);
    if(FAILED(hr))goto done;
    hr=IWICBitmapDecoder_GetFrame(decoder,0,&frame);
    if(FAILED(hr))goto done;
    UINT width=0,height=0;
    hr=IWICBitmapFrameDecode_GetSize(frame,&width,&height);
    if(FAILED(hr)||!width||!height||width>8192||height>8192||
       (uint64_t)width*height*4>MAX_DIB_BYTES)goto done;
    hr=IWICImagingFactory_CreateFormatConverter(factory,&convert);
    if(FAILED(hr))goto done;
    hr=IWICFormatConverter_Initialize(convert,(IWICBitmapSource*)frame,
        &GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,NULL,0.0,WICBitmapPaletteTypeCustom);
    if(FAILED(hr))goto done;
    UINT stride=width*4,bytes=stride*height;
    result=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(BITMAPINFOHEADER)+bytes);
    if(!result)goto done;
    BITMAPINFOHEADER *header=(BITMAPINFOHEADER*)GlobalLock(result);
    if(!header){GlobalFree(result);result=NULL;goto done;}
    header->biSize=sizeof(*header);header->biWidth=(LONG)width;header->biHeight=-(LONG)height;
    header->biPlanes=1;header->biBitCount=32;header->biCompression=BI_RGB;header->biSizeImage=bytes;
    hr=IWICFormatConverter_CopyPixels(convert,NULL,stride,bytes,(BYTE*)header+sizeof(*header));
    GlobalUnlock(result);
    if(FAILED(hr)){GlobalFree(result);result=NULL;}
done:
    if(convert)IWICFormatConverter_Release(convert);
    if(frame)IWICBitmapFrameDecode_Release(frame);
    if(decoder)IWICBitmapDecoder_Release(decoder);
    if(factory)IWICImagingFactory_Release(factory);
    return result;
}
static unsigned copyCapture(HWND owner,const Pending *file,HANDLE stop) {
    HGLOBAL drop=fileDrop(file->path);
    HGLOBAL dib=file->kind==CAPTURE_IMAGE?imageDib(file->path):NULL;
    unsigned outcome=0;
    if(!drop && !dib)return COPY_CLIPBOARD_ERROR;
    /* Clipboard is frequently busy in other apps. Retry briefly, but never
     * steal focus, synthesize Ctrl+V or touch the clipboard if stopping. */
    BOOL opened=FALSE;
    for(int i=0;i<20;++i) {
        if(WaitForSingleObject(stop,0)!=WAIT_TIMEOUT)break;
        if(OpenClipboard(owner)){opened=TRUE;break;}
        if(WaitForSingleObject(stop,100)!=WAIT_TIMEOUT)break;
    }
    if(opened) {
        if(WaitForSingleObject(stop,0)==WAIT_TIMEOUT && EmptyClipboard()) {
            if(dib && SetClipboardData(CF_DIB,dib)) {dib=NULL;outcome=COPY_IMAGE;}
            if(drop && SetClipboardData(CF_HDROP,drop)) {
                drop=NULL;
                if(!outcome)outcome=file->kind==CAPTURE_IMAGE?COPY_IMAGE_FILE:COPY_VIDEO;
            }
        }
        CloseClipboard();
    }
    if(drop)GlobalFree(drop);
    if(dib)GlobalFree(dib);
    return outcome?outcome:COPY_CLIPBOARD_ERROR;
}
static void considerChange(Pending *queue,const wchar_t *path,DWORD action) {
    enum CaptureKind kind=captureKind(path);
    if(kind==CAPTURE_NONE)return;
    Pending *slot=NULL,*freeSlot=NULL,*oldest=NULL;
    for(int i=0;i<QUEUE_CAP;++i) {
        if(!queue[i].kind) {if(!freeSlot)freeSlot=&queue[i];continue;}
        if(_wcsicmp(queue[i].path,path)==0){slot=&queue[i];break;}
        if(!oldest || queue[i].changed<oldest->changed)oldest=&queue[i];
    }
    if(action==FILE_ACTION_REMOVED||action==FILE_ACTION_RENAMED_OLD_NAME) {
        if(slot)slot->kind=CAPTURE_NONE;
        return;
    }
    if(action!=FILE_ACTION_ADDED&&action!=FILE_ACTION_RENAMED_NEW_NAME&&action!=FILE_ACTION_MODIFIED)return;
    /* Do not copy old files merely because they are edited: candidates must
     * have been created or renamed into the watched tree while enabled. */
    if(!slot && action==FILE_ACTION_MODIFIED)return;
    if(!slot)slot=freeSlot?freeSlot:oldest;
    if(!slot)return;
    slot->kind=kind;
    wcscpy(slot->path,path);
    slot->changed=GetTickCount64();
    slot->sampled=FALSE;
}
static void processChanges(Pending *queue,const wchar_t *base,const BYTE *data,DWORD bytes) {
    DWORD offset=0;
    size_t rootLen=wcslen(base);
    while(offset<=bytes && bytes-offset>=offsetof(FILE_NOTIFY_INFORMATION,FileName)) {
        const FILE_NOTIFY_INFORMATION *entry=(const FILE_NOTIFY_INFORMATION*)(data+offset);
        DWORD head=(DWORD)offsetof(FILE_NOTIFY_INFORMATION,FileName);
        if(entry->FileNameLength%sizeof(wchar_t)!=0||entry->FileNameLength>bytes-offset-head)break;
        size_t length=entry->FileNameLength/sizeof(wchar_t);
        if(rootLen+length+2<PATH_CAP) {
            wchar_t path[PATH_CAP];
            memcpy(path,base,rootLen*sizeof(wchar_t));
            size_t pos=rootLen;
            if(pos && path[pos-1]!=L'\\')path[pos++]=L'\\';
            memcpy(path+pos,entry->FileName,length*sizeof(wchar_t));path[pos+length]=0;
            considerChange(queue,path,entry->Action);
        }
        if(!entry->NextEntryOffset)break;
        if(entry->NextEntryOffset<head || entry->NextEntryOffset>bytes-offset)break;
        offset+=entry->NextEntryOffset;
    }
}
static BOOL anyPending(const Pending *queue) {
    for(int i=0;i<QUEUE_CAP;++i)if(queue[i].kind)return TRUE;
    return FALSE;
}
static void checkPending(Pending *queue,HWND clipboardOwner,const WatchContext *ctx) {
    ULONGLONG now=GetTickCount64();
    for(int i=0;i<QUEUE_CAP;++i) {
        Pending *p=&queue[i];
        if(!p->kind)continue;
        if(WaitForSingleObject(ctx->stop,0)!=WAIT_TIMEOUT)return;
        if(now-p->changed<QUIET_MS)continue;
        WIN32_FILE_ATTRIBUTE_DATA attrs;
        if(!GetFileAttributesExW(p->path,GetFileExInfoStandard,&attrs)) {
            DWORD error=GetLastError();
            if(error==ERROR_FILE_NOT_FOUND||error==ERROR_PATH_NOT_FOUND)p->kind=CAPTURE_NONE;
            continue;
        }
        if(attrs.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) {
            p->kind=CAPTURE_NONE;continue;
        }
        ULONGLONG size=((ULONGLONG)attrs.nFileSizeHigh<<32)|attrs.nFileSizeLow;
        if(!size)continue;
        if(!p->sampled||size!=p->observedSize||CompareFileTime(&attrs.ftLastWriteTime,&p->observedWrite)) {
            p->observedSize=size;p->observedWrite=attrs.ftLastWriteTime;p->sampled=TRUE;p->changed=now;
            continue;
        }
        /* An existing writer must have closed its handle. Holding a read
         * handle without FILE_SHARE_WRITE also prevents a writer reopening
         * during the copy. Never hold the file permanently. */
        HANDLE read=CreateFileW(p->path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(read==INVALID_HANDLE_VALUE)continue;
        BY_HANDLE_FILE_INFORMATION info;
        BOOL stable=GetFileInformationByHandle(read,&info) &&
            (((ULONGLONG)info.nFileSizeHigh<<32)|info.nFileSizeLow)==size &&
            CompareFileTime(&info.ftLastWriteTime,&p->observedWrite)==0;
        if(!stable){CloseHandle(read);p->sampled=FALSE;p->changed=now;continue;}
        unsigned outcome=copyCapture(clipboardOwner,p,ctx->stop);
        CloseHandle(read);
        p->kind=CAPTURE_NONE;
        if(WaitForSingleObject(ctx->stop,0)==WAIT_TIMEOUT)
            PostMessageW(ctx->notify,WM_CAPTURE_CLIPBOARD,outcome,0);
    }
}
static DWORD WINAPI watcher(void *argument) {
    WatchContext *ctx=(WatchContext*)argument;
    HRESULT com=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    /* Own the clipboard on this worker, so closing the render window can
     * stop the worker without waiting for a clipboard message on itself. */
    HWND clipboardOwner=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,GetModuleHandleW(NULL),NULL);
    HANDLE directory=CreateFileW(ctx->folder,FILE_LIST_DIRECTORY,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OVERLAPPED,NULL);
    HANDLE event=CreateEventW(NULL,TRUE,FALSE,NULL);
    /* Heap buffers avoid using the rendering thread's stack or frame times. */
    BYTE *data=(BYTE*)HeapAlloc(GetProcessHeap(),0,EVENT_BYTES);
    Pending *queue=(Pending*)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(Pending)*QUEUE_CAP);
    OVERLAPPED ov={0};ov.hEvent=event;
    BOOL outstanding=FALSE,failed=FALSE;
    if(!clipboardOwner||directory==INVALID_HANDLE_VALUE||!event||!data||!queue){failed=TRUE;goto done;}
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    HANDLE handles[2]={ctx->stop,event};
    ULONGLONG nextCheck=0;
    while(WaitForSingleObject(ctx->stop,0)==WAIT_TIMEOUT) {
        if(!outstanding) {
            ResetEvent(event);
            if(!ReadDirectoryChangesW(directory,data,EVENT_BYTES,TRUE,
                FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_SIZE,
                NULL,&ov,NULL)){failed=TRUE;break;}
            outstanding=TRUE;
        }
        DWORD timeout=INFINITE;
        if(anyPending(queue)) {
            ULONGLONG now=GetTickCount64();
            timeout=nextCheck>now?(DWORD)(nextCheck-now):0;
        }
        DWORD wait=MsgWaitForMultipleObjectsEx(2,handles,timeout,
            QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        if(wait==WAIT_OBJECT_0)break;
        if(wait==WAIT_OBJECT_0+1) {
            DWORD bytes=0;
            if(GetOverlappedResult(directory,&ov,&bytes,FALSE)) {
                if(bytes)processChanges(queue,ctx->folder,data,bytes);
            } else if(GetLastError()!=ERROR_NOTIFY_ENUM_DIR && GetLastError()!=ERROR_MORE_DATA) {
                failed=TRUE;outstanding=FALSE;break;
            }
            outstanding=FALSE;
        } else if(wait==WAIT_OBJECT_0+2) {
            MSG message;
            while(PeekMessageW(&message,NULL,0,0,PM_REMOVE)) {
                TranslateMessage(&message);DispatchMessageW(&message);
            }
        } else if(wait!=WAIT_TIMEOUT){failed=TRUE;break;}
        /* Recording may produce a burst of file-write notifications.
         * Debounce metadata/handle checks without ignoring any event. The
         * existing quiet/stability rule remains, with at most one extra
         * half-second between checks. No video contents are read. */
        ULONGLONG now=GetTickCount64();
        if(now>=nextCheck && anyPending(queue)) {
            checkPending(queue,clipboardOwner,ctx);
            nextCheck=GetTickCount64()+CHECK_MS;
        }
    }
done:
    if(outstanding) {
        CancelIoEx(directory,&ov);
        DWORD ignored;GetOverlappedResult(directory,&ov,&ignored,TRUE);
    }
    if(directory!=INVALID_HANDLE_VALUE)CloseHandle(directory);
    if(event)CloseHandle(event);
    if(data)HeapFree(GetProcessHeap(),0,data);
    if(queue)HeapFree(GetProcessHeap(),0,queue);
    if(clipboardOwner)DestroyWindow(clipboardOwner);
    if(SUCCEEDED(com))CoUninitialize();
    if(failed && WaitForSingleObject(ctx->stop,0)==WAIT_TIMEOUT)
        PostMessageW(ctx->notify,WM_CAPTURE_CLIPBOARD,COPY_WATCH_ERROR,0);
    return 0;
}
BOOL captureClipboardStart(HWND notifyWindow) {
    if(captureClipboardEnabled())return TRUE;
    captureClipboardStop();
    if(!videosPath(watch.folder,PATH_CAP))return FALSE;
    stopEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!stopEvent)return FALSE;
    watch.notify=notifyWindow;watch.stop=stopEvent;
    watcherThread=CreateThread(NULL,0,watcher,&watch,0,NULL);
    if(!watcherThread){CloseHandle(stopEvent);stopEvent=NULL;return FALSE;}
    return TRUE;
}
