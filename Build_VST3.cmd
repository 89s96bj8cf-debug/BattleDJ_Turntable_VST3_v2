@echo off
setlocal EnableExtensions
title Battle DJ Turntable v2 - Windows VST3 Build

cd /d "%~dp0"

echo ============================================================
echo  Battle DJ Turntable v2  -  Windows VST3 / Standalone Build
echo ============================================================
echo.

where cmake >nul 2>nul
if errorlevel 1 goto :no_cmake

set "BUILD_DIR=build"
set "DIST_DIR=dist"

echo [1/3] Configuring CMake...
echo       First run downloads JUCE 8.0.15 from GitHub, so this can take a few minutes.
cmake -S . -B "%BUILD_DIR%" -A x64 -DCMAKE_BUILD_TYPE=Release
if not errorlevel 1 goto :configured

echo.
echo [INFO] Default generator failed - retrying with "Visual Studio 17 2022"...
if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
cmake -S . -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :config_failed

:configured
echo.
echo [2/3] Building Release targets: BattleDJ_Turntable_v2_VST3 + BattleDJ_Turntable_v2_Standalone...
echo       The first JUCE compile takes about 3-10 minutes.
cmake --build "%BUILD_DIR%" --config Release --target BattleDJ_Turntable_v2_VST3 BattleDJ_Turntable_v2_Standalone --parallel
if errorlevel 1 goto :build_failed

echo.
echo [3/3] Staging output into "%DIST_DIR%" ...
if not exist "%DIST_DIR%" mkdir "%DIST_DIR%"

set "VST3_SRC="
for /d %%D in ("%BUILD_DIR%\BattleDJ_Turntable_v2_artefacts\Release\VST3\*.vst3") do set "VST3_SRC=%%~fD"
if not defined VST3_SRC goto :no_vst3

if exist "%DIST_DIR%\BattleDJ_Turntable_v2.vst3" rmdir /s /q "%DIST_DIR%\BattleDJ_Turntable_v2.vst3"
xcopy "%VST3_SRC%" "%DIST_DIR%\BattleDJ_Turntable_v2.vst3\" /E /I /Y /Q >nul
if errorlevel 1 goto :copy_failed

if exist "%BUILD_DIR%\BattleDJ_Turntable_v2_artefacts\Release\Standalone\BattleDJ Turntable v2.exe" copy /Y "%BUILD_DIR%\BattleDJ_Turntable_v2_artefacts\Release\Standalone\BattleDJ Turntable v2.exe" "%DIST_DIR%\BattleDJ_Turntable_v2_Standalone.exe" >nul

echo.
echo ============================================================
echo  BUILD COMPLETE
echo ============================================================
echo.
echo  VST3 folder : %CD%\%DIST_DIR%\BattleDJ_Turntable_v2.vst3
echo  Built from  : %VST3_SRC%
echo  Standalone  : %CD%\%DIST_DIR%\BattleDJ_Turntable_v2_Standalone.exe
echo.
echo  Install the VST3:
echo    1. Open  C:\Program Files\Common Files\VST3  in Explorer  ^(admin rights needed^)
echo    2. Copy the whole folder  BattleDJ_Turntable_v2.vst3  into it
echo    3. In REAPER: Preferences ^> Plug-ins ^> VST ^> Re-scan  ^(or press F5^)
echo.
if /i not "%~1"=="--no-open" start "" explorer "%CD%\%DIST_DIR%"
pause
endlocal
exit /b 0

:no_cmake
echo [ERROR] CMake was not found in PATH.
echo         Install CMake 3.22 or newer from https://cmake.org/download/
echo         and tick "Add CMake to the system PATH" during setup.
echo         Tip: the Visual Studio Installer component "C++ CMake tools for Windows" also provides it.
echo.
pause
endlocal
exit /b 1

:config_failed
echo.
echo [ERROR] CMake configure failed.
echo         Make sure Visual Studio 2022 (Community or Build Tools) is installed with the
echo         "Desktop development with C++" workload, and that CMake 3.22+ is in PATH.
echo.
pause
endlocal
exit /b 1

:build_failed
echo.
echo [ERROR] Build failed. See the compiler messages above.
echo.
pause
endlocal
exit /b 1

:no_vst3
echo [ERROR] Could not find the built .vst3 bundle under:
echo         %BUILD_DIR%\BattleDJ_Turntable_v2_artefacts\Release\VST3\
echo.
pause
endlocal
exit /b 1

:copy_failed
echo [ERROR] Failed to copy the .vst3 folder into "%DIST_DIR%".
echo.
pause
endlocal
exit /b 1
