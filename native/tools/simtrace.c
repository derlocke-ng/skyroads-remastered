/*
 * simtrace — run the ship simulation headless.
 *
 *   simtrace <gamedir> demo [--trace]         replay DEMO.REC on the demo road
 *   simtrace <gamedir> run LEVEL [--trace]     hold thrust, never steer or jump
 *
 * Prints the per-tick state with --trace and a one-line result: how far the
 * ship got, how it ended, and how many ticks it took. With the physics
 * ported correctly the demo must finish the road (160 rows).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "sim.h"

static const char *why(const sr_ship *s) {
    if (s->finished) return "road completed";
    switch (s->state) {
    case SR_STATE_CRASHED: return "crashed into a block";
    case SR_STATE_BURNED: return "burned";
    case SR_STATE_FELL: return "fell off";
    case SR_STATE_NO_FUEL: return "out of fuel";
    case SR_STATE_NO_OXYGEN: return "out of oxygen";
    default: return "still running";
    }
}

int main(int argc, char **argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: simtrace <gamedir> demo|run [LEVEL] [--trace] [--max N]\n");
        return 2;
    }
    int trace = 0, numeric = 0, level = 0, max = 100000;
    int demo = !strcmp(argv[2], "demo");
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--trace"))
            trace = 1;
        else if (!strcmp(argv[i], "--numeric"))
            numeric = 1;
        else if (!strcmp(argv[i], "--max") && i + 1 < argc)
            max = atoi(argv[++i]);
        else
            level = atoi(argv[i]);
    }
    sr_assets a;
    if (!sr_assets_open(&a, argv[1])) return 1;
    if (demo) level = 0;
    if (level < 0 || level >= a.nlevels) sr_die("no level %d", level);
    const sr_level *lv = &a.level[level];

    sr_ship s;
    sr_sim_start(&s, lv);
    int running = 1;
    while (running && (int)s.tick < max) {
        sr_input in = demo ? sr_demo_input(a.demo, a.demo_len, s.z) : (sr_input){0, 1, 0};
        running = sr_sim_tick(&s, lv, in);
        if (numeric)
            printf("%d %u %u %d %d %d %d %d %u %u %u %u %u %u %u\n", s.z, s.x, s.y, s.speed, s.vy, s.vx,
                   s.slip, s.boost, s.fuel, s.oxygen, s.dead, s.state, s.end_timer, s.assist_shown,
                   s.finished);
        if (trace)
            printf("%5u  z %7.3f x %04x y %04x  spd %5d vy %5d vx %3d slip %3d  fuel %5u oxy %5u  st %u dead "
                   "%u in %d,%d,%d%s%s\n",
                   s.tick, s.z / 65536.0, s.x, s.y, s.speed, s.vy, s.vx, s.slip, s.fuel, s.oxygen, s.state,
                   s.dead, in.lateral, in.thrust, in.jump, s.jumping ? " J" : "", s.sfx_mask ? " *" : "");
    }
    if (numeric) return s.finished ? 0 : 1;
    printf("%s %s: %s after %u ticks (%.1f s) at row %.2f of %d, x %04x y %04x speed %d fuel %u oxygen %u\n",
           demo ? "demo" : "run", sr_level_name(level), why(&s), s.tick, s.tick / 36.0, s.z / 65536.0,
           lv->rows, s.x, s.y, s.speed, s.fuel, s.oxygen);
    sr_assets_close(&a);
    return s.finished ? 0 : 1;
}
