#!/bin/bash
# port/tools/probe.sh -- how many of the game's, MUSASHI's and CRI's sources compile
# natively (Zig, x86-windows-gnu), each on its own; the errors per file in $OUT/e.
# usage: port/tools/probe.sh [zig] [out dir]
ZIG=${1:-zig}
OUT=${2:-/tmp/jsrf_probe}
HERE=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$OUT/o" "$OUT/e"
cd "$HERE/jet2" || exit 1
find src/JSRF src/MUSASHI src/CRI \( -name "*.c" -o -name "*.cpp" \) | grep -v "/fold_\|/unwind_" |
xargs -P "$(nproc)" -I{} bash -c '
  f={}; x=""; [ "${f##*.}" = c ] && x="-x c"
  n=$(echo "$f" | tr / _)
  if "'"$ZIG"'" c++ -target x86-windows-gnu -fms-extensions -w -c -o "'"$OUT"'/o/$n.o" -I"'"$HERE"'/include" -Isrc $x "$f" 2>"'"$OUT"'/e/$n.txt"
  then echo "OK $f"; else echo "BAD $f"; fi' > "$OUT/result.txt"
echo "compiled: $(grep -c ^OK "$OUT/result.txt") of $(wc -l < "$OUT/result.txt")"
