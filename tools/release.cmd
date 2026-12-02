@echo off
rem Usage: tools\release.cmd [-Version X.Y.Z] [-Draft] [-DryRun]
rem Builds the installer + portable ZIP and publishes them as a GitHub release. See tools\release.ps1.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0release.ps1" %*
