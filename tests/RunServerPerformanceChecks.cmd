@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist "build\current\checks" mkdir "build\current\checks"
cl /nologo /EHsc /O2 /MD /std:c++20 /I src /I "..\External_Lib\include" ^
    tests\ServerPerformanceChecks.cpp src\Multiplayer.cpp ^
    /Fo"build\current\checks\\" /Fe"build\current\checks\ServerPerformanceChecks.exe"
if errorlevel 1 exit /b 1
"build\current\checks\ServerPerformanceChecks.exe"
exit /b %errorlevel%
