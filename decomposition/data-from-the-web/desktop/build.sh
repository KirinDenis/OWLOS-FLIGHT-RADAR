#!/bin/sh
# the PC (Linux, macOS): the board's core built and run, every check ok or FAIL, the screen's shots in shots/
cd "$(dirname "$0")"
mkdir -p build
cc -O2 -Wall -Wextra -std=c11 -DGFX_W=320 -DGFX_H=240 -I../core -o build/desktop main.c png.c ../core/gfx.c \
   ../core/micro.c ../core/forecast.c ../core/answer.c ../core/pace.c ../core/screen.c -lm && build/desktop answers shots
