#!/bin/sh
# the settings on a board (Linux, macOS), built with ESP-IDF 5.5 (its export.sh run first in this shell)
#   ./build.sh                    for a classic ESP32
#   ./build.sh esp32c3            for an ESP32-C3, or esp32s3
#   ./build.sh esp32 /dev/ttyUSB0 built, flashed, its log shown (Ctrl+] leaves it)
set -e
cd "$(dirname "$0")"
CHIP=${1:-esp32}
case "$CHIP" in
    esp32|esp32c3|esp32s3) ;;
    *) echo "no chip $CHIP: pick esp32, esp32c3 or esp32s3"; exit 1 ;;
esac
ARGS="-B build/$CHIP -DSDKCONFIG=$(pwd)/build/$CHIP/sdkconfig -DIDF_TARGET=$CHIP"
if [ -z "$2" ]; then
    idf.py $ARGS build
else
    idf.py $ARGS -p "$2" build flash monitor
fi
