@echo off
rem =============================================================================
rem Run script for VaultScript
rem Use it when the exe does not start because a Qt DLL was not found.
rem It puts the Qt and MinGW folders on PATH for this run only.
rem =============================================================================
setlocal

set "PROJECT_DIR=%~dp0"
cd /d "%PROJECT_DIR%"

set "QT_DIR=C:/Qt/6.12.0/mingw_64"
set "MINGW_DIR=C:/Qt/Tools/mingw1310_64/bin"
set "EXE=%PROJECT_DIR%build\vaultscript.exe"

if not exist "%EXE%" (
    echo ERROR: %EXE% not found.
    echo Run vaultscript-build.bat first.
    pause
    exit /b 1
)

set "PATH=%MINGW_DIR%;%QT_DIR%\bin;%PATH%"

start "" "%EXE%"
exit /b 0
