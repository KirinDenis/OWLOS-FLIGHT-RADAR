#!/bin/sh
# the card on the PC (Linux, macOS), once for every board in ../boards.txt, each at its board's screen size, its
# checks ok or FAIL, its shots in shots/.   ./build.sh   every board.   ./build.sh cyd28   one
cd "$(dirname "$0")"
only="$1"
boards=0
bad=0
while read -r name chip w h shape driver title; do
  case "$name" in ''|'#'*) continue ;; esac
  [ -n "$only" ] && [ "$only" != "$name" ] && continue
  boards=$((boards + 1))
  round=0; paper=0
  [ "$shape" = round ] && round=1
  [ "$shape" = paper ] && paper=1
  mkdir -p "build/$name"
  if ! cc -O2 -Wall -Wextra -std=c11 -DGFX_W="$w" -DGFX_H="$h" -DGFX_ROUND=$round -DGFX_PAPER=$paper -I../core \
       -o "build/$name/desktop" main.c png.c ../core/gfx.c ../core/micro.c ../core/card.c ../core/paper.c -lm; then
    echo "FAIL $name: did not build"; bad=$((bad + 1)); continue
  fi
  "build/$name/desktop" "$name" "$chip" "$driver" shots "$title" || bad=$((bad + 1))
done < ../boards.txt
[ "$boards" -eq 0 ] && { echo "no board $only in boards.txt"; exit 1; }
[ "$bad" -ne 0 ] && { echo "$bad of $boards boards FAIL"; exit 1; }
echo "all $boards boards pass, the shots in shots"
