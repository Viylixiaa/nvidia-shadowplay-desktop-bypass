#include "DiscoveryRules.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(dcSteamFolder(L"D:\\Games\\SteamApps\\Common\\Example\\game.exe"));
    assert(!dcSteamFolder(L"D:\\Games\\fakeSteamApps\\Common\\Example\\game.exe"));
    assert(!dcSteamFolder(L"D:\\Games\\SteamApps\\Common\\game.exe"));
    assert(dcUnder(L"D:\\Epic\\Example\\Binaries\\Game.exe",L"d:\\epic\\example"));
    assert(dcUnder(L"D:\\Epic\\Example\\Game.exe",L"D:\\Epic\\Example\\"));
    assert(!dcUnder(L"D:\\Epic\\Example2\\Game.exe",L"D:\\Epic\\Example"));
    assert(!dcUnder(L"D:\\game.exe",L"D:\\"));
    assert(dcHelper(L"CrashReportClient.exe"));assert(dcHelper(L"STEAM.EXE"));
    assert(!dcHelper(L"game.exe"));
    char value[128];
    assert(dcField("\"AppState\" { \"installdir\" \"Game Folder\" }","installdir",0,value,sizeof(value)));
    assert(!strcmp(value,"Game Folder"));
    assert(dcField("{\"InstallLocation\": \"D:\\\\Games\\\\Example\", \"LaunchExecutable\": \"Bin/Game.exe\"}","InstallLocation",1,value,sizeof(value)));
    assert(!strcmp(value,"D:\\Games\\Example"));
    assert(dcField("{\"LaunchExecutable\": \"Bin/Game.exe\"}","LaunchExecutable",1,value,sizeof(value)));
    assert(!strcmp(value,"Bin/Game.exe"));
    assert(!dcField("{\"InstallLocation\": \"D:\\q\"}","InstallLocation",1,value,sizeof(value)));
    assert(!dcField("{\"InstallLocation\": \"Too long\"}","InstallLocation",1,value,3));
    assert(!dcField("{\"InstallLocation\": \"Unclosed","InstallLocation",1,value,sizeof(value)));
    assert(!dcField("{\"Other\": \"value\"}","InstallLocation",1,value,sizeof(value)));
    puts("20 discovery rule and manifest checks passed");
}
