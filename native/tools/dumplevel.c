/*
 * dumplevel — headless renderer for regression tests and the ground-truth diff.
 *
 *   dumplevel <gamedir> <level> <out.ppm> [X,Y,Z] [--no-dash] [--no-backdrop]
 *   dumplevel <gamedir> <level> <out.ppm> --demo N   DEMO.REC replayed for N ticks (level 0)
 *   dumplevel <gamedir> --map <level> <out.ppm>      top-down tile map, 1 tile = 4x4 px
 *
 * Writes a binary PPM and, next to it, a .pgm with the raw palette indices.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "game.h"
#include "render.h"

static void write_ppm(const char *path, const sr_fb *fb, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) sr_die("cannot write %s", path);
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++) {
        const u8 *c = fb->pal[fb->px[i]];
        u8 rgb[3] = {(u8)((c[0] << 2) | (c[0] >> 4)), (u8)((c[1] << 2) | (c[1] >> 4)), (u8)((c[2] << 2) | (c[2] >> 4))};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void write_pgm(const char *path, const sr_fb *fb, int w, int h) {
    FILE *f = fopen(path, "wb");
    if (!f) sr_die("cannot write %s", path);
    fprintf(f, "P5\n%d %d\n255\n", w, h);
    fwrite(fb->px, 1, (size_t)w * h, f);
    fclose(f);
}

static void pgm_name(char *out, size_t cap, const char *ppm) {
    snprintf(out, cap, "%s", ppm);
    size_t n = strlen(out);
    if (n > 4 && !strcmp(out + n - 4, ".ppm")) strcpy(out + n - 4, ".pgm");
    else snprintf(out, cap, "%s.pgm", ppm);
}

/* Top-down map: one 4x4 cell per tile, floor colour, block type as a marker. */
static void render_map(sr_fb *fb, const sr_level *lv, int *w, int *h) {
    *w = SR_ROAD_W * 4;
    *h = lv->rows * 4;
    if (*h > SR_SCREEN_H * SR_SCREEN_W / *w) *h = SR_SCREEN_H * SR_SCREEN_W / *w;
    memset(fb->px, 0, sizeof fb->px);
    for (int r = 0; r < lv->rows && r * 4 < *h; r++)
        for (int c = 0; c < SR_ROAD_W; c++) {
            u16 t = lv->tile[r][c];
            int b = SR_TILE_BOTTOM(t), tc = SR_TILE_TOP(t);
            u8 floor = b ? (u8)(SR_PAL_FLOOR_TOP + b - 2) : 0;
            u8 top = tc ? (u8)(SR_PAL_FLOOR_FRONT + tc - 2) : (u8)(SR_PAL_TOP_TOP - 1);
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    u8 v = floor;
                    if (t & SR_TILE_FULL) v = top;
                    else if (t & SR_TILE_HALF) v = (i + j) & 1 ? top : floor;
                    if ((t & SR_TILE_TUNNEL) && i >= 1 && i <= 2 && j >= 1 && j <= 2) v = SR_PAL_PIPE_INSIDE - 1;
                    fb->px[((lv->rows - 1 - r) * 4 + j) * *w + c * 4 + i] = v;
                }
        }
}

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: dumplevel <gamedir> <level> <out.ppm> [X,Y,Z] [--no-dash] [--no-backdrop]\n"
                        "       dumplevel <gamedir> --map <level> <out.ppm>\n");
        return 2;
    }
    sr_assets a;
    if (!sr_assets_open(&a, argv[1])) return 1;

    static sr_fb fb;
    char pgm[SR_PATH_MAX];

    if (!strcmp(argv[2], "--map")) {
        if (argc < 5) return 2;
        int level = atoi(argv[3]);
        if (level < 0 || level >= a.nlevels) sr_die("no level %d", level);
        int w, h;
        sr_scene_palette(&fb, &a, level);
        render_map(&fb, &a.level[level], &w, &h);
        write_ppm(argv[4], &fb, w, h);
        pgm_name(pgm, sizeof pgm, argv[4]);
        write_pgm(pgm, &fb, w, h);
        sr_assets_close(&a);
        return 0;
    }

    int level = atoi(argv[2]);
    if (level < 0 || level >= a.nlevels) sr_die("no level %d", level);
    sr_game g;
    sr_game_start(&g, &a.level[level], level, SR_MODE_FLY);
    for (int i = 4; i < argc; i++)
        if (!strcmp(argv[i], "--demo") && i + 1 < argc) {
            int n = atoi(argv[++i]);
            sr_game_start(&g, &a.level[level], level, SR_MODE_DEMO);
            while (n-- > 0 && !g.over) sr_game_tick(&g, &a.level[level], &a, 0);
        }
    sr_scene s;
    sr_game_scene(&g, &a, &s);
    for (int i = 4; i < argc; i++) {
        double x, y, z;
        if (!strcmp(argv[i], "--demo")) i++;
        else if (!strcmp(argv[i], "--no-dash")) s.show_dash = 0;
        else if (!strcmp(argv[i], "--no-backdrop")) s.show_backdrop = 0;
        else if (sscanf(argv[i], "%lf,%lf,%lf", &x, &y, &z) == 3) {
            s.cam.x = SR_FIX(x);
            s.cam.y = SR_FIX(y);
            s.cam.z = SR_FIX(z);
        }
    }
    sr_scene_palette(&fb, &a, level);
    sr_render_scene(&fb, &a, &s);
    write_ppm(argv[3], &fb, SR_SCREEN_W, SR_SCREEN_H);
    pgm_name(pgm, sizeof pgm, argv[3]);
    write_pgm(pgm, &fb, SR_SCREEN_W, SR_SCREEN_H);
    sr_assets_close(&a);
    return 0;
}
