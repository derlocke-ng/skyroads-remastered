#ifndef SR_RENDER_H
#define SR_RENDER_H

#include "assets.h"

/*
 * 8-bit paletted 320x200 framebuffer, like the VGA mode 13h screen the
 * original draws into. Colour is applied once per frame (sr_fb_to_xrgb).
 */
typedef struct {
    u8 px[SR_SCREEN_W * SR_SCREEN_H];
    u8 pal[256][3]; /* 6-bit DAC */
} sr_fb;

/*
 * In-game VGA palette layout. The four CMAPs used during play add up to
 * exactly 256 entries (72 + 114 + 50 + 20); their order inside the DAC is
 * an assumption until read from SKYROADS.EXE (see re/NOTES.md). It only
 * affects palette indices, not the colours on screen.
 */
enum {
    SR_PALBASE_LEVEL = 0,     /* 72: road faces */
    SR_PALBASE_WORLD = 72,    /* 114: WORLDn backdrop */
    SR_PALBASE_DASH = 186,    /* 50: dashboard */
    SR_PALBASE_CARS = 236,    /* 20: ship sprites */
};

#define SR_DASH_Y 129 /* dashboard top row: 200 - 71 */
#define SR_WORLD_H 138

void sr_fb_clear(sr_fb *fb, u8 c);
void sr_fb_set_pal(sr_fb *fb, int base, const u8 (*pal)[3], int n);
void sr_fb_set_image_pal(sr_fb *fb, int base, const sr_image *img);
void sr_fb_to_xrgb(const sr_fb *fb, u32 *out);

/* Blit a whole image, or a w*h window at (sx,sy) of it. transparent = -1 for none. */
void sr_fb_blit(sr_fb *fb, const sr_image *img, int x, int y, int palbase, int transparent);
void sr_fb_blit_sub(sr_fb *fb, const sr_image *img, int sx, int sy, int w, int h, int x, int y, int palbase,
                    int transparent);
void sr_fb_fill_rect(sr_fb *fb, int x, int y, int w, int h, u8 c);
/* Convex polygon, n points as x,y pairs, rows [0, clip_bottom). */
void sr_fb_fill_poly(sr_fb *fb, const int *xy, int n, u8 c, int clip_bottom);

/* Stamp one gauge state (FUL/OXY/SPEED .DAT); mask 1 -> c1, mask 2 -> c2. */
void sr_fb_draw_gauge(sr_fb *fb, const sr_gauge *g, int state, u8 c1, u8 c2);

/*
 * Road view. Positions are 16.16 fixed point: x in tiles across the road
 * (0 = left edge, 7 = right edge), y in block heights above the floor
 * (full block = 1.0), z in rows along the road.
 */
typedef struct {
    i32 x, y, z;
} sr_camera;

#define SR_FIX(v) ((i32)((v) * 65536))
#define SR_VIEW_ROWS 52 /* TREKDAT has 52 depth groups: the original draw distance */

/*
 * Stand-in perspective renderer. The original stamps pre-projected polygons
 * from TREKDAT.LZS; until that table is decoded this projects the road
 * mathematically with the same face colours, so it is not pixel-exact.
 */
void sr_render_road(sr_fb *fb, const sr_level *lv, const sr_camera *cam, int palbase);
/* Project a world point with the same stand-in camera; 0 if behind the near plane. */
int sr_project(const sr_camera *cam, double x, double y, double z, int *sx, int *sy);

/* Whole play screen: backdrop, road, ship sprite, dashboard, gauges. */
typedef struct {
    int level;
    sr_camera cam;
    int fuel_state, oxy_state, speed_state; /* 0..n-1 gauge states */
    int ship_frame;                         /* CARS.LZS frame, -1 to hide */
    int ship_x, ship_y;                     /* screen position of the sprite */
    int show_backdrop, show_road, show_dash;
} sr_scene;

void sr_render_scene(sr_fb *fb, const sr_assets *a, const sr_scene *s);
void sr_scene_palette(sr_fb *fb, const sr_assets *a, int level);

#define SR_CAR_FRAME_W 24
#define SR_CAR_FRAME_H 30
#define SR_CAR_FRAMES 77

#endif
