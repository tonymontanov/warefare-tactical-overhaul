@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\setup.ps1" -Action Prerequisites %*
if errorlevel 1 (
    pause
    exit /b 1
)
pause
