#!/bin/bash
# port/tools/probe.sh -- how many of the game's, MUSASHI's and CRI's sources compile
# natively (Zig, x86-windows-gnu), each on its own; the errors per file in $OUT/e.
# usage: port/tools/probe.sh [zig] [out dir] [only: a grep pattern of the files to try]
ZIG=${1:-zig}
OUT=${2:-/tmp/jsrf_probe}
ONLY=${3:-.}
HERE=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$OUT/o" "$OUT/e"
cd "$HERE/jet2" || exit 1
# The game's code sees our headers only: the Xbox SDK's (port/include) and a C++ library with the
# layouts of Visual C++ 7's (port/include/vc7), in place of the toolchain's libc++.
export ZIG OUT HERE FLAGS="-DJSRF_PORT -target x86-windows-gnu -fms-extensions -nostdinc++ -w -c -I$HERE/include/vc7 -I$HERE/include -Isrc"
find src/JSRF src/MUSASHI src/CRI \( -name "*.c" -o -name "*.cpp" \) | grep -v "/fold_\|/unwind_\|JSRF/Jet2.cpp" | grep -e "$ONLY" |
xargs -P "$(nproc)" -I{} bash -c '
  f={}; x="-Xclang -fms-compatibility -Xclang -fno-wchar -include $HERE/include/port_prelude.h"; [ "${f##*.}" = c ] && x="-x c -std=gnu89 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types"
  n=$(echo "$f" | tr / _)
  if "$ZIG" c++ $FLAGS -o "$OUT/o/$n.o" $x "$f" 2>"$OUT/e/$n.txt"
  then echo "OK $f"; else echo "BAD $f"; fi' > "$OUT/result.txt"
echo "compiled: $(grep -c ^OK "$OUT/result.txt") of $(wc -l < "$OUT/result.txt")"
