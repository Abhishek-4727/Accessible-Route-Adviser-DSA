@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

set "GPP="

REM 1. Check WinLibs installed via winget
for /f "delims=" %%F in ('dir /b /s "%LOCALAPPDATA%\Microsoft\WinGet\Packages\g++.exe" 2^>nul') do (
    set "GPP=%%F"
    goto :found_gpp
)

REM 2. Check MSYS2 UCRT64 / MINGW64
if exist "C:\msys64\ucrt64\bin\g++.exe" set "GPP=C:\msys64\ucrt64\bin\g++.exe" & goto :found_gpp
if exist "C:\msys64\mingw64\bin\g++.exe" set "GPP=C:\msys64\mingw64\bin\g++.exe" & goto :found_gpp

REM 3. Fallback to g++ in PATH
for /f "delims=" %%F in ('where g++ 2^>nul') do (
    set "GPP=%%F"
    goto :found_gpp
)

:found_gpp
if "%GPP%"=="" (
    echo [ERROR] No C++17 compiler ^(g++^) found.
    echo Please install WinLibs MinGW-w64:
    echo   winget install BrechtSanders.WinLibs.POSIX.UCRT
    pause
    exit /b 1
)

echo Using compiler: "%GPP%"
if not exist build mkdir build

set "NEED_BUILD=0"
if /I "%~1"=="rebuild" set "NEED_BUILD=1"
if not exist "build\server.exe" set "NEED_BUILD=1"
if "%NEED_BUILD%"=="0" (
    powershell -NoProfile -Command "$t=(Get-Item 'build\server.exe').LastWriteTimeUtc; $n=Get-ChildItem src,include -Recurse -File | Where-Object {$_.LastWriteTimeUtc -gt $t}; if($n){exit 1}else{exit 0}" >nul 2>&1
    if errorlevel 1 set "NEED_BUILD=1"
)

if "%NEED_BUILD%"=="1" (
    echo Building Accessible Route Adviser server...
    "%GPP%" -std=c++17 -O2 -D_WIN32_WINNT=0x0A00 -static -Iinclude -I. ^
        src\DataLoader.cpp src\RouteFinder.cpp src\ApiHandlers.cpp src\server.cpp ^
        -o build\server.exe -lws2_32 -lwsock32

    if errorlevel 1 (
        echo [ERROR] Build failed.
        pause
        exit /b 1
    )
) else (
    echo Server binary is up to date. ^(Pass "rebuild" to force recompile.^)
)

echo Starting server on http://localhost:8080 ...
start "" cmd /c "ping -n 2 127.0.0.1 >nul && start http://localhost:8080"
build\server.exe
