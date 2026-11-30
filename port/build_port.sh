#!/bin/bash
# port/build_port.sh -- builds the native port: jsrf_port.exe (Windows, x86) from the decompilation's
# game, MUSASHI and CRI sources (port/jet2/src), our replacements (port/src) and the host (port/host).
# usage: port/build_port.sh [zig] [build dir]      (CLEAN=1 rebuilds everything; OPT=-O0 for debugging)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ZIG=${1:-$HERE/../deps/zig/ziglang/zig}
[ -x "$ZIG" ] || ZIG=zig
B=${2:-$HERE/build}
OPT=${OPT:--O2}
[ "$CLEAN" = 1 ] && rm -rf "$B"
mkdir -p "$B/o"

python3 "$HERE/tools/stubs.py" "$HERE" > /dev/null

# The game's code sees our headers only (port/include: the Xbox SDK's, port/include/vc7: a C++ library
# with Visual C++ 7's layouts). Float maths as SSE with no contraction, so results match the original's;
# no strict aliasing, as the decompiled code reads one type through another. The C++ is compiled in
# clang's Microsoft mode (cc1's -fms-compatibility: enums are int, as VC7's, so an id of 0xFFFFFFFF is
# -1; the driver's flag would also claim _MSC_VER and break MinGW's headers).
COMMON="-target x86-windows-gnu -DJSRF_PORT -fms-extensions -w $OPT -msse2 -mfpmath=sse -ffp-contract=off \
 -fno-strict-aliasing -fwrapv -fno-omit-frame-pointer -fno-delete-null-pointer-checks -I$HERE/include -I$HERE/jet2/src"
CXX="-nostdinc++ -I$HERE/include/vc7 -Xclang -fms-compatibility -Xclang -fno-wchar -include $HERE/include/port_prelude.h"
CC="-x c -std=gnu89 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types"
export ZIG COMMON CXX CC B

{
	cd "$HERE/jet2"
	find src/JSRF src/MUSASHI src/CRI \( -name "*.c" -o -name "*.cpp" \) | grep -v "/fold_\|/unwind_\|JSRF/Jet2.cpp" | sed "s|^|$HERE/jet2/|"
	# from the Xbox libraries, built as they are: the texture formats and layouts
	echo "$HERE/jet2/src/XDK/D3D/pixeljar.cpp"
	find "$HERE/src" "$HERE/host" \( -name "*.c" -o -name "*.cpp" \)
} | sort > "$B/sources.txt"

FAIL=0
xargs -P "$(nproc)" -I{} bash -c '
	f={}; n=$(echo "${f#'"$HERE"'/}" | tr / _).o
	o="$B/o/$n"
	[ -f "$o" ] && [ "$o" -nt "$f" ] && exit 0
	if [ "${f##*.}" = c ]; then flags="$CC"; else flags="$CXX"; fi
	# naked member functions (MS asm bodies), which clang takes only outside its Microsoft mode
	case "$f" in */MUSASHI/DeviceLights.cpp) flags="${flags/-Xclang -fms-compatibility /}";; esac
	"$ZIG" c++ $COMMON $flags -c -o "$o" "$f" 2> "$o.err" || { echo "FAILED: $f"; cat "$o.err" | grep error: | head -5; exit 1; }
	rm -f "$o.err"' < "$B/sources.txt" || FAIL=1
[ $FAIL = 0 ] || { echo "compile failed"; exit 1; }
sed "s|^$HERE/||; s|/|_|g; s|^|$B/o/|; s|$|.o|" "$B/sources.txt" > "$B/objects.txt"
echo "compiled: $(wc -l < "$B/objects.txt") objects"

"$ZIG" c++ -target x86-windows-gnu $OPT -o "$B/jsrf_port.exe" $(cat "$B/objects.txt") \
	-lkernel32 -luser32 -lgdi32 -lwinmm 2> "$B/link.txt" || { echo "link failed:"; head -60 "$B/link.txt"; exit 1; }
echo "built $B/jsrf_port.exe"
