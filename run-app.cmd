@echo off
setlocal
set "APP_DIR=%~dp0dist\qt-library-management"

if not exist "%APP_DIR%\qt-library-management.exe" (
    echo Application package not found.
    echo Run windeployqt to create dist\qt-library-management first.
    pause
    exit /b 1
)

start "" "%APP_DIR%\qt-library-management.exe"
