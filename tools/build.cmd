@echo off
rem Usage: tools\build.cmd [build-dir] [target] [config]
rem   build-dir  defaults to "build"      (use a private dir per parallel worker, e.g. build-agent1)
rem   target     defaults to "all"        (e.g. fastroute_core, fastroute_ui, FastRoute, fr_tests)
rem   config     defaults to "Release" (disk space is limited; use RelWithDebInfo only when debugging)
setlocal
set BUILD_DIR=%~1
if "%BUILD_DIR%"=="" set BUILD_DIR=build
set TARGET=%~2
if "%TARGET%"=="" set TARGET=all
set CONFIG=%~3
if "%CONFIG%"=="" set CONFIG=Release

if not defined VSINSTALLDIR call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."

if not exist "%BUILD_DIR%\build.ninja" (
  cmake -S . -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% -DCMAKE_PREFIX_PATH=C:/Users/vikto/Qt/6.8.3/msvc2022_64 || exit /b 1
)
cmake --build "%BUILD_DIR%" --target %TARGET% -- -k 0
exit /b %ERRORLEVEL%
