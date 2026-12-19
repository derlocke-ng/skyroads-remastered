# SkyRoads Remastered

[![Build, test and release](https://github.com/derlocke-ng/skyroads-remastered/actions/workflows/release.yml/badge.svg)](https://github.com/derlocke-ng/skyroads-remastered/actions/workflows/release.yml)
[![Code license](https://img.shields.io/badge/license-GPL--3.0--or--later-blue)](LICENSE)
[![Latest release](https://img.shields.io/github/v/release/derlocke-ng/skyroads-remastered)](https://github.com/derlocke-ng/skyroads-remastered/releases/latest)
[![Recompendium](https://recompendium.com/insignias/port/skyroads-remastered.svg)](https://recompendium.com/en/port/skyroads-remastered/)

Fly all 30 roads of the 1993 DOS game on Linux, Windows and Android.
The port reads your game files directly. It includes a road selector, three
save slots, 12 seconds of rewind, gamepad support, graphics filters, Sound
Blaster effects and AdLib music.

[Website and setup guide](https://derlocke-ng.github.io/skyroads-remastered/#play) · [Gameplay gallery](https://derlocke-ng.github.io/skyroads-remastered/#gallery) · [Making of](https://derlocke-ng.github.io/skyroads-remastered/#story)

**Bring your own copy of SkyRoads.** The source and builds contain no original
game files. You can play directly from your DOS game ZIP without DOSBox.

## Download and play

| Platform | Download | Start |
| --- | --- | --- |
| Windows x64 | [Windows ZIP](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-Windows-x64.zip) | Extract the ZIP and open `skyroads.exe`. |
| Linux x86-64 | [Linux binary](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-Linux-x86_64) | Run `chmod +x SkyRoads-Linux-x86_64` and then `./SkyRoads-Linux-x86_64`. |
| Linux x86-64 | [AppImage](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-x86_64.AppImage) | Open in [Gear Lever](https://github.com/mijorus/gearlever) and add it to your app menu for updates. |
| Android 8+ (ARM64 or x86-64) | [Android APK](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SkyRoads-Android.apk) | Install the APK and tap **Open Game ZIP**. |

[Release notes](https://github.com/derlocke-ng/skyroads-remastered/releases/latest) · [SHA-256 checksums](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/SHA256SUMS.txt) · [Dependency notices](https://github.com/derlocke-ng/skyroads-remastered/releases/latest/download/THIRD-PARTY-NOTICES.txt)

**Already using an AppImage from v0.2.2 or earlier?** Download the new
AppImage once and replace the old copy in Gear Lever. From v0.2.3 onward,
Gear Lever finds stable releases and reads the `.zsync` file for you.

1. Select your **original DOS SkyRoads ZIP**. Keep the game files together
   alongside `ROADS.LZS` at the root of the ZIP or in a folder inside it.
   The reader supports ordinary unencrypted ZIPs up to 32 MiB.
   On desktop, drop the ZIP, a game folder or `ROADS.LZS` onto the window.
   Press Enter to browse files or F to browse folders. On the title screen,
   Ctrl+O opens a file and Ctrl+Shift+O opens a folder.
2. Choose **Select Road**, pick any of the 30 roads with the arrows and press Enter.
   Accelerate with Up and jump gaps with Space. Fly through the last tunnel
   to finish. Choose **Watch Demo** to see a complete run.

## Android

The app keeps a private copy of the selected ZIP and opens it on subsequent
launches. Tap **ZIP** on the title screen to replace it. Tap **Select Road**,
then tap the road you want. Slide your left thumb up to accelerate, down to
brake and diagonally to steer while accelerating. Tap **Jump** on the right,
hold **REW** to rewind, or tap **Pause** for saves and settings.

**Updating from v0.2.1 or later?** Install the new official APK over the
existing app. Choose **Update** to keep your saves, settings and imported ZIP.

**Still on v0.2.0?** Keep your original ZIP. That APK used a temporary
signing key, so you need to uninstall it once before installing v0.2.1 or
later. Uninstalling deletes local saves, settings and the app’s copy of
the ZIP. Tap **Open Game ZIP** to import your original again.

**No sound?** After loading the ZIP, open **Settings**. Check **Music** and
**Sound Effects**, the volume slider and your phone’s media volume. If you see
**NO MUZAX.LZS** or **NO SFX.SND**, import a complete ZIP with the indicated
file beside `ROADS.LZS`. If playback is unavailable, switch back to the game
from the home screen to reconnect the audio output.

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

| Red Heat · Road 1 | Blue Planet · Road 2 |
| :---: | :---: |
| ![The opening stretch of Red Heat](docs/screenshots/red-heat.png) | ![A purple road forks above a blue planet](docs/screenshots/blue-planet.png) |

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
[SDL3](https://github.com/libsdl-org/SDL), [miniz](https://github.com/richgel999/miniz) and
[Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3). The devcontainer
includes the Linux development headers.

```sh
cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --config Release --parallel
ctest --test-dir native/build -C Release --output-on-failure
cmake --install native/build --config Release --prefix package
```

Run `package/skyroads` on Linux or `package\skyroads.exe` on Windows.
The desktop app remembers your last selection. It also looks for `skyroads.zip`,
`SKYROADS.ZIP`, `skyroads-dos.zip` or a `skyroads-dos` folder next to the
executable and in the working directory. You can pass any ZIP name directly.

```sh
package/skyroads skyroads.zip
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
The game is single-player.

See the [development guide](native/README.md) for replay tests, data tools,
the free camera and build options. The [reverse-engineering notes](native/re/NOTES.md)
document the original routines.

## License

Copyright © 2026 SkyRoads Remastered contributors.

You may redistribute and modify the project's original code under the
[GNU General Public License](LICENSE) as published by the Free Software
Foundation, either version 3 or, at your option, any later version
(`GPL-3.0-or-later`). The software comes without warranty.

Starting with v0.2.4, each [release](https://github.com/derlocke-ng/skyroads-remastered/releases)
includes `SkyRoads-Source.tar.gz` with the matching code, build scripts and
library sources. On desktop, run the executable with `--license` to find
the release for your version.

## Credits

SkyRoads is © 1993 BlueMoon Interactive. This is an unofficial preservation
project. The code license grants no rights to the original game, its name,
data, music, sound effects or artwork, including artwork shown in screenshots.
You need your own DOS game files.

Third-party components retain their own licenses. The builds include notices
for SDL3 (zlib), miniz (MIT) and Nuked OPL3 (LGPL-2.1-or-later, copyright
2013–2020 Nuke.YKT). The AppImage also includes its runtime's license.
The website uses [DM Sans under the SIL Open Font License 1.1](https://github.com/derlocke-ng/skyroads-remastered/blob/main/docs/site/dm-sans-OFL.txt).

> [!NOTE]
> Made with the help of AI (OpenCode, Anthropic's Claude and OpenAI Codex) and tested before each release.
> Mistakes can still happen. Please [report issues](https://github.com/derlocke-ng/skyroads-remastered/issues)
> with the version, platform, game edition, settings and steps to reproduce. Keep original game files private.
