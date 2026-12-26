@echo off
rem the board's console on the PC, built with MSVC and run through every hard line it has to take
rem   BUILD.BAT        builds build\desktop.exe and runs it: a line ok or FAIL a check, and the run fails on a FAIL
rem the core\ files are the very ones the board and the web page build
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
cl /nologo /O2 /W3 /std:c11 /D_CRT_SECURE_NO_WARNINGS /I..\core /Fobuild\ /Febuild\desktop.exe ^
   main.c ..\core\console.c ..\core\json.c ..\core\kv_mem.c ..\core\line.c ..\core\settings.c ..\core\store.c
if errorlevel 1 exit /b 1
build\desktop.exe
