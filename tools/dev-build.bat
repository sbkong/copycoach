@echo off
rem Configure + build + test one preset from a plain shell (CLion users open CMakePresets.json instead).
rem Usage: tools\dev-build.bat dev-debug
setlocal
if "%~1"=="" (echo usage: dev-build.bat ^<preset^> & exit /b 2)
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
rem cl prints /showIncludes in the console code page; CMakeLists.txt expects the UTF-8 Korean prefix (VSLANG=1033
rem has no effect: the Build Tools ship no English resources). Set the same code page in the CLion toolchain env.
chcp 65001 >nul
set VSLANG=1033
set "CMAKE_BIN=C:\Program Files\JetBrains\CLion 2025.1.3\bin\cmake\win\x64\bin"
set "PATH=C:\Program Files\JetBrains\CLion 2025.1.3\bin\ninja\win\x64;%CMAKE_BIN%;%PATH%"
cd /d "%~dp0.."
cmake --preset %1 || exit /b 1
cmake --build --preset %1 || exit /b 1
ctest --preset %1 || exit /b 1
endlocal
