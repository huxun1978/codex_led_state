@echo off
chcp 65001 >nul
echo.
echo   ======================================
echo     Codex LED - CDP Auto Mode
echo     Monitor ^+ Watch
echo   ======================================
echo.
echo   Starting CDP monitor (reads Codex state)...
start "Codex Monitor" cmd /c "cd /d %~dp0scripts && python codex_monitor.py"
echo   Starting watch (sync to ESP32)...
start "Codex Watch" cmd /c "cd /d %~dp0scripts && python codex_companion.py --wifi watch C:\Users\huawei\Documents\Ledlight\status.txt"
echo.
echo   Both processes started!
echo   LEDs will auto-update as Codex works.
echo   Close this window when done.
echo.
pause
