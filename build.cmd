@echo off
rem Builds Flameshot on Windows with MSVC + Ninja. Usage: build.cmd Debug^|Release
rem Release also installs a portable copy (exe + Qt DLLs) to out\dist\flameshot.
rem Qt location: set QT_DIR to override the default below.
setlocal
set "CONFIG=%~1"
if /i "%CONFIG%"=="Debug" (
    set "BUILD_DIR=%~dp0out\build\x64-debug"
) else if /i "%CONFIG%"=="Release" (
    set "BUILD_DIR=%~dp0out\build\x64-release"
) else (
    echo Usage: %~nx0 Debug^|Release
    exit /b 2
)
if not defined QT_DIR set "QT_DIR=D:\Qt\6.9.3\msvc2022_64"
if not exist "%QT_DIR%\lib\cmake\Qt6" (
    echo Qt not found at "%QT_DIR%". Set QT_DIR to your Qt msvc2022_64 folder.
    exit /b 1
)

rem Visual Studio: VS_DIR override, else vswhere, else the standard install folders
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not defined VS_DIR if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_DIR=%%i"
)
if not defined VS_DIR (
    for /d %%v in ("%ProgramFiles%\Microsoft Visual Studio\*") do for /d %%e in ("%%v\*") do (
        if exist "%%e\VC\Auxiliary\Build\vcvars64.bat" set "VS_DIR=%%e"
    )
)
if not exist "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" (
    echo No Visual Studio with C++ tools found. Set VS_DIR to its install folder.
    exit /b 1
)
rem vcvars needs vswhere on PATH
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "%VS_DIR%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "PATH=%VS_DIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS_DIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

cmake -S "%~dp0." -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% ^
    -DCMAKE_C_COMPILER=cl.exe -DCMAKE_CXX_COMPILER=cl.exe ^
    -DCMAKE_PREFIX_PATH="%QT_DIR%" -DUSE_PORTABLE_CONFIG=TRUE -DUSE_MP=ON || exit /b 1
cmake --build "%BUILD_DIR%" || exit /b 1

if /i "%CONFIG%"=="Release" (
    cmake --install "%BUILD_DIR%" --prefix "%~dp0out\dist\flameshot" || exit /b 1
    echo Portable build: %~dp0out\dist\flameshot\bin\flameshot.exe
) else (
    echo Debug build: %BUILD_DIR%\src\flameshot.exe
)
