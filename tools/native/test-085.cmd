@echo off
setlocal
set "WTO_BENCH_LIGHT="
where python.exe >nul || goto failed
call :run "12_01 static, 0.78 reference 21.85-22.46 FPS" -BenchLight || goto failed
call :run "12_01 motion, 0.78 reference 27.90 FPS" -BenchLight -Motion || goto failed
call :run "4_10 reload, 0.78 reference 49.09 FPS" -BenchLight -ArchiveSave 4_10 -Reload || goto failed
call :run "8_09, 0.78 reference 32.16 FPS" -BenchLight -ArchiveSave 8_09 || goto failed
call :run "8_09 reload, 0.78 reference 34.55 FPS" -BenchLight -ArchiveSave 8_09 -Reload || goto failed
call :run "12_01 detailed, timing probes enabled" || goto failed
echo Completed all six routes.
pause
exit /b 0

:run
echo %~1
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0play.ps1" -Benchmark %2 %3 %4 %5 || exit /b 1
python -B "%~dp0..\battle_report.py" --pacing || exit /b 1
python -B "%~dp0..\battle_report.py" --phases || exit /b 1
exit /b 0

:failed
echo Benchmark stopped. Check the message above.
pause
exit /b 1
