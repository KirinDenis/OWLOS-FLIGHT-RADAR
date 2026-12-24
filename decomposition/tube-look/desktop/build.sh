#!/bin/sh
# the scene on the PC (Linux, macOS): built with cc, run through its session, each check ok or FAIL, shots as PNG
#   ./build.sh          the 320x240 screen of the 2.8" CYD, shots in shots/
set -e
cd "$(dirname "$0")"
mkdir -p build shots
${CC:-cc} -O2 -std=c11 -Wall -Wextra -I../core -I../demos -o build/desktop main.c png.c ../core/*.c ../demos/*.c -lm
build/desktop shots
