@echo off
setlocal
rem Adds "Precision Calc" to the Start Menu (All apps + search) for the current Windows user.
rem Usage: install-start-menu.bat            (current user, no admin needed)
rem        install-start-menu.bat -AllUsers  (all users, run from an Administrator prompt)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\start-menu.ps1" -Action install %*
if errorlevel 1 (
    echo.
    echo [ERROR] Could not create the Start Menu shortcut.
    if not defined NO_PAUSE pause
    exit /b 1
)
echo.
echo [OK] Look for "Precision Calc" in Start - All apps, or search for it in Start.
if not defined NO_PAUSE pause
endlocal
