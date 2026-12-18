# SkyRoads Remastered

[![Build, test and release](https://github.com/derlocke-ng/skyroads-remastered/actions/workflows/release.yml/badge.svg)](https://github.com/derlocke-ng/skyroads-remastered/actions/workflows/release.yml)
[![Latest release](https://img.shields.io/github/v/release/derlocke-ng/skyroads-remastered)](https://github.com/derlocke-ng/skyroads-remastered/releases/latest)

Fly all 30 roads of the 1993 DOS game in a native Linux or Windows window.
The port reads your game files directly. It includes a road selector, three
save slots, 12 seconds of rewind, gamepad support, graphics filters, Sound
Blaster effects and AdLib music.

**Bring your own copy of SkyRoads.** The source and builds contain no original
game files. You can play without DOSBox, the DOS executable or an extraction step.

## Download and play

| Platform | Download | Start |
| --- | --- | --- |
| Windows x64 | [Windows ZIP](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-Windows-x64.zip) | Extract the ZIP and open `skyroads.exe`. |
| Linux x86-64 | [Linux binary](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-Linux-x86_64.bin) | Run `chmod +x SkyRoads-Linux-x86_64.bin` and then `./SkyRoads-Linux-x86_64.bin`. |

[Release notes and optional AppImage](https://github.com/derlocke-ng/skyroads-remastered/releases/latest) · [SHA-256 checksums](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SHA256SUMS.txt) · [Dependency notices](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/THIRD-PARTY-NOTICES.txt)

1. Drop the **extracted DOS game folder** or its **ROADS.LZS** file onto the
   window. You can also press Enter to browse. Keep the rest of the game files
   together. Press Ctrl+O on the title screen to choose a different folder.
2. Choose **Select Road**, pick any of the 30 roads with the arrows and press Enter.
   Accelerate with Up and jump gaps with Space. Fly through the last tunnel
   to finish. Choose **Watch Demo** to see a complete run.

## Controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Steer | Left / Right or A / D | D-pad or left stick |
| Accelerate / brake | Up / Down or W / S | D-pad or left stick |
| Jump / confirm | Space / Enter | A |
| Pause / back | Esc | Start / B |
| Rewind during a run or after a crash | Hold Backspace | Hold LB |
| Restart | Home | X |
| Save or load | Esc, then Save Game or Load Game | Pause menu |
| Quick save / load the selected slot | F5 / F9 | |
| Open settings | F1 | Pause menu |
| Mute / unmute | M | Volume in Settings, then A |
| Adjust volume | − / + or drag the slider in Settings | Left / Right on Volume |
| Cycle graphics filters | F4 | Settings |
| Integer scaling / fullscreen | I / F11 | Settings |
| Screenshot | F12 | |

The game starts at **10% volume**. F1 opens Settings on the volume slider.
Music and effects share the slider and each has a separate on/off switch.
The game remembers both volume and mute across restarts.

In **Settings → Controls**, press Left or Right to switch between keyboard
and gamepad. Select an action and press its new key or button. Esc cancels.
Changing a keyboard binding replaces the default WASD shortcuts. Menu controls,
Esc, Start and the analog stick remain available.

## Display

Press **F1** and choose **Resolution** to set the window size from 640×480
through 3840×2160. Auto starts at 960×720. You can also resize the window
freely. The game keeps its original 4:3 proportions on wide displays.

Press **F4** to switch between **Sharp**, **Smooth**, **Scale3x** and
**Sprites 3x**. Scale3x rounds pixel edges across the scene. Sprites 3x
smooths the ship and explosions while preserving the original pixels in
the road, dashboard and sky. The source artwork is still 320×200.

## Saves and progress

Pause and choose one of the three slots. F5 overwrites the last selected slot
immediately. A load or restart clears rewind history. Clearing a road records
progress automatically. Finish each of the **30 different roads once**, in
any order, to see **The End**. Replays use the same layout, gravity, fuel and
oxygen. Each repeat win adds a mark beside that road, up to seven on screen.

The port reads completion counts from a valid `SKYROADS.CFG` when you have no
local profile. It leaves the DOS files untouched. Settings and saves live in
SDL's per-user preferences directory under `derlocke-ng/SkyRoads Remastered`.
Use `--saves DIR` to choose another folder. Keep the same road data and a
compatible build when resuming.

## Build from source

Use Git, a C11 compiler and CMake 3.21 or later. The first build fetches
[SDL3](https://github.com/libsdl-org/SDL) and
[Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3). The devcontainer
includes the Linux development headers.

```sh
cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --config Release --parallel
ctest --test-dir native/build -C Release --output-on-failure
cmake --install native/build --config Release --prefix package
```

Run `package/skyroads` on Linux or `package\skyroads.exe` on Windows.
A `skyroads-dos` folder next to the executable or in the working directory is
detected automatically. You can also pass a folder on the command line.

```sh
package/skyroads skyroads-dos/
package/skyroads skyroads-dos/ --play --level 1
package/skyroads skyroads-dos/ --demo --filter scale3x
```

## How close is it?

The native simulation matches 15 fields of the supplied DOS demo on every
one of its 1,703 ticks. In a separate test, all 248 sampled road frames match
the original VGA drawing routines pixel for pixel. Those checks cover the
demo and the road layer. The front end is new, the shadow and dashboard
lettering are approximations, and the animated DOS intro is still missing.
This is a single-player preview.

See the [development guide](native/README.md) for replay tests, data tools,
the free camera and build options. The [reverse-engineering notes](native/re/NOTES.md)
document the original routines. The [Three.js prototype](legacy-web/) is archived.

## Credits

SkyRoads is © 1993 BlueMoon Interactive. This is an unofficial preservation
project. The original game files remain with their owners. The engine license
is still undecided. The builds include notices for SDL3 and Nuked OPL3.
