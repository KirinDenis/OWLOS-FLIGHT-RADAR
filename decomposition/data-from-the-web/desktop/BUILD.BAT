@echo off
rem the PC: the board's core built with MSVC and run, every check ok or FAIL, the screen's shots in shots\
rem the answers it reads are in answers\, as Open-Meteo sent them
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
cl /nologo /O2 /W3 /std:c11 /D_CRT_SECURE_NO_WARNINGS /DGFX_W=320 /DGFX_H=240 /I..\core /Fobuild\ /Febuild\desktop.exe ^
   main.c png.c ..\core\gfx.c ..\core\micro.c ..\core\forecast.c ..\core\answer.c ..\core\pace.c ..\core\screen.c >build\cl.log
if errorlevel 1 (
  type build\cl.log
  exit /b 1
)
build\desktop.exe answers shots
