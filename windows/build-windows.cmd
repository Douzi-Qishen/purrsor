@echo off
setlocal
cd /d "%~dp0"
if not exist "build" mkdir "build"
if not exist "dist" mkdir "dist"
python src\resources.py || exit /b 1
zig c++ -target x86_64-windows-gnu -std=c++17 -O2 -s -municode -Wl,--subsystem,windows -fno-exceptions -fno-rtti src\purrsor.cpp build\pet.res -o build\Purrsor.exe -lgdiplus -lshlwapi -lshell32 -lole32 -luuid -lcomctl32 -lwinmm -lgdi32 -luser32 -lshcore -lcomdlg32 || exit /b 1
if /i "%1"=="installer" makensis /INPUTCHARSET UTF8 src\install.nsi
