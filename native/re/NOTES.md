# Reverse-engineering notes — SKYROADS.EXE

The shipped `SKYROADS.EXE` (18,035 bytes) is **DIET-compressed** (v1.02–1.20
stub: `dlz` header at 0x37, self-relocating decompressor at the entry point) —
contrary to `AUDIT.md` §15. Unpack it first; everything below refers to the
unpacked image:

```sh
deark -m diet -od native/re -o SKYROADS_UNPACKED skyroads-dos/SKYROADS.EXE
mv native/re/SKYROADS_UNPACKED.000.exe native/re/SKYROADS_UNPACKED.EXE   # git-ignored
```

Unpacked: 30,588 bytes, MZ header 512 bytes, image 30,076 bytes, entry
`0000:61F3`, 3 relocations (all to segment 0). Compiled C (every function has
an `enter n,0` prologue, 16-bit, unoptimised), one code segment at CS=0 and the
data segment at **DS = CS + 0x676**, so data offset *d* is image offset
*d* + 0x6760. The code ends at 0x6766; strings start at DS:0007.

## Static scan

`native/re/scan.py` (needs the `capstone` module) writes `native/re/out/`
(git-ignored): `skyroads.asm` (linear disassembly with function headers and
string annotations), `skyroads.funcs` (table of the 181 functions with
callers/callees, `int` services, I/O ports and referenced strings) and
`skyroads.strings`.

## Function map

| Address | Role | Notes |
| --- | --- | --- |
| `0000` | Set video mode | `[0x3C]` VGA flag: mode **13h** if set, else mode **0Dh** (EGA 320×200×16); fetches font pointers (int 10h/1130h) |
| `01B8` | **main** | detect VGA (603B) / EGA (6027), hook timer (3ACC), load config (5737), music (57C4), gauges+demo (5508), TREKDAT (00BB), intro (4591), main menu (4E52), go menu (5180), world (5387), roads (5614), cars/dash/sfx (5567), play (2B3D) |
| `04C0` | **Tile lookup** `tile(z, x)` | `ci = x/128 − 95`, 0 if `ci ≥ 322`; `row = z >> 16`; `col = ci / 46`; word at `road[row*7 + col]` (buffer DS:162C, 7000 bytes, zero-filled) |
| `0533` | Finish test | in a pipe (`0x100/0x300/0x500`) and `(y − 0x2200)/128 < (outer[v] + inner[v]) / 2` |
| `074C` | **Input** | switch on `[0x95F6]`: 0 keyboard, 1 mouse (int 33h), 2 joystick (port 201h), 3 **demo**: `byte = DEMO.REC[z / 0x666]`, thrust = (b & 3) − 1, lateral = ((b >> 2) & 3) − 1, jump = b >> 4 & 1. Writes `[0x95F4]` lateral, `[0x9330]` thrust, `[0x547A]` jump |
| `0C98` | Frame render | road via 2D1F/34AE (TREKDAT), ship sprite, page flip (0ED0) |
| `12F8` | **Dashboard update** | speed needle `(speed − boost) / 0x141` (34 states), fuel `(fuel + 2999) / 3000`, oxygen likewise (10 states), progress `(z − 3) / ((rows − 3) / 30)` (30 steps), Grav-O-Meter, warning blink every 9 ticks + SFX 3 |
| `1631` | `solid(tile, v, y)` | see *Pipe geometry* |
| `1732` | **`blocked(z, x, y)`** | floor slab at `x ± 0x700`; block test on the centre tile and the neighbour toward the ship's side |
| `186B` | **Move** `move(nz, nx, ny)` | 5-step bisection, then z refined in 0x1000 steps (÷16 per pass), x and y in 0x7D steps (÷5 per pass) |
| `1B49` | **Tile effects** | nibble 2 sticky −0x12F, 9 supplies refill both to 30000 (SFX 4 if either < 27000), 0xA boost +0x12F, 0xC burning = death (SFX 0); then clamp speed |
| `1C62` | Deadly landing? | gap or burning (uses the top colour on blocks); a round pipe never |
| `1CCD` | Trajectory sim | fly on with (speed, vx, vy, current thrust) until `y ≤ 0x2800`; safe iff neither the last two positions are deadly |
| `1DFA` | **Jump-O-Master** | if the jump will not land safely, try vx ±10…60 % then speed ±10…60 % (speed must stay < 0x2AAA); `boost [0xAF2E] = speed − speed0`, `[0x455A] = 1` lights the lamp |
| `1FD9` | **Game loop** | level init 1FD9–20A7; frame head 20AA (pause P, Esc → 7, exit tests 229D); render; `while ([0x1600] unchanged)`; input; then **one physics tick per counter step** (2317–2AFD, catch-up loop) |
| `2B3D` | Play a road | sets palette, hooks keyboard (3B9D), runs 1FD9, "Road completed" / "The End" |
| `2D1F`, `34AE`, `2E6C`, `31D1` | Road renderer | TREKDAT span lists, VGA and EGA paths |
| `3ACC` | **Timer hook** | saves int 8, installs 3B17; PIT ch.0 = 0x19E4 → **180 Hz**; handler: music (5A55), `[0x1600]++` when the 10-state counter `[0x3192]` is 0 or 5 (**36 Hz**), PC-speaker SFX via ch.2, chains to BIOS every 10th interrupt (18.2 Hz) |
| `3B9D` | Keyboard hook | int 9 → scancode table DS:0BD2, bit 7 = held: Up Down Left Right Home PgUp End PgDn Esc Space P |
| `5508` | Load gauges + demo | `oxy_disp.dat`, `ful_disp.dat`, `speed.dat`, `demo.rec` |
| `5614` | **Load a road** | header table, then u16 gravity → `[0x4562]`, u16 fuel → `[0x54A2]`, u16 oxygen → `[0x4566]`, 216-byte palette → DS:41C2, LZSS tiles → DS:162C |
| `5A55` | OPL2 music player | word stream at `[0x3196]`; low 3 bits select a handler from the table at DS:0C5B, `al >> 4` is the argument; `[0x0C83]` delay counter |
| `5A7D` | AdLib detect | timer-based |
| `60FF`, `6168` | DAC palette set | `out 3C8h/3C9h`, 64 entries per retrace; int 10h/1012h on EGA |
| `66E6` | LZSS decoder | self-modifying width fields; matches the wiki algorithm |

## Game tick (36 Hz) — ported to `src/sim.c`

Variables (DS offsets): z `[9618]` 16.16 rows, x `[AF1C]` u16 (centre 0x8000,
one tile 0x1700, road [0x2F80, 0xD080)), y `[AF2C]` u16 (floor 0x2800, half
block 0x3200, full block 0x3C00, one block 0x1400), speed `[54AC]` i32 z-units
per tick 0…0x2AAA, vy `[9336]`, vx `[4568]`, slip `[5496]`, gravity `[54AA]`,
boost `[AF2E]`, fuel `[5494]`, oxygen `[B13C]`, dead `[456A]`, reason `[456E]`,
end timer `[4558]`.

- Start: z = 3.0, x = 0x8000, y = 0x2800, fuel = oxygen = 30000,
  **gravity = −(raw × 0x1680 / 0x190)** (raw 8 → −115 per tick).
- Thrust ±0x4B per tick (0 → max in 146 ticks). Lateral velocity = input × 0x1D;
  Δx per tick = vx × (speed + 0x618) / 0x200 (+ slip); sticky removes the 0x618 base.
- Jump impulse 0x480, only when grounded, not over a gap, and gravity raw < 20.
- Landing: if |vy| ≥ 0x104 × raw / 8 the ship **bounces** at −vy × 5 / 10 (SFX 1).
- Landing on a tile edge: probe `x ± i×128` (i = 1…14) just under the ship;
  the side with nothing there wins and `slip += ±0x11` per landing → the ship slides off.
- Blocked ahead at speed ≥ 0xE38 → explosion (reason 1); slower → stop (SFX 2).
  Blocked sideways → vx = 0, speed −0x97.
- If the forward move is blocked but x is not, try `x ∓ 0x3A0`: this is what lets a
  slightly off-centre ship slip into a pipe mouth.
- **Fuel** drains `30000 / fuel_rows × speed / 65536` per tick (= per row
  travelled: fuel is "squares"). **Oxygen** drains `30000 / (36 × oxygen)` per
  tick: the level value is seconds at 36 Hz; The Earth R3's 2 is literal (it
  starts on supply tiles). The AUDIT's open question is settled.
- Reasons: 1 crash, 2 burned, 3 fell (y < 0x2800), 4 fuel, 5 oxygen. The
  explosion runs 0x2A ticks; fuel/oxygen runs end after 0x6C ticks.
- Every road ends in a pipe: completion = `z ≥ rows − 0.5` inside the pipe's lower half.

### Pipe geometry (`func_1631`)

`v` = mirrored column position inside the tile: `d = (x/128 − 49) mod 46`,
`v = 23 − d`, if `v ≤ 0` then `v = 1 − v` (1 = centre, 23 = edge).
`yy = (y − 0x2200) / 128`. Tables at DS:004C (`inner`, hollow ceiling) and
DS:0098 (`outer`, wall top), 38 words each:

| tile bits 8–10 | solid when |
| --- | --- |
| 0x100 round pipe | `inner[v] ≤ yy < outer[v]` |
| 0x200 half block | `y < 0x3200` |
| 0x300 half + pipe | `y < 0x3200 and yy ≥ inner[v]` |
| 0x400 full block | `y < 0x3C00` |
| 0x500 full + pipe | `y < 0x3C00 and yy ≥ inner[v]` |

At ground level a round pipe is passable only for `v ≤ 6` (±768 units of the
tile centre): tunnels are tight. Riding on top of a pipe puts the ship at
0x3200 (table DS:00E4: heights 0x2800, 0x3200, 0x3200, 0x3200, 0x3C00, 0x3C00
for bits 8–10 = 0…5).

### Validation

The original demo reads one byte at offset `z / 0x666` from DS:961E
(0A49–0ACA). This is close to 40 samples per row. Integer division by
0x666 matters for exact playback. The reference test in
`tools/groundtruth/verify_sim.py` runs 1FD9 up to 20A7, then 2317 through
2AFD once per tick, with the finish call at 241B as an alternate stop.
Each of 1,703 ticks matches the native engine across 15 fields including
position, velocity, resource counters, assist and finish state.

## VGA playfield

- 00BB loads eight consecutive LZSS streams from TREKDAT. The first two
  words are expanded and decompressed sizes. 3A96 copies the 624-byte
  table then widens two-byte spans to three bytes. The table references the
  expanded offsets. See `src/trekdat.h` for the six groups per entry.
- 2D1F draws eleven rows from far to near in two mirrored passes. The
  arguments include `z / 0x2000`. The bottom three bits select a phase.
  The ship's row uses entries 44–47 then 48–51, with the car in between.
  3153 and 3190 fill VGA spans from screen y=32. The colour table at
  DS:0352 has 74 entries, including list colour 73 for the last pipe shade.
  2E6C draws floors, 2EBB through 3059 handle blocks and tunnels.
- 5387 and 5567 place the level, car, dashboard and world palettes at
  indices 0, 72, 92 and 142. 4052 offsets nonzero image pixels. The
  dashboard starts at y=129 with transparent corners over the 138-row
  world. 0277 loads WORLD0 for the demo.
- 0C98 chooses explosion frames 0–13 or one of seven columns × three
  pitches × three exhaust states. 325B draws 29 columns of 24 pixels
  from each 720-byte frame. 32C1–336A clip the sprite to rows 0–137
  and the dashboard outline at DS:047A. The port clips at row 138 and
  draws the original cockpit over the sprite. 0C26 samples the height below each engine.
  33FD darkens floor colours by 45 and turns 61 into 64. The port derives
  the shadow silhouette from CARS instead of embedding the EXE masks.
- 0F8C lights individual gauge segments with DAC 94 and 95. 12F8 updates
  all intervening segments. 1218 fills the progress strip from x=42 with
  colour 96. 1282 swaps 99 and 100 during resource warnings. 1114 draws
  four gravity digits at (96,156). 1073 draws the assist panel at (203,156).
  The port draws its own lettering.
- `verify_road.py` compares 248 road-only samples with 2D1F, all identical.
  This check excludes sprites, scenery, instruments, palette and menus.

## Audio

03C2 reads two adjacent u16 offsets for a Sound Blaster effect.
5B76 sends the first byte as the DSP time constant. The remaining bytes
are unsigned mono PCM at `1000000 / (256 - constant)` Hz. The five effects
use 4000, 8000, 50000, 8000 and 8000 Hz.

57C4 reads a six-byte MUZAX entry (offset, number of instruments, decoded
size) and decompresses one track. Entry 0 is the intro. 4E5B and 518E
choose track 2 for menus. 029C–02C9 pick from tracks 1–9 during play.
The remaster uses a repeatable rotation by road. Each instrument occupies
16 bytes. At 180 Hz, 5A55 consumes command pairs until a delay. The low
three bits of the first byte index DS:0C5B and the high nibble selects a
voice. The second byte supplies the argument. Commands in order are delay,
instrument, note, key off, volume, loop back, set loop and intro sync.
5919 programs the operators, 5971 handles pitched notes and percussion,
59CF clears a voice and 5A0D sets volume. The native mixer sends register
writes to Nuked OPL3 in compatibility mode.

## Road selection and progress

5180 lays out 30 roads down two columns of 15, using GOMENU's world names.
All roads are selectable immediately. 529B clamps the selector to index 29,
52E7–5321 move it by one or fifteen entries and Enter at 5337 accepts it
without consulting the completion counters. 02CF loads that index plus one.
5251 reads one counter per road from DS:451C and displays up to seven
markers. 030E–0362 checks for 29 nonzero counts and zero on the selected
road. On success 2C76–2CAC uses that flag to show "The End" in place of
"Road completed". 039C increments the counter. There is no third-clear
event. 02CF–02DC and 5614 load the same level record for every replay.
5737 and 578C read and write 66
bytes at DS:4516. Word 0 is the checksum from 56DF, the 16-bit sum of
`word[i] XOR i` for i from 1 through 32. Words 1–2 hold settings and
3–32 hold completion counts. The remaster imports valid counts once
and saves locally without writing the DOS file.

## Remaining fidelity work

The DOS intro sequence (4591), exact shadow and LCD masks, EGA mode,
PC speaker output and the original completion animation (0F05) remain
outside the native release.

## Corrections to earlier documents

- **`SKYROADS.EXE` is DIET-packed** (AUDIT §15 says "no packer"); the
  fragmented strings in the packed file are LZ literal runs.
- **The game ticks at 36 Hz**, not 70 Hz (AUDIT §10 assumed 70 fps for
  `DEMO.REC`; the demo is not time-indexed at all).
- **Video mode is 0Dh or 13h** depending on the adapter; the CMAP "unknown"
  bytes are the EGA dither pairs used in mode 0Dh.
- **Tile word layout** (AUDIT §4, old extractor, Three.js prototype): bits 8–11
  are *not* a "height level": **bit 8 tunnel, bit 9 half block, bit 10 full
  block**, bits 11–15 unused. Confirmed by the EXE (`tile & 0xF00` switch).
- **Oxygen is seconds, fuel is rows** (AUDIT §4 left this open).
- `DASHBRD.LZS` references pixel index 50 with a 50-entry CMAP; `CARS.LZS` is
  77 column-major frames of 30×24 (0–13 explosion); gauge `.DAT` state counts are 10/10/34
  by self-consistency; `TREKDAT.LZS` has a 4-byte header then LZSS.
