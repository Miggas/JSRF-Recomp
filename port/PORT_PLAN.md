# JSRF native port: the plan

The `port` branch of JSRF-Recomp: Jet Set Radio Future built from source (the Jet2
decompilation, CC0, from github.com/2Jet2Set/Jet2 at the commit in `port/JET2_COMMIT`,
fetched into `port/jet2/` by the build with the port's changes from `port/jet2.patch`) with Zig/clang, no Xbox SDK, and as little emulation as
possible. Branched from `test` at v316b; the recomp stays as it is on `test`.

## Why

The recomp runs the Xbox's x86 code translated (registers as variables, every memory
access through a translation) and draws by reading back the Xbox GPU's commands
(pushbuffers). The game itself ran on a 733 MHz Pentium III; almost all our cost
beyond that is translation. From source the game's code runs native, and its drawing
can go straight to our renderer.

## Rules

- **A clean port, not spaghetti (decided 2026-12-02).** The port ends up as its own layered
  code, not the recomp's emulation-shaped code bolted on: the game (Jet2) → Direct3D 8 (Xbox),
  DirectSound and XAPI implemented in the port's host → a small renderer interface shaped around
  what Direct3D needs (resources, state, draws), not around OpenGL calls (today's `nv2a_rb.h`:
  uniform locations, texture units) or NV2A registers → native OpenGL and Vulkan backends (no
  OpenGL-on-Vulkan `glvk` layer). Xbox vertex shaders and combiners are translated to GLSL/SPIR-V
  once, when created, not interpreted per draw. The recomp's picture features (widescreen, HUD
  scale, see-through, boost) come over as passes of the renderer, not patches in a decoder.
  Code from the recomp is moved and tidied into this shape, not linked in as it is. The interim
  pieces (push buffer, executor and decoder, `nv2a_bridge`, the shadow compare) are deleted when
  stage 3 is done.
- Build with Zig/clang only, as the recomp does: no Xbox SDK, no Microsoft compiler.
  Our own headers stand in for the XDK's (`xtl.h`, Direct3D 8 for Xbox, XAPI), written
  from what the code uses.
- No game files in the repo; players use their own copy, as with the recomp.
- Jet2 is CC0, but some of its files are Microsoft's libraries as decompiled (their headers
  say so), so this repository does not carry Jet2: `port/tools/jet2.sh fetch` (run by the
  build) clones it at the pinned commit and applies `port/jet2.patch`, which has no context
  lines so it quotes as little of Jet2 as it can; `jet2.sh patch` writes the patch back after
  editing. It is kept apart in `port/jet2/` so it can be updated from upstream. New code goes in `port/include/`, `port/src/` and
  `port/host/`; changes inside `port/jet2/` are kept few and small, each marked
  `// port:` (or under `#ifdef JSRF_PORT` where VC7's version should stay readable),
  and listed below, so an update from upstream can carry them over.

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
3. **Drawing without the GPU's commands**: Direct3D 8 (Xbox) implemented on the port's
   own renderer interface (see Rules) with OpenGL and Vulkan backends, as Jet2PC does on
   D3D11: no pushbuffer written and read back, no CPU vertex programs where the GPU
   can run them. The recomp's renderer work (widescreen, see-through glass, the sun
   and lens flare, the boost effect, the HUD scale) moves over where it fits.
   - Interim, if it gets running sooner: the decomp's own Xbox D3D library compiled
     natively, writing pushbuffers our NV2A renderer reads (emulation of the GPU only).
4. **Sound**: DirectSound (Xbox) and CRI ADX on the recomp's audio layer.
5. **The launcher** builds and runs the port beside the recomp.
6. Later: 64-bit and ARM (the pointers in data widened), higher frame rates
   (interpolated drawing, logic kept at 60 Hz), modern-compiler optimisation.

## How the game's code is compiled

`port/tools/probe.sh` (Zig's clang, `-target x86-windows-gnu`):

- `-DJSRF_PORT -fms-extensions -w`; C++ with `-nostdinc++` and the C files as `-std=gnu89`
  (CRI's code is C89 with undeclared calls).
- `port/include/`: `xtl.h` (MinGW's `windows.h` and `unknwn.h`, lean, then ours),
  `xbox/xd3d8.h` (Direct3D 8 for Xbox: the resource layouts, the Xbox numbering of
  formats, primitives and states, the flat `D3DDevice_*` API with the signatures of the
  decomp's library, and the state arrays the game writes into: `D3D__RenderState`,
  `D3D__TextureState`, `D3D__DirtyFlags`, `D3DSIMPLERENDERSTATEENCODE`...),
  `xbox/xdsound.h` (DirectSound for Xbox: the C entry points, mix bins, I3DL2, the
  effects image), `xbox/xapi.h` (XInput, memory units, saves, launch data, console
  settings, save signatures), `xgraphics.h`.
- `port/include/vc7/`: `<vector>`, `<list>`, `<string>`, `<stdexcept>`, `<new>` with the
  member layouts of Visual C++ 7's library (an empty allocator word first: vector 16
  bytes, list 12, string 28). The game's structures embed these at fixed offsets and
  check them with size asserts, and its code calls VC7 internals (`_Mynode()`).
- `port/include/port_prelude.h` (`-include`) with clang's `-fno-wchar`: VC7's
  `wchar_t` was `unsigned short`, and the code uses both names for one type.

Changes inside `port/jet2/` (all marked `// port:`):

| File | Why |
|---|---|
| `JSRF/Files/PlayerFileLoaders.cpp`, `JSRF/Stage/CStageObjectSet.cpp` | VC7 kept a `for` loop's variable after the loop; declared ahead (CStageObjectSet relies on `k` being 16 after its loop) |
| `JSRF/Files/FileManager.cpp`, `JSRF/Player/PlayerMethodsTwo.cpp`, `JSRF/Player/PlayerPartSettings.cpp`, `JSRF/Sound/CSoundSources.cpp` | a `goto` jumps past an initialised variable (VC7 allowed it): declaration and assignment split |
| `JSRF/Actor/ThrownPickup.cpp` | a second declaration of `PopMatrix` with `throw()` (a matching trick) left out |
| `JSRF/Mission/CMission.cpp` | `pointer > 0` made an unsigned compare, as VC7 compiled it |
| `MUSASHI/CEventGroup.cpp` | `void *` to `LPSECURITY_ATTRIBUTES` cast for `CreateEventA` |
| `MUSASHI/MGameGL.cpp` | `MultiplyForShader`: the same products in C (the asm takes a global's address with `offset`, which clang's MS asm can't) |
| `JSRF/Event/Action.hpp` | `eACTID_NOTINDEXED` is -1, not `0xFFFFFFFF`: clang makes an enum with no negative value unsigned, so `0 <= id` was always true and unindexed actions went to `m_lpActTbl[-1]` (VC7's enums are int) |
| `MUSASHI/MMath.cpp`, `SseHelpers.cpp`, `CollisionPlane.cpp`, `MeshLists.cpp`, `ShadowVolumes.cpp`, `DeviceSetup.cpp`, `DeviceLights.cpp` | each `rcpss`/`rsqrtss` through `P3_RCPSS`/`P3_RSQRTSS` (`port_p3.h`): the host's estimates differ from the console's on AMD CPUs |
| `JSRF/Stage/CStage.cpp` | `DrawListDefault` marks the map's passes for the native path (`port_native_map_pass`: additive layers don't write depth there) |
| `CRI/cri_ext.h` | three prototypes made unprototyped: the CRI objects define them with their own pointer types |
| `JSRF/Mission/ObjectiveGroup.cpp`, `JSRF/Effect/CLightingAction.cpp`, `JSRF/Player/PlayerHelpers.cpp`, `JSRF/Stage/CPointRegistry.cpp`, `JSRF/Stage/CSysTagManager.cpp`, `JSRF/Hud/CTextRenderer.cpp`, `JSRF/Hud/CMessageWindowManager.cpp`, `JSRF/Menu/VersusTagSaves.cpp` | 17 functions defined `inline` in one unit and called from others (VC7 kept a body; clang inlines every use and keeps none): not inline in the port |

`JSRF/Jet2.cpp` (`void main`) is not compiled: the port has its own entry.

## How the port is linked

`port/build_port.sh [zig] [build dir]` compiles the 476 sources and ours and links
`jsrf_port.exe` (Windows, x86) with lld. Ours:

- `port/src/MUSASHI/MatrixStack.cpp`: the matrix stack of `MatrixStack.asm` and
  `MatrixQuaternions.asm` (34 functions) in C++ with SSE intrinsics, operation for
  operation, so the results are the same to the bit (the game's `LookAt` and
  `InverseMatrix` use the `rsqrtss`/`rcpss` approximations: the Pentium III's, since p89). Checked
  against plain matrix maths (`MultiMatrix` exact; inverse, rotations, quaternion,
  look-at as expected).
- `port/src/P3Estimates.cpp` and `port/include/port_p3.h`: `rcpss` and `rsqrtss` with the
  Pentium III's results (the recomp's tables), as C functions and as asm helpers that keep every
  register, for Jet2's inline asm (`P3_RCPSS`, `P3_RSQRTSS`).
- `port/src/folded.c`, written by `port/tools/folded.py` from `JSRF/aliases.asm`: the
  26 names the original's linker folded onto one body, as `/alternatename` directives
  for lld (as MSVC's link did), the names matched between the two manglings.
- `port/src/MUSASHI/ClassFactory*.cpp`: the shared `QueryInterface` of seven class
  factories, so that their vtables are made (with the Itanium ABI a vtable goes with
  the first out-of-line virtual function).
- `port/host/`: the entry (`main.cpp`, as `Jet2.cpp`), the log (`jsrf_port.log`), the
  data the game takes from the Xbox libraries (`xbox_data.cpp`: D3D's state arrays and
  tables, device tables, interface ids), contiguous memory (`xbox_memory.cpp`) and
  `xbox_stubs.cpp`, written by `port/tools/stubs.py`: a stub for each of the 212 Xbox
  SDK functions not implemented yet, which logs its name the first time and returns 0.
  Implementing one in another file of `port/host` takes it out of the stubs.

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

- (2026-11-30) **Stage 1 done: all 476 game, MUSASHI and CRI sources compile** with our
  headers (the 477th is `Jet2.cpp`, replaced by the port's entry).
- What the objects need that none of them define (`port/tools/missing.sh`), 380 symbols:
  - Direct3D 8 (Xbox): 110 (`D3DDevice_*`, `D3DResource_*`, `Direct3D_*`, the state
    arrays and tables);
  - DirectSound (Xbox): 53; XAPI and XGraphics: 28 (XInput, saves, memory units,
    signatures, launch, `XG*Header`, `XGCompressRect`);
  - Win32 and the C library: 114, which MinGW gives;
  - the game's own C++ that is not in C++ sources (75, less the C++ runtime's):
    - `MUSASHI/MatrixStack.asm` and `MatrixQuaternions.asm` (2,000 lines of MASM: the
      matrix stack, `PushMatrix`, `Rotate*`, `TransformVertices`...): to be written in C;
    - `JSRF/aliases.asm`: names the linker folded onto one body (`LTCG::Nop0Arg`,
      `DWORDGetters::GetFirstDWORDMember`...): to be given as aliases or small bodies;
    - seven factory vtables (`CSoundFactory`, `CStreamFactory`...) to look into.

- (2026-11-30) **It links**: `jsrf_port.exe`, 3.1 MB, Windows x86, from 486 objects. The
  Xbox SDK is stubs, so it does not run the game yet; nothing here can run a Windows
  program (no Wine), so the first runs are on Windows.

- (2026-11-30) p1 on Windows: stopped at once, in graphics start-up
  (`Direct3D_GetAdapterModeCount` gave 0 modes). p2: the start of the host proper:
  - `host/d3d_device.cpp`: the adapter (modes, caps of the Xbox, format checks), the
    device with a window, the frame and depth buffers, resources with the Xbox's
    headers (formats, mip chains and surface layouts from the decomp's `pixeljar.cpp`,
    built as it is), `Clear` into the render target in memory, `Swap` showing the back
    buffer in the window (paced to 59.94 Hz), the vertical blank callback on a thread
    and the beam position. No drawing yet.
  - `host/host_paths.cpp`: the game's file calls (`CreateFileA`... in place of
    kernel32's, by name and import slot) with the Xbox drives laid out as the recomp
    does: `D:`/`A:` the game folder, `Z:` its `cache` (reads served from the game folder),
    `U:` `UDATA\<title id>` and `T:` `TDATA\<title id>` in the game folder (the title id
    from the XBE).
  - `host/xbox_xapi.cpp`: console settings (NTSC, standard AV), controllers through
    XInput (the keyboard on port 1 without one), saves with XAPI's folder names and
    `SaveMeta.xbx`, save signatures as HMAC-SHA1 with zero keys (the recomp's).
  - `host/crash.cpp`: a crash is logged with offsets that the build's PDB turns into
    functions and lines (`llvm-symbolizer --obj=jsrf_port.exe`); each build sent is kept
    with its PDB.
  - Stubs return `E_FAIL` for an `HRESULT`, so the game never uses an object it did not get.

- (2026-11-30) p3-p11, one cause each: `XGSetSurfaceHeader`; a silent DirectSound (the
  game's start-up needs sound); LookAt's matrix pointer; `XGetDevices`/`XGetDeviceChanges`
  as the Xbox counts changes; 16-byte aligned curve tables; `eACTID_NOTINDEXED` as -1.
- (2026-11-30) **p11 runs**: start-up passes every step, the game loop runs and draws
  (into stubs) until the window is closed, no crash, no stall. The window shows only the
  clear colours.

- (2026-11-30) **p12, drawing wired up** (untested): the game's Direct3D calls go to the
  Xbox's own D3D library (decomp, `-mrtd`). Its register accesses are hooked
  (`src/XDK/nv2a_bridge.cpp`); a PUT write runs the push buffer through the recomp's decoder
  and OpenGL renderer (`nv2a_pb_run`) into fb_present's window. Xbox RAM: a 64 MB arena at
  0x80000000, registers at 0xFD000000 (large-address-aware: 64-bit Windows only). A thread
  calls the library's VBlank at 59.94 Hz. The renderer's own output goes into
  `jsrf_port.log`. Build fails on lld's stdcall-to-cdecl fix-ups (one was found: a `-mrtd`
  file calling the renderer's C functions).

- (2026-12-01) p13–p33: the game runs through the title, menus and into play with the Xbox D3D
  library writing NV2A push buffers for the recomp's renderer (the interim path). Fixed on the way:
  the AV pack answer, privileged instructions, physical page 0, `-fno-auto-import` (MS inline asm and
  .refptr), Progress vtable views (two destructor slots), header dependencies in the build, and
  several of the image's adjacent-data layouts the code relies on (D3D__RenderState with its
  deferred tail, MMatrix/MMath export blocks, g_inputs[4]); CRI's priority lock kept per thread.
- **Decided (2026-12-01): the end goal is the game calling the renderer natively, with no middle
  man** (no NV2A push buffers written and decoded). The NV2A path stays only until the game side
  runs cleanly; then Direct3D (Xbox) is implemented on the renderer's backends directly.

- (2026-12-01) p34–p44: white effect textures (the shared effect records are the image's 137,
  not 25: the overflow wrote record pointers into the effect file state). Sound through the
  recomp's host DirectSound mixer (`apu/dsound_host.c`) and SDL's audio device. No music: a
  kernel wait never saw the Direct3D library clear the vertical blank event by writing its
  word, so CRI's server, paced by it, spun and its error check took the waiting decoder for a
  stuck one (p42: a wait follows the KEVENT's word). The sewers' echo: the recomp's I3DL2
  reverb, moved into `apu/i3dl2_reverb.c` and shared (p44). `jsrf_port.ini`: scale, full
  screen, volume. Confirmed on Windows: title, menus, play, controls, music, effects, echo.
- (2026-12-01) Pushed as the `port` branch, with a README marking it experimental. Jet2 is no
  longer in the repository (it includes Microsoft's libraries as decompiled): the build
  fetches it at `port/JET2_COMMIT` and applies `port/jet2.patch` (`port/tools/jet2.sh`).

- (2026-12-01) p45–p55: **native drawing, by steps, checked at every draw** (`host/d3d_native.c`).
  The library's draw, clear and swap entries hand the game's Direct3D state to the port and
  push a NO_OPERATION tag; the executor compares what it decoded with it.
  - Shadow check (p45–p51): render target, clip and scissors, raster state, fog, the pixel
    shader or fixed-function combiners, the four texture stages, the vertex program (packed
    by `nv2a_vsh_pack_program`), constants c[96..191], vertex arrays, fog mode, and the
    fixed-function matrices, texgen and lights (`port_d3d_ff` in `lazy.cpp`). All match over
    200,000 draws; a singular model-view's inverse is undefined in the library and not compared.
  - p52: draws use Direct3D's state; p53: clears too; p55: textures decode from the renderer's
    own description (`nv2a_exec_decode_gl_texture`), and flips are compared (not yet used).
    `RECOMP_D3D_NATIVE_DRAW=0` goes back to the decoded state, `RECOMP_D3D_NATIVE=0` turns it
    all off.
  - Still the executor's: vertex data and constants (streamed to the GPU), fences, the flip's
    pacing, and its own picture adjustments (widescreen, HUD, sun, see-through).
- (2026-12-01) p56–p66: flips show Swap's frame (p56). The reserved vertex constants checked
  (p57). Primitive, count, indices and vertex data checked (p59: the data never changed between
  the call and the executor's draw). p60: DrawVertices/DrawIndexedVertices leave their indices
  with the native path (a ring of its own) and push one NO_OPERATION (0x7C) in place of
  BEGIN_END and the indices. p61–p66: the vertex constants kept natively as a log of the
  library's writes (SetVertexShaderConstant, ShadowVertexShaderState, the fixed-function table,
  CommonSetViewport's c[58]/c[59], the passthrough c[0]/c[1]), applied in order to an image with
  a generation per register (`NvGlVsState.const_changed`); draws use it (p63). Every compared
  field matches over 200,000 draws.
- (2026-12-01) p58: CRI's error check set and cleared a recovered stream's error with the game's
  thread free to read it in between (damaged disc screen); kept local now. The port builds the
  renderer with `RECOMP_NO_SUN`: the game's own sun, no redesign, no lens flare of ours.
- What still goes through the push buffer and the executor: the order of everything (tags), the
  vertex arrays' setup (equal to Direct3D's), the library's own draws (the swap's copy, Begin/End
  and UP draws), fences, and the executor's picture adjustments (widescreen, HUD, see-through).
- (2026-12-01) p54: a cubic curve's point at t = 0 is the curve descriptor read as floats
  (matching code). On the Xbox that is the origin; in a 32-bit Windows process an address above
  1 GB is not, and in some runs the can thrown to the counter showed for a frame by the trick
  counter. Now the origin. **Watching**: no repeat in several runs, not yet called fixed.
- (2026-12-02) The renderer the port uses today: the recomp's OpenGL backend (3.3 core,
  `#version 330 core`); `build_port.sh` does not build the Vulkan backend. `nv2a_rb.h` is
  OpenGL-shaped and the recomp's Vulkan backend sits on `glvk` (OpenGL calls on Vulkan), so
  under the clean-port rule neither is carried over as it is.
- (2026-12-02) p67: step 1, the executor's GPU vertex path takes the draw's arrays, program and
  inputs from Direct3D at the 0x7C tag (need and kind matched the decoder at every draw). p68:
  `CAlertableThread::Suspend` made cooperative (a `SuspendThread` landing inside the heap hung
  the start-up). p69: the attributes' current values (SetVertexData*, the texture coordinate
  stomp) logged with the constants; inputs 3 and 4 still differ at some draws, source unknown.
- (2026-12-02) p71: **cleanup**. The checks of the parts proven equal (observers, comparison
  tables, reports, per-feature switches, the p65/p70 diagnostics, `port_d3d_reserved`) are gone;
  only `RECOMP_D3D_NATIVE=0` remains. `host/d3d_native.c` split by job:
  - `d3d_state.c`: render target, raster state, textures, combiners (`NvGlState`);
  - `d3d_vertex.c`: program cache, vertex arrays, fog, fixed function;
  - `d3d_constants.c`: the constant and attribute log and its image;
  - `d3d_native.c`: the per-draw ring, the library's entry points and the executor's hooks;
  - `d3d_native.h`: what they share.
- (2026-12-02) p73: **stage 3 step 1, the native draw path** (`host/d3d_draw.c`). A vertex buffer
  draw at the 0x7C tag goes from Direct3D's description straight to the renderer: the state, the
  program or fixed-function pipeline, the constants and attribute values, the arrays copied as
  stored (`nv2a_gl_map_native`), `nv2a_gl_draw_raw`. The executor keeps the order and its counts,
  and draws what the native path cannot take (passthrough, programs writing constants,
  SetModelView, unusual formats, points and lines). New from the library: the shader stage
  program and bump environment as sent, and SetVertexShader's default colours for fixed function
  (the p69 difference in inputs 3 and 4). Without the executor's picture adjustments for now
  (widescreen, HUD scale, menu depth); the see-through fix is the renderer's and still applies.
  Confirmed on Windows: the game looks right; 97% of the draws at the tag drawn natively. Known,
  low priority: the graffiti menu's three icons broken (seen before p73 too; the menu depth fix).
- (2026-12-02) p74: the passthrough program's draws (XYZRHW: HUD, 2D) natively too: the program
  CommonSetPassthroughProgram loads, drawn flat with the title's depth. Draws with no triangle
  (points, lines) are counted and not drawn, as the executor did.
  Confirmed: looks the same as p73; at the tag 683,380 of 687,474 drawn natively.
- (2026-12-02) p75: UP draws (DrawVerticesUP, DrawIndexedVerticesUP) natively: the vertices
  copied at the call into a ring of the port's (an indexed draw's in index order), the 0x7C tag
  in place of BEGIN_END and the inline array. The draw tag is cleared after a native draw, so a
  later draw the executor decodes (the swap's copy, Begin/End) no longer takes its state.
- (2026-12-03) p76-p87 reverted: p88 is p75's code again. They chased 99th Street's sign, drawn
  over the walls in front of it from far away since p73 (right with RECOMP_D3D_NATIVE=0 and with
  RECOMP_GL_WDEPTH=0, which brings back the distant flicker; Jet2PC draws it right and flickers).
  What was learnt, for when it is taken up again (the commits stay in the history):
  - the sign is a vertex program draw; the executor draws it flat (title's z, screen space) only
    by accident: its `nv2a_vsh_is_passthrough` answer is cached by decode generation and asked
    before the new program's decode, so the draw after a passthrough draw inherits it;
  - the renderer's depth bands (title's z out to w 128, 1/w beyond) assume w means the same
    distance for every draw; JSRF's projections scale z and w with the field of view (w per eye
    unit 0.62 in play, 0.77 elsewhere, 0.0077 with a near plane at 653 in the menus);
  - p85 (w divided by that scale) kept the flicker away, did not fix the sign and broke other
    things; p87 (w in near-plane units) was not tested.
- (2026-12-03) p89: rcpss and rsqrtss give the Pentium III's results (port/include/port_p3.h,
  port/src/P3Estimates.cpp, with the recomp's tables from jsrf_recomp/src/sse_p3.h). The game's
  code ran the host's instructions, whose low bits differ on AMD CPUs (the recomp's v125 problem):
  normalising, colour / 255, collision planes, shadow volumes, the 2D projections, LookAt and
  InverseMatrix. Jet2's 18 inline-asm sites call an asm helper that keeps every register
  (P3_RCPSS / P3_RSQRTSS); the matrix stack calls the C forms. The helpers were checked against
  the tables over all 2^32 inputs; the exe has no rcpss or rsqrtss left.
  Tested: no visible change.
- (2026-12-03) p90: the Skyscraper District's light pillars no longer hide the chain-link floor
  (the recomp's v237/v239). In the map's passes (`CStage::DrawListDefault`, marked through
  `port_native_map_pass`) an additive layer (destination ONE, source not ZERO) does not write
  depth; `d3dn_state` applies it, so native and executor draws both get it.
  `RECOMP_GL_ADDITIVE_DEPTH=1` keeps the game's writes.
  Confirmed fixed. Also seen: Jazz's skin drawn over other geometry, like the sign; both right
  with `RECOMP_GL_WDEPTH=0`, which brings back the distant flicker.
- (2026-12-03) p91: depth as the console stores it, the title's own 24-bit z, for every draw
  (`RECOMP_GL_WDEPTH=0` and `RECOMP_GL_FRAGDEPTH=1` by default in `main.cpp`; the native path's
  `zdirect_off` 0). The reversed 1/w depth compared w across draws whose projections scale it
  differently. The distant flicker it cured is taken to come from the mix of depth sources: 3D
  draws took GL's z, worked back from the title's screen z through clip space (a few steps
  off), while flat layers took the title's own, so coplanar layers fought. Now every draw takes
  the title's z; a fragment of a triangle with a vertex behind the eye falls back to GL's.
  Tested: the sign right, the flicker still there, so the mix of depth sources was not it.
- (2026-12-03) p92: the depth bias's slope term per pixel of the console's picture (renderer,
  `nv2a_render.c`). The game's decals and shadows use Direct3D's ZBIAS (slope scale 0.25 per
  unit, from MGameGL's state 0x82); the slope was measured across GL's pixels, three times
  smaller at x3, so the bias kept a third of its slope term and fought most on slanted, distant
  surfaces. The factor is multiplied by `RECOMP_GL_SCALE` (the shader's and GL's own offset).
  Tested: still flickers (the fix stays: it is right at any scale).
- (2026-12-03) p93: **reversed title depth** (`RECOMP_GL_WDEPTH=2`, the port's default; renderer,
  `nv2a_render.c`). The idea comes from JSRF-PC's notes (github.com/spriteice/JSRF-PC, GPL; read
  for the approach, no code taken), which doesn't flicker: the title layers decals and menus a
  step or two of the 24-bit range apart near the far end, where z/zmax in floats (and the trip
  through GL's -1..1) is coarsest, and the fixed-function composite has the 0..zmax scale folded
  in, so z before the divide is billions with float steps in the hundreds. So:
  - depth is zmax - z, the title's own z counted down from the far end, into the float buffer
    with the 1/w mode's flipped comparisons and clear: the console's order for every draw (no w
    compared across projections), small numbers where the layers are;
  - for a vertex program, zmax - z from z less a base near the far end (exact subtraction);
  - for an unskinned fixed-function draw, from a row worked out in double once a draw,
    ((zmax - c[59].z) * row w - row z), so the shader sums small numbers (`u_ffrev`);
  - the depth bias applied to it in the shader; a fragment of a triangle reaching behind the
    eye falls back to GL's depth.
  Tested: the distant flicker gone, but close surfaces near the screen's edges flickered in and
  out: the depth came from a screen-linear varying, wrong on triangles GL clips (a vertex behind
  the eye or far off the screen), and those fell back to GL's coarser depth.
- (2026-12-03) p94: the reversed depth goes into GL's own position (`ndc.z`, the vertex shaders),
  so GL interpolates it, clipped triangles included; the fragment shader only adds the depth
  bias (`gl_FragCoord.z` less the bias, in the 0..1 range). With `ARB_clip_control` the clip
  range is 0..w (`RbFixed.clip01`, `RbCaps.clip01` in the backend interface), so the value is
  not squeezed through -1..1; without it, it is (less precise, logged by the cache salt).
  Tested: Shibuya Terminal's buildings missing behind the title, the sky in their place.
- (2026-12-03) p95: in the reversed mode every vertex goes to GL in true clip coordinates
  (`ndc * w, w`). The renderer gives a vertex in front of the eye as (ndc, 1) and one behind as
  (ndc * w, w): the same point, but along a triangle reaching behind the eye (the sky dome) GL's
  interpolated depth between the two forms is wrong, and since p94 depth is GL's. The other
  varyings are screen-linear (noperspective), so the form doesn't change them.
  Tested: still most of the scene missing (buildings, characters), as in p94: taking GL's own
  depth with the reversed range was what broke it, not the vertex form (cause not found).
- (2026-12-03) p96: p94's GL depth and the 0..w clip range withdrawn (`clip01` out of the backend
  interface again); back to p93's depth worked out by the shaders, interpolated properly instead:
  the vertex shaders pass (zmax - z) * w and w as perspective-interpolated varyings in true clip
  coordinates (p95's form), and the fragment shader takes their ratio, which is zmax - z at the
  pixel on clipped triangles too (p93's screen-linear varying was not). The depth bias in the
  title's units on top, as in p93; no fallback to GL's depth.
  Tested: the scene drawn, but every texture flickering in and out.
- (2026-12-03) p97: the reversed depth rounded to whole steps of the 24-bit range after the bias,
  as the console stores it. The game draws a surface again for further texture passes (EQUAL or
  LEQUAL); another shader's value comes out a hair apart in float, and at full precision the
  test fails at random. p93 hid it by chance: its round trip through `u_zfr` (about 16,777)
  dropped the low bits.

## Next

1. Stage 3 proper, no push buffers, in this order:
   1. a native draw path (map_native from Direct3D's vertex layout, draw_raw with Direct3D's
      state) run at the 0x7C tag in place of the executor's;
   2. Begin/End, UP draws, the swap's copy and the attributes' current values native;
   3. a command queue of the port's own to the renderer's thread, fences from it, and the push
      buffer no longer written;
   4. the executor's picture adjustments (widescreen, HUD, see-through) moved to the native path.
   - Under the clean-port rule: design the port's renderer interface first (Direct3D-shaped),
     put the OpenGL backend under it, then a native Vulkan backend under the same interface.
2. Longer play-testing for game-side bugs (freezes, crashes, saves).
3. Linux (i386) and the Steam Deck; then the launcher building and running the port.
4. Stage 2 leftovers: the `X*` section/launch functions still stubbed.
