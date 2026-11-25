@echo off
rem Builds the vcpkg manifest dependencies (libheif, miniz) into vcpkg_installed\
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0.."
"%VSINSTALLDIR%VC\vcpkg\vcpkg.exe" install --triplet x64-windows --x-install-root=vcpkg_installed
