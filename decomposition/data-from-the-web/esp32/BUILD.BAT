@echo off
rem the board, built with ESP-IDF 5.5, in build\
rem   BUILD.BAT            built
rem   BUILD.BAT COM5       built, flashed to COM5, its log shown (Ctrl+] leaves it). type wifi there to set the network
rem ESP-IDF from %USERPROFILE%\esp\v5.5\esp-idf, or set IDF_PATH to where it is
setlocal
cd /d "%~dp0"
set PORT=%~1
if "%IDF_PATH%"=="" set "IDF_PATH=%USERPROFILE%\esp\v5.5\esp-idf"
if "%IDF_TOOLS_PATH%"=="" set "IDF_TOOLS_PATH=%USERPROFILE%\.espressif"
if not exist "%IDF_PATH%\export.bat" (
  echo ESP-IDF not found at %IDF_PATH%
  exit /b 1
)
rem the IDF's own python first, not whatever else is on this PC
for /d %%P in ("%IDF_TOOLS_PATH%\tools\idf-python\*") do set "PATH=%%P;%PATH%"
call "%IDF_PATH%\export.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
rem a build folder made where the project used to be (moved or copied) keeps the old path in its CMake cache, and
rem CMake refuses it: such a folder starts fresh
set "HERE=%~dp0"
set "HERE=%HERE:\=/%"
if exist "build\CMakeCache.txt" (
  findstr /i /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%HERE:~0,-1%" "build\CMakeCache.txt" >nul
  if errorlevel 1 (
    echo build was made in another folder, starting it fresh
    rmdir /s /q build
  )
)
set ARGS=-B build "-DSDKCONFIG=%~dp0build\sdkconfig"
if "%PORT%"=="" (
  idf.py %ARGS% build
) else (
  idf.py %ARGS% -p %PORT% build flash monitor
)
