#!/bin/sh
# the scene on the 2.8" CYD (ESP32-2432S028R), built with ESP-IDF 5.5 (Linux, macOS), after . $IDF_PATH/export.sh
#   ./build.sh                  built, in build/
#   ./build.sh /dev/ttyUSB0     built, flashed, its log shown (Ctrl+] leaves it)
set -e
cd "$(dirname "$0")"
if [ -z "$1" ]; then
  idf.py build
else
  idf.py -p "$1" build flash monitor
fi
