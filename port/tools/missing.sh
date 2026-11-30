#!/bin/bash
# port/tools/missing.sh -- after probe.sh: the symbols the compiled objects use that none of them
# define (what the Xbox libraries, Win32, the C library and the C++ runtime must give), by kind.
# usage: port/tools/missing.sh [probe out dir]
OUT=${1:-/tmp/jsrf_probe}
NM=${NM:-llvm-nm}
cd "$OUT/o" || exit 1
$NM --defined-only -g *.o 2>/dev/null | awk 'NF==3{print $3}' | sort -u > "$OUT/defined.txt"
$NM --undefined-only -g *.o 2>/dev/null | awk '{print $NF}' | grep -v ':$' | sort -u > "$OUT/used.txt"
comm -23 "$OUT/used.txt" "$OUT/defined.txt" | sed -E 's/@[0-9]+$//' > "$OUT/missing.txt"
k() { grep -cE "$1" "$OUT/missing.txt"; }
echo "missing: $(wc -l < "$OUT/missing.txt")"
echo "  Direct3D 8 (Xbox):  $(k '^_D3D|^_Direct3D|^@D3D')"
echo "  DirectSound (Xbox): $(k '^_IDirectSound|^_DirectSound')"
echo "  XAPI, XGraphics:    $(k '^_X')"
echo "  C++ (game's own and runtime): $(k '^__Z|^@_Z')"
echo "  Win32 and C library (MinGW gives them): $(grep -vcE '^_D3D|^_Direct3D|^@D3D|^_IDirectSound|^_DirectSound|^_X|^__Z|^@_Z' "$OUT/missing.txt")"
