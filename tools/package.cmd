@echo off
rem Usage: tools\package.cmd [build-dir]
rem Builds FastRoute (Release), stages it into dist\FastRoute with cmake --install, and creates
rem   dist\FastRoute-<version>-windows-Setup.exe     (Inno Setup installer, installer\FastRoute.iss)
rem   dist\FastRoute-<version>-windows-portable.zip  (the staged folder; runs without installing)
rem The version is project(VERSION) in CMakeLists.txt.
rem   build-dir  defaults to "build-mingw" (MinGW, as tools\build.cmd picks when the Qt mingw_64 kit exists)
rem Needs Inno Setup 6 (one-time: winget install JRSoftware.InnoSetup). ISCC overrides its location.
rem No ( ) blocks with %VAR% inside: cmd expands them before any set inside the block runs.
setlocal
set BUILD_DIR=%~1
if "%BUILD_DIR%"=="" set BUILD_DIR=build-mingw
cd /d "%~dp0.."

for /f %%v in ('powershell -NoProfile -Command "(Select-String -Path CMakeLists.txt -Pattern 'project\(FastRoute VERSION ([0-9.]+)').Matches[0].Groups[1].Value"') do set VERSION=%%v
if "%VERSION%"=="" echo Could not read the version from CMakeLists.txt& exit /b 1
echo === FastRoute %VERSION%

if not defined ISCC if exist "%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe" set "ISCC=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not defined ISCC if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not defined ISCC if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if not defined ISCC echo Inno Setup 6 not found: winget install JRSoftware.InnoSetup& exit /b 1

echo === Build
call tools\build.cmd "%BUILD_DIR%" FastRoute Release || exit /b 1

rem windeployqt (run by the install step) finds the MinGW runtime DLLs on the PATH.
if not defined QT_ROOT set "QT_ROOT=%USERPROFILE%\Qt"
set "PATH=%QT_ROOT%\Tools\mingw1310_64\bin;%QT_ROOT%\6.8.3\mingw_64\bin;%PATH%"
where cmake >nul 2>nul || set "PATH=%QT_ROOT%\Tools\CMake_64\bin;%PATH%"

echo === Stage dist\FastRoute
if exist dist\FastRoute rmdir /s /q dist\FastRoute
cmake --install "%BUILD_DIR%" --prefix "%CD%\dist\FastRoute" || exit /b 1
if not exist dist\FastRoute\FastRoute.exe echo Staging failed: dist\FastRoute\FastRoute.exe missing& exit /b 1

echo === Installer
"%ISCC%" /Q /DAppVersion=%VERSION% installer\FastRoute.iss || exit /b 1

echo === Portable ZIP
set ZIP=dist\FastRoute-%VERSION%-windows-portable.zip
if exist "%ZIP%" del "%ZIP%"
powershell -NoProfile -Command "Compress-Archive -Path dist\FastRoute -DestinationPath '%ZIP%'" || exit /b 1

echo.
echo Done:
dir /b dist\FastRoute-%VERSION%-windows-*
exit /b 0
