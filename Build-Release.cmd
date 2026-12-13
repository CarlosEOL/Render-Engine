@echo off
setlocal
cd /d "%~dp0"
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -version [17.0^,18.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (
  echo Visual Studio 2022 with the x64 C++ tools is required.
  exit /b 1
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
call tools\BuildShaderTools.cmd
if errorlevel 1 exit /b 1

rem Both projects deploy into the same folder. Finish each deployment before the next.
for %%P in (Render-Engine.vcxproj Render-Engine.DX12.vcxproj) do (
  MSBuild %%P /t:Build /p:Configuration=Release /p:Platform=x64 /nologo /verbosity:minimal
  if errorlevel 1 exit /b 1
)
exit /b 0
