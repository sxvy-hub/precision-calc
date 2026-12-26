@echo off
setlocal EnableExtensions
rem ============================================================================
rem  Precision Calc - one-click build script for MinGW-w64 (g++) + CMake + Ninja
rem  Usage:  build.bat          -> Release (build\bin\PrecisionCalc.exe + .\PrecisionCalc.exe)
rem          build.bat debug    -> Debug   (build-debug\bin\PrecisionCalc.exe, for gdb)
rem ============================================================================
set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"
set "CFG=Release"
set "BUILD_DIR=%ROOT%\build"
set "IS_DEBUG=0"
if /I "%~1"=="debug" (
    set "CFG=Debug"
    set "BUILD_DIR=%ROOT%\build-debug"
    set "IS_DEBUG=1"
)

rem ---- locate toolchain -------------------------------------------------------
where cmake >nul 2>nul
if errorlevel 1 if exist "D:\mingw64\bin\cmake.exe" set "PATH=D:\mingw64\bin;%PATH%"
where g++ >nul 2>nul
if errorlevel 1 if exist "D:\mingw64\bin\g++.exe" set "PATH=D:\mingw64\bin;%PATH%"

where cmake >nul 2>nul
if errorlevel 1 goto :no_cmake
where g++ >nul 2>nul
if errorlevel 1 goto :no_gcc

rem ---- locate Boost headers ---------------------------------------------------
if not defined BOOST_ROOT if exist "%ROOT%\third_party\boost\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=%ROOT%\third_party\boost"
if not defined BOOST_ROOT if exist "E:\boost_1_93_0\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=E:\boost_1_93_0"
if not defined BOOST_ROOT if exist "D:\boost_1_93_0\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=D:\boost_1_93_0"
if not defined BOOST_ROOT if exist "C:\boost_1_93_0\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=C:\boost_1_93_0"
if not defined BOOST_ROOT if exist "C:\local\boost_1_93_0\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=C:\local\boost_1_93_0"
if not defined BOOST_ROOT if exist "C:\boost\boost\multiprecision\cpp_int.hpp" set "BOOST_ROOT=C:\boost"
if not defined BOOST_ROOT goto :no_boost
if not exist "%BOOST_ROOT%\boost\multiprecision\cpp_int.hpp" goto :bad_boost
echo [Info] BOOST_ROOT = %BOOST_ROOT%

rem ---- configure once, then build --------------------------------------------
if exist "%BUILD_DIR%\CMakeCache.txt" goto :build
where ninja >nul 2>nul
if errorlevel 1 (set "GEN=MinGW Makefiles") else (set "GEN=Ninja")
echo [Info] Configuring %CFG% with generator "%GEN%" ...
cmake -S "%ROOT%" -B "%BUILD_DIR%" -G "%GEN%" -DCMAKE_BUILD_TYPE=%CFG% -DCMAKE_CXX_COMPILER=g++ -DCMAKE_RC_COMPILER=windres
if errorlevel 1 goto :failed

:build
echo [Info] Building Precision Calc (%CFG%) ...
cmake --build "%BUILD_DIR%" --parallel
if errorlevel 1 goto :failed

echo [Info] Running engine regression tests ...
ctest --test-dir "%BUILD_DIR%" --output-on-failure
if errorlevel 1 goto :failed

if "%IS_DEBUG%"=="0" (
    copy /Y "%BUILD_DIR%\bin\PrecisionCalc.exe" "%ROOT%\PrecisionCalc.exe" >nul
    echo.
    echo [OK] Release build ready: "%ROOT%\PrecisionCalc.exe"
) else (
    echo.
    echo [OK] Debug build ready: "%BUILD_DIR%\bin\PrecisionCalc.exe"
)
endlocal
exit /b 0

:no_cmake
echo [ERROR] cmake was not found. Install CMake or add it to PATH.
goto :failed
:no_gcc
echo [ERROR] g++ was not found. Install MinGW-w64 (for example D:\mingw64\bin) and add it to PATH.
goto :failed
:no_boost
echo [ERROR] Boost headers were not found.
echo         Set BOOST_ROOT to the Boost folder that contains boost\multiprecision\cpp_int.hpp, e.g.
echo             set BOOST_ROOT=E:\boost_1_93_0
echo         and run build.bat again.
goto :failed
:bad_boost
echo [ERROR] BOOST_ROOT="%BOOST_ROOT%" does not contain boost\multiprecision\cpp_int.hpp.
goto :failed
:failed
echo.
echo [FAILED] Build did not complete.
endlocal
exit /b 1
