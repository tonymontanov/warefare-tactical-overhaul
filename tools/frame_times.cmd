@echo off
setlocal
set "WTO_FRAME_SCRIPT=%~dp0frame_times.ps1"
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $p=Join-Path $env:TEMP ('wto-frames-'+(Get-Date -Format yyyyMMdd-HHmmss-fff)+'.csv'); Write-Host $p; & $env:WTO_FRAME_SCRIPT -Capture $p | Format-List"
if errorlevel 1 (pause & exit /b 1)
pause
