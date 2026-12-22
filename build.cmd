@echo off
rem SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
rem SPDX-License-Identifier: GPL-3.0-or-later
setlocal
set "ROOT=%~dp0"
cd /d "%ROOT%"

if defined VCINSTALLDIR goto :have_vc
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VCVARS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
  echo vcvars64.bat introuvable
  exit /b 1
)
call "%VCVARS%" >nul
if errorlevel 1 (
  echo Echec de l'initialisation de l'environnement Visual Studio
  exit /b 1
)
:have_vc

if not exist build mkdir build
if not exist bin mkdir bin

rc /nologo /I src /fo build\KeyBacklightSync.res src\KeyBacklightSync.rc
if errorlevel 1 exit /b 1

cl /nologo /O2 /std:c++20 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX ^
  src\Core.cpp src\Ui.cpp src\Window.cpp src\Main.cpp src\UpdateCheck.cpp build\KeyBacklightSync.res ^
  /Fo:build\ /Fe:bin\KeyBacklightSync.exe ^
  /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib winhttp.lib
if errorlevel 1 exit /b 1

cl /nologo /O2 /std:c++20 /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DKEYBACKLIGHTSYNC_CLI ^
  src\Core.cpp src\Ui.cpp src\Window.cpp src\Cli.cpp src\Main.cpp src\UpdateCheck.cpp ^
  /Fo:build\ /Fe:bin\KeyBacklightSyncCli.exe ^
  /link /SUBSYSTEM:CONSOLE /ENTRY:wmainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib winhttp.lib
if errorlevel 1 exit /b 1

echo Build OK
