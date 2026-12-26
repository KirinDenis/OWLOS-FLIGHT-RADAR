@echo off
rem the settings on a board, built with ESP-IDF 5.5. any board of the chip will do: nothing but the USB cable is used
rem   BUILD.BAT                 for a classic ESP32 (a CH340 or CP210x on the board: the CYDs, most dev boards)
rem   BUILD.BAT esp32c3         for an ESP32-C3
rem   BUILD.BAT esp32s3         for an ESP32-S3
rem   BUILD.BAT esp32 COM5      built, flashed to COM5, its log shown (Ctrl+] leaves it)
rem each chip gets a build folder of its own, build\<chip>
rem ESP-IDF from %USERPROFILE%\esp\v5.5\esp-idf, or set IDF_PATH to where it is
setlocal
cd /d "%~dp0"
set CHIP=%~1
set PORT=%~2
if "%CHIP%"=="" set CHIP=esp32
if /i not "%CHIP%"=="esp32" if /i not "%CHIP%"=="esp32c3" if /i not "%CHIP%"=="esp32s3" (
  echo no chip %CHIP%: pick esp32, esp32c3 or esp32s3
  exit /b 1
)
set BDIR=build\%CHIP%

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
rem a build folder made where the project used to be (moved or copied) keeps the old path in its
rem CMake cache, and CMake refuses it: such a folder starts fresh
set "HERE=%~dp0"
set "HERE=%HERE:\=/%"
if exist "%BDIR%\CMakeCache.txt" (
  findstr /i /c:"CMAKE_HOME_DIRECTORY:INTERNAL=%HERE:~0,-1%" "%BDIR%\CMakeCache.txt" >nul
  if errorlevel 1 (
    echo %BDIR% was made in another folder, starting it fresh
    rmdir /s /q "%BDIR%"
  )
)
set ARGS=-B %BDIR% "-DSDKCONFIG=%~dp0%BDIR%\sdkconfig" -DIDF_TARGET=%CHIP%
if "%PORT%"=="" (
  idf.py %ARGS% build
) else (
  idf.py %ARGS% -p %PORT% build flash monitor
)
