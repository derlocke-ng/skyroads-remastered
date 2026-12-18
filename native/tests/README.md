# Native regression tests

Run `ctest --test-dir native/build --output-on-failure` after building.
`session_test.c` uses generated roads by default. It checks menu navigation,
all three slots, cancellation, invalid files, exact replay after restore,
rewind wraparound, progress import, the final distinct clear and repeat wins.
Display tests cover sprite clipping, interpolated jumps and selective Scale3x.
CTest also checks the version and opens the data picker with dummy SDL devices.
With DOS data installed the suite checks that overlays leave the background
colours intact on all 30 roads. It also checks all five effects and, when
enabled, all ten AdLib tracks for nonzero output from the mixer.

For an Android release, import a complete DOS ZIP through the system picker.
Verify title music, then turn Music off and jump on a road to isolate effects.
Check mute, return from the home screen and change the output route. Confirm
that mute stays set and that unmuting restores sound. Install the next signed
APK over this one and verify that the ZIP and settings survive the update.

Set `SKYROADS_DATA_DIR` at configure time for the optional integration tests.
Run `native/tests/run_traces.sh [build-dir] [game-dir]` for the developer
demo and six thrust-only runs. The expected lines contain only final numeric
states and labels. Do not refresh them to conceal a simulation change.

The [machine-code comparisons](../tools/groundtruth/README.md) check each
demo tick and the road pixels separately. No game data is needed on CI.
