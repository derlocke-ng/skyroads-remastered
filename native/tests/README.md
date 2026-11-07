# Tick-exact tests

Empty until the physics port (milestone 3). The plan, mirroring the trace
replays in the asterix port:

1. `DEMO.REC` (one input byte per tick, 6,398 ticks on the demo road) is the
   first trace: feed it into `sr_game_tick` and compare ship position, speed,
   fuel and oxygen per tick against values dumped from the real game.
2. The real-game values come from a patched `SKYROADS.EXE` running in the
   ground-truth rig (`../tools/groundtruth/`), writing the ship state to a file
   every tick.
3. `run_traces.sh` replays every `traces/*.trace` through a headless
   `simtrace` tool and fails on the first differing tick.
