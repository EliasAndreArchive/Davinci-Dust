@echo off
setlocal
set "DUST_SETUP_CLIP=%~1"
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -STA -ExecutionPolicy Bypass -File "%~dp0Setup-Offline.ps1"
set "DUST_SETUP_STATUS=%ERRORLEVEL%"
if not defined DUST_SETUP_CLIP pause
exit /b %DUST_SETUP_STATUS%
