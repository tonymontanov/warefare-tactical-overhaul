@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0test-engine.ps1" -RunBenchmarks
if errorlevel 1 (
    echo Benchmark stopped. Check the message above.
    pause
    exit /b 1
)
pause
