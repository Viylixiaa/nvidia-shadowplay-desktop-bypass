@echo off
setlocal
cd /d "%~dp0"
where gcc >nul 2>nul || (echo Install x64 MinGW-w64 and add gcc to PATH. & exit /b 1)
where windres >nul 2>nul || (echo Missing MinGW-w64 windres. & exit /b 1)
where cargo >nul 2>nul || (echo Install Rust and add cargo to PATH. & exit /b 1)
call engine\build.bat
if errorlevel 1 exit /b 1
cd /d "%~dp0panel"
set CARGO_TARGET_X86_64_PC_WINDOWS_GNU_LINKER=gcc
set RUSTFLAGS=-C target-feature=+crt-static
cargo build --locked --release --target x86_64-pc-windows-gnu
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist dist mkdir dist
copy /y "engine\qxndelle desktop.exe" "dist\qxndelle desktop.exe" >nul
if errorlevel 1 exit /b 1
copy /y "panel\target\x86_64-pc-windows-gnu\release\qxndelle-menu.exe" "dist\qxndelle menu.exe" >nul
if errorlevel 1 exit /b 1
copy /y README.txt dist\README.txt >nul
copy /y LICENSE.txt dist\LICENSE.txt >nul
copy /y auto-pause-games.txt dist\auto-pause-games.txt >nul
xcopy /e /i /y licenses dist\licenses >nul
xcopy /e /i /y packaging dist >nul
if errorlevel 1 exit /b 1
echo Built both Windows x64 apps in dist.
