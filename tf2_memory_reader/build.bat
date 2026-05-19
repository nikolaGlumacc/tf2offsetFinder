@echo off
cd /d "%~dp0"
echo Configuring and building TF2 Memory Reader...

:: Generate build files
cmake -B build

:: Build the project in Release mode
cmake --build build --config Release

if %errorlevel% neq 0 (
    echo.
    echo Build failed! Please check the errors above.
    pause
    exit /b %errorlevel%
)

echo.
echo Build successful! You can now run start.bat
pause
