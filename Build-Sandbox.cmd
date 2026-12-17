@echo off
setlocal
cd /d "%~dp0"
if not "%~2"=="" goto usage
set "BACKEND=%~1"
if not defined BACKEND set "BACKEND=Both"
if /i not "%BACKEND%"=="Both" if /i not "%BACKEND%"=="OpenGL" if /i not "%BACKEND%"=="DX12" goto usage

set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -version [17.0^,18.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (
  echo Visual Studio 2022 with the x64 C++ tools is required.
  exit /b 1
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1

rem Deploy one renderer at a time because they share the sandbox runtime files.
set "BUILD_ARGS=/t:Build /p:Configuration=Release /p:Platform=x64 /p:RenderSandbox=true /nologo /verbosity:minimal"
if /i not "%BACKEND%"=="DX12" (
  MSBuild Render-Engine.vcxproj %BUILD_ARGS%
  if errorlevel 1 exit /b 1
)
if /i not "%BACKEND%"=="OpenGL" (
  call tools\BuildShaderTools.cmd
  if errorlevel 1 exit /b 1
  MSBuild Render-Engine.DX12.vcxproj %BUILD_ARGS%
  if errorlevel 1 exit /b 1
)
exit /b 0

:usage
echo Usage: Build-Sandbox.cmd [OpenGL^|DX12^|Both]
exit /b 2
