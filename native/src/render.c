#include "render.h"
#include "sim.h"

#include <stdlib.h>
#include <string.h>

void sr_fb_clear(sr_fb *fb, u8 c) {
    memset(fb->px, c, sizeof fb->px);
}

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

static void palette_lut(const sr_fb *fb, u32 lut[256]) {
    for (int i = 0; i < 256; i++) {
        /* 6-bit DAC -> 8-bit, the usual (v << 2) | (v >> 4) expansion */
        u32 r = fb->pal[i][0], g = fb->pal[i][1], b = fb->pal[i][2];
        r = (r << 2) | (r >> 4);
        g = (g << 2) | (g >> 4);
        b = (b << 2) | (b >> 4);
        lut[i] = 0xFF000000u | (r << 16) | (g << 8) | b;
    }
}

void sr_fb_to_xrgb(const sr_fb *fb, u32 *out) {
    u32 lut[256];
    palette_lut(fb, lut);
    for (size_t i = 0; i < sizeof fb->px; i++)
        out[i] = lut[fb->px[i]];
}

static int car_pixel(u8 index) {
    return index > SR_PALBASE_CARS && index < SR_PALBASE_DASH;
}

/* Preserve the centre of every pixel. In sprite mode only round contours
 * belonging to the ship and explosions. Leave the VGA dithering alone. */
void sr_scale3x(const sr_fb *fb, u32 *out, int sprites_only) {
    u32 lut[256];
    palette_lut(fb, lut);
    const int stride = SR_SCREEN_W * 3;
    for (int y = 0; y < SR_SCREEN_H; y++) {
        const u8 *mid = fb->px + y * SR_SCREEN_W;
        const u8 *top = y ? mid - SR_SCREEN_W : mid;
        const u8 *bot = y + 1 < SR_SCREEN_H ? mid + SR_SCREEN_W : mid;
        for (int x = 0; x < SR_SCREEN_W; x++) {
            int l = x ? x - 1 : x, r = x + 1 < SR_SCREEN_W ? x + 1 : x;
            u8 a = top[l], b = top[x], c = top[r], d = mid[l], e = mid[x], f = mid[r];
            u8 g = bot[l], h = bot[x], i = bot[r];
            u32 *p = out + (y * stride + x) * 3;
            for (int j = 0; j < 3; j++)
                p[j * stride] = p[j * stride + 1] = p[j * stride + 2] = lut[e];
            if (b == h || d == f) continue;
            if (sprites_only && !car_pixel(e)) {
                if (car_pixel(b) && b == d) p[0] = lut[b];
                if (car_pixel(b) && b == f) p[2] = lut[b];
                if (car_pixel(h) && h == d) p[2 * stride] = lut[h];
                if (car_pixel(h) && h == f) p[2 * stride + 2] = lut[h];
                continue;
            }
            if (d == b) p[0] = lut[d];
            if ((d == b && e != c) || (b == f && e != a)) p[1] = lut[b];
            if (b == f) p[2] = lut[f];
            if ((d == b && e != g) || (d == h && e != a)) p[stride] = lut[d];
            if ((b == f && e != i) || (h == f && e != c)) p[stride + 2] = lut[f];
            if (d == h) p[2 * stride] = lut[d];
            if ((d == h && e != i) || (h == f && e != g)) p[2 * stride + 1] = lut[h];
            if (h == f) p[2 * stride + 2] = lut[f];
        }
    }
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
            fb->px[dy * SR_SCREEN_W + dx] = (u8)(v ? palbase + v : 0);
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
        for (int i = x0; i < x1; i++)
            fb->px[j * SR_SCREEN_W + i] = c;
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

void sr_fb_blit_car(sr_fb *fb, const sr_image *cars, int frame, int x, int y) {
    if (!cars || !cars->pix || frame < 0 || frame >= SR_CAR_FRAMES ||
        (size_t)cars->w * cars->h < (size_t)(frame + 1) * SR_CAR_FRAME_W * SR_CAR_FRAME_H)
        return;
    const u8 *src = cars->pix + (size_t)frame * SR_CAR_FRAME_W * SR_CAR_FRAME_H;
    for (int c = 0; c < SR_CAR_DRAW_W; c++)
        for (int r = 0; r < SR_CAR_FRAME_H; r++) {
            u8 v = src[c * SR_CAR_FRAME_H + r];
            int dx = x + c, dy = y + r;
            /* The DOS sprite mask at 32C1 ends at scanline 137. The black
             * gaps in the gauge artwork below it must never reveal the ship. */
            if (!v || dx < 0 || dx >= SR_SCREEN_W || dy < 0 || dy >= SR_WORLD_H) continue;
            fb->px[dy * SR_SCREEN_W + dx] = (u8)(SR_PALBASE_CARS + v);
        }
}

/* ---- road (func_2D1F and the per-tile routines at DS:0BAF) ------------- */

/* DS:0352: list colour -> DAC index for the normal (left) and mirrored (right) filler. */
static const u8 colour_map[74][2] = {
    {0, 0},   {1, 1},   {2, 2},   {3, 3},   {4, 4},   {5, 5},   {6, 6},   {7, 7},   {8, 8},   {9, 9},
    {10, 10}, {11, 11}, {12, 12}, {13, 13}, {14, 14}, {15, 15}, {16, 16}, {17, 17}, {18, 18}, {19, 19},
    {20, 20}, {21, 21}, {22, 22}, {23, 23}, {24, 24}, {25, 25}, {26, 26}, {27, 27}, {28, 28}, {29, 29},
    {30, 30}, {31, 46}, {32, 47}, {33, 48}, {34, 49}, {35, 50}, {36, 51}, {37, 52}, {38, 53}, {39, 54},
    {40, 55}, {41, 56}, {42, 57}, {43, 58}, {44, 59}, {45, 60}, {46, 0},  {47, 0},  {48, 0},  {49, 0},
    {50, 0},  {51, 0},  {52, 0},  {53, 0},  {54, 0},  {55, 0},  {56, 0},  {57, 0},  {58, 0},  {59, 0},
    {60, 0},  {61, 61}, {62, 62}, {63, 64}, {64, 0},  {65, 65}, {66, 66}, {67, 67}, {71, 70}, {70, 69},
    {69, 68}, {68, 69}, {69, 70}, {70, 71}};

typedef struct {
    sr_fb *fb;
    const sr_level *lv;
    const sr_trekphase *ph;
    int row;    /* tile row being drawn */
    int col;    /* tile column being drawn */
    int mirror; /* 0: func_3153, 1: func_3190 */
    u16 tile, nbr, near;
} roadctx;

static u16 tile_at(const sr_level *lv, int row, int col) {
    if (row < 0 || row >= lv->rows || col < 0 || col >= SR_ROAD_W) return 0;
    return lv->tile[row][col];
}

/* func_3153 / func_3190: one list, colour taken from the list (possibly patched). */
static void fill(roadctx *c, int li, int colour) {
    const sr_treklist *l = &c->ph->list[li];
    if (colour < 0) colour = l->colour;
    u8 dac = colour_map[colour > 73 ? 0 : colour][c->mirror];
    int y = SR_ROAD_Y + l->base / SR_SCREEN_W;
    int bx = l->base % SR_SCREEN_W;
    const u8 *sp = c->ph->spans + (size_t)l->first * 2;
    for (int i = 0; i < l->count; i++, y++, sp += 2) {
        int left = sp[0], count = sp[1];
        if (y < 0 || y >= SR_WORLD_H) continue;
        int x0 = c->mirror ? bx + left - count : bx - left;
        int x1 = x0 + count; /* exclusive */
        if (x0 < 0) x0 = 0;
        if (x1 > SR_SCREEN_W) x1 = SR_SCREEN_W;
        if (x1 > x0) memset(c->fb->px + y * SR_SCREEN_W + x0, dac, (size_t)(x1 - x0));
    }
}

/* func_2E6C: floor top, the side toward the road centre, the front. */
static void draw_floor(roadctx *c, const u16 *e) {
    int nib = c->tile & 0xF;
    if (!nib) return;
    int k = e[0];
    fill(c, k++, nib);
    if ((c->nbr & 0xF) == 0) fill(c, k, nib + 0x1E);
    k++;
    if ((c->near & 0xF) == 0) fill(c, k, nib + 0xF);
}

static int top_colour(u16 tile) {
    int t = (tile >> 4) & 0xF;
    return t ? t : 0x3D;
}

static void draw_tile(roadctx *c, const u16 *e) {
    int nearhi = c->near >> 8, nbrhi = c->nbr >> 8;
    int k;
    switch ((c->tile >> 8) & 0xF) {
    case 0: draw_floor(c, e); break;
    case 1: /* func_3059: round pipe */
        draw_floor(c, e);
        if (nearhi < 1) fill(c, e[1], 0x43);
        k = e[4];
        for (int i = 0; i < 6; i++)
            fill(c, k++, -1);
        if (nearhi < 1) {
            fill(c, k++, -1);
            fill(c, k, -1);
        }
        break;
    case 2: /* func_2EBB: half block */
        draw_floor(c, e);
        if (nearhi < 2) fill(c, e[3], -1);
        k = e[2];
        fill(c, k++, top_colour(c->tile));
        if (nbrhi < 2) fill(c, k, -1);
        break;
    case 3: /* func_2EFD: half block with a pipe through it */
        draw_floor(c, e);
        if (nearhi < 2) fill(c, e[1], 0x41);
        k = e[2];
        fill(c, k++, top_colour(c->tile));
        if (nbrhi < 2) fill(c, k, -1);
        if (nearhi < 2) {
            k = e[3] + 1;
            fill(c, k++, -1);
            fill(c, k, -1);
        }
        break;
    case 4: /* func_2F58: full block */
        draw_floor(c, e);
        if (nearhi < 2) fill(c, e[3], -1);
        k = e[2] + 1;
        if (nbrhi < 2) fill(c, k, -1);
        k = e[5];
        fill(c, k++, top_colour(c->tile));
        if (nbrhi < 4) fill(c, k, -1);
        k++;
        if (nearhi < 4) fill(c, k, -1);
        break;
    case 5: /* func_2FCC: full block with a pipe through it */
        draw_floor(c, e);
        if (nearhi < 2) fill(c, e[1], 0x41);
        k = e[2] + 1;
        if (nbrhi < 2) fill(c, k, -1);
        if (nearhi < 2) {
            k = e[3] + 1;
            fill(c, k++, -1);
            fill(c, k, -1);
        }
        k = e[5];
        fill(c, k++, top_colour(c->tile));
        if (nbrhi < 4) fill(c, k, -1);
        k++;
        if (nearhi < 4) fill(c, k, -1);
        break;
    default: break; /* func_3AC9: ret */
    }
}

/* One table row (4 column slots) in both passes: columns 0-3 left-to-right
 * with the normal filler, then 6-3 with the mirrored one. */
static void draw_row(roadctx *c, int entry0) {
    for (int pass = 0; pass < 2; pass++) {
        c->mirror = pass;
        for (int k = 0; k < 4; k++) {
            int col = pass ? 6 - k : k;
            c->col = col;
            c->tile = tile_at(c->lv, c->row, col);
            c->nbr = tile_at(c->lv, c->row, pass ? col - 1 : col + 1);
            c->near = tile_at(c->lv, c->row - 1, col);
            draw_tile(c, c->ph->entry[entry0 + k]);
        }
    }
}

/* func_33FD shades floor and block tops. Project the player's own sprite
 * into the nine-row footprint, since the DOS shadow masks live in the EXE. */
static void draw_shadow(sr_fb *fb, const sr_scene *s, const sr_image *cars) {
    if (s->shadow < 0 || s->shadow >= 25 || s->ship_frame < 0 || s->ship_frame >= SR_CAR_FRAMES || !cars ||
        !cars->pix || cars->w * cars->h < SR_CAR_FRAMES * SR_CAR_FRAME_W * SR_CAR_FRAME_H)
        return;
    /* A stable footprint, independent of exhaust flicker and nose pitch. */
    if (s->ship_frame < 14) return;
    int hull = 14 + (s->ship_frame - 14) / 9 * 9;
    const u8 *src = cars->pix + hull * SR_CAR_FRAME_W * SR_CAR_FRAME_H;
    int scale = 5 - s->shadow / 5;
    for (int i = 0; i < SR_CAR_DRAW_W; i++) {
        int x = s->ship_x + 14 + (i - 14) * scale / 5;
        if (x < 0 || x >= SR_SCREEN_W) continue;
        for (int j = 0; j < SR_CAR_FRAME_H; j++) {
            if (!src[i * SR_CAR_FRAME_H + j]) continue;
            int y = s->ship_y + 20 + s->shadow + (j - 15) * scale / 10;
            if (y < 0 || y >= SR_WORLD_H) continue;
            u8 *p = &fb->px[y * SR_SCREEN_W + x];
            if (*p == 61)
                *p = 64;
            else if (*p > 0 && *p < 16)
                *p += 45;
        }
    }
}

void sr_render_road(sr_fb *fb, const sr_level *lv, const sr_trekdat *trek, const sr_scene *s,
                    const sr_image *cars) {
    if (!trek->loaded || s->z < 0) return;
    u32 z8 = (u32)s->z >> 13;
    int ship_row = (int)(z8 >> 3);
    roadctx c = {fb, lv, &trek->phase[z8 & 7], 0, 0, 0, 0, 0, 0};
    for (int r = 0; r < SR_TREK_ROWS; r++) {
        c.row = ship_row + 7 - r;
        if (r == 7) {
            /* the ship's own row: the part behind the ship, the sprite, the part in front */
            draw_row(&c, 44);
            draw_shadow(fb, s, cars);
            if (s->ship_frame >= 0) sr_fb_blit_car(fb, cars, s->ship_frame, s->ship_x, s->ship_y);
            draw_row(&c, 48);
        } else {
            draw_row(&c, r * 4);
        }
    }
}

/* ---- full scene ------------------------------------------------------- */

void sr_scene_palette(sr_fb *fb, const sr_assets *a, int level) {
    memset(fb->pal, 0, sizeof fb->pal);
    if (level >= 0 && level < a->nlevels)
        sr_fb_set_pal(fb, SR_PALBASE_LEVEL, a->level[level].pal, SR_PAL_COUNT);
    int w = sr_level_world(level);
    sr_fb_set_image_pal(fb, SR_PALBASE_WORLD, sr_imageset_first(&a->world[w]));
    sr_fb_set_image_pal(fb, SR_PALBASE_DASH, sr_imageset_first(&a->dashboard));
    sr_fb_set_image_pal(fb, SR_PALBASE_CARS, sr_imageset_first(&a->cars));
}

/* The glass in DASHBRD already contains unlit segmented digits and IDLE.
 * Paint only the lit strokes and the changing status panel. */
static void instruments(sr_fb *fb, const sr_level *lv, const sr_scene *s) {
    static const u8 digits[] = {0x3f, 6, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 7, 0x7f, 0x6f};
    int g = sr_gravity_display(lv);
    for (int x = 111; g > 0 && x >= 96; x -= 5, g /= 10) {
        int mask = digits[g % 10];
        for (int i = 0; i < 7; i++) {
            if (!(mask & (1 << i))) continue;
            static const u8 dx[] = {0, 3, 3, 0, 0, 0, 0}, dy[] = {0, 0, 2, 4, 2, 0, 2};
            int bar = i == 0 || i == 3 || i == 6;
            sr_fb_fill_rect(fb, x + dx[i], 156 + dy[i], bar ? 4 : 1, bar ? 1 : 3, 0);
        }
    }
    if (s->assist) {
        /* 26x5 LCD reads IN USE when Jump-O-Master intervenes. */
        static const u8 strokes[5][5] = {
            {8, 8, 8, 8, 8}, {14, 9, 9, 9, 9}, {9, 9, 9, 9, 15}, {15, 8, 15, 1, 15}, {15, 8, 14, 8, 15}};
        static const int dx[] = {0, 2, 12, 17, 22};
        sr_fb_fill_rect(fb, 203, 156, 26, 5, 98);
        for (int i = 0; i < 5; i++)
            for (int y = 0; y < 5; y++)
                for (int x = 0; x < 4; x++)
                    if (strokes[i][y] & (8 >> x)) fb->px[(156 + y) * 320 + 203 + dx[i] + x] = 0;
    }
    /* func_1218: fill the vertical run through y=143 inside each progress column. */
    int step = ((lv->rows - 3) * 65536) / 30;
    int progress = step > 0 && s->z > (3 << 16) ? (s->z - (3 << 16)) / step : 0;
    for (int x = 42; x < 71 && x - 42 < progress; x++) {
        u8 colour = fb->px[143 * 320 + x];
        int y = 143;
        while (y > SR_DASH_Y && fb->px[(y - 1) * 320 + x] == colour)
            y--;
        for (; y < 200 && fb->px[y * 320 + x] == colour; y++)
            fb->px[y * 320 + x] = 96;
    }
    if (s->warning == SR_STATE_NO_FUEL || s->warning == SR_STATE_NO_OXYGEN) {
        int fuel = s->warning == SR_STATE_NO_FUEL;
        int pos = fuel ? 169 * 320 + 155 : 161 * 320 + 160;
        for (int y = 0; y < (fuel ? 5 : 7); y++)
            for (int x = 0; x < (fuel ? 16 : 7); x++) {
                u8 *p = &fb->px[pos + y * 320 + x];
                if (*p == 99 || *p == 100) *p = (u8)(199 - *p);
            }
    }
}

void sr_render_scene(sr_fb *fb, const sr_assets *a, const sr_scene *s) {
    sr_fb_clear(fb, 0);

    if (s->show_backdrop) {
        const sr_image *bg = sr_imageset_first(&a->world[sr_level_world(s->level)]);
        sr_fb_blit(fb, bg, 0, 0, SR_PALBASE_WORLD, -1);
    }
    const sr_image *cars = sr_imageset_first(&a->cars);
    if (s->show_road && s->level >= 0 && s->level < a->nlevels)
        sr_render_road(fb, &a->level[s->level], &a->trekdat, s, cars);
    else if (s->ship_frame >= 0)
        sr_fb_blit_car(fb, cars, s->ship_frame, s->ship_x, s->ship_y);

    if (s->show_dash && s->level >= 0 && s->level < a->nlevels) {
        sr_fb_blit(fb, sr_imageset_first(&a->dashboard), 0, SR_DASH_Y, SR_PALBASE_DASH, 0);
        /* Each entry is one additional segment, not a whole needle (func_12F8). */
        for (int i = 0; i <= s->fuel_state; i++)
            sr_fb_draw_gauge(fb, &a->fuel, i, 94, 95);
        for (int i = 0; i <= s->oxy_state; i++)
            sr_fb_draw_gauge(fb, &a->oxygen, i, 94, 95);
        for (int i = 0; i <= s->speed_state; i++)
            sr_fb_draw_gauge(fb, &a->speed, i, 94, 95);
        instruments(fb, &a->level[s->level], s);
    }
}
