#!/bin/sh
# the board's console on the PC (Linux, macOS): built with cc and run through every hard line it has to take
#   ./build.sh        builds build/desktop and runs it: a line ok or FAIL a check, and the run fails on a FAIL
set -e
cd "$(dirname "$0")"
mkdir -p build
${CC:-cc} -O2 -std=c11 -Wall -Wextra -I../core -o build/desktop \
    main.c ../core/console.c ../core/json.c ../core/kv_mem.c ../core/line.c ../core/settings.c ../core/store.c -lm
build/desktop
