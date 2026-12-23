@echo off
rem Usage: tools\build.cmd [build-dir] [target] [config]
rem   build-dir  defaults to "build"      (use a private dir per parallel worker, e.g. build-agent1)
rem   target     defaults to "all"        (e.g. fastroute_core, fastroute_ui, FastRoute, fr_tests)
rem   config     defaults to "Release" (disk space is limited; use RelWithDebInfo only when debugging)
rem Toolchain: MinGW (no Visual Studio needed) when the Qt mingw_64 kit is installed, MSVC otherwise.
rem   Override with FR_TOOLCHAIN=mingw or FR_TOOLCHAIN=msvc. Qt location: QT_ROOT (default below).
rem   A build dir is tied to the toolchain it was configured with: use a separate dir per toolchain.
setlocal
set BUILD_DIR=%~1
if "%BUILD_DIR%"=="" set BUILD_DIR=build
set TARGET=%~2
if "%TARGET%"=="" set TARGET=all
set CONFIG=%~3
if "%CONFIG%"=="" set CONFIG=Release

if not defined QT_ROOT set "QT_ROOT=%USERPROFILE%\Qt"
set QT_VERSION=6.8.3
if not defined FR_TOOLCHAIN (
  if exist "%QT_ROOT%\%QT_VERSION%\mingw_64" (set FR_TOOLCHAIN=mingw) else (set FR_TOOLCHAIN=msvc)
)

if /i "%FR_TOOLCHAIN%"=="mingw" (
  set "PATH=%QT_ROOT%\Tools\mingw1310_64\bin;%QT_ROOT%\%QT_VERSION%\mingw_64\bin;%PATH%"
  set QT_KIT=%QT_ROOT%\%QT_VERSION%\mingw_64
) else (
  if not defined VSINSTALLDIR call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
  set QT_KIT=%QT_ROOT%\%QT_VERSION%\msvc2022_64
)
rem Fall back to the CMake and Ninja that come with Qt when they are not on PATH.
where cmake >nul 2>nul || set "PATH=%QT_ROOT%\Tools\CMake_64\bin;%PATH%"
where ninja >nul 2>nul || set "PATH=%QT_ROOT%\Tools\Ninja;%PATH%"
cd /d "%~dp0.."

if not exist "%BUILD_DIR%\build.ninja" (
  cmake -S . -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% "-DCMAKE_PREFIX_PATH=%QT_KIT%" || exit /b 1
)
cmake --build "%BUILD_DIR%" --target %TARGET% -- -k 0
exit /b %ERRORLEVEL%
