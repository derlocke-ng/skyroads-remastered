# Check against the DOS executable

## Direct comparisons

Use the local game directory and the 30,588-byte unpacked executable described
in [the notes](../../re/NOTES.md). Install Python's `unicorn` package for these
two tests. From the repository root run

```sh
python3 native/tools/groundtruth/verify_sim.py native/build skyroads-dos
python3 native/tools/groundtruth/verify_road.py native/build skyroads-dos
```

- `verify_sim.py` runs the original initializer and 36 Hz tick body, including
  the demo input reader. It stops before the finish animation and omits the
  sound hardware. The test compares 15 values with `simtrace --numeric` on
  every tick, including the final tick.
- `verify_road.py` runs the original TREKDAT expansion and VGA road routines.
  It skips the sprite and dirty rectangle copies. For each of 31 roads it
  compares eight samples across the length of the road, one per projection
  phase, against the raw palette indices from `dumplevel`. The top 138 rows
  include the corners behind the dashboard.

These tests use isolated 16-bit CPU emulation for the reference routines.
The player application uses native code only. Neither test writes to the
original game folder.

## Full-screen integration with DOSBox-X

The existing DOSBox-X rig in the devcontainer uses Xvfb and xdotool for
unattended screen capture. The DOSBox-X window is a 2× pixel-replicated
320×200 frame, sampled back to exact pixels.

## Use

```sh
native/tools/groundtruth/capture.sh setup     # game dir -> native/re/gt/game
native/tools/groundtruth/capture.sh boot      # logo / intro / menu screenshots
native/tools/groundtruth/capture.sh demo      # attract-mode demo, a shot every 2 s
native/tools/groundtruth/capture.sh run go wait:3 key:space wait:2 key:Return wait:2 shot:gomenu
```

`gt.py` steps: `wait:S`, `key:K`, `type:TEXT`, `hold:K:S`, `shot[:NAME]`,
`until:REF.png:KEY:TIMEOUT[:PCT]` (press KEY until the screen matches REF),
`waitfor:REF.png:TIMEOUT[:PCT]`, `xshot` (raw X display, for debugging the
rig). Put a main-menu reference in `native/re/gt/ref/menu.png` to get through
the variable-length intro with `until:`.

Compare against the engine with `diff.py real.png ours.bmp out.png --skip-hud`
(`ours.bmp` from `skyroads skyroads-dos --level L --at Z --frames 2 --shot ours.bmp`;
`--skip-hud` ignores the dashboard rows 129–199).

## Still to work out

- Menu key sequence for the GO (level select) screen, so `all` can shoot
  every road at its start position like the asterix rig does.
- Whether the demo starts from a fixed frame count after the menu appears
  (needed to align screenshots with DEMO.REC ticks).

Output in `native/re/gt/` is git-ignored (it is the game's own art).
