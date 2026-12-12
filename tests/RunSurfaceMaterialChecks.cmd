@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 >nul
if errorlevel 1 exit /b 1
if not exist "build\material-checks" mkdir "build\material-checks"
cl /nologo /EHsc /std:c++20 /MDd /I src /I "..\External_Lib\include" ^
    tests\SurfaceMaterialChecks.cpp src\glad.c /Fo"build\material-checks\\" /Fe"build\material-checks\checks.exe" ^
    /link /LIBPATH:"..\External_Lib\lib" glfw3.lib opengl32.lib user32.lib gdi32.lib shell32.lib
if errorlevel 1 exit /b 1
build\material-checks\checks.exe
exit /b %errorlevel%
