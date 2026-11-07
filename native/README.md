# native/ — the engine

C11 + SDL3. Reads the original game data (`skyroads-dos/*.LZS`, `*.DAT`,
`*.SND`, `LOGO.PCX`) directly; ships no assets.

## Status: milestone 3 in progress — ship physics ported, demo replays to the finish

Decodes every shipped data file (LZSS, CMAP/PICT images, `ROADS.LZS`,
`LOGO.PCX`, the three gauge `.DAT` tables, `TREKDAT.LZS`) byte-identically to
the Python reference extractor, and draws any of the 31 roads over its world
backdrop with the dashboard and gauges. The **ship simulation is ported from
the (DIET-unpacked) `SKYROADS.EXE`** — 36 Hz tick, tile lookup, block/pipe
collision, the move resolver, bounce, edge slip, tile effects, fuel/oxygen,
the Jump-O-Master — and the developers' own `DEMO.REC` replays through it to
the finish pipe (`tests/`). The road projection is still a mathematical
stand-in; the original stamps pre-projected polygons from `TREKDAT.LZS`, which
is next (see `re/NOTES.md`). Ship sprite frames, sound and menus are not done.

## Build

Inside the devcontainer (or any Linux/Windows box with CMake ≥ 3.21 and a C compiler):

```sh
cmake -S native -B native/build -G Ninja
cmake --build native/build
```

The first configure clones and builds SDL 3 **statically**, so the resulting
`native/build/skyroads` runs on a host that has nothing installed (X11/Wayland/GL
are dlopen'd at runtime). Pass `-DSKYROADS_SYSTEM_SDL=ON` to link an installed
SDL3 instead.

Without CMake (e.g. a bare `zig cc` / `cc`), the headless tools need only the
core sources:

```sh
cc -std=c11 -Inative/src native/src/{common,lzs,pcx,roads,gauge,assets,render,game}.c \
   native/tools/lzsinfo.c -lm -o lzsinfo
```

## Run

```sh
native/build/skyroads skyroads-dos/                  # Red Heat R1
native/build/skyroads skyroads-dos/ --level 0        # demo road
native/build/skyroads skyroads-dos/ --list           # level table
native/build/skyroads skyroads-dos/ --image GOMENU.LZS       # a menu screen, own palette
native/build/skyroads skyroads-dos/ --image INTRO.LZS:2      # record 2 of a multi-image file
native/build/skyroads skyroads-dos/ --image LOGO.PCX
native/build/skyroads skyroads-dos/ --level 5 --cam 3.5,1,20 --frames 2 --shot out.bmp
native/build/skyroads skyroads-dos/ --level 1 --play     # drive Red Heat R1
native/build/skyroads skyroads-dos/ --demo               # watch DEMO.REC
```

| Key | Action |
| --- | --- |
| Up / Down | Play: accelerate / brake (original keys). Free camera: move along the road |
| Left / Right | Play: steer. Free camera: strafe |
| Space | Jump |
| F2 | Toggle play mode / free camera |
| F3 | Replay the demo |
| Q / E (R / F) | Free camera up / down |
| Shift | Fast camera |
| PgDn / PgUp, N / P | Next / previous road |
| Home | Restart the road |
| 1 / 2 / 3 | Toggle backdrop / road / dashboard |
| I | Integer scaling |
| F11 / F12 / Esc | Fullscreen / screenshot (BMP) / quit |

The window shows the 320×200 frame at 4:3 like a VGA monitor would.

## Regression tests

```sh
native/tools/regress.sh                 # after cmake --build native/build
native/tests/run_traces.sh              # DEMO.REC replay + smoke runs vs tests/expected.txt
```

`tests/run_traces.sh` replays `DEMO.REC` (a per-position input recording that
ships with the game) through the ported physics: it must complete the demo
road in exactly 1,703 ticks with the recorded end state, and six thrust-only
smoke runs must end exactly as recorded.

1. `tools/verify_extract.py` runs `lzsinfo` on every image record of every
   `.LZS` file and on all 31 levels and compares the output byte for byte with
   `tools/skyroads_extractor.py` (61 checks).
2. `dumplevel` renders every road at its start position and a top-down map
   of each into `native/build/regress/` for eyeballing / diffing between runs.

Once the ground-truth rig (`tools/groundtruth/`) has real screenshots, the
renders are diffed against those instead; once the physics is ported,
`DEMO.REC` replays become the tick-exact test.

## Layout

| File | Role |
| --- | --- |
| `src/lzs.c` | LZSS bit-stream decoder, CMAP/PICT record scanner (port of `tools/skyroads_extractor.py`) |
| `src/roads.c` | `ROADS.LZS`: level table, header, 72-colour palette, tile words (corrected bit layout) |
| `src/pcx.c` | `LOGO.PCX` |
| `src/gauge.c` | `FUL_DISP` / `OXY_DISP` / `SPEED .DAT` needle sprites |
| `src/assets.c` | Loads the whole data directory once ("loading data files") |
| `src/sim.c` | **Ship simulation ported from the EXE**: tile lookup, pipe profiles, `blocked`, the move resolver, tick, Jump-O-Master, demo input decoding (addresses in comments) |
| `src/render.c` | 8-bit paletted 320×200 framebuffer, blits, convex polygon fill, gauge stamping, the stand-in road projection, full play screen |
| `src/game.c` | Game state: free camera / play / demo modes on the fixed 36 Hz tick, scene description |
| `src/main.c` | SDL3 window, timing, key handling, screenshots — the only file that includes SDL |
| `tools/dumplevel.c` | Headless renderer (PPM + palette-index PGM) and top-down maps |
| `tools/lzsinfo.c` | Inventory of all data files, record dumps, gauge tables, tile hex dumps |
| `tools/simtrace.c`, `tests/run_traces.sh` | Headless replay of `DEMO.REC` and thrust-only runs |
| `tools/verify_extract.py`, `tools/regress.sh` | Decoder check against the Python extractor; render all levels |
| `tools/groundtruth/` | DOSBox-X rig for exact screenshots of the real game |
| `re/` | `scan.py` static analysis (capstone), Ghidra export script, `NOTES.md` |

## Design rules (read before adding code)

1. **Faithful first.** No gameplay behaviour goes in until it is traced in
   `SKYROADS.EXE` and documented in `re/NOTES.md` with its address. Enhancements
   come after the renderer is pixel-exact against the real game, and always
   behind an option.
2. **Deterministic simulation.** Game state lives in plain structs, integer
   only with the original's widths (16-bit x/y, 32-bit speed/z), fixed 36 Hz
   tick, no floats, no pointers inside state. This is what makes rewind,
   save-anywhere, ghosts and lockstep multiplayer one mechanism. (The stand-in
   renderer uses doubles; it is not state and will be replaced by the TREKDAT
   tables.)
3. **8-bit paletted framebuffer.** All drawing is palette indices; colour is
   applied once per frame. Palette tricks (intro cycling, fades) stay exact.
4. **Platform code only in `main.c`.** Everything else is pure C with no SDL
   dependency so it can be unit-tested and compiled with Emscripten.
