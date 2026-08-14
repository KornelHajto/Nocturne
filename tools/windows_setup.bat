@echo off
rem Launcher for tools/windows_setup.ps1
rem Runs the PowerShell bootstrap with the right execution policy.
setlocal
set "SCRIPT=%~dp0windows_setup.ps1"
powershell -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT%" %*
exit /b %ERRORLEVEL%
