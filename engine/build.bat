@echo off
cd /d "%~dp0"
where gcc >nul 2>nul || (echo Install a 64-bit MinGW-w64 compiler and add it to PATH. & exit /b 1)
where windres >nul 2>nul || (echo Missing MinGW-w64 windres. & exit /b 1)
windres ScreenMirror.rc -O coff -o ScreenMirror.res
if errorlevel 1 exit /b 1
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic -static -mwindows ScreenMirror.c CaptureClipboard.c GameWatch.c GameDiscovery.c Toast.c WinCapture.c ScreenMirror.res -o "qxndelle desktop.exe" -ld3d11 -ldxgi -ld3dcompiler -ldxguid -luuid -lgdi32 -luser32 -lwinmm -lshell32 -ladvapi32 -lole32 -loleaut32 -lwindowscodecs -lshcore -lruntimeobject -s
if errorlevel 1 exit /b 1
echo Built qxndelle desktop.exe
