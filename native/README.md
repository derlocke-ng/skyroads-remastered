# Native development guide

The [player guide](../README.md) covers installation and controls. The engine
is C11 with an SDL3 front end. All project sources outside `main.c` are
independent of SDL. The simulation uses the DOS integer widths and a fixed
36 Hz step. Rendering starts with a 320×200 indexed framebuffer, displayed
at 4:3. Live play interpolates ship and camera positions between consecutive
ticks. Rewind, pause, loading and frame-indexed captures use exact tick states.

## Build

From the repository root, with the Linux development packages from the
[devcontainer](../.devcontainer/Dockerfile) or a Windows C++ build toolchain
that includes C11 support, run

```sh
cmake -S native -B native/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build native/build
ctest --test-dir native/build --output-on-failure
```

The default build links SDL3 statically. To use an installed SDL3, pass
`-DSKYROADS_SYSTEM_SDL=ON`. Set `-DSKYROADS_PREFER_STATIC_SDL=OFF` for the
system package's default target. Supply the SDL runtime separately if you
link it dynamically. To omit the FM emulator, pass `-DSKYROADS_MUSIC=OFF`.
Sound effects work independently.

For an offline configuration, point `FETCHCONTENT_SOURCE_DIR_SDL3`,
`FETCHCONTENT_SOURCE_DIR_MINIZ` and `FETCHCONTENT_SOURCE_DIR_NUKED_OPL3` at existing source trees. The revisions
are pinned in [CMakeLists.txt](CMakeLists.txt). To use a modified emulator,
point the last variable at the replacement and rebuild.

The `SkyRoads-Source.tar.gz` release archive includes the sources of SDL3,
miniz and Nuked OPL3 in `deps/`. To rebuild or relink the desktop game
without downloading libraries, run these commands from the extracted
`SkyRoads` directory with the build tools and system headers installed.

```sh
cmake -S native -B out -DCMAKE_BUILD_TYPE=Release \
  -DFETCHCONTENT_BASE_DIR="$PWD/deps" -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build out --config Release --parallel
ctest --test-dir out -C Release --output-on-failure
```

## Android

From a Linux x86-64 host with JDK 21, CMake, Ninja, Git, zip and unzip, set
`ANDROID_HOME` to an Android SDK containing platform 36, Build Tools 36.0.0
and NDK 28.2.13676358. Run `native/android/build.sh` to create
`dist/SkyRoads-Android.apk` for ARM64 and x86-64. The script checks the
signature, native libraries and 16 KiB alignment. It builds SDLActivity from
the same SDL sources as the native libraries. Use `SDL_SOURCE` to specify
an existing SDL checkout.

Local builds reuse `~/.android/skyroads-debug.jks` by default. Set
`SR_ANDROID_KEYSTORE` to reuse an existing development keystore. Test these
builds on a separate device or emulator. Switching between development and
official signing keys requires uninstalling the app and clears its data.

CI sets `SR_ANDROID_UNSIGNED=1` to build an aligned APK without a private key.
Only the publish job on `main` uses the `android-release` GitHub environment.
It supplies `ANDROID_KEYSTORE_BASE64` (the PKCS12 keystore with alias
`skyroads-release`) and `ANDROID_KEYSTORE_PASSWORD` to
[`sign-release.sh`](android/sign-release.sh). The script checks the signature,
[public certificate fingerprint](android/release-cert.sha256), package ID,
version and alignment before the workflow hashes and publishes the signed APK.
Keep an offline backup of the original keystore and password for future updates.

## Development controls

```sh
native/build/skyroads skyroads.zip --list
native/build/skyroads skyroads.zip --touch --play --level 1
native/build/skyroads skyroads-dos/ --list
native/build/skyroads skyroads-dos/ --roads
native/build/skyroads skyroads-dos/ --level 5 --at 20.375
native/build/skyroads skyroads-dos/ --level 5 --play
native/build/skyroads skyroads-dos/ --demo --frames 440 --shot screenshot.bmp
native/build/skyroads skyroads-dos/ --demo --filter sprites --scale 4
native/build/skyroads skyroads-dos/ --image INTRO.LZS:2
native/build/skyroads skyroads-dos/ --image LOGO.PCX
native/build/dumplevel skyroads-dos/ 0 /tmp/frame.ppm --demo 439
native/build/dumplevel skyroads-dos/ --map 7 /tmp/map.ppm
```

- `--level` without `--play` opens the viewer. F2 toggles the viewer and
  play, starting a fresh run. Up and Down scrub the road by one eighth of
  a row. Hold Shift to step whole rows.
- PgUp and PgDn change roads. F3 plays the demo. Keys 1, 2 and 3 toggle the
  background, road and dashboard.
- `--frames N` renders the initial frame, then one frame per tick. The last
  frame is tick N−1. `--shot` alone captures the initial frame. BMP output
  contains the indexed image converted to RGB before display scaling, or
  the 960×600 Scale3x or Sprites 3x result. Smooth filtering runs on the display texture.
- `--scale N` overrides the saved window size at launch. Resolution presets
  set the window dimensions. Fullscreen follows the desktop.
- `--saves DIR` isolates a test profile. `--no-audio` skips the audio device.
  For unattended work set `SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`.
- `--touch` previews the mobile launcher and controls. A selected document
  is copied to the profile directory and validated before replacing the
  last good ZIP. Desktop mode reads the selected archive in place.

## Releases

[Build, test and release](../.github/workflows/release.yml) builds for Linux,
Windows and Android. Both desktop jobs run CTest and launch their final package with dummy
SDL devices. Only the publish job on `main` can write releases. A new
[`VERSION`](../VERSION) creates a matching `v` tag and publishes the tested
Linux binary, AppImage and matching `.zsync` file, Windows ZIP, Android APK,
`SkyRoads-Source.tar.gz`, `LICENSE`, dependency notices and `SHA256SUMS.txt`.
Use `major.minor.patch` with minor and patch below 100. The optional suffix
`-rc.1` through `-rc.98` selects a prerelease. The final build ranks above all
its release candidates. Existing tags are left alone and every new version must
increase the [Android version code](android/version-code.sh).

To package the default Linux build locally, run
`cmake --install native/build --prefix package`, then `tools/build-linux.sh`.
Run `tools/build-appimage.sh` to package the same binary as an AppImage.
The script downloads appimagetool and the type 2 runtime and checks both
SHA-256 hashes. For offline builds, set `APPIMAGETOOL` and `APPIMAGE_RUNTIME`
to local copies of the pinned files.

Gear Lever reads the embedded `gh-releases-zsync` source and looks for
`SkyRoads-x86_64.AppImage.zsync` on the latest stable GitHub release.
The build uses `GITHUB_REPOSITORY` (defaults to `derlocke-ng/skyroads-remastered`)
and checks the embedded source, desktop version, relative URL and AppImage
hash before staging both files.

## Verification

The default CTest suite uses synthetic roads and runs the launcher with
dummy SDL devices. With Python 3 installed it also generates ZIP fixtures,
including invalid archives. To include local game data, configure again and run

```sh
cmake -S native -B native/build -DSKYROADS_DATA_DIR="$PWD/skyroads-dos"
cmake --build native/build
ctest --test-dir native/build --output-on-failure
native/tests/run_traces.sh
native/tools/regress.sh
```

The local suite opens every road, exercises saves and rewind, renders the
entire demo and checks output from five sound effects and ten music streams.
The shell scripts compare the demo and six thrust-only runs against stored
end states, check 61 decoder outputs against the Python extractor, and render
all roads and maps to the build directory.

For an independent comparison with the DOS machine code, see the
[reference tests](tools/groundtruth/README.md). Local test data, regression screenshots,
unpacked executables and disassembly stay out of version control.

## Website

GitHub Pages serves the static [website](../docs/index.html) from `main` under
`docs/`. Open the HTML directly for a local preview. The gallery uses six
selected gameplay captures at 4:3. The download links follow the latest
release. Update the displayed version when publishing a new stable build.

## Source map

| Path | Role |
| --- | --- |
| `src/data.c`, `lzs.c`, `pcx.c`, `gauge.c`, `roads.c`, `assets.c` | Read a game folder or ZIP and decode the DOS files |
| `src/trekdat.c`, `render.c` | Projected spans, sprites, dashboard, palettes and Scale3x |
| `src/sim.c`, `game.c` | DOS physics, input decoding, scene and sound events |
| `src/audio.c` | Sound Blaster samples and the MUZAX sequencer |
| `src/session.c`, `ui.c` | Menus, snapshot ring, save validation and indexed drawing |
| `src/main.c` | SDL window, timing, file picker, devices and profile storage |
| `src/touch.c`, `android/` | Touch input, landscape layout and APK packaging |
| `tools/dumplevel.c`, `lzsinfo.c`, `simtrace.c` | Headless inspection and replay |
| `re/` | [Current findings](re/NOTES.md), static scanner and Ghidra export |

## Design rules

Keep the DOS simulation pointer-free, deterministic and integer-only.
Document each original behavior with an address in `re/NOTES.md` before
changing gameplay. Keep enhancements optional and out of the tick. Preserve
the original frame for comparisons, with all game drawing using palette
indices. Keep SDL calls in `main.c`. Run the trace, decoder and reference
comparisons when changing the simulation or road renderer.
