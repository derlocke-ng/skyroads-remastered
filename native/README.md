# native/ — the engine

C11 + SDL3. Reads the original game data (`skyroads-dos/*.LZS`, `*.DAT`,
`*.SND`, `LOGO.PCX`) directly; ships no assets.

## Status: milestone 1 — level viewer from the original files

Decodes every shipped data file (LZSS, CMAP/PICT images, `ROADS.LZS`,
`LOGO.PCX`, the three gauge `.DAT` tables, `TREKDAT.LZS`) byte-identically to
the Python reference extractor, and draws any of the 31 roads over its world
backdrop with the dashboard and gauges, from a free camera. The road
projection is a mathematical stand-in; the original stamps pre-projected
polygons from `TREKDAT.LZS`, which is still to be decoded (see `re/NOTES.md`).
No ship, no physics yet.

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
```

| Key | Action |
| --- | --- |
| Up / Down, W / S | Move the camera along the road |
| Left / Right, A / D | Strafe |
| Q / E (R / F) | Camera up / down |
| Shift | Fast |
| PgDn / PgUp, N / P | Next / previous road |
| Home | Back to the start of the road |
| 1 / 2 / 3 | Toggle backdrop / road / dashboard |
| I | Integer scaling |
| F11 / F12 / Esc | Fullscreen / screenshot (BMP) / quit |

The window shows the 320×200 frame at 4:3 like a VGA monitor would.

## Regression tests

```sh
native/tools/regress.sh                 # after cmake --build native/build
```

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
| `src/render.c` | 8-bit paletted 320×200 framebuffer, blits, convex polygon fill, gauge stamping, the stand-in road projection, full play screen |
| `src/game.c` | Simulation state and fixed 70 Hz tick (free camera only so far) |
| `src/main.c` | SDL3 window, timing, key handling, screenshots — the only file that includes SDL |
| `tools/dumplevel.c` | Headless renderer (PPM + palette-index PGM) and top-down maps |
| `tools/lzsinfo.c` | Inventory of all data files, record dumps, gauge tables, tile hex dumps |
| `tools/verify_extract.py`, `tools/regress.sh` | Decoder check against the Python extractor; render all levels |
| `tools/groundtruth/` | DOSBox-X rig for exact screenshots of the real game |
| `re/` | Ghidra scripts and reverse-engineering notes |

## Design rules (read before adding code)

1. **Faithful first.** No gameplay behaviour goes in until it is traced in
   `SKYROADS.EXE` (Ghidra) and documented in `re/NOTES.md`. Enhancements come
   after the demo road replays `DEMO.REC` tick-exactly, and always behind an
   option.
2. **Deterministic simulation.** Game state lives in plain structs, integer /
   16.16 fixed-point only, fixed tick, no floats, no pointers inside state. This
   is what makes rewind, save-anywhere, ghosts and lockstep multiplayer one
   mechanism. (The stand-in renderer uses doubles; it is not state and will be
   replaced by the TREKDAT tables.)
3. **8-bit paletted framebuffer.** All drawing is palette indices; colour is
   applied once per frame. Palette tricks (intro cycling, fades) stay exact.
4. **Platform code only in `main.c`.** Everything else is pure C with no SDL
   dependency so it can be unit-tested and compiled with Emscripten.
