@echo off
setlocal
if not defined VCToolsInstallDir (
  echo Run this from an x64 Native Tools Command Prompt for Visual Studio.
  exit /b 1
)
cd /d "%~dp0"
cl /nologo /O2 /MT /EHsc /std:c++17 /DNDEBUG "prepare_cleanup.cpp" /Fe:"prepare_cleanup.exe"
if errorlevel 1 exit /b 1
prepare_cleanup.exe > cleanup_metrics.csv
if errorlevel 1 exit /b 1

