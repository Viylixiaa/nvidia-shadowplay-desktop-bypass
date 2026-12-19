/* No process injection, modules, driver queries, network, or game memory
 * reads. Only local executable names in the current Windows session. */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "GameWatch.h"
#include "GameDiscovery.h"
#define MAX_GAMES 128
#define GAME_CHECK_MS 2000
static const wchar_t *defaults[]={
    L"!RobloxPlayerBeta.exe",L"!RobloxPlayer.exe",L"FortniteClient-Win64-Shipping.exe",
    L"cs2.exe",L"VALORANT-Win64-Shipping.exe",L"r5apex.exe",L"Overwatch.exe",
    L"RocketLeague.exe",L"Minecraft.Windows.exe",L"GTA5.exe",L"GTA5_Enhanced.exe",
    L"RainbowSix.exe",L"RainbowSix_DX11.exe",L"Cyberpunk2077.exe",L"eldenring.exe",
    L"dota2.exe",L"League of Legends.exe",L"Destiny2.exe",L"Warframe.x64.exe",
    L"helldivers2.exe",L"Marvel-Win64-Shipping.exe",L"TheFinals.exe",L"FallGuys_client_game.exe"
};
static wchar_t games[MAX_GAMES][MAX_PATH];
static unsigned gameCount;
static wchar_t exclusions[MAX_GAMES][MAX_PATH];
static unsigned exclusionCount;
static BOOL excluded(const wchar_t *name) {
    for(unsigned i=0;i<exclusionCount;i++)if(!_wcsicmp(exclusions[i],name))return TRUE;
    return FALSE;
}
static HANDLE stopEvent,thread;
static HWND receiver;
static ULONG_PTR generation;
static DWORD sessionId;
static BOOL sessionValid;
static BOOL listPath(wchar_t path[MAX_PATH]) {
    DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH);
    if(!n||n>=MAX_PATH)return FALSE;
    wchar_t *slash=wcsrchr(path,L'\\');
    const wchar_t filename[]=L"auto-pause-games.txt";
    if(!slash||(size_t)(slash-path+1)+wcslen(filename)>=MAX_PATH)return FALSE;
    wcscpy(slash+1,filename);
    return TRUE;
}
static void addName(const wchar_t *name) {
    BOOL deny=*name==L'!';if(deny)name++;
    size_t n=wcslen(name);
    if(n<5||n>=MAX_PATH||(deny?exclusionCount:gameCount)>=MAX_GAMES||_wcsicmp(name+n-4,L".exe")||
        wcspbrk(name,L"\\/:*?\"<>|"))return;
    if(!_wcsicmp(name,L"qxndelle desktop.exe")||!_wcsicmp(name,L"qxndelle menu.exe"))return;
    if(deny){if(!excluded(name))wcscpy(exclusions[exclusionCount++],name);return;}
    for(unsigned i=0;i<gameCount;i++)if(!_wcsicmp(games[i],name))return;
    wcscpy(games[gameCount++],name);
}
static BOOL loadGames(void) {
    gameCount=0;exclusionCount=0;
    wchar_t path[MAX_PATH];
    if(!listPath(path))return FALSE;
    DWORD attrs=GetFileAttributesW(path);
    if(attrs==INVALID_FILE_ATTRIBUTES) {
        DWORD e=GetLastError();
        if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return FALSE;
        for(unsigned i=0;i<sizeof(defaults)/sizeof(defaults[0]);i++)addName(defaults[i]);
        return TRUE;
    }
    FILE *f=_wfopen(path,L"rb");
    if(!f)return FALSE;
    char line[1024];
    unsigned lines=0;
    while(lines++<2048&&fgets(line,sizeof(line),f)) {
        size_t len=strlen(line);
        if(len==sizeof(line)-1&&line[len-1]!='\n') {
            int c;while((c=fgetc(f))!=EOF&&c!='\n'){}continue;
        }
        char *start=line;
        if(lines==1&&len>=3&&!memcmp(start,"\xef\xbb\xbf",3))start+=3;
        while(*start==' '||*start=='\t')start++;
        if(*start=='#'||*start==';')continue;
        char *end=start+strlen(start);
        while(end>start&&(end[-1]==' '||end[-1]=='\t'||end[-1]=='\r'||end[-1]=='\n'))*--end=0;
        if(!*start)continue;
        wchar_t name[MAX_PATH];
        if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,start,-1,name,MAX_PATH)>0)addName(name);
    }
    BOOL ok=!ferror(f);
    fclose(f);
    return ok;
}
static int scan(void) {
    if(!sessionValid)return -1;
    if(!gameCount)return 0;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE)return -1;
    PROCESSENTRY32W pe={0};pe.dwSize=sizeof(pe);
    int result=0;
    if(Process32FirstW(snapshot,&pe)) {
        do {
            for(unsigned i=0;i<gameCount;i++)if(!_wcsicmp(pe.szExeFile,games[i])&&!excluded(pe.szExeFile)) {
                DWORD session;
                if(ProcessIdToSessionId(pe.th32ProcessID,&session)&&session==sessionId) {result=1;goto done;}
            }
        }while(Process32NextW(snapshot,&pe));
        if(GetLastError()!=ERROR_NO_MORE_FILES)result=-1;
    } else if(GetLastError()!=ERROR_NO_MORE_FILES)result=-1;
done:
    CloseHandle(snapshot);
    return result;
}
static DWORD WINAPI watcher(void *unused) {
    (void)unused;
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    ULONG_PTR token=generation;
    while(WaitForSingleObject(stopEvent,GAME_CHECK_MS)==WAIT_TIMEOUT) {
        int result=scan();
        if(discoveryScan(excluded))result=1;
        if(WaitForSingleObject(stopEvent,0)!=WAIT_TIMEOUT)break;
        PostMessageW(receiver,WM_GAME_WATCH,(WPARAM)(INT_PTR)result,(LPARAM)token);
    }
    return 0;
}
ULONG_PTR gameWatchGeneration(void){return generation;}
void gameWatchStop(void) {
    if(thread){SetEvent(stopEvent);WaitForSingleObject(thread,INFINITE);CloseHandle(thread);thread=NULL;}
    if(stopEvent){CloseHandle(stopEvent);stopEvent=NULL;}
    discoveryReset();
    generation++;
}
int gameWatchStart(HWND notify) {
    gameWatchStop();
    if(!loadGames())return -1;
    receiver=notify;
    sessionValid=ProcessIdToSessionId(GetCurrentProcessId(),&sessionId);
    if(!sessionValid)return -1;
    stopEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!stopEvent)return -1;
    int first=scan();
    thread=CreateThread(NULL,0,watcher,NULL,0,NULL);
    if(!thread){CloseHandle(stopEvent);stopEvent=NULL;return -1;}
    return first;
}
BOOL gameWatchEdit(HWND owner) {
    wchar_t path[MAX_PATH];if(!listPath(path))return FALSE;
    if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES) {
        FILE *f=_wfopen(path,L"wb");if(!f)return FALSE;
        fputs("# Optional exact game names; !name.exe excludes automatic detection. Save and reload via the tray.\r\n",f);
        for(unsigned i=0;i<sizeof(defaults)/sizeof(defaults[0]);i++) {
            char name[MAX_PATH];
            if(WideCharToMultiByte(CP_UTF8,0,defaults[i],-1,name,sizeof(name),NULL,NULL)>0)
                fprintf(f,"%s\r\n",name);
        }
        fclose(f);
    }
    /* Use the normal Windows file association, not a shell command. */
    return (INT_PTR)ShellExecuteW(owner,L"open",path,NULL,NULL,SW_SHOWNORMAL)>32;
}
