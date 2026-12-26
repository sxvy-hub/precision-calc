@echo off
setlocal
rem Build (Release) and start Precision Calc in one step.
call "%~dp0build.bat"
if errorlevel 1 (
    pause
    exit /b 1
)
start "" "%~dp0PrecisionCalc.exe"
endlocal
