@echo off
setlocal
cd /d "%~dp0"
if not "%~2"=="" goto usage
set "RENDER_STAGE="
if /i "%~1"=="staged" (
  set "RENDER_STAGE=build\stage-%RANDOM%-%RANDOM%"
  goto build
)
if "%~1"=="" goto build
if /i not "%~1"=="signed" goto usage

rem A detached signature covers the two launchers in one output directory.
if not defined ReleaseOutputDir set "ReleaseOutputDir=%CD%\build\current\bin"
for %%D in ("%ReleaseOutputDir%\.") do set "SIGN_BIN=%%~fD"
if defined DX12OutputDir (
  for %%D in ("%DX12OutputDir%\.") do if /i not "%%~fD"=="%SIGN_BIN%" (
    echo Signed builds require a common ReleaseOutputDir and DX12OutputDir.
    exit /b 2
  )
)
set "ReleaseOutputDir=%SIGN_BIN%\"
set "DX12OutputDir=%SIGN_BIN%\"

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
if defined RENDER_STAGE (
  call tools\BuildShaderTools.cmd --reuse
) else (
  call tools\BuildShaderTools.cmd
)
if errorlevel 1 exit /b 1

rem Stage in a new directory so neither renderer reuses an old object or PDB.
if defined RENDER_STAGE (
  mkdir "%RENDER_STAGE%" || exit /b 1
  echo Staging Release x64 in "%CD%\%RENDER_STAGE%"
  rem Use the SDK picked by VsDevCmd even when registry discovery is unavailable.
  set "STAGE_SDK=%WindowsSDKVersion:\=%"
  set "TargetPlatformSdkPath=%WindowsSdkDir%"
  set "TargetPlatformDisplayName=Windows"
)
rem Both projects deploy into the same folder. Finish each deployment before the next.
for %%P in (Render-Engine.vcxproj Render-Engine.DX12.vcxproj) do (
  if defined RENDER_STAGE (
    MSBuild %%P /t:Build /p:Configuration=Release /p:Platform=x64 /nologo /verbosity:minimal /nr:false ^
      /p:StageRelease=true /p:_LatestWindowsTargetPlatformVersion=%STAGE_SDK% ^
      /p:WindowsTargetPlatformVersion=%STAGE_SDK% /p:SurfaceSdkVersion=%STAGE_SDK% ^
      /p:IntDir=%RENDER_STAGE%\obj\%%~nP\ /p:OutDir=%RENDER_STAGE%\bin\ ^
      "/flp:LogFile=%RENDER_STAGE%\%%~nP.log;Verbosity=normal"
  ) else (
    MSBuild %%P /t:Build /p:Configuration=Release /p:Platform=x64 /nologo /verbosity:minimal
  )
  if errorlevel 1 exit /b 1
)
if defined RENDER_STAGE (
  for %%F in (Render-Engine.exe Render-Engine-DX12.exe) do (
    certutil.exe -hashfile "%RENDER_STAGE%\bin\%%F" SHA256
    if errorlevel 1 exit /b 1
  )
)
if /i "%~1"=="signed" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\ReleaseSignature.ps1 -Action Sign -BinDir "%SIGN_BIN%\."
  if errorlevel 1 exit /b 1
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\ReleaseSignature.ps1 -Action Verify -BinDir "%SIGN_BIN%\."
  if errorlevel 1 exit /b 1
)
exit /b 0

:usage
echo Usage: Build-Release.cmd [signed ^| staged]
exit /b 2
