@echo off
rem Double-click to install the mod into the game and start it. See play.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0play.ps1" %*
if errorlevel 1 pause
