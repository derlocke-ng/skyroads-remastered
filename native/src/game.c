#include "game.h"

#include <string.h>

#define FLY_STEP (1 << 13) /* one TREKDAT phase */
#define FLY_FAST (1 << 16)

void sr_game_start(sr_game *g, const sr_level *lv, int level, int mode) {
    memset(g, 0, sizeof *g);
    g->level = level;
    g->mode = mode;
    g->view_z = 3 << 16;
    sr_sim_start(&g->ship, lv);
}

void sr_game_tick(sr_game *g, const sr_level *lv, const sr_assets *a, unsigned in) {
    g->tick++;
    g->sfx_mask = 0;
    if (g->mode == SR_MODE_FLY) {
        i32 step = (in & SR_IN_FAST) ? FLY_FAST : FLY_STEP;
        if (in & SR_IN_UP) g->view_z += step;
        if (in & SR_IN_DOWN) g->view_z -= step;
        if (g->view_z < 0) g->view_z = 0;
        if (g->view_z > ((i32)lv->rows << 16)) g->view_z = (i32)lv->rows << 16;
        return;
    }
    if (g->over) return;
    sr_input si;
    if (g->mode == SR_MODE_DEMO) {
        si = sr_demo_input(a->demo, a->demo_len, g->ship.z);
    } else {
        si.lateral = ((in & SR_IN_RIGHT) ? 1 : 0) - ((in & SR_IN_LEFT) ? 1 : 0);
        si.thrust = ((in & SR_IN_UP) ? 1 : 0) - ((in & SR_IN_DOWN) ? 1 : 0);
        si.jump = (in & SR_IN_JUMP) ? 1 : 0;
    }
    if (!sr_sim_tick(&g->ship, lv, si)) g->over = 1;
    g->sfx_mask = g->ship.sfx_mask;
    if ((g->ship.state == SR_STATE_NO_FUEL || g->ship.state == SR_STATE_NO_OXYGEN) && g->tick % 9 == 5)
        g->sfx_mask |= 1u << SR_SFX_WARN;
}

/* func_0BE9: which of the 7 columns the ship is over */
static int ship_column(u16 x) {
    int c = ((int)(x / 0x80) - 0x5F) / 0x2E;
    return c < 0 ? 0 : c > 6 ? 6 : c;
}

/* func_0BAF: nose up / level / down */
static int ship_pitch(i16 vy, u16 y) {
    if (vy <= -0x163 || y < 0x2800) return 2;
    return vy >= 0x163 ? 1 : 0;
}

/* func_0C26: find the surface beneath each engine. */
static int surface(u16 t, int inside) {
    if (!inside && (t & 0xf00)) {
        if ((t & 0xf00) == SR_TILE_TUNNEL) return 0;
        return (t & SR_TILE_FULL) ? 0x3c00 : 0x3200;
    }
    return (t & 15) ? 0x2800 : 0;
}

void sr_game_scene(const sr_game *g, const sr_assets *a, sr_scene *s) {
    memset(s, 0, sizeof *s);
    s->level = g->level;
    s->show_backdrop = s->show_road = s->show_dash = 1;
    s->ship_frame = -1;
    s->shadow = -1;
    s->fuel_state = s->oxy_state = s->speed_state = -1;
    if (g->mode == SR_MODE_FLY) {
        s->z = g->view_z;
        return;
    }

    const sr_ship *sh = &g->ship;
    const sr_level *lv = &a->level[g->level];
    int inside = sr_sim_inside_pipe(lv, sh->z, sh->x, sh->y);
    s->z = sh->z;
    s->assist = sh->assist_shown;
    if (g->tick % 9 > 4) s->warning = sh->state;
    /* func_12F8: gauge states; state 0 = nothing drawn */
    int fuel = (sh->fuel + 0xBB7) / 0xBB8;
    int oxy = (sh->oxygen + 0xBB7) / 0xBB8;
    i32 spd = sh->speed - sh->boost;
    int speed = spd < 0 ? 0 : (int)(spd / 0x141);
    s->fuel_state = fuel > 10 ? 9 : fuel - 1;
    s->oxy_state = oxy > 10 ? 9 : oxy - 1;
    s->speed_state = speed > a->speed.n ? a->speed.n - 1 : speed - 1;

    /* func_0C98: sprite frame and position */
    static const int xadj[7] = {-1, -1, -1, 0, 1, 2, 4}; /* DS:003E */
    static const int flicker[4] = {0, 1, 2, 1};          /* DS:011A */
    int col = ship_column(sh->x);
    if (sh->dead) {
        int f = sh->dead / 3;
        s->ship_frame = f < 14 ? f : -1;
    } else {
        int fl = sh->state == SR_STATE_NO_FUEL ? 0 : flicker[(g->tick / 2) % 4];
        int pitch = inside ? 0 : ship_pitch(sh->vy, sh->y);
        s->ship_frame = 14 + (col * 3 + pitch) * 3 + fl;
        int left = surface(sr_sim_tile(lv, sh->z, (u16)(sh->x - 0x380)), inside);
        int right = surface(sr_sim_tile(lv, sh->z, (u16)(sh->x + 0x380)), inside);
        int floor = left > right ? left : right;
        if (floor && sh->y >= floor) s->shadow = (sh->y - floor) / 0x80;
    }
    int ypx = (int)(sh->y - (sh->sticky ? 0x80 : 0)) / 0x80;
    s->ship_x = (int)(sh->x / 0x80) + xadj[col] - 0x6E;
    s->ship_y = 0x9D - ypx;
}

/* Blend positions only between consecutive live ticks. Keep the simulation,
 * save files and deterministic captures on their exact 36 Hz samples. */
void sr_game_scene_at(const sr_game *prev, const sr_game *g, const sr_assets *a, u32 elapsed, sr_scene *s) {
    if (elapsed >= SR_TICK_NS || g->mode == SR_MODE_FLY || g->tick != prev->tick + 1 ||
        g->level != prev->level || g->mode != prev->mode || g->over || !!g->ship.dead != !!prev->ship.dead) {
        sr_game_scene(g, a, s);
        return;
    }
    double t = (double)elapsed / SR_TICK_NS;
    sr_game frame = *g;
    const sr_ship *p = &prev->ship, *q = &g->ship;
    frame.ship.x = (u16)(p->x + (q->x - p->x) * t + 0.5);
    frame.ship.y = (u16)(p->y + (q->y - p->y) * t + 0.5);
    frame.ship.z = (i32)(p->z + (q->z - p->z) * t + 0.5);
    sr_game_scene(&frame, a, s);
}
