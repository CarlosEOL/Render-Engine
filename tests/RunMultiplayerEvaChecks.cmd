@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist "build\staged\checks\planet-eva\eva" mkdir "build\staged\checks\planet-eva\eva"
cl /nologo /EHsc /O2 /Gy /MD /std:c++20 /I src /I "..\External_Lib\include" ^
    tests\MultiplayerEvaChecks.cpp src\Multiplayer.cpp src\SuitPhysics.cpp ^
    /Fo"build\staged\checks\planet-eva\eva\\" /Fe"build\staged\checks\planet-eva\MultiplayerEvaChecks.exe" /link /OPT:REF
if errorlevel 1 exit /b 1
"build\staged\checks\planet-eva\MultiplayerEvaChecks.exe"
exit /b %errorlevel%
