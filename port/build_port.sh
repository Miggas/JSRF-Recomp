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

# Jet2 (port/jet2) is fetched from upstream at the pinned commit, with the port's changes applied
"$HERE/tools/jet2.sh" fetch
python3 "$HERE/tools/stubs.py" "$HERE" > /dev/null

# The game's code sees our headers only (port/include: the Xbox SDK's, port/include/vc7: a C++ library
# with Visual C++ 7's layouts). Float maths as SSE with no contraction, so results match the original's;
# no strict aliasing, as the decompiled code reads one type through another.
# -fno-auto-import: a global is addressed directly. Without it MinGW's clang loads an extern global's
# address from a .refptr slot into a spare register, and in the decomp's MS inline asm (naked
# functions above all) that register is not spare: SetRenderState_Simple clobbered esi, the shadow and
# light helpers their fastcall arguments.
COMMON="-target x86-windows-gnu -DJSRF_PORT -fms-extensions -fno-auto-import -w $OPT -msse2 -mfpmath=sse -ffp-contract=off \
 -fno-strict-aliasing -fwrapv -fno-omit-frame-pointer -fno-delete-null-pointer-checks -I$HERE/include -I$HERE/jet2/src"
CXX="-nostdinc++ -I$HERE/include/vc7 -Xclang -fno-wchar -include $HERE/include/port_prelude.h"
CC="-x c -std=gnu89 -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types"
# The Xbox's Direct3D library (src/XDK/D3D, XGraphics) was built with /Gz: functions are __stdcall unless
# they say otherwise
XDK="-mrtd -Wno-c++11-narrowing"
# The recomp's renderer (C): its own headers, glad and SDL2 (32-bit MinGW build: SDL_I686)
RS=$(cd "$HERE/../xboxrecomp/src" && pwd)
SDL=${SDL_I686:-/tmp/sdlm/SDL2-2.30.9/i686-w64-mingw32}
RCC="-target x86-windows-gnu -DRECOMP_NO_SUN -fno-auto-import -w $OPT -msse2 -mfpmath=sse -fno-omit-frame-pointer -I$RS/kernel -I$RS -I$RS/third_party/glad/include -I$SDL/include/SDL2"
export ZIG COMMON CXX CC XDK RCC B HERE

{
	cd "$HERE/jet2"
	find src/JSRF src/MUSASHI src/CRI \( -name "*.c" -o -name "*.cpp" \) | grep -v "/fold_\|/unwind_\|JSRF/Jet2.cpp" | sed "s|^|$HERE/jet2/|"
	# the Xbox's Direct3D library and XGraphics' resource headers, built as they are
	ls "$HERE"/jet2/src/XDK/D3D/*.cpp
	echo "$HERE/jet2/src/XDK/XGraphics/header.cpp"
	find "$HERE/src" "$HERE/host" \( -name "*.c" -o -name "*.cpp" \)
	# the recomp's command decoder, renderer (OpenGL), window and DirectSound mixer
	for f in kernel/nv2a_pb_exec.c kernel/nv2a_pb_scan.c kernel/nv2a_render.c kernel/nv2a_rb_dispatch.c \
	         kernel/nv2a_rb_gl.c kernel/nv2a_combiner.c kernel/nv2a_vsh_interp.c third_party/glad/src/gl.c \
	         video/fb_present.c apu/dsound_host.c apu/i3dl2_reverb.c; do echo "$RS/$f"; done
} | sort > "$B/sources.txt"

FAIL=0
xargs -P "$(nproc)" -I{} bash -c '
	f={}; n=$(echo "${f#'"$HERE"'/}" | tr / _).o
	o="$B/o/$n"
	# up to date when the object is newer than its source and every header it read (the .d file)
	if [ -f "$o" ] && [ -f "$o.d" ] && [ "$o" -nt "$f" ]; then
		stale=0
		for h in $(sed "s/\\\\$//; s/^[^:]*://" "$o.d"); do [ "$h" -nt "$o" ] && { stale=1; break; }; done
		[ $stale = 0 ] && exit 0
	fi
	case "$f" in
	*/xboxrecomp/*|*/host/*.c) cmd="$ZIG cc $RCC";;
	*/XDK/*) cmd="$ZIG c++ $COMMON $CXX $XDK";;
	*.c) cmd="$ZIG c++ $COMMON $CC";;
	*) cmd="$ZIG c++ $COMMON $CXX";;
	esac
	$cmd -MMD -MF "$o.d" -c -o "$o" "$f" 2> "$o.err" || { echo "FAILED: $f"; cat "$o.err" | grep error: | head -5; exit 1; }
	rm -f "$o.err"' < "$B/sources.txt" || FAIL=1
[ $FAIL = 0 ] || { echo "compile failed"; exit 1; }
sed "s|^$HERE/||; s|/|_|g; s|^|$B/o/|; s|$|.o|" "$B/sources.txt" > "$B/objects.txt"
echo "compiled: $(wc -l < "$B/objects.txt") objects"

# Large-address-aware: the Xbox's RAM is mapped at 0x80000000 and the GPU's registers at 0xFD000000
"$ZIG" c++ -target x86-windows-gnu $OPT -o "$B/jsrf_port.exe" $(cat "$B/objects.txt") \
	"$SDL/lib/libSDL2.a" -lopengl32 -limm32 -lsetupapi -lversion -lole32 -loleaut32 -lshell32 -luuid -ladvapi32 \
	-lkernel32 -luser32 -lgdi32 -lwinmm -ldwmapi 2> "$B/link.txt" || { echo "link failed:"; head -60 "$B/link.txt"; exit 1; }
# lld quietly binds a __stdcall reference (_f@8) to a cdecl definition (_f): the stack would be
# unbalanced after every call, so it is an error here
if grep -q "Resolving _.*@[0-9]* by linking to" "$B/link.txt"; then
	echo "calling-convention mismatch:"; grep "Resolving" "$B/link.txt"; exit 1
fi
# set IMAGE_FILE_LARGE_ADDRESS_AWARE (0x20) in the PE header (zig's linker has no switch for it)
python3 - "$B/jsrf_port.exe" <<'PY'
import struct, sys
f = open(sys.argv[1], 'r+b'); d = f.read(0x400)
pe = struct.unpack_from('<I', d, 0x3c)[0]; c = struct.unpack_from('<H', d, pe + 22)[0] | 0x20
f.seek(pe + 22); f.write(struct.pack('<H', c)); f.close()
PY
echo "built $B/jsrf_port.exe"
