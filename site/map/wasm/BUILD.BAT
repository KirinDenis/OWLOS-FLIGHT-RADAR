@echo off
rem the map's WebAssembly: map.c (the night map) into ..\js\map.wasm and clouds.c (the clouds' noise) into
rem ..\js\clouds.wasm, with no JavaScript of Emscripten's beside them
rem   BUILD.BAT      Emscripten from C:\emsdk, or set EMSDK=path
setlocal
if "%EMSDK%"=="" set EMSDK=C:\emsdk
if not exist "%EMSDK%\upstream\emscripten\emcc.exe" (
  echo Emscripten not found in %EMSDK%
  exit /b 1
)
set "PATH=%EMSDK%\upstream\emscripten;%PATH%"
set "EM_CONFIG=%EMSDK%\.emscripten"
for /d %%P in ("%EMSDK%\python\*") do set "EMSDK_PYTHON=%%P\python.exe"
cd /d "%~dp0"
call emcc map.c -O3 --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=33554432 -sALLOW_MEMORY_GROWTH=1 -o ..\js\map.wasm
if errorlevel 1 exit /b %errorlevel%
call emcc clouds.c -O3 --no-entry -sSTANDALONE_WASM -sINITIAL_MEMORY=4194304 -sALLOW_MEMORY_GROWTH=1 -o ..\js\clouds.wasm
exit /b %errorlevel%
