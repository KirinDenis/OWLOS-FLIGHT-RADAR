#!/bin/sh
# the board, built with ESP-IDF 5.5 (Linux, macOS), its environment loaded first (. $IDF_PATH/export.sh)
#   ./build.sh                  built, in build/
#   ./build.sh /dev/ttyUSB0     built, flashed, its log shown (Ctrl+] leaves it). type wifi there to set the network
cd "$(dirname "$0")"
if [ -n "$1" ]; then
  exec idf.py -B build "-DSDKCONFIG=$PWD/build/sdkconfig" -p "$1" build flash monitor
fi
exec idf.py -B build "-DSDKCONFIG=$PWD/build/sdkconfig" build
