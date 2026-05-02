@echo off
chcp 65001 >nul
setlocal

echo ============================================
echo  MicroTrader Build Script
echo ============================================

REM MinGW64 toolchain path
set "PATH=C:\msys64\mingw64\bin;%PATH%"

REM Verify toolchain
where g++.exe >nul 2>&1 || (echo ERROR: g++.exe not found in PATH && exit /b 1)
where cmake.exe >nul 2>&1 || (echo ERROR: cmake.exe not found in PATH && exit /b 1)

REM Create build directory
if not exist "build" mkdir build
cd build

echo.
echo Configuring with CMake...
cmake .. -G "MinGW Makefiles" ^
    -DCMAKE_C_COMPILER=C:/msys64/mingw64/bin/gcc.exe ^
    -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe ^
    -DCMAKE_BUILD_TYPE=Release

if %ERRORLEVEL% NEQ 0 (
    echo ERROR: CMake configuration failed
    exit /b 1
)

echo.
echo Building...
cmake --build . -j%NUMBER_OF_PROCESSORS%

if %ERRORLEVEL% NEQ 0 (
    echo ERROR: Build failed
    exit /b 1
)

echo.
echo ============================================
echo  Build complete! Executables in build\bin\
echo ============================================
cd ..
