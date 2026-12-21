@echo off
setlocal
cd /d "%~dp0.."
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -version [17.0^,18.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
set "OUT=build\staged\checks\blueprints"
if not exist "%OUT%" mkdir "%OUT%"
cl /nologo /DGLM_ENABLE_EXPERIMENTAL /EHsc /std:c++20 /Gy /O2 /MD /I src /I "..\External_Lib\include" tools\ExportBlueprints.cpp /Fo"%OUT%\ExportBlueprints.obj" /Fe"%OUT%\ExportBlueprints.exe" /link /OPT:REF gdiplus.lib
if errorlevel 1 exit /b 1
"%OUT%\ExportBlueprints.exe" %*
