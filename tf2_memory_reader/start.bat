@echo off
cd /d "%~dp0"
echo Starting TF2 Memory Reader...

:: Check if it built in the Release folder (Visual Studio generator)
if exist build\Release\TF2_Memory_Reader.exe (
    start build\Release\TF2_Memory_Reader.exe
    exit
) 

:: Check if it built in the root build folder (MinGW/Ninja generators)
if exist build\TF2_Memory_Reader.exe (
    start build\TF2_Memory_Reader.exe
    exit
)

:: If neither exists, warn the user
echo.
echo Could not find the executable! 
echo Make sure you run build.bat first and verify that the build succeeds.
pause
