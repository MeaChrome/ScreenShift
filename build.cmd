@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT exit /b 1
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 || exit /b 1
cmake -S . -B build/native -G Ninja -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build/native || exit /b 1
ctest --test-dir build/native --output-on-failure || exit /b 1
if /I "%~1"=="test" exit /b 0
if /I "%~2"=="test" exit /b 0
if not exist "dist" mkdir "dist"
copy /Y "build\native\ScreenShift.exe" "dist\" >nul || exit /b 1
