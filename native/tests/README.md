# Native regression tests

Run `ctest --test-dir native/build --output-on-failure` after building.
`session_test.c` uses generated roads by default. It checks menu navigation,
all three slots, cancellation, invalid files, exact replay after restore,
rewind wraparound, progress import and recovery after a crash. CTest also
opens the data picker with dummy SDL devices.

Set `SKYROADS_DATA_DIR` at configure time for the optional integration tests.
Run `native/tests/run_traces.sh [build-dir] [game-dir]` for the developer
demo and six thrust-only runs. The expected lines contain only final numeric
states and labels. Do not refresh them to conceal a simulation change.

The [machine-code comparisons](../tools/groundtruth/README.md) check each
demo tick and the road pixels separately. No game data is needed on CI.
