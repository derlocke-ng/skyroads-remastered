#ifndef SR_SIM_H
#define SR_SIM_H

#include "roads.h"

/*
 * Ship simulation, ported from SKYROADS.EXE (unpacked; addresses are code
 * offsets in the image, data offsets are DS-relative — see re/NOTES.md).
 * One call of sr_sim_tick() is one 36 Hz game tick (the loop body at
 * 0x2317–0x2AFD of func_1FD9).
 *
 * Units:
 *   z      16.16 rows along the road (start 3.0)
 *   x      u16, road centre 0x8000, one tile = 0x1700, road = [0x2F80, 0xD080)
 *   y      u16, floor 0x2800, half block 0x3200, full block 0x3C00
 *   speed  32-bit, z units per tick, 0..0x2AAA
 */

enum {
    SR_STATE_PLAYING = 0,
    SR_STATE_CRASHED = 1,   /* hit a block at speed */
    SR_STATE_BURNED = 2,    /* burning tile */
    SR_STATE_FELL = 3,      /* below the floor when the run ended */
    SR_STATE_NO_FUEL = 4,
    SR_STATE_NO_OXYGEN = 5,
};

/* SFX indices as passed to func_03C2 (SFX.SND order). */
enum { SR_SFX_EXPLODE = 0, SR_SFX_LAND = 1, SR_SFX_SCRAPE = 2, SR_SFX_WARN = 3, SR_SFX_SUPPLIES = 4 };

typedef struct {
    i32 z;          /* [0x9618] */
    u16 x;          /* [0xAF1C] */
    u16 y;          /* [0xAF2C] */
    i32 speed;      /* [0x54AC] */
    i16 vy;         /* [0x9336] vertical velocity */
    i16 vx;         /* [0x4568] lateral velocity */
    i16 slip;       /* [0x5496] sideways push after landing on a tile edge */
    i16 gravity;    /* [0x54AA] = -(raw * 0x1680 / 0x190) */
    i32 boost;      /* [0xAF2E] speed added by the jump assist, removed on landing */
    u16 fuel;       /* [0x5494] 30000 = full, drains per row travelled */
    u16 oxygen;     /* [0xB13C] 30000 = full, drains per tick */
    u16 dead;       /* [0x456A] 0 = alive, else ticks since death */
    u16 state;      /* [0x456E] SR_STATE_* */
    u16 end_timer;  /* [0x4558] ticks since state became non-zero; the run ends at 0x6C */
    u16 finished;   /* set when func_0533 reports the road completed */
    u16 assist_shown; /* [0x455A] Jump-O-Master lamp */
    u16 gravity_raw;/* [0x4562] */
    u16 fuel_rows;  /* [0x54A2] level fuel value */
    u16 oxy_secs;   /* [0x4566] level oxygen value */
    u16 pipe_cap;   /* [0x4570] jump assist enabled (always 1 in the shipped game) */

    /* locals of func_1FD9 that live across ticks */
    i16 grounded;   /* bp-0x0C */
    i16 jumping;    /* bp-0x08 */
    i16 slippery;   /* bp-0x0E */
    i16 sticky;     /* bp-0x10 */
    i16 assisted;   /* bp-0x06 */
    u16 jump_y;     /* bp-0x0A y at take-off */
    u16 pred_y;     /* bp-0x1C y predicted last tick */
    i16 edge_col;   /* bp-0x18 */
    u16 gap;        /* bp-0x12: no tile under the ship */

    u32 tick;
    u32 sfx_mask;   /* bit n set when SFX n was triggered this tick */
} sr_ship;

typedef struct {
    int lateral; /* -1, 0, 1  ([0x95F4]) */
    int thrust;  /* -1, 0, 1  ([0x9330]) */
    int jump;    /* 0 / 1     ([0x547A]) */
} sr_input;

void sr_sim_start(sr_ship *s, const sr_level *lv);
/* Returns 1 while the run continues, 0 when it is over (s->state / s->finished say why). */
int sr_sim_tick(sr_ship *s, const sr_level *lv, sr_input in);

/* DEMO.REC: the byte for a position (index = z * 40 >> 16), decoded like func_074C case 3. */
sr_input sr_demo_input(const u8 *demo, size_t len, i32 z);

/* Exposed for tools/tests */
u16 sr_sim_tile(const sr_level *lv, i32 z, u16 x); /* func_04C0 */
int sr_sim_blocked(const sr_level *lv, i32 z, u16 x, u16 y); /* func_1732 */
int sr_sim_inside_pipe(const sr_level *lv, i32 z, u16 x, u16 y); /* func_0533 */

#endif
