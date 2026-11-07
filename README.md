# SkyRoads Remastered

A source-port-style reimplementation of **SkyRoads** (BlueMoon Software /
Creative Dimensions, DOS 1993), in the spirit of eDuke32, the Doom ports,
devilutionX and hode: the original game logic, driven by the original data files,
running natively on Linux and Windows — then widescreen, high-res, rewind,
save-anywhere, ghosts and multiplayer layered on top as options.

No source code was ever released, so game logic is being reconstructed from
`SKYROADS.EXE` (an 18 KB 16-bit real-mode binary). **This repository contains no
game assets.** You need your own copy of the game (`ROADS.LZS`, `WORLD*.LZS`, …);
BlueMoon released it as freeware in 2004.

## Repository layout

| Path | What |
| --- | --- |
| `native/` | **The engine.** C11 + SDL3. See `native/README.md`. |
| `tools/` | Python scripts that extract and convert the original data (LZSS, images, levels, gauges, sounds). Verified correct; the C code ports these. |
| `AUDIT.md` | Binary-format audit of every data file. Partly superseded by `native/re/NOTES.md` (tile bit layout, CMAP extra data, gauge tables), which is derived from the data and the EXE and wins on any conflict. |
| `skyroads-maps.pdf` | Printed maps of all 30 roads (reference). |
| `legacy-web/` | Frozen Three.js prototype. Not developed further; kept as a visual reference. |
| `skyroads-dos/`, `extracted/` | Local game data and its extraction (git-ignored). |

## Getting started

1. Open the repo in the devcontainer (podman works; see `.devcontainer/`).
2. `cmake -S native -B native/build -G Ninja && cmake --build native/build`
3. `native/build/skyroads skyroads-dos/` — level viewer, `--help` for options.

## Roadmap

1. **Level viewer** from original files — *done (native/)*: every data file
   decoded byte-identically to the Python tools; roads drawn over their world
   backdrop with dashboard and gauges; headless renderer and decoder regression.
2. **Decompile `SKYROADS.EXE`** — *next*: tick source, VGA palette layout, the
   TREKDAT draw lists (pixel-exact road), ship physics, fuel/oxygen, tile
   effects, collision, menus, `DEMO.REC` bit assignment.
   - **Ground truth rig** (`native/tools/groundtruth/`): the original game runs
     headless in the devcontainer under DOSBox-X and produces exact screenshots;
     the shipped attract-mode demo is a per-tick input recording.
3. **Transplant game logic function by function**; validate against the real
   game in DOSBox-X. **Milestone: the demo road replays `DEMO.REC` tick-exactly.**
4. **Whole game**: all 30 roads, menus, settings and `SKYROADS.CFG` progress,
   intro with palette cycling, SFX (`SFX.SND`), music (`MUZAX.LZS` via an OPL2
   emulator such as Nuked OPL3).
5. **Enhancements**, each behind an option with original behaviour as default:
   widescreen, arbitrary resolution + scaling filters, rewind, save-anywhere,
   render interpolation, rebindable input, ghost replays.
6. **Multiplayer**: ghost races from recordings → lockstep LAN → internet.

## Reverse-engineering setup

Ghidra is the decompiler. On Fedora Atomic / Silverblue install it from Flathub
(`flatpak install flathub org.ghidra_sre.Ghidra`) and point it at
`skyroads-dos/SKYROADS.EXE` (MZ, 16-bit real mode — loads natively). Findings go
into `native/re/NOTES.md`.

## License

Engine code: to be decided (likely GPL-2.0-or-later, as is customary for ports).
SkyRoads is © 1993 BlueMoon Interactive. This is a fan preservation project;
nothing here is affiliated with or endorsed by the rights holders.
