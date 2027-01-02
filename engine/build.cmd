@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
  for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64') do set "VSROOT=%%i"
)
if not defined VSROOT set "VSROOT=%ProgramFiles%\Microsoft Visual Studio\2022\Community"
if not defined VSCMD_VER call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if not exist ..\bin mkdir ..\bin
if not exist ..\checks mkdir ..\checks
set "FLAGS=/nologo /std:c++17 /W3 /utf-8 /O2 /Oi /EHsc /fp:fast /MT /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /DWIN32 /Fo..\bin\"
if "%1"=="bake" (
 cl %FLAGS% ..\source\companions.cpp /Fe:..\bin\companions.exe
 if errorlevel 1 exit /b 1
 ..\bin\companions.exe
 exit /b
)
if "%1"=="icon" (
 cl %FLAGS% makeicon.cpp /Fe:..\bin\makeicon.exe
 if errorlevel 1 exit /b 1
 ..\bin\makeicon.exe
 exit /b
)
if "%1"=="local" (
 if not exist ..\bin\local mkdir ..\bin\local
 rc /nologo /d TRAIL_LOCAL /c 65001 /fo ..\bin\local\art.res art.rc
 if errorlevel 1 exit /b 1
 cl %FLAGS% /DTRAIL_LOCAL main.cpp ..\bin\local\art.res /Fe:..\bin\local\PokeTrail.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:trail.manifest /OPT:REF /OPT:ICF /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT
 if errorlevel 1 exit /b 1
 if exist ..\build\CompanionStore\catalog-1.bin (
  if not exist ..\bin\local\CompanionStore mkdir ..\bin\local\CompanionStore
  copy /y /b "..\build\CompanionStore\*.ptp" "..\bin\local\CompanionStore\" >nul
  if errorlevel 1 exit /b 1
  copy /y /b "..\build\CompanionStore\catalog-1.bin" "..\bin\local\CompanionStore\" >nul
  if errorlevel 1 exit /b 1
 )
 exit /b 0
)
rc /nologo /c 65001 /fo ..\bin\art.res art.rc
if errorlevel 1 exit /b 1
if "%1"=="companions" (
 cl %FLAGS% /DTRAIL_LOCAL companions_test.cpp ..\bin\art.res /Fe:..\bin\companions_test.exe /link /MANIFEST:EMBED /MANIFESTINPUT:trail.manifest
 if errorlevel 1 exit /b 1
 exit /b 0
)
if "%1"=="test" (
 cl %FLAGS% test.cpp ..\bin\art.res /Fe:..\bin\test.exe /link /MANIFEST:EMBED /MANIFESTINPUT:trail.manifest
 if errorlevel 1 exit /b 1
 exit /b 0
)
if not exist ..\release mkdir ..\release
cl %FLAGS% main.cpp ..\bin\art.res /Fe:..\release\PokeTrail.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:trail.manifest /OPT:REF /OPT:ICF /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT
exit /b
