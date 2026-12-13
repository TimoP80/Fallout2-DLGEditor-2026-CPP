@echo off
rem =============================================================================
rem Build script for Fallout 2 Dialogue Editor (Qt6 C++ project)
rem =============================================================================
setlocal

set "PROJECT_DIR=%~dp0"
cd /d "%PROJECT_DIR%"

set "BUILD_DIR=build"

rem -- Toolchain: Qt 6 (MinGW kit) and its compiler --
rem Change these two lines if you use another Qt version or kit.
set "QT_DIR=C:/Qt/6.12.0/mingw_64"
set "MINGW_DIR=C:/Qt/Tools/mingw1310_64/bin"

if not exist "%QT_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
    echo ERROR: Qt 6 not found in %QT_DIR%
    echo Edit QT_DIR in this script to point at your Qt kit folder.
    goto :fail
)

set "PATH=%MINGW_DIR%;%QT_DIR%\bin;%PATH%"

rem -- Delete a build cache that was made for a different folder --
rem CMake refuses to use it, and gives the "directory is different" error.
if exist "%BUILD_DIR%\CMakeCache.txt" (
    findstr /I /C:"CMAKE_CACHEFILE_DIR:INTERNAL=%CD:\=/%" "%BUILD_DIR%\CMakeCache.txt" >nul
    if errorlevel 1 (
        echo Old build cache was made for another folder. Removing it...
        rmdir /s /q "%BUILD_DIR%"
    )
)

if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"

rem -- Configure --
echo Configuring project with CMake...
cmake -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="%QT_DIR%" -S . -B "%BUILD_DIR%"
if errorlevel 1 goto :fail

rem -- Build --
echo Building project...
cmake --build "%BUILD_DIR%" --config Debug
if errorlevel 1 goto :fail

rem -- Copy the Qt DLLs next to the exe --
rem Without this step the exe shows "Qt6Core.dll was not found".
rem The deploy is quiet: no console window, no translations.
echo Copying Qt runtime files...
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-opengl-sw --compiler-runtime "%BUILD_DIR%\fallout2-dialogue-editor.exe"
if errorlevel 1 goto :fail

echo.
echo Build completed successfully!
echo Output: %BUILD_DIR%\fallout2-dialogue-editor.exe
pause
exit /b 0

:fail
echo.
echo BUILD FAILED. See the errors above.
pause
exit /b 1
