@echo off
setlocal
cd /d "%~dp0..\engine"
if not defined VSCMD_VER (
  for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64') do set "VSROOT=%%i"
)
if not defined VSROOT set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if not defined VSCMD_VER call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if not exist ..\bin mkdir ..\bin
if not exist ..\checks mkdir ..\checks
set "FLAGS=/nologo /std:c++17 /W3 /utf-8 /O2 /Oi /EHsc /fp:fast /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /DWIN32 /Fo..\bin\"

rc /nologo /d TRAIL_LOCAL /c 65001 /fo ..\bin\panel_art.res art.rc
if errorlevel 1 exit /b 1
cl %FLAGS% /DTRAIL_LOCAL ..\source\panel_check.cpp ..\bin\panel_art.res /Fe:..\bin\panel_check.exe /link /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /MANIFESTINPUT:trail.manifest /STACK:33554432
if errorlevel 1 exit /b 1
..\bin\panel_check.exe
exit /b %errorlevel%
