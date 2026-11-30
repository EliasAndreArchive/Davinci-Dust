@echo off
setlocal
set "DUST_SDK=C:\ProgramData\Blackmagic Design\DaVinci Resolve\Support\Developer\OpenFX"
if not defined VCToolsInstallDir (
  echo Run this from an x64 Native Tools Command Prompt for Visual Studio.
  exit /b 1
)
cd /d "%~dp0"
python generate.py
if errorlevel 1 exit /b 1
set "DUST_WIN64=LightBlackDustShuffle.ofx.bundle\Contents\Win64"
if not exist "build\%DUST_WIN64%" mkdir "build\%DUST_WIN64%"
pushd build
set "DUST_FLAGS=/nologo /O2 /MT /LD /EHsc /std:c++17 /DNDEBUG /DWIN32 /DNOMINMAX /DWIN32_LEAN_AND_MEAN"
cl %DUST_FLAGS% ^
  /I"%DUST_SDK%\OpenFX-1.4\include" /I"%DUST_SDK%\Support\include" ^
  "..\LightBlackDustShuffle.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsCore.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsImageEffect.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsInteract.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsLog.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsMultiThread.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsParams.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsProperty.cpp" ^
  "%DUST_SDK%\Support\Library\ofxsPropertyValidation.cpp" ^
  /link windowscodecs.lib ole32.lib /OUT:"%DUST_WIN64%\LightBlackDustShuffle.ofx"
if errorlevel 1 exit /b 1
dumpbin /exports /dependents "%DUST_WIN64%\LightBlackDustShuffle.ofx"
if errorlevel 1 exit /b 1
popd
