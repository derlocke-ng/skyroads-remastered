#include "render.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

void sr_fb_clear(sr_fb *fb, u8 c) { memset(fb->px, c, sizeof fb->px); }

void sr_fb_set_pal(sr_fb *fb, int base, const u8 (*pal)[3], int n) {
    for (int i = 0; i < n && base + i < 256; i++) {
        fb->pal[base + i][0] = pal[i][0];
        fb->pal[base + i][1] = pal[i][1];
        fb->pal[base + i][2] = pal[i][2];
    }
}

void sr_fb_set_image_pal(sr_fb *fb, int base, const sr_image *img) {
    if (img) sr_fb_set_pal(fb, base, img->pal, img->ncolors);
}

void sr_fb_to_xrgb(const sr_fb *fb, u32 *out) {
    u32 lut[256];
    for (int i = 0; i < 256; i++) {
        /* 6-bit DAC -> 8-bit, the usual (v << 2) | (v >> 4) expansion */
        u32 r = fb->pal[i][0], g = fb->pal[i][1], b = fb->pal[i][2];
        r = (r << 2) | (r >> 4);
        g = (g << 2) | (g >> 4);
        b = (b << 2) | (b >> 4);
        lut[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    for (size_t i = 0; i < sizeof fb->px; i++) out[i] = lut[fb->px[i]];
}

void sr_fb_blit_sub(sr_fb *fb, const sr_image *img, int sx, int sy, int w, int h, int x, int y, int palbase,
                    int transparent) {
    if (!img || !img->pix) return;
    for (int j = 0; j < h; j++) {
        int dy = y + j, iy = sy + j;
        if (dy < 0 || dy >= SR_SCREEN_H || iy < 0 || iy >= img->h) continue;
        for (int i = 0; i < w; i++) {
            int dx = x + i, ix = sx + i;
            if (dx < 0 || dx >= SR_SCREEN_W || ix < 0 || ix >= img->w) continue;
            int v = img->pix[(size_t)iy * img->w + ix];
            if (v == transparent) continue;
            fb->px[dy * SR_SCREEN_W + dx] = (u8)(palbase + v);
        }
    }
}

void sr_fb_blit(sr_fb *fb, const sr_image *img, int x, int y, int palbase, int transparent) {
    if (img) sr_fb_blit_sub(fb, img, 0, 0, img->w, img->h, x, y, palbase, transparent);
}

void sr_fb_fill_rect(sr_fb *fb, int x, int y, int w, int h, u8 c) {
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > SR_SCREEN_W ? SR_SCREEN_W : x + w;
    int y1 = y + h > SR_SCREEN_H ? SR_SCREEN_H : y + h;
    for (int j = y0; j < y1; j++)
        for (int i = x0; i < x1; i++) fb->px[j * SR_SCREEN_W + i] = c;
}

void sr_fb_fill_poly(sr_fb *fb, const int *xy, int n, u8 c, int clip_bottom) {
    if (n < 3) return;
    int ymin = xy[1], ymax = xy[1];
    for (int i = 1; i < n; i++) {
        if (xy[i * 2 + 1] < ymin) ymin = xy[i * 2 + 1];
        if (xy[i * 2 + 1] > ymax) ymax = xy[i * 2 + 1];
    }
    if (ymin < 0) ymin = 0;
    if (ymax >= clip_bottom) ymax = clip_bottom - 1;
    if (ymax >= SR_SCREEN_H) ymax = SR_SCREEN_H - 1;
    for (int y = ymin; y <= ymax; y++) {
        int xl = SR_SCREEN_W, xr = -1;
        for (int i = 0; i < n; i++) {
            int x0 = xy[i * 2], y0 = xy[i * 2 + 1];
            int x1 = xy[((i + 1) % n) * 2], y1 = xy[((i + 1) % n) * 2 + 1];
            if (y0 == y1) {
                if (y == y0) {
                    if (x0 < xl) xl = x0;
                    if (x1 < xl) xl = x1;
                    if (x0 > xr) xr = x0;
                    if (x1 > xr) xr = x1;
                }
                continue;
            }
            if (y < (y0 < y1 ? y0 : y1) || y > (y0 < y1 ? y1 : y0)) continue;
            int x = x0 + (int)((long)(y - y0) * (x1 - x0) / (y1 - y0));
            if (x < xl) xl = x;
            if (x > xr) xr = x;
        }
        if (xr < xl) continue;
        if (xl < 0) xl = 0;
        if (xr >= SR_SCREEN_W) xr = SR_SCREEN_W - 1;
        memset(fb->px + y * SR_SCREEN_W + xl, c, (size_t)(xr - xl + 1));
    }
}

void sr_fb_draw_gauge(sr_fb *fb, const sr_gauge *g, int state, u8 c1, u8 c2) {
    if (!g->data || g->n == 0) return;
    if (state < 0) state = 0;
    if (state >= g->n) state = g->n - 1;
    const sr_gauge_state *s = &g->st[state];
    for (int j = 0; j < s->h; j++)
        for (int i = 0; i < s->w; i++) {
            int m = s->mask[j * s->w + i];
            if (!m) continue;
            int x = s->x + i, y = s->y + j;
            if (x < 0 || x >= SR_SCREEN_W || y < 0 || y >= SR_SCREEN_H) continue;
            fb->px[y * SR_SCREEN_W + x] = m == 1 ? c1 : c2;
        }
}

/* ---- road ------------------------------------------------------------- */

/*
 * Stand-in projection. The original's screen geometry is baked into
 * TREKDAT.LZS; these constants were picked so the near row ends just above
 * the dashboard and the far row at the backdrop's horizon.
 */
#define PROJ_FX 110.0
#define PROJ_FY 92.0 /* FX / 1.2: mode 13h pixels are 1.2x taller than wide */
#define PROJ_HORIZON 98.0
#define PROJ_NEAR 0.55
#define FLOOR_SLAB 0.18 /* thickness of the thin floor block */
#define FULL_H 1.0
#define HALF_H 0.5

typedef struct {
    double cx, cy, cz;
} view;

static int project(const view *v, double x, double y, double z, int *sx, int *sy) {
    double dz = z - v->cz;
    if (dz < PROJ_NEAR) return 0;
    *sx = (int)floor(160.0 + PROJ_FX * (x - v->cx) / dz + 0.5);
    *sy = (int)floor(PROJ_HORIZON - PROJ_FY * (y - v->cy) / dz + 0.5);
    return 1;
}

int sr_project(const sr_camera *cam, double x, double y, double z, int *sx, int *sy) {
    view v = {cam->x / 65536.0, cam->y / 65536.0, cam->z / 65536.0};
    return project(&v, x, y, z, sx, sy);
}

static void quad(sr_fb *fb, const view *v, const double p[4][3], u8 c) {
    int xy[8];
    for (int i = 0; i < 4; i++)
        if (!project(v, p[i][0], p[i][1], p[i][2], &xy[i * 2], &xy[i * 2 + 1])) return;
    sr_fb_fill_poly(fb, xy, 4, c, SR_DASH_Y);
}

/* Axis-aligned box [x0,x1] x [y0,y1] x [z0,z1] with per-face colours (0 = skip). */
static void box(sr_fb *fb, const view *v, double x0, double x1, double y0, double y1, double z0, double z1, u8 top,
                u8 front, u8 left, u8 right) {
    if (z1 - v->cz < PROJ_NEAR) return;
    if (z0 - v->cz < PROJ_NEAR) z0 = v->cz + PROJ_NEAR;
    double p[4][3];
    if (top && v->cy > y1) {
        double q[4][3] = {{x0, y1, z0}, {x1, y1, z0}, {x1, y1, z1}, {x0, y1, z1}};
        memcpy(p, q, sizeof p);
        quad(fb, v, p, top);
    }
    if (right && v->cx > x1) {
        double q[4][3] = {{x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {x1, y0, z1}};
        memcpy(p, q, sizeof p);
        quad(fb, v, p, right);
    }
    if (left && v->cx < x0) {
        double q[4][3] = {{x0, y0, z0}, {x0, y1, z0}, {x0, y1, z1}, {x0, y0, z1}};
        memcpy(p, q, sizeof p);
        quad(fb, v, p, left);
    }
    if (front) {
        double q[4][3] = {{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0}};
        memcpy(p, q, sizeof p);
        quad(fb, v, p, front);
    }
}

static u8 col(int palbase, int entry1) { return (u8)(palbase + entry1 - 1); }

static void draw_tile(sr_fb *fb, const view *v, u16 t, int c, int r, int palbase) {
    double x0 = c, x1 = c + 1, z0 = r, z1 = r + 1;
    int bottom = SR_TILE_BOTTOM(t), topc = SR_TILE_TOP(t);

    if (bottom) {
        box(fb, v, x0, x1, -FLOOR_SLAB, 0.0, z0, z1, col(palbase, SR_PAL_FLOOR_TOP + bottom - 1),
            col(palbase, SR_PAL_FLOOR_FRONT + bottom - 1), col(palbase, SR_PAL_FLOOR_LEFT + bottom - 1),
            col(palbase, SR_PAL_FLOOR_RIGHT + bottom - 1));
    }

    int full = t & SR_TILE_FULL, half = t & SR_TILE_HALF, tunnel = t & SR_TILE_TUNNEL;
    if (!(full || half || tunnel)) return;

    u8 ctop, cfront, cleft, cright;
    if (topc) {
        ctop = col(palbase, SR_PAL_FLOOR_TOP + topc - 1);
        cfront = col(palbase, SR_PAL_FLOOR_FRONT + topc - 1);
        cleft = col(palbase, SR_PAL_FLOOR_LEFT + topc - 1);
        cright = col(palbase, SR_PAL_FLOOR_RIGHT + topc - 1);
    } else {
        ctop = col(palbase, SR_PAL_TOP_TOP);
        cfront = col(palbase, SR_PAL_TOP_FRONT);
        cleft = col(palbase, SR_PAL_TOP_LEFT);
        cright = col(palbase, SR_PAL_TOP_RIGHT);
    }

    if (tunnel && !(full || half)) {
        /* round pipe: drawn as a box in the pipe colours with a hole in the front face */
        box(fb, v, x0, x1, 0.0, FULL_H, z0, z1, col(palbase, SR_PAL_PIPE_TOP), col(palbase, SR_PAL_PIPE_FRONT),
            col(palbase, SR_PAL_PIPE_SIDE), col(palbase, SR_PAL_PIPE_SIDE));
        box(fb, v, x0 + 0.12, x1 - 0.12, 0.0, FULL_H - 0.12, z0, z0, 0, col(palbase, SR_PAL_PIPE_INSIDE), 0, 0);
        return;
    }

    double h = full ? FULL_H : HALF_H;
    box(fb, v, x0, x1, 0.0, h, z0, z1, ctop, cfront, cleft, cright);
    if (tunnel) {
        /* flat-topped pipe: block with an inside */
        box(fb, v, x0 + 0.12, x1 - 0.12, 0.0, h - 0.12, z0, z0, 0, col(palbase, SR_PAL_TOP_INSIDE), 0, 0);
    }
}

void sr_render_road(sr_fb *fb, const sr_level *lv, const sr_camera *cam, int palbase) {
    view v = {cam->x / 65536.0, cam->y / 65536.0, cam->z / 65536.0};
    int first = (int)floor(v.cz);
    if (first < 0) first = 0;
    int last = first + SR_VIEW_ROWS;
    if (last > lv->rows) last = lv->rows;
    int camcol = (int)floor(v.cx);

    for (int r = last - 1; r >= first; r--) {
        /* outer columns first so the faces that look toward the camera stay on top */
        int order[SR_ROAD_W], n = 0;
        for (int d = SR_ROAD_W; d >= 0; d--) {
            int l = camcol - d, rr = camcol + d;
            if (l >= 0 && l < SR_ROAD_W) order[n++] = l;
            if (d && rr >= 0 && rr < SR_ROAD_W) order[n++] = rr;
        }
        for (int i = 0; i < n; i++) {
            int c = order[i];
            u16 t = lv->tile[r][c];
            if (t) draw_tile(fb, &v, t, c, r, palbase);
        }
    }
}

/* ---- full scene ------------------------------------------------------- */

void sr_scene_palette(sr_fb *fb, const sr_assets *a, int level) {
    memset(fb->pal, 0, sizeof fb->pal);
    if (level >= 0 && level < a->nlevels) sr_fb_set_pal(fb, SR_PALBASE_LEVEL, a->level[level].pal, SR_PAL_COUNT);
    int w = sr_level_world(level);
    sr_fb_set_image_pal(fb, SR_PALBASE_WORLD, sr_imageset_first(&a->world[w]));
    sr_fb_set_image_pal(fb, SR_PALBASE_DASH, sr_imageset_first(&a->dashboard));
    sr_fb_set_image_pal(fb, SR_PALBASE_CARS, sr_imageset_first(&a->cars));
}

void sr_render_scene(sr_fb *fb, const sr_assets *a, const sr_scene *s) {
    sr_fb_clear(fb, SR_PALBASE_LEVEL); /* level entry 1 is always black */

    if (s->show_backdrop) {
        const sr_image *bg = sr_imageset_first(&a->world[sr_level_world(s->level)]);
        sr_fb_blit(fb, bg, 0, 0, SR_PALBASE_WORLD, -1);
    }
    if (s->show_road && s->level >= 0 && s->level < a->nlevels)
        sr_render_road(fb, &a->level[s->level], &s->cam, SR_PALBASE_LEVEL);

    if (s->ship_frame >= 0) {
        const sr_image *cars = sr_imageset_first(&a->cars);
        sr_fb_blit_sub(fb, cars, 0, s->ship_frame * SR_CAR_FRAME_H, SR_CAR_FRAME_W, SR_CAR_FRAME_H, s->ship_x,
                       s->ship_y, SR_PALBASE_CARS, 0);
    }

    if (s->show_dash) {
        sr_fb_blit(fb, sr_imageset_first(&a->dashboard), 0, SR_DASH_Y, SR_PALBASE_DASH, -1);
        /* needle colours: unknown until read from the EXE; dark/bright dashboard entries for now */
        u8 dark = SR_PALBASE_DASH + 1, bright = SR_PALBASE_DASH + 49;
        if (s->fuel_state >= 0) sr_fb_draw_gauge(fb, &a->fuel, s->fuel_state, dark, bright);
        if (s->oxy_state >= 0) sr_fb_draw_gauge(fb, &a->oxygen, s->oxy_state, dark, bright);
        if (s->speed_state >= 0) sr_fb_draw_gauge(fb, &a->speed, s->speed_state, dark, bright);
    }
}
