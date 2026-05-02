@echo off
chcp 65001 >nul
setlocal

echo ============================================
echo  MicroTrader Startup Script
echo ============================================

REM Add DLL paths
set "PATH=C:\msys64\mingw64\bin;C:\AlphaMoment\tts\win64;%PATH%"

REM Change to build output directory
cd /d "C:\AlphaMoment\build\bin"

echo.
echo Starting Manager...
start "MicroTrader-Manager" Manager.exe

timeout /t 3 /nobreak >nul

echo Starting MDSrv...
start "MicroTrader-MDSrv" MDSrv.exe

echo Starting TDSrv...
start "MicroTrader-TDSrv" TDSrv.exe

timeout /t 5 /nobreak >nul

echo Starting DualMA strategy...
start "MicroTrader-DualMA" DualMA.exe --instruments=ag2506

echo.
echo ============================================
echo  All processes launched!
echo  Run Cli.exe for interactive control.
echo ============================================

cd ..\..
pause
