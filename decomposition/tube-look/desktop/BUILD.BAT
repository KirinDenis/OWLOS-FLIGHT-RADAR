@echo off
rem the scene on the PC: built with MSVC, run through its session, each check ok or FAIL, the shots as PNG files
rem   BUILD.BAT          the 320x240 screen of the 2.8" CYD, shots in shots\
rem the core's and the demos' files are the very ones the ESP32 and the web page build
setlocal
cd /d "%~dp0"
set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" (
  echo Visual Studio 2022 C++ tools not found, or build with build.sh and gcc or clang
  exit /b 1
)
call "%VCVARS%" >nul
rem vcvars may leave another folder current
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /O2 /W3 /std:c11 /D_CRT_SECURE_NO_WARNINGS /I..\core /I..\demos ^
   /Fobuild\ /Febuild\desktop.exe ^
   main.c png.c ..\core\*.c ..\demos\*.c
if errorlevel 1 exit /b 1
build\desktop.exe shots
