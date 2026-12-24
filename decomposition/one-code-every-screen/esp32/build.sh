#!/bin/sh
# the card on a board, built with ESP-IDF 5.5 (Linux, macOS), its environment loaded first (. $IDF_PATH/export.sh)
#   ./build.sh cyd28                 the 2.8" CYD, its build in build/cyd28
#   ./build.sh cyd28 /dev/ttyUSB0    built, flashed, its log shown (Ctrl+] leaves it)
#   ./build.sh all                   every board in ../boards.txt, ok or FAIL each, the logs in build/
cd "$(dirname "$0")"
board="$1"
port="$2"
if [ -z "$board" ]; then
  echo "./build.sh <board> [port], or ./build.sh all. the boards:"
  grep -v '^#' ../boards.txt | awk 'NF { print "  " $1 }'
  exit 1
fi
if [ "$board" != all ]; then
  if [ -n "$port" ]; then
    exec idf.py -B "build/$board" "-DSDKCONFIG=$PWD/build/$board/sdkconfig" "-DBOARD=$board" -p "$port" build flash monitor
  fi
  exec idf.py -B "build/$board" "-DSDKCONFIG=$PWD/build/$board/sdkconfig" "-DBOARD=$board" build
fi
mkdir -p build
boards=0
bad=0
for name in $(grep -v '^#' ../boards.txt | awk 'NF { print $1 }'); do
  boards=$((boards + 1))
  if idf.py -B "build/$name" "-DSDKCONFIG=$PWD/build/$name/sdkconfig" "-DBOARD=$name" build >"build/$name.log" 2>&1; then
    echo "ok   $name  $(($(wc -c < "build/$name/one-code-every-screen.bin") / 1024)) KB"
  else
    echo "FAIL $name: see build/$name.log"; bad=$((bad + 1))
  fi
done
[ "$bad" -ne 0 ] && { echo "$bad of $boards boards FAIL"; exit 1; }
echo "all $boards boards built"
