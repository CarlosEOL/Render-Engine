@echo off
setlocal
cd /d "%~dp0"
if not "%~2"=="" goto usage
set "RELEASE_ROOT=build\staged"
if /i "%~1"=="staged" goto build
if "%~1"=="" goto build
if /i not "%~1"=="signed" goto usage

:build
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -version [17.0^,18.0^) -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (
  echo Visual Studio 2022 with the x64 C++ tools is required.
  exit /b 1
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
call tools\BuildShaderTools.cmd --reuse
if errorlevel 1 exit /b 1

if not exist "%RELEASE_ROOT%\" (
  mkdir "%RELEASE_ROOT%" || exit /b 1
)
echo Building Release x64 in "%CD%\%RELEASE_ROOT%\bin"
rem Use the SDK picked by VsDevCmd even when registry discovery is unavailable.
set "SDK_ARGS="
set "SDK_VERSION="
if defined WindowsSDKVersion set "SDK_VERSION=%WindowsSDKVersion:\=%"
if defined SDK_VERSION (
  set "TargetPlatformSdkPath=%WindowsSdkDir%"
  set "TargetPlatformDisplayName=Windows"
  set "SDK_ARGS=/p:_LatestWindowsTargetPlatformVersion=%SDK_VERSION% /p:WindowsTargetPlatformVersion=%SDK_VERSION% /p:SurfaceSdkVersion=%SDK_VERSION%"
)
rem Both projects deploy into the same folder. Finish each deployment before the next.
for %%P in (Render-Engine.vcxproj Render-Engine.DX12.vcxproj) do (
  MSBuild %%P /t:Build /p:Configuration=Release /p:Platform=x64 /nologo /verbosity:minimal /nr:false ^
    /p:StageRelease=true %SDK_ARGS% "/flp:LogFile=%RELEASE_ROOT%\%%~nP.log;Verbosity=normal"
  if errorlevel 1 exit /b 1
)
if /i "%~1"=="staged" (
  for %%F in (Render-Engine.exe Render-Engine-DX12.exe) do (
    certutil.exe -hashfile "%RELEASE_ROOT%\bin\%%F" SHA256
    if errorlevel 1 exit /b 1
  )
)
if /i "%~1"=="signed" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\PublishRelease.ps1
  if errorlevel 1 exit /b 1
)
exit /b 0

:usage
echo Usage: Build-Release.cmd [signed ^| staged]
exit /b 2
