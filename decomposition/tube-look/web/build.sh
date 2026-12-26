#!/bin/sh
# the scene in a web page (Linux, macOS): core/ and demos/ built for WebAssembly with Emscripten (emcc on the PATH,
# after emsdk_env.sh), tube.js and tube.wasm here. then serve this folder over http and open index.html
set -e
cd "$(dirname "$0")"
emcc -O2 -Wall -Wextra -I../core -I../demos main.c ../core/*.c ../demos/*.c \
  -sMODULARIZE=1 -sEXPORT_NAME=Tube -sENVIRONMENT=web \
  -sEXPORTED_FUNCTIONS=_web_init,_web_frame,_web_touch,_web_width,_web_height,_web_rgba,_web_part \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8 -o tube.js
echo built tube.js and tube.wasm
