#ifndef SR_GAME_H
#define SR_GAME_H

#include "assets.h"
#include "render.h"
#include "sim.h"

/*
 * Game state. Plain struct, integers only, no pointers: this is what gets
 * snapshotted for rewind / save-anywhere and hashed for lockstep.
 *
 * The ship physics (sim.c) is ported from SKYROADS.EXE and runs at the
 * original 36 Hz tick. "Fly" mode just scrubs the view along the road.
 */

enum {
    SR_IN_LEFT = 1 << 0,
    SR_IN_RIGHT = 1 << 1,
    SR_IN_UP = 1 << 2,
    SR_IN_DOWN = 1 << 3,
    SR_IN_JUMP = 1 << 4,
    /* viewer only */
    SR_IN_FAST = 1 << 8,
};

/* func_3ACC: PIT channel 0 reloaded with 0x19E4 -> 180 Hz; the handler bumps
 * the frame counter on 2 of every 10 interrupts: 36 game ticks per second. */
#define SR_TICK_HZ 36
#define SR_TICK_NS (1000000000ull / SR_TICK_HZ)

enum { SR_MODE_FLY = 0, SR_MODE_PLAY = 1, SR_MODE_DEMO = 2 };

typedef struct {
    int level;
    int mode;
    u32 tick;
    i32 view_z; /* fly mode: 16.16 rows */
    sr_ship ship;
    int over;     /* play/demo: the run has ended (ship.state / ship.finished say how) */
    u32 sfx_mask; /* SFX triggered by the last tick */
} sr_game;

void sr_game_start(sr_game *g, const sr_level *lv, int level, int mode);
void sr_game_tick(sr_game *g, const sr_level *lv, const sr_assets *a, unsigned in);
/* Fill the scene description used by sr_render_scene. */
void sr_game_scene(const sr_game *g, const sr_assets *a, sr_scene *s);
void sr_game_scene_at(const sr_game *prev, const sr_game *g, const sr_assets *a, u32 elapsed, sr_scene *s);

#endif
