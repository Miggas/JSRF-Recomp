# JSRF native port: the plan

The `port` branch of JSRF-Recomp: Jet Set Radio Future built from source (the Jet2
decompilation, `port/jet2/`, CC0, from github.com/2Jet2Set/Jet2 at the commit in
`port/jet2/UPSTREAM`) with Zig/clang, no Xbox SDK, and as little emulation as
possible. Branched from `test` at v316b; the recomp stays as it is on `test`.

## Why

The recomp runs the Xbox's x86 code translated (registers as variables, every memory
access through a translation) and draws by reading back the Xbox GPU's commands
(pushbuffers). The game itself ran on a 733 MHz Pentium III; almost all our cost
beyond that is translation. From source the game's code runs native, and its drawing
can go straight to our renderer.

## Rules

- Build with Zig/clang only, as the recomp does: no Xbox SDK, no Microsoft compiler.
  Our own headers stand in for the XDK's (`xtl.h`, Direct3D 8 for Xbox, XAPI), written
  from what the code uses.
- No game files in the repo; players use their own copy, as with the recomp.
- Jet2 is CC0: its source may be used as is. It is kept apart in `port/jet2/` so it
  can be updated from upstream; our changes go in `port/src/` (files laid over it)
  and `port/host/`.

## Stages

1. **The game's code compiles natively** (32-bit x86). The game turns offsets in
   its data into 32-bit pointers in place (the stage files' rail lists, models), so
   it stays a 32-bit program until that is all found and widened. Windows (x86) and
   Linux (i386; the Deck's Steam runtime has 32-bit libraries).
   - Our headers for what the code takes from the XDK.
   - Fixes for what Clang/GCC read differently from VC7 (the decomp is written to
     match VC7's output byte for byte: inline asm, `__thiscall` details, SEH,
     matching-only tricks marked `// Quality: stand-in`).
2. **The Xbox libraries replaced** (`src/XDK` is not built): the kernel and XAPI from
   the recomp's kernel layer (files, threads, saves, the cache layer of v315), the
   game's memory at the addresses it expects (a 32-bit process can map 0x00010000 up,
   so a game pointer and our pointer are the same and the renderer's translation is
   none).
3. **Drawing without the GPU's commands**: Direct3D 8 (Xbox) implemented on our
   renderer's backends (`nv2a_rb.h`: OpenGL and Vulkan) directly, as Jet2PC does on
   D3D11: no pushbuffer written and read back, no CPU vertex programs where the GPU
   can run them. The recomp's renderer work (widescreen, see-through glass, the sun
   and lens flare, the boost effect, the HUD scale) moves over where it fits.
   - Interim, if it gets running sooner: the decomp's own Xbox D3D library compiled
     natively, writing pushbuffers our NV2A renderer reads (emulation of the GPU only).
4. **Sound**: DirectSound (Xbox) and CRI ADX on the recomp's audio layer.
5. **The launcher** builds and runs the port beside the recomp.
6. Later: 64-bit and ARM (the pointers in data widened), higher frame rates
   (interpolated drawing, logic kept at 60 Hz), modern-compiler optimisation.

## Status

- (2026-11-30) Branch made; Jet2 imported (953 objects: 477 game, MUSASHI and CRI
  sources, 262 XDK).
- First probe (`port/tools/probe.sh`): the 477 game, MUSASHI and CRI sources with Zig
  (x86-windows-gnu, `-fms-extensions`) and a stand-in `xtl.h` that is only MinGW's
  `windows.h` and the PC `d3d8.h`: **100 compile as they are**. What stops the rest is
  nearly all the Xbox's own types, the headers' job:
  - `D3DSurface` (675 errors) and the rest of Direct3D 8 for Xbox (`D3DVBLANKCALLBACK`...);
    the decomp's `src/XDK/D3D/d3d8.h`, `d3d8types.h` cover what its own D3D library needs;
  - DirectSound for Xbox (`DSCAPS`, `LPDIRECTSOUND`, `LPDIRECTSOUNDBUFFER`,
    `DSMIXBINVOLUMEPAIR`, `DSI3DL2LISTENER`): 440;
  - XInput (`XINPUT_STATE`, `_CAPABILITIES`, `_FEEDBACK`), `LD_LAUNCH_DASHBOARD`;
  - then smaller C++ points: `using` declarations clashing with MinGW's C library (119),
    `goto` over an initialisation (17, VC7 allowed it), 11 headers not found.

## Next

1. `port/include/xtl.h` and its parts: Direct3D 8 (Xbox), DirectSound (Xbox), XInput,
   XAPI, written from what the code uses (the decomp's XDK headers as a start).
2. Every game, MUSASHI and CRI source compiling (`port/tools/probe.sh` at 477 of 477).
3. Then linking: the list of what the game needs from the Xbox libraries, which is
   stage 2's work list.
