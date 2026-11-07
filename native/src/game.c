#include "game.h"

#include <string.h>

/* Free-camera start: behind row 0, one block up. The ship itself starts at z = 3.0. */
#define START_X SR_FIX(3.5)
#define START_Y SR_FIX(1.0)
#define START_Z SR_FIX(-2.5)

#define FLY_STEP SR_FIX(0.06)
#define FLY_FAST SR_FIX(0.25)
#define FLY_STRAFE SR_FIX(0.05)
#define FLY_RISE SR_FIX(0.04)

/* Camera behind the ship. The original's view is fixed to the road centre
 * (the ship moves across the screen), so only z follows. */
#define CAM_BEHIND SR_FIX(2.5)

void sr_game_start(sr_game *g, const sr_level *lv, int level, int mode) {
    memset(g, 0, sizeof *g);
    g->level = level;
    g->mode = mode;
    g->cam.x = START_X;
    g->cam.y = START_Y;
    g->cam.z = START_Z;
    sr_sim_start(&g->ship, lv);
}

static i32 clampi(i32 v, i32 lo, i32 hi) { return v < lo ? lo : v > hi ? hi : v; }

void sr_game_tick(sr_game *g, const sr_level *lv, const sr_assets *a, unsigned in) {
    g->tick++;
    g->sfx_mask = 0;
    if (g->mode == SR_MODE_FLY) {
        i32 step = (in & SR_IN_FAST) ? FLY_FAST : FLY_STEP;
        if (in & SR_IN_UP) g->cam.z += step;
        if (in & SR_IN_DOWN) g->cam.z -= step;
        if (in & SR_IN_LEFT) g->cam.x -= FLY_STRAFE;
        if (in & SR_IN_RIGHT) g->cam.x += FLY_STRAFE;
        if (in & SR_IN_RISE) g->cam.y += FLY_RISE;
        if (in & SR_IN_SINK) g->cam.y -= FLY_RISE;
        g->cam.x = clampi(g->cam.x, SR_FIX(-3.0), SR_FIX(10.0));
        g->cam.y = clampi(g->cam.y, SR_FIX(0.2), SR_FIX(6.0));
        g->cam.z = clampi(g->cam.z, SR_FIX(-4.0), SR_FIX(lv->rows + 2));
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
    g->cam.x = START_X;
    g->cam.y = START_Y;
    g->cam.z = g->ship.z - CAM_BEHIND;
}

void sr_game_scene(const sr_game *g, const sr_assets *a, sr_scene *s) {
    memset(s, 0, sizeof *s);
    s->level = g->level;
    s->cam = g->cam;
    s->show_backdrop = s->show_road = s->show_dash = 1;
    s->ship_frame = -1;
    if (g->mode == SR_MODE_FLY) return;

    const sr_ship *sh = &g->ship;
    /* func_12F8: gauge states; state 0 = nothing drawn */
    int fuel = (sh->fuel + 0xBB7) / 0xBB8;
    int oxy = (sh->oxygen + 0xBB7) / 0xBB8;
    i32 spd = sh->speed - sh->boost;
    int speed = spd < 0 ? 0 : (int)(spd / 0x141);
    s->fuel_state = fuel > 10 ? 9 : fuel - 1;
    s->oxy_state = oxy > 10 ? 9 : oxy - 1;
    s->speed_state = speed > a->speed.n ? a->speed.n - 1 : speed - 1;

    /* ship in world units of the stand-in renderer */
    double xt = (sh->x - 0x2F80) / (double)0x1700;
    double yb = ((int)sh->y - 0x2800) / (double)0x1400;
    double z = sh->z / 65536.0;
    int sx, sy;
    if (sr_project(&g->cam, xt, yb, z, &sx, &sy)) {
        /* CARS.LZS: frames 0-13 explosion, 14-76 ship (bank x exhaust; table not read from the EXE yet) */
        s->ship_frame = sh->dead ? (sh->dead - 1) / 3 : 36;
        if (s->ship_frame > 13 && sh->dead) s->ship_frame = -1;
        s->ship_x = sx - SR_CAR_FRAME_W / 2;
        s->ship_y = sy - SR_CAR_FRAME_H + 4;
    }
}
