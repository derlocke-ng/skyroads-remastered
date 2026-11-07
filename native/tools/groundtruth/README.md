# Ground truth from the original game, unattended

Reference screenshots (and later per-tick state traces) from the real DOS
game, without anyone playing it. Everything runs headless in the devcontainer
image (`dosbox-x` + `Xvfb` + `xdotool`); the DOSBox-X window is a 2x
pixel-replicated 320x200 frame, sampled back to exact pixels.

## Why SkyRoads is a good candidate

- **`DEMO.REC` is a per-tick input recording** (6,398 bytes, one byte per
  tick) that the game replays on the demo road when the main menu idles.
  Once the physics is ported, feeding the same bytes into the engine must
  reproduce the demo tick for tick — the SkyRoads equivalent of the trace
  files in `../../tests/`.
- The game paces itself on the VGA vertical retrace, so with fixed cycles
  DOSBox-X runs it deterministically.
- `SKYROADS.EXE` is a tiny 18 KB real-mode binary: patching a tick hook that
  dumps ship state is feasible (see `patch_trace.py` in the asterix repo for
  the approach).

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
(`ours.bmp` from `skyroads skyroads-dos --level L --cam X,Y,Z --frames 2 --shot ours.bmp`;
`--skip-hud` ignores the dashboard rows 129–199).

## Still to work out

- Menu key sequence for the GO (level select) screen, so `all` can shoot
  every road at its start position like the asterix rig does.
- Whether the demo starts from a fixed frame count after the menu appears
  (needed to align screenshots with DEMO.REC ticks).

Output in `native/re/gt/` is git-ignored (it is the game's own art).
