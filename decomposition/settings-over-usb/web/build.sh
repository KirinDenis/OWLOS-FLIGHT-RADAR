#!/bin/sh
# the twin for the page (Linux, macOS): core/ and twin.c built for WebAssembly with Emscripten (emcc on the PATH)
#   ./build.sh        twin.js and twin.wasm here. serve this folder over http and open index.html
set -e
cd "$(dirname "$0")"
emcc -O2 -Wall -Wextra -I../core twin.c ../core/console.c ../core/json.c ../core/kv_mem.c ../core/line.c \
    ../core/settings.c ../core/store.c \
    -sMODULARIZE=1 -sEXPORT_NAME=Twin -sENVIRONMENT=web \
    -sEXPORTED_FUNCTIONS=_twin_start,_twin_restart,_twin_erase,_twin_buf,_twin_bytes,_twin_tick \
    -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o twin.js
echo built twin.js and twin.wasm
