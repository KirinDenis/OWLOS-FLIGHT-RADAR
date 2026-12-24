@echo off
rem the radar in a web page: core\ built for WebAssembly with Emscripten, into twin.js and twin.wasm here
rem   BUILD.BAT      Emscripten from C:\emsdk, or set EMSDK=path
rem what goes in is in emcc.args, the site's workflow builds from the same file
rem then serve this folder with any web server: a page opened from a file can't load the wasm
setlocal
if "%EMSDK%"=="" set EMSDK=C:\emsdk
if not exist "%EMSDK%\upstream\emscripten\emcc.exe" (
  echo Emscripten not found in %EMSDK%
  exit /b 1
)
rem its own python and settings, not whatever else is on this PC
set "PATH=%EMSDK%\upstream\emscripten;%PATH%"
set "EM_CONFIG=%EMSDK%\.emscripten"
for /d %%P in ("%EMSDK%\python\*") do set "EMSDK_PYTHON=%%P\python.exe"
cd /d "%~dp0"
rem the version, as the firmware takes it: the first "## " line of CHANGES.md
set VER=
for /f "tokens=2" %%v in ('findstr /b /c:"## " ..\CHANGES.md') do if not defined VER set VER=%%v
rem one radar for each size of screen: 800x480, 320x240, 480x320, the round one, 480x272, the 4.2" e-paper,
rem the 1.9"'s 320x170, the 3.5" RPi LCD's 480x320 (no touch: no desk, as the board), the 7"'s with its tube,
rem the 7B's 1024x600, the Tab5's 1280x720 and the JC8012's 1280x800 (the P4 boards: the glass's letters, not the big face)
rem each with its own letters: the 5" has its own set, in the glass's pixels, the paper its bold ones too
set FONTS=../core/font_small.c ../core/font_medium.c ../core/font_large.c ../core/font_huge.c
set GLASS=../core/font_glass_small.c ../core/font_glass_medium.c ../core/font_glass_large.c ../core/font_glass_huge.c ../core/font_glass_tiny.c
set PAPER=%FONTS% ../core/font_paper_s.c ../core/font_paper_m.c ../core/font_paper_l.c ../core/font_paper_xl.c ../core/font_paper_xxl.c
rem the big face (core/config.h RADAR_BIG): its instruments' figures and the radar's labels, as core/CMakeLists.txt gives them
set BIG=%GLASS% ../core/font_fig.c ../core/font_fig_s.c ../core/font_glass_label.c
rem the 7"'s tube (core/config.h RADAR_TUBE): its side's letters, and the board's own tube.c and tube_page.c, on the
rem board tube_web.c and shim\ make of the page
set TUBE=%BIG% ../core/font_side_s.c ../core/font_side_m.c ../core/font_side_l.c -Ishim -I../firmware/main ../firmware/main/tube.c ../firmware/main/tube_page.c tube_web.c
call :one 10 Twin twin "%BIG%" || exit /b 1
call :one 1 Twin1 twin1 "%FONTS%" || exit /b 1
call :one 2 Twin2 twin2 "%FONTS%" || exit /b 1
call :one 4 Twin4 twin4 "%FONTS%" || exit /b 1
call :one 13 Twin5 twin5 "%FONTS%" || exit /b 1
call :one 5 Twin6 twin6 "%PAPER%" || exit /b 1
call :one 25 Twin7 twin7 "%FONTS%" || exit /b 1
call :one 3 Twin8 twin8 "%FONTS%" || exit /b 1
call :one 15 Twin9 twin9 "%TUBE%" || exit /b 1
call :one 16 Twin10 twin10 "%BIG%" || exit /b 1
call :one 12 Twin11 twin11 "%GLASS%" || exit /b 1
call :one 17 Twin12 twin12 "%GLASS%" || exit /b 1
echo built the radars, version %VER%
exit /b 0

:one
call emcc @emcc.args %~4 -DFLIGHT_VERSION=\"%VER%\" -DRADAR_DISPLAY=%1 -sEXPORT_NAME=%2 -o %3.js
exit /b %errorlevel%
