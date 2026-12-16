@echo off
setlocal
cd /d "%~dp0.."
if not exist "..\External_Lib\lib\NvCloth_x64.lib" (
    echo Build the NVIDIA solver first with tools\BuildNvCloth.ps1
    exit /b 1
)
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist "build\current\checks" mkdir "build\current\checks"
cl /nologo /EHsc /std:c++20 /MD /O2 /DNDEBUG /DRENDER_ENGINE_NVCLOTH=1 ^
    /DNV_CLOTH_IMPORT= /DNV_CLOTH_ENABLE_DX11=1 /DNV_CLOTH_ENABLE_CUDA=0 ^
    /I src /I "..\External_Lib\include" /I tools\nvcloth\compat ^
    /I "..\External_Lib\src\NvCloth\NvCloth\include" /I "..\External_Lib\src\NvCloth\PxShared\include" ^
    tests\CrewHairChecks.cpp src\CrewHair.cpp /Fo"build\current\checks\\" /Fe"build\current\checks\CrewHairChecks.exe" ^
    /link "..\External_Lib\lib\NvCloth_x64.lib" d3d11.lib dxgi.lib
if errorlevel 1 exit /b 1
"build\current\checks\CrewHairChecks.exe" %*
exit /b %errorlevel%
