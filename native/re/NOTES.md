# Reverse-engineering notes — SKYROADS.EXE

`skyroads-dos/SKYROADS.EXE`: 18,035-byte MZ executable, 16-bit real mode,
one relocation, no packer, no overlay. Entry CS:IP 0000:0000, SS:SP
118A:0800. Requires a 286 (string at 0x3F30). All game data is external
(`*.LZS`, `*.SND`, `*.DAT`, `SKYROADS.CFG`, `DEMO.REC`).

Decompiler output lives in `native/re/out/` (git-ignored: derived from the
copyrighted binary). Scripts to regenerate it are in `native/re/ghidra/`.

## Reproducing the decompilation

Ghidra loads MZ executables natively (language `x86:LE:16:Real Mode`). On
Fedora Atomic: `flatpak install flathub org.ghidra_sre.Ghidra`.

```sh
$GHIDRA/support/analyzeHeadless /tmp/ghproj skyroads \
    -import skyroads-dos/SKYROADS.EXE -scriptPath native/re/ghidra \
    -postScript ExportDecomp.java native/re/out/skyroads
```

Produces `skyroads.c` (all functions, decompiled), `skyroads.calls` (call
graph) and `skyroads.strings` (strings with referencing functions).

Things to find first (in order of what the engine needs):

1. **Main loop and tick source** — retrace wait (`in al, 3DAh` / bit 3) or
   a PIT reprogram (`out 43h`). Decides `SR_TICK_HZ` (70 Hz assumed).
2. **VGA palette layout** — where each CMAP is written (`out 3C8h/3C9h`):
   base DAC index of the level palette (72), the WORLDn backdrop (114),
   the dashboard (50) and the ship sheet (20). They sum to exactly 256.
3. **Ship physics** — speed table (`SPEED.DAT` has 34 needle states so the
   speed is probably quantised to 34 steps or less), acceleration, lateral
   step, jump impulse and the gravity formula from the level's raw value.
4. **Fuel/oxygen drain** — fuel "squares of forward travel", oxygen
   "roughly seconds"; Mystery R3 ships with oxygen = 2.
5. **Tile effects** — sticky / slippery / supplies / boost / burning, keyed
   on bottom-colour index (3, 9, 10, 11, 13).
6. **Collision** — ship box vs. full / half blocks, tunnels, falling off.
7. **TREKDAT.LZS** — how the 312 draw lists (52 depths × 6 faces) are
   selected and stamped; this is what makes the renderer pixel-exact.
8. **DEMO.REC** bit assignment (0x05 = most common state).
9. `CARS.LZS` frame selection (77 frames of 24×30) and sprite position.
10. `MUZAX.LZS` player (OPL2 register stream) and `SFX.SND` triggers.

## Function map

| Address | Role | Notes |
| --- | --- | --- |
| — | — | nothing traced yet |

## Corrections to earlier documents

- **Tile word layout** (`AUDIT.md` §4, `tools/skyroads_extractor.py`,
  `extracted/levels/*.json`, the Three.js prototype): bits 8–11 are *not* a
  0–5 "height level". The layout is the ModdingWiki one — **bit 8 tunnel,
  bit 9 half-height top block, bit 10 full-height top block**, bits 11–15
  unused. Verified on all 4,655 tiles of the shipped file: bits 12–15 are
  never set, bits 8–10 only appear in the combinations 1, 2, 3, 4, 5
  (never 6 = half+full), and 3 / 5 are the wiki's "flat-topped pipes".
  The prototype's level maps and "height" rendering are therefore wrong.
- **CMAP "unkData"** (2 bytes per entry, values 0–15): almost certainly the
  **EGA colour pair** used to dither each VGA colour on EGA cards
  (`DASHBRD` runs 0/0, 1/1, 2/2 …; the menu highlight 15/15; the intro text
  overlays alternate 15/1, 3/1 …). Not needed for VGA output.
- `DASHBRD.LZS` references pixel index **50** although its CMAP has only 50
  entries (0–49): one dashboard colour comes from outside its own palette.
  Which DAC entry that is depends on the palette layout (item 2 above).
- `CARS.LZS` is a 24×2310 sheet = **77 frames of 24×30**, not "~96 frames".
- `FUL_DISP.DAT` / `OXY_DISP.DAT` / `SPEED.DAT`: the state count is not in
  the file; the offset table length is the only N for which the states tile
  the file exactly (10 / 10 / 34). Offsets are relative to the end of the
  table. Mask values are 0 / 1 / 2.
- `TREKDAT.LZS`: 4-byte header (u16 decompressed size 24,716; u16 18,072 —
  possibly the offset of a second table inside the decompressed data), then
  a normal LZSS stream.
