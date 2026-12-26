@echo off
setlocal
rem Removes the "Precision Calc" Start Menu shortcut for the current user.
rem Usage: uninstall-start-menu.bat            (current user)
rem        uninstall-start-menu.bat -AllUsers  (run from an Administrator prompt)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\start-menu.ps1" -Action uninstall %*
if errorlevel 1 (
    echo.
    echo [ERROR] Could not remove the Start Menu shortcut.
    if not defined NO_PAUSE pause
    exit /b 1
)
if not defined NO_PAUSE pause
endlocal
