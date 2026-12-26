@echo off
rem the card on a board, built with ESP-IDF 5.5. the boards are the lines of ..\boards.txt
rem   BUILD.BAT cyd28            the 2.8" CYD, its build in build\cyd28
rem   BUILD.BAT cyd28 COM5       built, flashed to COM5, its log shown (Ctrl+] leaves it)
rem   BUILD.BAT all              every board one after another, ok or FAIL and the size of each, the logs in build\
rem ESP-IDF from %USERPROFILE%\esp\v5.5\esp-idf, or set IDF_PATH to where it is
setlocal enabledelayedexpansion
cd /d "%~dp0"
set BOARD=%~1
set PORT=%~2
if "%BOARD%"=="" (
  echo BUILD.BAT ^<board^> [port], or BUILD.BAT all. the boards:
  for /f "eol=# tokens=1,7*" %%a in (..\boards.txt) do echo   %%a
  exit /b 1
)

if "%IDF_PATH%"=="" set "IDF_PATH=%USERPROFILE%\esp\v5.5\esp-idf"
if "%IDF_TOOLS_PATH%"=="" set "IDF_TOOLS_PATH=%USERPROFILE%\.espressif"
if not exist "%IDF_PATH%\export.bat" (
  echo ESP-IDF not found at %IDF_PATH%
  exit /b 1
)
rem the IDF's own python first, not whatever else is on this PC
for /d %%P in ("%IDF_TOOLS_PATH%\tools\idf-python\*") do set "PATH=%%P;!PATH!"
call "%IDF_PATH%\export.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"

if /i not "%BOARD%"=="all" (
  call :fresh %BOARD%
  set ARGS=-B build\%BOARD% "-DSDKCONFIG=%~dp0build\%BOARD%\sdkconfig" -DBOARD=%BOARD%
  if "%PORT%"=="" (
    idf.py !ARGS! build
  ) else (
    idf.py !ARGS! -p %PORT% build flash monitor
  )
  exit /b !errorlevel!
)

set BOARDS=0
set BAD=0
if not exist build mkdir build
for /f "eol=# tokens=1,2,6" %%a in (..\boards.txt) do call :one %%a %%b %%c
echo.
if %BAD% neq 0 (
  echo %BAD% of %BOARDS% boards FAIL
  exit /b 1
)
echo all %BOARDS% boards built
exit /b 0

rem one board of all: name chip driver
:one
set /a BOARDS+=1
call :fresh %1
idf.py -B build\%1 "-DSDKCONFIG=%~dp0build\%1\sdkconfig" -DBOARD=%1 build >build\%1.log 2>&1
if errorlevel 1 (
  echo FAIL %1: see build\%1.log
  set /a BAD+=1
  exit /b 0
)
set SIZE=0
for %%F in (build\%1\one-code-every-screen.bin) do set SIZE=%%~zF
set /a KB=SIZE/1024
echo ok   %1  %2, main\%3.c, %KB% KB
exit /b 0

rem a build folder made where the project used to be (moved or copied) keeps the old path in its CMake cache, and
rem CMake refuses it: such a folder starts fresh
:fresh
set "HERE=%~dp0"
set "HERE=%HERE:\=/%"
if exist "build\%1\CMakeCache.txt" (
  findstr /i /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%HERE:~0,-1%" "build\%1\CMakeCache.txt" >nul
  if errorlevel 1 (
    echo build\%1 was made in another folder, starting it fresh
    rmdir /s /q "build\%1"
  )
)
exit /b 0
