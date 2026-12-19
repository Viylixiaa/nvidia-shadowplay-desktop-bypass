#ifndef QXNDELLE_DISCOVERY_RULES_H
#define QXNDELLE_DISCOVERY_RULES_H
#include <wchar.h>
#include <wctype.h>
#include <stddef.h>
#include <string.h>
static inline int dcEqualN(const wchar_t *a,const wchar_t *b,size_t n) {
    for(size_t i=0;i<n;i++)if(!a[i]||!b[i]||towlower(a[i])!=towlower(b[i]))return 0;
    return 1;
}
static inline int dcUnder(const wchar_t *path,const wchar_t *root) {
    size_t n=wcslen(root);while(n&&root[n-1]==L'\\')n--;
    return n>3&&wcslen(path)>n+1&&dcEqualN(path,root,n)&&path[n]==L'\\';
}
static inline int dcEqual(const wchar_t *a,const wchar_t *b) {
    return wcslen(a)==wcslen(b)&&dcEqualN(a,b,wcslen(a));
}
/* Steam library paths may be on any drive. Match a complete folder component. */
static inline const wchar_t *dcSteamFolder(const wchar_t *path) {
    const wchar_t marker[]=L"\\steamapps\\common\\";
    size_t n=wcslen(marker);
    for(const wchar_t *p=path;*p;p++)if(*p==L'\\'&&dcEqualN(p,marker,n)) {
        const wchar_t *folder=p+n,*end=wcschr(folder,L'\\');
        if(end&&end>folder&&end[1])return folder;
    }
    return NULL;
}
static inline int dcHelper(const wchar_t *name) {
    const wchar_t *exclude[]={L"steam.exe",L"steamwebhelper.exe",L"EpicGamesLauncher.exe",
        L"EpicWebHelper.exe",L"launcher.exe",L"setup.exe",L"install.exe",L"uninstall.exe",
        L"UnityCrashHandler64.exe",L"CrashReportClient.exe",L"CrashReportClientEditor.exe",
        L"EasyAntiCheat.exe",L"EasyAntiCheat_EOS.exe",L"BEService.exe",L"GameLauncher.exe",
        L"UEPrereqSetup_x64.exe",L"UE4PrereqSetup_x64.exe"};
    for(size_t i=0;i<sizeof(exclude)/sizeof(exclude[0]);i++)if(dcEqual(name,exclude[i]))return 1;
    return 0;
}
/* Extract a quoted key/value pair, accepting ACF whitespace or JSON colon.
 * Decode the common escaped JSON characters; fail closed on unusual escapes. */
static inline int dcField(const char *data,const char *key,int json,char *value,size_t cap) {
    if(cap<2)return 0;
    size_t k=strlen(key);
    for(const char *p=data;(p=strchr(p,'"'))!=NULL;p++) {
        if(strncmp(p+1,key,k)||p[k+1]!='"')continue;
        const char *q=p+k+2;while(*q==' '||*q=='\t'||*q=='\r'||*q=='\n')q++;
        if(json){if(*q++!=':')continue;while(*q==' '||*q=='\t'||*q=='\r'||*q=='\n')q++;}
        if(*q++!='"')continue;
        size_t n=0;
        while(*q&&*q!='"'&&n+1<cap) {
            char c=*q++;
            if(c=='\\'&&json) {
                c=*q++;if(c!='\\'&&c!='"'&&c!='/')return 0;
            }
            value[n++]=c;
        }
        if(*q!='"'||!n)return 0;
        value[n]=0;
        return 1;
    }
    return 0;
}
#endif
