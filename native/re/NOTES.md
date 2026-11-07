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
| `2D1F`, `34AE`, `2E6C`, `31D1` | Road renderer | TREKDAT draw lists through the VGA graphics controller (`out 3CEh`); still to decode |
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
  tick: the level value is seconds at 36 Hz; Mystery R3's 2 is literal (it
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

`DEMO.REC` is indexed by position (byte `z × 40 / 65536`; 6,398 bytes = the
demo road's 160 rows), recorded by the developers. Replayed through
`src/sim.c` it **completes the road** (1,703 ticks; `tests/expected.txt`).
Per-tick numeric comparison against the real game is the next step
(`tools/groundtruth/`).

## Still to read

- The road renderer (2D1F/34AE/2E6C/31D1): TREKDAT draw-list format and the
  VGA planar tricks (mode 13h is unchained? the code writes `3CE` constantly).
- Palette layout: where each CMAP lands in the DAC (6168 is called from the
  intro/menus; the in-game palette build is in 2B3D/5387).
- Ship sprite frame selection (`CARS.LZS` 14…76) and screen position.
- MUZAX command handlers (table DS:0C5B) and `SFX.SND` playback (PC speaker
  stream at `[0xBD0]` / Sound Blaster).
- Menus, `SKYROADS.CFG` layout (5737/578C), "Road completed" sequence (0F05).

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
  77 frames of 24×30 (0–13 explosion); gauge `.DAT` state counts are 10/10/34
  by self-consistency; `TREKDAT.LZS` has a 4-byte header then LZSS.
