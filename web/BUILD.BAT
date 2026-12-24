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
rem one radar for each board the site has, built as that board is built: its screen's size, its name in ABOUT, its
rem pages (an LED tab only where there is an LED, BOOT only where there is one). the 3.5" RPi LCD has no touch: no
rem desk, as the board. the 7"'s runs its tube. the round 2424S012C and Waveshare 1.28" make the very same file as the
rem GC9A01 (the round face names no board, no twin has the light's rows): the site gives them twin4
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
call :one 11 Twin13 twin13 "%BIG%" || exit /b 1
call :one 14 Twin14 twin14 "%BIG%" || exit /b 1
call :one 18 Twin15 twin15 "%BIG%" || exit /b 1
call :one 7 Twin16 twin16 "%FONTS%" || exit /b 1
call :one 8 Twin17 twin17 "%FONTS%" || exit /b 1
call :one 9 Twin18 twin18 "%FONTS%" || exit /b 1
call :one 19 Twin19 twin19 "%FONTS%" || exit /b 1
call :one 20 Twin20 twin20 "%FONTS%" || exit /b 1
call :one 21 Twin21 twin21 "%FONTS%" || exit /b 1
call :one 23 Twin22 twin22 "%FONTS%" || exit /b 1
call :one 24 Twin23 twin23 "%FONTS%" || exit /b 1
echo built the radars, version %VER%
exit /b 0

:one
call emcc @emcc.args %~4 -DFLIGHT_VERSION=\"%VER%\" -DRADAR_DISPLAY=%1 -sEXPORT_NAME=%2 -o %3.js
exit /b %errorlevel%
