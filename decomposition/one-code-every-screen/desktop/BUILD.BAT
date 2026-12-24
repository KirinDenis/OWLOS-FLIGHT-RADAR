@echo off
rem the card on the PC, once for every board in ..\boards.txt: each built at its board's screen size with MSVC, run,
rem its checks ok or FAIL, its shots in shots\. the core's files are the very ones every board builds
rem   BUILD.BAT            every board
rem   BUILD.BAT cyd28      one
setlocal enabledelayedexpansion
cd /d "%~dp0"
set ONLY=%~1
set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" set VCVARS=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat
if not exist "%VCVARS%" (
  echo Visual Studio 2022 C++ tools not found, or build with build.sh and gcc or clang
  exit /b 1
)
call "%VCVARS%" >nul
rem vcvars may leave another folder current
cd /d "%~dp0"
set BOARDS=0
set BAD=0
for /f "eol=# tokens=1-6*" %%a in (..\boards.txt) do (
  if "%ONLY%"=="" (call :one %%a %%b %%c %%d %%e %%f "%%g") else if /i "%ONLY%"=="%%a" (call :one %%a %%b %%c %%d %%e %%f "%%g")
)
if %BOARDS%==0 (
  echo no board %ONLY% in boards.txt
  exit /b 1
)
if %BAD% neq 0 (
  echo %BAD% of %BOARDS% boards FAIL
  exit /b 1
)
echo all %BOARDS% boards pass, the shots in shots
exit /b 0

rem one board: name chip width height shape driver "title"
:one
set /a BOARDS+=1
set ROUND=0
set PAPER=0
if /i "%5"=="round" set ROUND=1
if /i "%5"=="paper" set PAPER=1
if not exist build\%1 mkdir build\%1
cl /nologo /O2 /W3 /std:c11 /D_CRT_SECURE_NO_WARNINGS /DGFX_W=%3 /DGFX_H=%4 /DGFX_ROUND=%ROUND% /DGFX_PAPER=%PAPER% ^
   /I..\core /Fobuild\%1\ /Febuild\%1\desktop.exe main.c png.c ..\core\gfx.c ..\core\micro.c ..\core\card.c ..\core\paper.c >build\%1\cl.log
if errorlevel 1 (
  type build\%1\cl.log
  echo FAIL %1: did not build
  set /a BAD+=1
  exit /b 0
)
build\%1\desktop.exe %1 %2 %6 shots %7
if errorlevel 1 set /a BAD+=1
exit /b 0
