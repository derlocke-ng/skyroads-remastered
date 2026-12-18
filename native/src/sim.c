#include "sim.h"

#include <string.h>

/*
 * Port of the SKYROADS.EXE ship simulation. Every block names the code
 * offset it was taken from (unpacked image, CS = 0). Integer widths and
 * signedness follow the original: x, y are 16-bit unsigned (jb/ja), speed
 * and z are 32-bit signed, 16-bit idiv/imul truncate toward zero.
 */

#define Y_FLOOR 0x2800
#define Y_HALF 0x3200
#define Y_FULL 0x3C00
#define Y_CEILING 0x3700 /* assist kicks in above this while jumping */
#define SPEED_MAX 0x2AAA
#define ACCEL 0x4B
#define CRASH_SPEED 0xE38
#define WALL_FRICTION 0x97
#define TILE_SPEED 0x12F
#define JUMP_VY 0x480
#define SLIDE 0x3A0
#define HALF_WIDTH 0x700
#define RES_FULL 0x7530

/* DS:00E4 — ship height when standing on a tile, by (tile >> 8) */
static const u16 top_height[8] = {0x2800, 0x3200, 0x3200, 0x3200, 0x3C00, 0x3C00, 0x32, 0x34};
/* DS:004C / DS:0098 — pipe cross-section, hollow ceiling and outer wall, in (y - 0x2200) / 128 */
static const u16 pipe_inner[38] = {16, 16, 16, 16, 15, 14, 13, 11, 8, 7, 6, 5, 3, 3, 3, 3, 3, 3, 2,
                                   1,  0,  0,  0,  0,  0,  0,  1,  2, 3, 3, 3, 3, 3, 3, 5, 6, 7, 8};
static const u16 pipe_outer[38] = {32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 32, 31, 31,
                                   31, 31, 31, 30, 30, 30, 29, 29, 29, 28, 27, 26, 25, 24, 22, 20, 18, 17, 14};

static void sfx(sr_ship *s, int n) { s->sfx_mask |= 1u << n; }

/* func_04C0: tile word under (z, x); 0 off the road or past the end. */
u16 sr_sim_tile(const sr_level *lv, i32 z, u16 x) {
    u16 ci = (u16)(x / 0x80 + 0xFFA1); /* x/128 - 95 */
    if (ci >= 0x142) return 0;
    u32 row = (u32)z / 0x2000 / 8;
    int col = ci / 0x2E;
    if (row >= (u32)lv->rows) return 0; /* the original's 7000-byte buffer is zero-filled */
    return lv->tile[row][col];
}

/* 0x17D9–0x181C and 0x056C–0x05A1: mirrored position inside the tile, 1 = centre. */
static u16 tile_col(u16 x, int *flip) {
    u16 d = (u16)(x / 0x80 + 0xFFCF) % 0x2E;
    u16 v = (u16)(0x17 - d);
    *flip = 0;
    if (v > 0x7FFF || v == 0) {
        v = (u16)(1 - v);
        *flip = 1;
    }
    return v;
}

/* func_1631: is (column v, height y) inside the solid part of the tile's block? */
static int solid(u16 tile, u16 v, u16 y) {
    if (v > 0x25) return 0;
    u16 yy = (u16)(y + 0xDE00) / 0x80;
    switch (tile & 0xF00) {
    case 0x100: return yy < pipe_outer[v] && yy >= pipe_inner[v];
    case 0x200: return y < Y_HALF;
    case 0x300: return y < Y_HALF && yy >= pipe_inner[v];
    case 0x400: return y < Y_FULL;
    case 0x500: return y < Y_FULL && yy >= pipe_inner[v];
    default: return 0;
    }
}

/* func_1732: would the ship at (z, x, y) intersect the road? */
int sr_sim_blocked(const sr_level *lv, i32 z, u16 x, u16 y) {
    u16 tr = sr_sim_tile(lv, z, (u16)(x + HALF_WIDTH));
    u16 tl = sr_sim_tile(lv, z, (u16)(x - HALF_WIDTH));
    if ((tr & 0xF) != 0 || (tl & 0xF) != 0) {
        /* floor slab: just below the surface */
        if (y < Y_FLOOR && (u16)(y + 0x600) > 0x2480) return 1;
    }
    if ((u16)(y + 0x680) <= Y_FLOOR) return 0;
    if ((tl & 0xF00) == 0 && (tr & 0xF00) == 0) return 0;
    u16 tc = sr_sim_tile(lv, z, x);
    int flip;
    u16 v = tile_col(x, &flip);
    u16 side = flip ? 0x1700 : 0xE900;
    if (solid(tc, v, y)) return 1;
    if (solid(sr_sim_tile(lv, z, (u16)(x + side)), (u16)(0x2F - v), y)) return 1;
    return 0;
}

/* func_0533: inside a pipe, below its middle (the finish gate test). */
int sr_sim_inside_pipe(const sr_level *lv, i32 z, u16 x, u16 y) {
    u16 t = sr_sim_tile(lv, z, x) & 0xF00;
    if (t != 0x100 && t != 0x300 && t != 0x500) return 0;
    int flip;
    u16 v = tile_col(x, &flip);
    if (v > 0x25) return 0;
    u16 yy = (u16)(y + 0xDE00) / 0x80;
    return yy < (u16)((pipe_outer[v] + pipe_inner[v]) / 2);
}

/* func_186B: move toward (nz, nx, ny) as far as the road allows. */
static void move(sr_ship *s, const sr_level *lv, i32 nz, u16 nx, u16 ny) {
    if (s->z == nz && s->x == nx && s->y == ny) return;
    int i;
    for (i = 1; i <= 5; i++) {
        u16 ty = (u16)(s->y + (i16)((i16)(ny - s->y) * i) / 5);
        u16 tx = (u16)(s->x + (i16)((i16)(nx - s->x) * i) / 5);
        i32 tz = s->z + (i32)((nz - s->z) * i) / 5;
        if (sr_sim_blocked(lv, tz, tx, ty)) break;
    }
    s->z += (i32)((nz - s->z) * (i - 1)) / 5;
    s->x = (u16)(s->x + (i16)((i16)(nx - s->x) * (i - 1)) / 5);
    s->y = (u16)(s->y + (i16)((i16)(ny - s->y) * (i - 1)) / 5);

    u32 step = 0x1000;
    while (step) {
        while ((u32)(nz - s->z) >= step && !sr_sim_blocked(lv, s->z + (i32)step, s->x, s->y)) s->z += (i32)step;
        step /= 0x10;
    }
    i16 d = nx > s->x ? 0x7D : -0x7D;
    while (d) {
        for (;;) {
            i16 rem = (i16)(nx - s->x);
            if (rem < 0) rem = (i16)-rem;
            i16 ad = d > 0 ? d : (i16)-d;
            if (rem < ad) break;
            if (sr_sim_blocked(lv, s->z, (u16)(s->x + d), s->y)) break;
            s->x = (u16)(s->x + d);
        }
        d /= 5;
    }
    d = ny > s->y ? 0x7D : -0x7D;
    while (d) {
        for (;;) {
            i16 rem = (i16)(ny - s->y);
            if (rem < 0) rem = (i16)-rem;
            i16 ad = d > 0 ? d : (i16)-d;
            if (rem < ad) break;
            if (sr_sim_blocked(lv, s->z, s->x, (u16)(s->y + d))) break;
            s->y = (u16)(s->y + d);
        }
        d /= 5;
    }
}

static void clamp_speed(sr_ship *s) {
    if (s->speed < 0) s->speed = 0;
    if (s->speed > SPEED_MAX) s->speed = SPEED_MAX;
}

/* func_1B49: floor colour effects (nibble = palette entry - 1). */
static void tile_effect(sr_ship *s, u16 tile) {
    switch (tile & 0xF) {
    case SR_FLOOR_STICKY:
        if (s->dead == 0) s->speed -= TILE_SPEED;
        break;
    case SR_FLOOR_SUPPLIES:
        if (s->state == 0) {
            if (s->fuel < 0x6978 || s->oxygen < 0x6978) sfx(s, SR_SFX_SUPPLIES);
            s->fuel = RES_FULL;
            s->oxygen = RES_FULL;
        }
        break;
    case SR_FLOOR_BOOST:
        if (s->dead == 0) s->speed += TILE_SPEED;
        break;
    case SR_FLOOR_BURNING:
        if (s->state == 0) s->state = SR_STATE_BURNED;
        if (s->dead == 0) s->dead = 1;
        sfx(s, SR_SFX_EXPLODE);
        break;
    default: break;
    }
    clamp_speed(s);
}

/* func_1C62: would landing on (z, x) kill? Gaps and burning tiles do; a round pipe never does. */
static int deadly(const sr_level *lv, i32 z, u16 x) {
    u16 t = sr_sim_tile(lv, z, x);
    u16 hi = t & 0xF00;
    if (hi == 0x100) return 0;
    if (hi != 0) t >>= 4;
    u16 nib = t & 0xF;
    if (nib == 0 && hi == 0) return 1;
    return nib == SR_FLOOR_BURNING;
}

/* func_1CCD: fly the rest of the jump with these parameters; 1 if it lands on a safe tile. */
static int safe_landing(const sr_level *lv, const sr_ship *s, i32 z, u16 x, u16 y, i32 speed, i16 vx, i16 vy,
                        int thrust) {
    for (;;) {
        u16 px = x;
        i32 pz = z;
        vy = (i16)(vy + s->gravity);
        z += speed;
        x = (u16)(x + (i16)(((i32)vx * (speed + 0x618)) / 0x200) + s->slip);
        if (x < 0x2F80 || x > 0xD080) return 0;
        y = (u16)(y + vy);
        speed += (i32)thrust * ACCEL;
        if (speed < 0) speed = 0;
        if (speed > SPEED_MAX) speed = SPEED_MAX;
        if (y > Y_FLOOR) continue;
        return !deadly(lv, pz, px) && !deadly(lv, z, x);
    }
}

/* func_1DFA: the Jump-O-Master. Near the top of a jump that would not land
 * safely, nudge the lateral velocity or the speed by 10..60 % until one does. */
static void jump_assist(sr_ship *s, const sr_level *lv, int thrust) {
    if (safe_landing(lv, s, s->z, s->x, s->y, s->speed, s->vx, s->vy, thrust)) return;
    i32 speed0 = s->speed;
    i16 vx0 = s->vx;
    int d;
    for (d = 1; d <= 6; d++) {
        s->vx = (i16)(vx0 + (vx0 * d) / 10);
        if (safe_landing(lv, s, s->z, s->x, s->y, s->speed, s->vx, s->vy, thrust)) break;
        s->vx = (i16)(vx0 - (vx0 * d) / 10);
        if (safe_landing(lv, s, s->z, s->x, s->y, s->speed, s->vx, s->vy, thrust)) break;
        s->vx = vx0;
        s->speed = speed0 + (speed0 * d) / 10;
        if (s->speed < SPEED_MAX && safe_landing(lv, s, s->z, s->x, s->y, s->speed, s->vx, s->vy, thrust)) break;
        s->speed = speed0 - (speed0 * d) / 10;
        if (safe_landing(lv, s, s->z, s->x, s->y, s->speed, s->vx, s->vy, thrust)) break;
        s->speed = speed0;
    }
    s->boost = s->speed - speed0;
    if (d <= 6) s->assist_shown = 1;
}

void sr_sim_start(sr_ship *s, const sr_level *lv) {
    memset(s, 0, sizeof *s);
    s->gravity_raw = lv->gravity_raw;
    s->fuel_rows = lv->fuel;
    s->oxy_secs = lv->oxygen;
    s->pipe_cap = 1;
    /* 0x1FFA–0x206C */
    s->gravity = (i16) - (i32)(((u32)lv->gravity_raw * 0x1680u) / 0x190u);
    s->z = 3 << 16;
    s->x = 0x8000;
    s->y = Y_FLOOR;
    s->fuel = RES_FULL;
    s->oxygen = RES_FULL;
    s->grounded = 1;
    s->pred_y = Y_FLOOR; /* bp-0x1C is uninitialised in the original; y == pred_y on tick 1 either way */
}

sr_input sr_demo_input(const u8 *demo, size_t len, i32 z) {
    sr_input in = {0, 0, 0};
    u32 idx = (u32)z / 0x666;
    if (!demo || idx >= len) return in;
    u8 b = demo[idx];
    in.thrust = (b & 3) - 1;
    in.lateral = ((b >> 2) & 3) - 1;
    in.jump = (b >> 4) & 1;
    return in;
}

int sr_sim_tick(sr_ship *s, const sr_level *lv, sr_input in) {
    s->tick++;
    s->sfx_mask = 0;

    /* 0x2324: tile under the ship; riding a block uses its top colour */
    u16 tile = sr_sim_tile(lv, s->z, s->x);
    s->gap = tile == 0;
    if (s->grounded) {
        if (s->y > Y_FLOOR) {
            if (top_height[(tile >> 8) & 7] == s->y) tile >>= 4;
            else tile = 0;
        }
        tile_effect(s, tile);
        s->slippery = (tile & 0xF) == SR_FLOOR_SLIPPERY;
        s->sticky = (tile & 0xF) == SR_FLOOR_STICKY;
    } else {
        s->sticky = 0;
    }

    /* 0x23CA: finish gate in the last half row */
    i32 end = ((i32)lv->rows << 16) - 0x8000;
    if (s->z >= end) {
        if (sr_sim_inside_pipe(lv, s->z, s->x, s->y) && s->state == 0) {
            s->finished = 1;
            return 0;
        }
    }

    /* 0x2421: the vertical move was blocked last tick: bounce or stop */
    if (s->y != s->pred_y) {
        if (s->slip == 0 || s->edge_col >= 2) {
            i16 avy = s->vy > 0 ? s->vy : (i16)-s->vy;
            i16 thresh = (i16)((0x104 * (i16)s->gravity_raw) / 8);
            if (avy >= thresh && s->dead == 0) {
                if (s->state == 0 && s->vy < 0) sfx(s, SR_SFX_LAND);
                s->vy = (i16)((-(s->vy * 5)) / 10);
            } else {
                s->vy = 0;
            }
        } else {
            s->vy = 0;
        }
    }

    /* 0x24BA: thrust */
    if (s->state == 0) {
        s->speed += (i32)in.thrust * ACCEL;
        clamp_speed(s);
    }

    /* 0x252B: steering */
    if (!s->slippery) {
        int steer = 0;
        if (s->jumping == 0 && !s->gap) steer = 1;
        else if (s->vx == 0 && s->vy > 0 && (u16)(s->y - s->jump_y) < 0xF00) steer = 1;
        if (steer) s->vx = (i16)(in.lateral * 0x1D);
    }

    /* 0x2570: jump */
    if (s->jumping == 0 && !s->gap && in.jump && s->gravity_raw < 0x14) {
        s->vy = JUMP_VY;
        s->jumping = 1;
        s->jump_y = s->y;
    }

    /* 0x25AC: jump assist near the top of a jump */
    if (s->pipe_cap && s->jumping && !s->assisted && s->y >= Y_CEILING) {
        jump_assist(s, lv, in.thrust);
        s->assisted = 1;
    }

    /* 0x25DB: gravity */
    if (s->dead == 0) {
        if (s->y >= Y_FLOOR) s->vy = (i16)(s->vy + s->gravity);
        else if (s->vy <= -0x6A) s->vy = -0x6A;
    } else {
        if (s->vy < 0) s->vy = 0;
        if (s->vy < 0x47) s->vy = (i16)(s->vy + 0x27);
        else s->vy = 0x47;
    }

    /* 0x2635: intended position */
    i32 nz = s->z + s->speed;
    i32 lat = (s->sticky ? 0 : 0x618) + s->speed;
    u16 nx = (u16)(s->x + (i16)(((i32)s->vx * lat) / 0x200) + s->slip);
    u16 ny = (u16)(s->y + s->vy);
    s->pred_y = ny;
    /* 0x26AA: no wrapping from one side of the road to the other (leaving it is allowed) */
    if ((s->x < 0x2F80 && nx > 0xD080) || (nx < 0x2F80 && s->x > 0xD080)) nx = s->x;

    move(s, lv, nz, nx, ny);

    /* 0x26EC: blocked ahead but not sideways: try to slip past (into a pipe mouth) */
    if (s->z != nz && s->x == nx && sr_sim_blocked(lv, nz, s->x, s->y)) {
        if (!sr_sim_blocked(lv, nz, (u16)(s->x - SLIDE), s->y)) {
            s->x = (u16)(s->x - SLIDE);
            nz = s->z;
            sfx(s, SR_SFX_SCRAPE);
        } else if (!sr_sim_blocked(lv, nz, (u16)(s->x + SLIDE), s->y)) {
            s->x = (u16)(s->x + SLIDE);
            nz = s->z;
            sfx(s, SR_SFX_SCRAPE);
        }
    }

    /* 0x27A3: blocked ahead */
    if (s->z != nz) {
        if (s->speed >= CRASH_SPEED && s->dead == 0) {
            s->dead = 1;
            sfx(s, SR_SFX_EXPLODE);
            if (s->state == 0) s->state = SR_STATE_CRASHED;
        } else {
            if (s->z > nz - s->speed) sfx(s, SR_SFX_SCRAPE);
            s->speed = 0;
        }
    }

    /* 0x283C: blocked sideways */
    if (s->x != nx) {
        s->vx = 0;
        if ((s->slip > 0 && nx > s->x) || (s->slip < 0 && nx < s->x)) s->slip = 0;
        s->speed -= WALL_FRICTION;
        clamp_speed(s);
    }

    /* 0x28D7: landing */
    s->grounded = 0;
    if (s->y != ny && s->vy < 0) {
        s->assist_shown = 0;
        s->assisted = 0;
        s->jumping = 0;
        s->grounded = 1;
        s->speed -= s->boost;
        clamp_speed(s);
        s->boost = 0;
        /* probe just under the ship to each side: nothing there -> slip toward that side (off the edge) */
        int n = 0, i;
        for (i = 1; i <= 0xE; i++)
            if (!sr_sim_blocked(lv, s->z, (u16)(s->x + (i << 7)), (u16)(s->y - 1))) {
                n++;
                s->edge_col = (i16)i;
                break;
            }
        for (i = 1; i <= 0xE; i++)
            if (!sr_sim_blocked(lv, s->z, (u16)(s->x - (i << 7)), (u16)(s->y - 1))) {
                n--;
                s->edge_col = (i16)i;
                break;
            }
        s->slip = n ? (i16)(s->slip + n * 0x11) : 0;
    }

    /* 0x2A24 */
    if (s->y > 0x7FFF) s->y = 0;

    /* 0x2A35: fuel and oxygen */
    if (s->state == 0) {
        u16 od = (u16)(0x24 * s->oxy_secs);
        u16 o = od ? (u16)(RES_FULL / od) : RES_FULL;
        s->oxygen = (u16)(s->oxygen - o);
        if (s->oxygen > RES_FULL) s->oxygen = 0;
        u32 per_row = s->fuel_rows ? RES_FULL / s->fuel_rows : RES_FULL;
        u32 f = (u32)(((u32)per_row * (u32)s->speed) / 0x10000);
        s->fuel = (u16)(s->fuel - f);
        if (s->fuel > RES_FULL) s->fuel = 0;
    }

    /* 0x2AA7: reasons */
    if (s->state == 0) {
        if (s->y < Y_FLOOR) s->state = SR_STATE_FELL;
        if (s->fuel == 0) s->state = SR_STATE_NO_FUEL;
        if (s->oxygen == 0) s->state = SR_STATE_NO_OXYGEN;
    } else {
        s->end_timer++;
    }
    if (s->dead) s->dead++;

    /* 0x229D: loop exit conditions (evaluated once per frame in the original) */
    if (s->dead != 0 && s->dead <= 0x2A) return 1;
    if (s->state == SR_STATE_CRASHED || s->state == SR_STATE_BURNED) return 0;
    if (s->state == SR_STATE_FELL && s->dead != 0) return 0;
    return s->end_timer < 0x6C;
}
