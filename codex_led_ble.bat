@echo off
chcp 65001 >nul
echo.
echo   ======================================
echo     Codex LED - Bluetooth Auto Mode
echo     CDP Monitor + BT Watch
echo   ======================================
echo.
echo   Starting CDP monitor (reads Codex state)...
start "Codex Monitor" cmd /c "cd /d %~dp0scripts && python codex_monitor.py"
echo   Starting BT watch (sync via Bluetooth)...
start "Codex BT" cmd /c "cd /d %~dp0scripts && python codex_bt.py watch"
echo.
echo   Make sure Windows is paired with 'Codex-LED'!
echo   Close this window when done.
echo.
pause
