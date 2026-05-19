@echo off
cd /d "%~dp0TF2-Offset-Dumper-master\TF2_Offset_Dumper"
if not exist "Release\TF2_Offset_Dumper.exe" if not exist "Debug\TF2_Offset_Dumper.exe" if not exist "x64\Release\TF2_Offset_Dumper.exe" if not exist "x64\Debug\TF2_Offset_Dumper.exe" (
    echo Building the project...
    set "MSBUILD_PATH="

    where /q msbuild.exe
    if %errorlevel%==0 (
        for /f "delims=" %%i in ('where msbuild.exe') do set "MSBUILD_PATH=%%i" & goto :FoundMsbuild
    )

    if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
        for /f "delims=" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath') do set "VSINSTALLDIR=%%i"
        if defined VSINSTALLDIR (
            if exist "%VSINSTALLDIR%\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=%VSINSTALLDIR%\MSBuild\Current\Bin\MSBuild.exe"
            if not defined MSBUILD_PATH if exist "%VSINSTALLDIR%\MSBuild\15.0\Bin\MSBuild.exe" set "MSBUILD_PATH=%VSINSTALLDIR%\MSBuild\15.0\Bin\MSBuild.exe"
            if not defined MSBUILD_PATH if exist "%VSINSTALLDIR%\MSBuild\14.0\Bin\MSBuild.exe" set "MSBUILD_PATH=%VSINSTALLDIR%\MSBuild\14.0\Bin\MSBuild.exe"
        )
    )

    if not defined MSBUILD_PATH (
        if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
        if not defined MSBUILD_PATH if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files\Microsoft Visual Studio\2022\Professional\MSBuild\Current\Bin\MSBuild.exe"
        if not defined MSBUILD_PATH if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\MSBuild\Current\Bin\MSBuild.exe"
        if not defined MSBUILD_PATH if exist "C:\Program Files\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
        if not defined MSBUILD_PATH if exist "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
        if not defined MSBUILD_PATH if exist "C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe" set "MSBUILD_PATH=C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe"
    )

    :FoundMsbuild
    if not defined MSBUILD_PATH (
        echo MSBuild not found. Please ensure Visual Studio is installed and MSBuild is in PATH, or build the project manually in Visual Studio.
        pause
        exit /b 1
    )

    "%MSBUILD_PATH%" TF2_Offset_Dumper.sln /p:Configuration=Release /p:Platform=x64
    if errorlevel 1 (
        echo Build failed.
        pause
        exit /b 1
    )
)
echo Starting TF2 Offset Dumper...
if exist "Release\TF2_Offset_Dumper.exe" (
    Release\TF2_Offset_Dumper.exe
) else if exist "Debug\TF2_Offset_Dumper.exe" (
    Debug\TF2_Offset_Dumper.exe
) else if exist "x64\Release\TF2_Offset_Dumper.exe" (
    x64\Release\TF2_Offset_Dumper.exe
) else if exist "x64\Debug\TF2_Offset_Dumper.exe" (
    x64\Debug\TF2_Offset_Dumper.exe
) else (
    echo Executable not found. Please build the project first.
    pause
    exit /b 1
)
pause