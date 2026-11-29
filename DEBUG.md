# Jet Set Radio Future — debug and advanced settings

These settings aren't in `jsrf.ini` because most players never need them. To
use one, add it as a new line in `jsrf.ini` (`NAME=value`), or in the
launcher's **Settings → All settings**. Remove it again when you're done.

The launcher's hidden **Debug** tab (`DEBUG_MENU=1` in `launcher.ini`) has the
checks (generated code, `default.xbe`, the hard-disk cache), Play stopping
after 30 s with a dump (`RECOMP_WATCHDOG_SECS=30`), Sample a hang and Trace one
frame (they make `sample.flag` / `trace.flag` in the game folder), and the
whole log.

> [!WARNING]
> Most of these are for testing and finding problems. Some slow the game down
> or write very large logs. If something breaks, remove the line first.

Back to the main guide: [README.md](README.md#6-settings-jsrfini).

---

## Graphics

| Setting | What it does |
|---|---|
| `RECOMP_GL_CPU_VERTEX=1` | Process vertices on the CPU instead of the GPU, for comparing when something is drawn wrong. |
| `RECOMP_RENDERER=sw` | Use the software renderer instead of OpenGL. Very slow; for comparing when the GPU renderer draws something wrong. |
| `RECOMP_GL_WDEPTH=0` | Turn off the distance-precise depth buffer and go back to the console's 24-bit depth. On by default, it stops far-away textures and shadows from flickering. `RECOMP_GL_WDEPTH_NEAR` (default `128`) sets the distance up to which the game's own depth is kept. |
| `RECOMP_GL_EDGE=0` | Turn off the edge fix (full-screen layers pushed one pixel past the screen edges, so no line shows along the top and left). |
| `RECOMP_GL_ADDITIVE_DEPTH=1` | Let the map's glows and light beams write depth again, as the original does. Brings back the Skyscraper District bug where the chain-link floor disappears behind the light pillars. |
| `RECOMP_GL_MENU_DEPTH=0` | Turn off the menu depth fix (graffiti menu icons hidden behind their buttons). |
| `RECOMP_VK_PIPES_WAIT=0` | Vulkan: don't wait at the start for the pipelines ("Building Shaders"); they're made during play instead. OpenGL's is `RECOMP_GL_PREBUILD=0`, in `jsrf.ini`. |
| `RECOMP_GL_NO_WINDOW_CLIP=1` | Ignore the game's window clipping (used by split screen). |

## Widescreen

| Setting | What it does |
|---|---|
| `RECOMP_ASPECT=w:h` | A specific screen shape instead of `RECOMP_WIDESCREEN`, for example `16:10` or `21:9`. |
| `RECOMP_WS_HUD=0` | Keep the HUD in the middle (4:3 positions). |
| `RECOMP_WS_MENU_HOLD43=1` | Show the menus 4:3 again, with black bars. |
| `RECOMP_WS_MENU_MAP=0` | Turn off the widescreen menu layouts (pieces moved to the screen edges or stretched). |

## Map and objects

| Setting | What it does |
|---|---|
| `RECOMP_DRAW_AREAS=<number>` | Instead of `hops`: add the map areas within this distance of the camera. |
| `RECOMP_DRAW_AREAS_PASSES=11` | Which of the map's four draw passes get the extra areas (bit mask: `1`, `2`, `4`, `8`; default `11`). |

## Audio

| Setting | What it does |
|---|---|
| `RECOMP_APU_REVERB=0` | Turn off the echo effect in some areas. |
| `RECOMP_SND_MUTE=…` | Sounds never played, as `bank:sound,bank:sound`. The default, `52:35`, mutes the Chuo Street signs' electric buzz that is heard all over the map. `none` plays everything. |
| `RECOMP_AUDIO_DEBUG=1` | Audio debugging: logs every voice, the music and dialogue streams, timing and slow file reads, and records the last 30–60 s of sound to `apu_capture_0.wav` / `apu_capture_1.wav`. Very large log. |
| `RECOMP_SND_DIST=1` | Log 3D sound distances (which sounds play or are cut off, and why). |
| `RECOMP_VBLANK_ACK=executor` | Testing only: the old vblank handling, which loses vblanks (music and dialogue crackle). |

## CPU

| Setting | What it does |
|---|---|
| `RECOMP_KICK_SPIN_US=200` | How long the game's GPU wait spins before it sleeps, in microseconds (with `RECOMP_SLEEP_WAITS=all`, the Windows default). Higher is faster in busy areas and uses more CPU; `0` sleeps at once. |
| `RECOMP_GL_THREAD_SPIN=…` | How long the GL thread waits awake for more work before it sleeps, in microseconds. Default `3` on Windows, `50` on the Steam Deck (waking it up is slow under Proton). |

## Input

| Setting | What it does |
|---|---|
| `RECOMP_SDL_PADS=0` | Turn off support for PlayStation, Switch Pro and other non-Xbox controllers (they work on Windows by default, rumble included). |
| `RECOMP_PAD_LABELS=1` | Map Nintendo pads by the letters printed on them instead of by position (by default the bottom button is A on every pad). |

## Files

| Setting | What it does |
|---|---|
| `RECOMP_CACHE_DIR=…` | Where the Xbox hard-disk cache goes (default: `cache` in the game folder). |
| `RECOMP_CACHE_FROM_GAME=0` | Let the game copy its files into the cache as on a console, instead of reading them from `Media`. |
| `RECOMP_DEVICE_DIR=…` | Where the emulated disk's partition images go (default: a folder in the system's temporary folder). |
| `XBOX_KERNEL_LOG=1` | Write the kernel layer's log lines to `xbox_kernel.log` as well (by default they're in the normal log). |
| `RECOMP_SAVE_DIR=…` | Where the old `savegame` folder is looked for and tidied (default: in the game folder). Your save itself stays in `UDATA`. |

## Free camera

| Setting | What it does |
|---|---|
| `RECOMP_FREECAM=1` | Free camera, for looking around a level. F5 = on/off, WASD = move, Shift / Ctrl = up / down, mouse = look, wheel = speed (shown in the window title). The game gets no keyboard input while the camera flies. |
| `RECOMP_FREECAM_SPEED=2` | The free camera's start speed. |
| `RECOMP_FREECAM_SENS=0.003` | The free camera's mouse sensitivity. |

## Logs for finding problems

All of these need `RECOMP_LOG=stderr.txt`. Put a `;` in front of
`RECOMP_QUIET=1` while using them.

| Setting | What it does |
|---|---|
| `RECOMP_MENU_LOG=1` | Press **F9** to log the next 1500 draws: what each one is, where it is on screen, its depth and blend state, and which game functions drew it. Used to make the menus widescreen. |
| `RECOMP_SUN=0` | The game's own sun (glow sprite, never hidden) instead of v315d's new sun, which is hidden by anything solid in front of it. `RECOMP_SUN_AT=<units>` sets how far back the new sun is put (default: 0.9 of the sky's distance). |
| `RECOMP_LENS_FLARE=0` | No lens flare from the new sun (v316). `RECOMP_LENS_FLARE_STRENGTH=<n>` scales it (default `2`, v316b). |
| `RECOMP_SUN_DEBUG=1` | The sun diagnostic (v315b/c): marks where the stage's light direction meets the sky and on the game's own sun (magenta), the direction at the top right, `[SUN]` lines in the log. |
| `RECOMP_GL_DRAWLOG=1` | Only the F9 draw list, without the call chains. `RECOMP_GL_DRAWLOG_N` sets how many draws (default `1500`). |
| `RECOMP_DRAW_WHO=1` | Only the call chains of every new draw (F9 marks a point in the log). |
| `RECOMP_WS_LOG=1` | Log widescreen decisions: which full-width layers are kept full width and which are squeezed. |
| `RECOMP_WS_MENU_DEBUG=1` | Log each menu piece the widescreen layouts move, with its call site. |
