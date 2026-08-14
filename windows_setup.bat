@echo off
REM Bootstraps the Nocturne Windows dev environment.
REM Launches the PowerShell setup script with execution policy bypass.
setlocal
set "SCRIPT_DIR=%~dp0tools"
if not exist "%SCRIPT_DIR%\windows_setup.ps1" (
    echo ERROR: tools\windows_setup.ps1 not found next to this script.
    exit /b 1
)
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%\windows_setup.ps1" %*
endlocal
