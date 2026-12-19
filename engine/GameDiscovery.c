/* Local launcher metadata only; no hooks, game memory, or NVIDIA APIs. */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "GameDiscovery.h"
#include "DiscoveryRules.h"
#define PATH_CAP 1024
#define MAX_TRACKED 8
#define MAX_MANIFESTS 512
#define MAX_BYTES 65536
static HANDLE tracked[MAX_TRACKED];
static DWORD lastPid;
static ULONGLONG lastCheck;
void discoveryReset(void) {
    for(unsigned i=0;i<MAX_TRACKED;i++)if(tracked[i]){CloseHandle(tracked[i]);tracked[i]=NULL;}
    lastPid=0;lastCheck=0;
}
static char *readManifest(const wchar_t *path) {
    FILE *f=_wfopen(path,L"rb");if(!f)return NULL;
    char *data=malloc(MAX_BYTES+1);
    if(!data){fclose(f);return NULL;}
    size_t n=fread(data,1,MAX_BYTES,f);
    int ok=!ferror(f)&&(n<MAX_BYTES||fgetc(f)==EOF);
    fclose(f);if(!ok){free(data);return NULL;}data[n]=0;return data;
}
static int field(const char *data,const char *key,int json,wchar_t *out,size_t cap) {
    char value[PATH_CAP*4];
    return dcField(data,key,json,value,sizeof(value)) &&
        MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value,-1,out,(int)cap)>0;
}
static int steamGame(const wchar_t *exe) {
    const wchar_t *folder=dcSteamFolder(exe);if(!folder)return 0;
    const wchar_t *end=wcschr(folder,L'\\');
    size_t n=(size_t)(end-folder);
    size_t base=(size_t)(folder-exe)-wcslen(L"common\\");
    wchar_t search[PATH_CAP],path[PATH_CAP],name[PATH_CAP];
    if(base+40>=PATH_CAP||n>=PATH_CAP)return 0;
    wmemcpy(search,exe,base);search[base]=0;wcscat(search,L"appmanifest_*.acf");
    WIN32_FIND_DATAW fd;HANDLE find=FindFirstFileW(search,&fd);
    if(find==INVALID_HANDLE_VALUE)return 0;
    int match=0;unsigned count=0;
    do {
        if(++count>MAX_MANIFESTS)break;
        if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        if(base+wcslen(fd.cFileName)>=PATH_CAP)continue;
        wmemcpy(path,exe,base);wcscpy(path+base,fd.cFileName);
        char *data=readManifest(path);if(!data)continue;
        match=field(data,"installdir",0,name,PATH_CAP)&&wcslen(name)==n&&dcEqualN(folder,name,n);
        free(data);if(match)break;
    }while(FindNextFileW(find,&fd));
    FindClose(find);return match;
}
static int epicGame(const wchar_t *exe) {
    wchar_t root[PATH_CAP],search[PATH_CAP],path[PATH_CAP],install[PATH_CAP],launch[PATH_CAP];
    const wchar_t suffix[]=L"\\Epic\\EpicGamesLauncher\\Data\\Manifests\\";
    DWORD n=GetEnvironmentVariableW(L"ProgramData",root,PATH_CAP);
    if(!n||n+wcslen(suffix)+MAX_PATH>=PATH_CAP)return 0;
    wcscat(root,suffix);swprintf(search,PATH_CAP,L"%ls*.item",root);
    WIN32_FIND_DATAW fd;HANDLE find=FindFirstFileW(search,&fd);
    if(find==INVALID_HANDLE_VALUE)return 0;
    int match=0;unsigned count=0;
    do {
        if(++count>MAX_MANIFESTS)break;
        if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        swprintf(path,PATH_CAP,L"%ls%ls",root,fd.cFileName);
        char *data=readManifest(path);if(!data)continue;
        if(field(data,"InstallLocation",1,install,PATH_CAP)&&field(data,"LaunchExecutable",1,launch,PATH_CAP)) {
            for(wchar_t *p=install;*p;p++)if(*p==L'/')*p=L'\\';
            match=wcslen(install)>3&&install[1]==L':'&&install[2]==L'\\'&&dcUnder(exe,install);
        }
        free(data);if(match)break;
    }while(FindNextFileW(find,&fd));
    FindClose(find);return match;
}
int discoveryScan(GameExcluded excluded) {
    int active=0,slot=-1;
    for(unsigned i=0;i<MAX_TRACKED;i++) {
        if(tracked[i]&&WaitForSingleObject(tracked[i],0)!=WAIT_TIMEOUT){CloseHandle(tracked[i]);tracked[i]=NULL;}
        if(tracked[i])active=1;else if(slot<0)slot=(int)i;
    }
    HWND hwnd=GetForegroundWindow();DWORD pid=0;RECT rect;
    if(!hwnd||!IsWindowVisible(hwnd)||!GetWindowRect(hwnd,&rect)||
        rect.right-rect.left<640||rect.bottom-rect.top<360||
        (GetWindowLongPtrW(hwnd,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return active;
    GetWindowThreadProcessId(hwnd,&pid);
    if(!pid||pid==GetCurrentProcessId()||slot<0)return active;
    for(unsigned i=0;i<MAX_TRACKED;i++)if(tracked[i]&&GetProcessId(tracked[i])==pid)return 1;
    ULONGLONG now=GetTickCount64();
    if(pid==lastPid&&now-lastCheck<30000)return active;
    lastPid=pid;lastCheck=now;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
    if(!process)return active;
    wchar_t exe[PATH_CAP];DWORD length=PATH_CAP;
    if(QueryFullProcessImageNameW(process,0,exe,&length)) {
        const wchar_t *name=wcsrchr(exe,L'\\');name=name?name+1:exe;
        if(!excluded(name)&&!dcHelper(name)&&(steamGame(exe)||epicGame(exe))) {
            tracked[slot]=process;return 1;
        }
    }
    CloseHandle(process);return active;
}
