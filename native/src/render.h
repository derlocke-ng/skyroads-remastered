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
 * In-game DAC layout, from the loaders (func_5567 / func_5387: image pixels
 * are offset by the base at load, CMAPs stored from the base):
 */
enum {
    SR_PALBASE_LEVEL = 0,  /* 72: road faces (ROADS.LZS palette), DAC index = entry - 1 */
    SR_PALBASE_CARS = 72,  /* 20: CARS.LZS */
    SR_PALBASE_DASH = 92,  /* 50: DASHBRD.LZS */
    SR_PALBASE_WORLD = 142 /* 114: WORLDn.LZS */
};

#define SR_DASH_Y  129 /* dashboard top row: 200 - 71 */
#define SR_WORLD_H 138
#define SR_ROAD_Y  32 /* the road polygons are addressed from screen row 32 (func_2D1F: es += 0x280) */

void sr_fb_clear(sr_fb *fb, u8 c);
void sr_fb_set_pal(sr_fb *fb, int base, const u8 (*pal)[3], int n);
void sr_fb_set_image_pal(sr_fb *fb, int base, const sr_image *img);
void sr_fb_to_xrgb(const sr_fb *fb, u32 *out);
void sr_scale3x(const sr_fb *fb, u32 *out, int sprites_only); /* 960x600 XRGB */

/* Blit a whole image, or a w*h window at (sx,sy) of it. transparent = -1 for none.
 * Non-transparent pixels get palbase added (func_4052 does this at load). */
void sr_fb_blit(sr_fb *fb, const sr_image *img, int x, int y, int palbase, int transparent);
void sr_fb_blit_sub(sr_fb *fb, const sr_image *img, int sx, int sy, int w, int h, int x, int y, int palbase,
                    int transparent);
void sr_fb_fill_rect(sr_fb *fb, int x, int y, int w, int h, u8 c);

/* Stamp one gauge state (FUL/OXY/SPEED .DAT); mask 1 -> c1, mask 2 -> c2. */
void sr_fb_draw_gauge(sr_fb *fb, const sr_gauge *g, int state, u8 c1, u8 c2);

/* CARS.LZS frames are stored column-major: 30 columns of 24 pixels. The game
 * draws 29 columns (func_325B). Pixel 0 is transparent. */
#define SR_CAR_FRAME_W 30
#define SR_CAR_FRAME_H 24
#define SR_CAR_DRAW_W  29
#define SR_CAR_FRAMES  77
void sr_fb_blit_car(sr_fb *fb, const sr_image *cars, int frame, int x, int y);

/* What one frame shows. z selects the view: rows ship_row+7 .. ship_row-3 and the 1/8-row phase. */
typedef struct {
    int level;
    i32 z;                                  /* 16.16 rows */
    int fuel_state, oxy_state, speed_state; /* gauge state, -1 = none */
    int ship_frame;                         /* CARS.LZS frame, -1 to hide */
    int ship_x, ship_y;                     /* top-left of the sprite on screen */
    int shadow;                             /* height above the surface in pixels, -1 if hidden */
    int assist, warning;
    int show_backdrop, show_road, show_dash;
} sr_scene;

/* The road as func_2D1F draws it: TREKDAT lists for the 11 visible rows, columns 0-3
 * mirrored for 6-4, the ship sprite between the two halves of its own row. */
void sr_render_road(sr_fb *fb, const sr_level *lv, const sr_trekdat *trek, const sr_scene *s,
                    const sr_image *cars);
void sr_render_scene(sr_fb *fb, const sr_assets *a, const sr_scene *s);
void sr_scene_palette(sr_fb *fb, const sr_assets *a, int level);

#endif
