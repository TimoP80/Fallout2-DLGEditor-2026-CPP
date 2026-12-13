@echo off
rem =============================================================================
rem Installer build script for Fallout 2 Dialogue Editor (Qt6 C++ project)
rem Builds the app, copies the Qt DLLs, and writes the Windows setup program.
rem The setup program is written to build\Fallout2DialogueEditor-1.0.0-win64.exe
rem =============================================================================
setlocal

set "PROJECT_DIR=%~dp0"
cd /d "%PROJECT_DIR%"

set "BUILD_DIR=build"

rem -- Toolchain: Qt 6 (MinGW kit) and its compiler --
rem Change these lines if you use another Qt version or kit.
set "QT_DIR=C:/Qt/6.12.0/mingw_64"
set "MINGW_DIR=C:/Qt/Tools/mingw1310_64/bin"
set "NSIS_DIR=C:/Program Files (x86)/NSIS"

if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
    echo ERROR: Qt 6 not found in %QT_DIR%
    echo Edit QT_DIR in this script to point at your Qt kit folder.
    goto :fail
)

if not exist "%NSIS_DIR%\makensis.exe" (
    echo ERROR: NSIS not found in %NSIS_DIR%
    echo Install NSIS from https://nsis.sourceforge.io/ or edit NSIS_DIR.
    goto :fail
)

set "PATH=%MINGW_DIR%;%QT_DIR%\bin;%NSIS_DIR%;%PATH%"

if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo Configuring project with CMake...
    cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DIR%" -S . -B "%BUILD_DIR%"
    if errorlevel 1 goto :fail
)

echo Building project...
cmake --build "%BUILD_DIR%" --config Release
if errorlevel 1 goto :fail

echo Building the installer with CPack and NSIS...
cmake --build "%BUILD_DIR%" --target package
if errorlevel 1 goto :fail

echo.
echo Installer created:
echo   %PROJECT_DIR%%BUILD_DIR%\Fallout2DialogueEditor-1.0.0-win64.exe
echo.
echo This setup program installs the app with its Qt DLLs, adds a Start Menu
echo shortcut, and includes an uninstaller.
pause
exit /b 0

:fail
echo.
echo INSTALLER BUILD FAILED. See the errors above.
pause
exit /b 1
