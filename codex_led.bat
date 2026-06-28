@echo off
chcp 65001 >nul
setlocal

echo.
echo   ╔══════════════════════════════╗
echo   ║   Codex LED Companion v2.0  ║
echo   ║      WiFi / USB 双模式       ║
echo   ╚══════════════════════════════╝
echo.

cd /d "%~dp0scripts"

if "%1"=="" (
    python codex_companion.py --wifi interactive
) else (
    python codex_companion.py --wifi %*
)

pause
