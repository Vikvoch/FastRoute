@echo off
rem Builds the vcpkg manifest dependencies (libheif, miniz) into vcpkg_installed\
rem Toolchain selection matches tools\build.cmd: MinGW when the Qt mingw_64 kit is installed
rem (needs a standalone vcpkg: set VCPKG_ROOT, default C:\vcpkg), MSVC otherwise.
rem No ( ) blocks: cmd expands %VAR% for a whole block before any set inside it runs.
setlocal
if not defined QT_ROOT set "QT_ROOT=%USERPROFILE%\Qt"
set QT_VERSION=6.8.3
if not defined FR_TOOLCHAIN if exist "%QT_ROOT%\%QT_VERSION%\mingw_64" set FR_TOOLCHAIN=mingw
if not defined FR_TOOLCHAIN set FR_TOOLCHAIN=msvc
cd /d "%~dp0.."
if /i "%FR_TOOLCHAIN%"=="mingw" goto mingw

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
"%VSINSTALLDIR%VC\vcpkg\vcpkg.exe" install --triplet x64-windows --x-install-root=vcpkg_installed
exit /b %ERRORLEVEL%

:mingw
if not defined VCPKG_ROOT set VCPKG_ROOT=C:\vcpkg
set "PATH=%QT_ROOT%\Tools\mingw1310_64\bin;%PATH%"
set VCPKG_DEFAULT_HOST_TRIPLET=x64-mingw-dynamic
"%VCPKG_ROOT%\vcpkg.exe" install --triplet x64-mingw-dynamic --x-install-root=vcpkg_installed
exit /b %ERRORLEVEL%
