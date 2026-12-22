@echo off
setlocal
cd /d "%~dp0"

set "QT_BASE=C:\Qt"
if not exist "%QT_BASE%\Tools\mingw1310_64\bin\g++.exe" set "QT_BASE=%~d0\Qt"
if not defined QT_MINGW_ROOT set "QT_MINGW_ROOT=%QT_BASE%\Tools\mingw1310_64"
if not defined QT_ROOT set "QT_ROOT=%QT_BASE%\6.12.0\mingw_64"
set "PATH=%QT_MINGW_ROOT%\bin;%PATH%;%QT_BASE%\Tools\CMake_64\bin;%QT_BASE%\Tools\Ninja"

if /i "%~1"=="core" (
    set "TARGET=core"
    set "BUILD_DIR=build/core"
) else if "%~1"=="" (
    set "TARGET=MoneyManager"
    set "BUILD_DIR=build/qt"
    if not exist "%QT_ROOT%\bin\windeployqt.exe" (
        echo Qt kit not found. Set QT_ROOT to your Qt MinGW kit directory.
        exit /b 1
    )
    set "PATH=%QT_ROOT%\bin;%PATH%"
    set "QT_PLUGIN_PATH=%QT_ROOT%\plugins"
    set "CMAKE_PREFIX_PATH=%QT_ROOT%;%CMAKE_PREFIX_PATH%"
) else (
    echo Usage: build.bat [core]
    exit /b 1
)

if not exist "%QT_MINGW_ROOT%\bin\g++.exe" (
    echo Compiler not found. Set QT_MINGW_ROOT to the MinGW matching your Qt kit.
    exit /b 1
)

cmake -S . -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=%QT_MINGW_ROOT%/bin/g++.exe"
if errorlevel 1 exit /b 1
cmake --build "%BUILD_DIR%" --target %TARGET%
if errorlevel 1 exit /b 1
if "%TARGET%"=="core" exit /b 0

"%QT_ROOT%\bin\windeployqt.exe" --release --no-translations --compiler-runtime build\qt\MoneyManager.exe
if errorlevel 1 exit /b 1
echo San sang: build\qt\MoneyManager.exe
echo Chay run.bat de mo ung dung.
