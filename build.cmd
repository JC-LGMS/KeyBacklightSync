@echo off
rem SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
rem SPDX-License-Identifier: GPL-3.0-or-later
setlocal
set "ROOT=%~dp0"
cd /d "%ROOT%"

if not defined VCINSTALLDIR (
  call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
  if errorlevel 1 (
    echo vcvars64.bat introuvable
    exit /b 1
  )
)

if not exist build mkdir build
if not exist bin mkdir bin

rc /nologo /I src /fo build\BacklightSync.res src\BacklightSync.rc
if errorlevel 1 exit /b 1

cl /nologo /O2 /std:c++17 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX ^
  src\BacklightSync.cpp build\BacklightSync.res ^
  /Fo:build\BacklightSync.obj /Fe:bin\BacklightSync.exe ^
  /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib
if errorlevel 1 exit /b 1

cl /nologo /O2 /std:c++17 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DBACKLIGHTSYNC_CLI ^
  src\BacklightSync.cpp ^
  /Fo:build\BacklightSyncCli.obj /Fe:bin\BacklightSyncCli.exe ^
  /link /SUBSYSTEM:CONSOLE /ENTRY:wmainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib
if errorlevel 1 exit /b 1

echo Build OK
