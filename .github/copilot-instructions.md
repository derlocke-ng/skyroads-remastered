# Copilot Instructions — SkyRoads Remastered

## Project Overview

The project is a native **C11 + SDL3** reimplementation of **SkyRoads** (BlueMoon
Software, DOS 1993) in `native/`, source-port style: original data files, game logic
reconstructed from `SKYROADS.EXE` (16-bit real-mode MZ, DIET-packed; unpack with deark,
see `native/re/NOTES.md`). Rules: faithful first,
deterministic integer simulation, 8-bit paletted framebuffer, SDL only in `main.c`. See
`native/README.md`. The Three.js prototype is frozen in `legacy-web/`. `tools/` (Python)
remains the reference decoder implementation; `native/tools/verify_extract.py` checks the
C decoders against it.

## Reference documents

| Document | Purpose |
| --- | --- |
| `native/re/NOTES.md` | Current truth: RE findings, corrections to older docs, what to look for in the EXE next. **Wins on any conflict.** |
| `AUDIT.md` | File-format audit of every data file (byte layouts correct; tile bit layout in §4 is wrong, see NOTES). |
| ModdingWiki `SkyRoads`, `SkyRoads compression`, `SkyRoads Image Format`, `SkyRoads level format` | External format references (credit Tahg, Malvineous, Wolfy, KeenRush). |

## Original game specs

- 320×200: VGA mode 13h (256 colours, 6-bit DAC) or EGA mode 0Dh (16 colours, the
  CMAP dither pairs). Layout: world backdrop 320×138 at y=0, road view over it,
  dashboard 320×71 at y=129.
- **36 Hz game tick** (PIT at 180 Hz, frame counter on 2 of 10 interrupts), one
  physics step per tick with catch-up.
- Road: 7 tiles wide, up to 237 rows; 31 roads in `ROADS.LZS` (0 = demo, then 10
  worlds × 3 roads).
- Inputs: Left/Right strafe, Up accelerate, Down brake, Space jump.

## File formats (summary)

| File | Format |
| --- | --- |
| `*.LZS` images | `CMAP` (u8 n, n×RGB 6-bit, n×2 bytes EGA dither pair) + `PICT` (u16 0, u16 h, u16 w, LZSS). Several records per file; INTRO has palette-only CMAPs for cycling. |
| LZSS | 3-byte header (count bits, short-dist bits, long-dist extra bits), **MSB-first** bit stream: `0` short ref, `10` long ref, `11` literal. |
| `ROADS.LZS` | Table of (u16 offset, u16 decompressed size); per level u16 gravity (display = (raw−3)×100), u16 fuel, u16 oxygen, 72×RGB palette, LZSS tile words. |
| Tile word | bits 0–3 floor colour (0 = gap), 4–7 top colour override, **bit 8 tunnel, bit 9 half block, bit 10 full block**, 11–15 unused. |
| Level palette | 1 black; 2–16 floor top; 17–31 front; 32–46 right; 47–61 left; 62–66 top block top/front/right/left/inside; 67–72 pipe. Special floors: 2 sticky, 8 slippery, 9 supplies, 10 boost, 12 burning. |
| `*_DISP.DAT`, `SPEED.DAT` | u16 offsets (count by self-consistency: 10/10/34) then per state u16 VGA offset, u8 w, u8 h, mask 0/1/2. |
| `CARS.LZS` | 24×2310 sheet = 77 column-major frames of 30×24. |
| `TREKDAT.LZS` | 8 phases, each with expanded size, decoded size and LZSS data. 52 entries, 6 groups, 1,040 lists per phase. |
| `SFX.SND` | 12-byte offset table, 5 effects with a DSP time constant followed by unsigned PCM. `INTRO.SND` raw PCM. |
| `MUZAX.LZS` | 10 compressed tracks, 16-byte instruments and 180 Hz commands. |
| `DEMO.REC` | One input byte per 1/40 row of the demo road, index `z / 0x666`: bits 0–1 thrust+1, 2–3 lateral+1, 4 jump (idle = 0x05). |
| `SKYROADS.CFG` | 66 bytes with checksum, settings and 30 road completion counts. |
| `LOGO.PCX` | PCX v5, 8 bpp, RLE, 256-colour palette. |

## Engine layout

See [the native guide](../native/README.md) for the module map and test
commands. The palette starts at 0 for roads, 72 for cars, 92 for the
dashboard and 142 for the world. The UI temporarily reserves 248–255.
The C renderer uses the original TREKDAT spans.

## Coding rules

- C11, `-Wall -Wextra -Wshadow` clean, `.clang-format` (LLVM, 4 spaces, 110 cols).
- No floats and no pointers in simulation state (`sr_ship`, `sr_game`); keep the
  original's integer widths and signedness (u16 x/y, i32 speed/z, truncating
  division). The renderer may use doubles until TREKDAT replaces it.
- `native/tests/run_traces.sh` must stay green: the demo replay is the physics test.
- No gameplay behaviour without a traced source in `SKYROADS.EXE`, documented in
  `native/re/NOTES.md` with the address. Guesses stay in the viewer, clearly labelled.
- Decoders must stay byte-identical to `tools/skyroads_extractor.py`
  (`native/tools/regress.sh`). If the Python is wrong, fix both and note it.
- Game data (`skyroads-dos/`, `extracted/`, `native/re/out/`, `native/re/gt/`) is never
  committed.

## Build / run

```sh
cmake -S native -B native/build -G Ninja && cmake --build native/build
native/build/skyroads skyroads-dos/            # title screen, --help for options
native/tools/regress.sh                        # decoder checks + render all levels
```
