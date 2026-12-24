@echo off
rem the twin for the page: core\ and twin.c built for WebAssembly with Emscripten, twin.js and twin.wasm here
rem   BUILD.BAT
rem Emscripten from C:\emsdk, or set EMSDK to where it is. then serve this folder over http (any static web server)
rem and open index.html: a page opened as a file cannot load the wasm, and Web Serial wants http on localhost or https
setlocal
cd /d "%~dp0"
if "%EMSDK%"=="" set EMSDK=C:\emsdk
if not exist "%EMSDK%\upstream\emscripten\emcc.bat" if not exist "%EMSDK%\upstream\emscripten\emcc.exe" (
  echo Emscripten not found in %EMSDK%
  exit /b 1
)
rem its own python and settings, not whatever else is on this PC
set "PATH=%EMSDK%\upstream\emscripten;%PATH%"
set "EM_CONFIG=%EMSDK%\.emscripten"
for /d %%P in ("%EMSDK%\python\*") do set "EMSDK_PYTHON=%%P\python.exe"
call emcc -O2 -Wall -Wextra -I../core twin.c ../core/console.c ../core/json.c ../core/kv_mem.c ../core/line.c ^
  ../core/settings.c ../core/store.c ^
  -sMODULARIZE=1 -sEXPORT_NAME=Twin -sENVIRONMENT=web ^
  -sEXPORTED_FUNCTIONS=_twin_start,_twin_restart,_twin_erase,_twin_buf,_twin_bytes,_twin_tick ^
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o twin.js
if errorlevel 1 exit /b 1
echo built twin.js and twin.wasm
