#include "game.h"

#include <string.h>

/* Where the camera sits relative to the road when a level starts. The ship
 * starts on the centre column; these offsets are the viewer's, not the game's. */
#define START_X SR_FIX(3.5)
#define START_Y SR_FIX(1.0)
#define START_Z SR_FIX(-2.5)

#define FLY_STEP SR_FIX(0.06)
#define FLY_FAST SR_FIX(0.25)
#define FLY_STRAFE SR_FIX(0.05)
#define FLY_RISE SR_FIX(0.04)

void sr_game_start(sr_game *g, const sr_level *lv, int level) {
    memset(g, 0, sizeof *g);
    g->level = level;
    g->fly = 1;
    g->cam.x = START_X;
    g->cam.y = START_Y;
    g->cam.z = START_Z;
    (void)lv;
}

static i32 clampi(i32 v, i32 lo, i32 hi) { return v < lo ? lo : v > hi ? hi : v; }

void sr_game_tick(sr_game *g, const sr_level *lv, unsigned in) {
    g->tick++;
    if (g->fly) {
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
    }
}

void sr_game_scene(const sr_game *g, const sr_level *lv, sr_scene *s) {
    memset(s, 0, sizeof *s);
    s->level = g->level;
    s->cam = g->cam;
    s->show_backdrop = s->show_road = s->show_dash = 1;
    s->fuel_state = 0;
    s->oxy_state = 0;
    s->speed_state = 0;
    /* no ship in free-camera mode; the sprite sits where the physics port will put it */
    s->ship_frame = -1;
    s->ship_x = 160 - SR_CAR_FRAME_W / 2;
    s->ship_y = 100;
    (void)lv;
}
