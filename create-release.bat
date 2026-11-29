@echo off
setlocal
if "%~1"=="" goto draft
if /i "%~1"=="--package-only" if "%~2"=="" goto package
echo Usage: create-release.bat [--package-only]
exit /b 2
:draft
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Release.ps1" -Draft
exit /b %errorlevel%
:package
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Release.ps1"
exit /b %errorlevel%
