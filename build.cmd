@echo off
rem SPDX-FileCopyrightText: 2026 Jean-Cyril Poiraud <jclgms@gmail.com>
rem SPDX-License-Identifier: GPL-3.0-or-later
setlocal
set "ROOT=%~dp0"
cd /d "%ROOT%"

if not defined VCINSTALLDIR (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
  if not defined VCINSTALLDIR if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
)
if not defined VCINSTALLDIR (
  echo vcvars64.bat introuvable
  exit /b 1
)

rem Derniere norme C++ stable supportee par le compilateur detecte.
set "CXXSTD=/std:c++20"
for /f "tokens=1,2 delims=." %%a in ("%VCToolsVersion%") do set /a VCTOOLS_NUM=%%a*100+%%b
if %VCTOOLS_NUM% GEQ 1452 (set "CXXSTD=/std:c++23") else if %VCTOOLS_NUM% GEQ 1443 set "CXXSTD=/std:c++23preview"

if not exist build mkdir build
if not exist bin mkdir bin

powershell -NoProfile -ExecutionPolicy Bypass -File tools\version.ps1
if errorlevel 1 exit /b 1

rc /nologo /I src /I src\common /I build /fo build\KeyBacklightSync.res src\KeyBacklightSync.rc
if errorlevel 1 exit /b 1

cl /nologo /O2 %CXXSTD% /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX ^
  /I src /I src\common /I src\core /I src\gui /I src\cli /I src\main /I build ^
  src\core\Core.cpp src\gui\Ui.cpp src\gui\Window.cpp src\main\Main.cpp src\common\UpdateCheck.cpp build\KeyBacklightSync.res ^
  /Fo:build\ /Fe:bin\KeyBacklightSync.exe ^
  /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib winhttp.lib
if errorlevel 1 exit /b 1

cl /nologo /O2 %CXXSTD% /EHsc /MT /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DKEYBACKLIGHTSYNC_CLI ^
  /I src /I src\common /I src\core /I src\gui /I src\cli /I src\main /I build ^
  src\core\Core.cpp src\gui\Ui.cpp src\gui\Window.cpp src\cli\Cli.cpp src\main\Main.cpp src\common\UpdateCheck.cpp ^
  /Fo:build\ /Fe:bin\KeyBacklightSyncCli.exe ^
  /link /SUBSYSTEM:CONSOLE /ENTRY:wmainCRTStartup /MANIFEST:EMBED ^
  advapi32.lib user32.lib gdi32.lib gdiplus.lib comctl32.lib comdlg32.lib shell32.lib ole32.lib oleaut32.lib wbemuuid.lib winhttp.lib
if errorlevel 1 exit /b 1

echo Build OK
