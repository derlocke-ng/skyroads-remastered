#ifndef SR_GAME_H
#define SR_GAME_H

#include "render.h"

/*
 * Simulation state. Plain struct, integers only, no pointers: this is what
 * gets snapshotted for rewind / save-anywhere and hashed for lockstep.
 *
 * Milestone 1 contains only the free camera. The ship physics, fuel/oxygen
 * drain, tile effects and collision are ported from SKYROADS.EXE in
 * milestone 3 and validated against DEMO.REC tick for tick.
 */

/* Input bits. The order follows DEMO.REC's per-tick byte where bit 0 and
 * bit 2 (0x05) are the most common "hold forward" state; the exact meaning
 * of each bit is still to be confirmed in the EXE. */
enum {
    SR_IN_LEFT = 1 << 0,
    SR_IN_RIGHT = 1 << 1,
    SR_IN_UP = 1 << 2,
    SR_IN_DOWN = 1 << 3,
    SR_IN_JUMP = 1 << 4,
    /* viewer only */
    SR_IN_FAST = 1 << 8,
    SR_IN_RISE = 1 << 9,
    SR_IN_SINK = 1 << 10,
};

/* The original runs its loop off the VGA vertical retrace: 70 Hz (assumed, see re/NOTES.md). */
#define SR_TICK_HZ 70
#define SR_TICK_NS (1000000000ull / SR_TICK_HZ)

typedef struct {
    int level;
    u32 tick;
    sr_camera cam;
    int fly; /* 1 = free camera */
} sr_game;

void sr_game_start(sr_game *g, const sr_level *lv, int level);
void sr_game_tick(sr_game *g, const sr_level *lv, unsigned in);
/* Fill the scene description used by sr_render_scene. */
void sr_game_scene(const sr_game *g, const sr_level *lv, sr_scene *s);

#endif
