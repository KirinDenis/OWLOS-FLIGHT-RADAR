@echo off
rem the scene in a web page: core\ and demos\ built for WebAssembly with Emscripten, tube.js and tube.wasm here
rem Emscripten from C:\emsdk, or set EMSDK to where it is. then serve this folder over http (any static web
rem server) and open index.html: a page opened as a file cannot load the wasm
setlocal enabledelayedexpansion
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
set SRC=
for %%f in (..\core\*.c ..\demos\*.c) do set SRC=!SRC! %%f
call emcc -O2 -Wall -Wextra -I../core -I../demos main.c !SRC! ^
  -sMODULARIZE=1 -sEXPORT_NAME=Tube -sENVIRONMENT=web ^
  -sEXPORTED_FUNCTIONS=_web_init,_web_frame,_web_touch,_web_width,_web_height,_web_rgba,_web_part ^
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o tube.js
if errorlevel 1 exit /b 1
echo built tube.js and tube.wasm
