/*
 * lzsinfo — list the records of every data file, or dump one as PPM.
 *
 *   lzsinfo <gamedir>                       inventory of all files
 *   lzsinfo <gamedir> FILE.LZS [REC out.ppm]  records of one file / dump a record
 *   lzsinfo <gamedir> --gauge FUL_DISP.DAT    gauge state table
 *   lzsinfo <gamedir> --tiles N               hex dump of level N's tile words
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "pcx.h"

static void dump_ppm(const sr_image *img, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) sr_die("cannot write %s", path);
    fprintf(f, "P6\n%d %d\n255\n", img->w, img->h);
    for (int i = 0; i < img->w * img->h; i++) {
        const u8 *c = img->pal[img->pix[i]];
        u8 rgb[3] = {(u8)((c[0] << 2) | (c[0] >> 4)), (u8)((c[1] << 2) | (c[1] >> 4)), (u8)((c[2] << 2) | (c[2] >> 4))};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("wrote %s\n", path);
}

static void list_set(const char *name, const sr_imageset *s) {
    for (int i = 0; i < s->n; i++) {
        const sr_image *r = &s->rec[i];
        if (r->pix) printf("  %-13s [%d] @0x%05zx  %3d colours  %dx%d\n", name, i, r->file_off, r->ncolors, r->w, r->h);
        else printf("  %-13s [%d] @0x%05zx  %3d colours  (palette only)\n", name, i, r->file_off, r->ncolors);
    }
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: lzsinfo <gamedir> [FILE.LZS [REC out.ppm] | --gauge FILE.DAT | --tiles N]\n");
        return 2;
    }
    sr_assets a;
    if (!sr_assets_open(&a, argv[1])) return 1;

    if (argc == 2) {
        printf("%d levels\n", a.nlevels);
        for (int i = 0; i < a.nlevels; i++) {
            const sr_level *l = &a.level[i];
            printf("  %2d %-13s rows %3d  gravity %4d  fuel %3d  oxygen %3d  (hdr size %u)\n", i, sr_level_name(i),
                   l->rows, sr_gravity_display(l), l->fuel, l->oxygen, l->decompressed_size);
        }
        char n[16];
        for (int i = 0; i < 10; i++) {
            snprintf(n, sizeof n, "WORLD%d.LZS", i);
            list_set(n, &a.world[i]);
        }
        list_set("CARS.LZS", &a.cars);
        list_set("DASHBRD.LZS", &a.dashboard);
        list_set("MAINMENU.LZS", &a.mainmenu);
        list_set("GOMENU.LZS", &a.gomenu);
        list_set("HELPMENU.LZS", &a.helpmenu);
        list_set("SETMENU.LZS", &a.setmenu);
        list_set("INTRO.LZS", &a.intro);
        list_set("ANIM.LZS", &a.anim);
        if (a.logo.pix) printf("  LOGO.PCX       %dx%d\n", a.logo.w, a.logo.h);
        printf("  gauges: fuel %d states, oxygen %d, speed %d\n", a.fuel.n, a.oxygen.n, a.speed.n);
        printf("  SFX.SND %zu B, INTRO.SND %zu B, DEMO.REC %zu bytes, MUZAX.LZS %zu B, TREKDAT %s\n", a.sfx_len,
               a.intro_snd_len, a.demo_len, a.muzax_len, a.trekdat.loaded ? "8 phases" : "not loaded");
        sr_assets_close(&a);
        return 0;
    }

    if (!strcmp(argv[2], "--gauge") && argc > 3) {
        char path[SR_PATH_MAX];
        sr_gauge g;
        if (!sr_data_path(path, sizeof path, a.dir, argv[3]) || !sr_gauge_load(path, &g)) sr_die("cannot load %s", argv[3]);
        printf("%s: %d states\n", argv[3], g.n);
        for (int i = 0; i < g.n; i++)
            printf("  [%2d] at %3d,%3d  %2dx%2d\n", i, g.st[i].x, g.st[i].y, g.st[i].w, g.st[i].h);
        sr_gauge_free(&g);
    } else if (!strcmp(argv[2], "--tiles") && argc > 3) {
        int lv = atoi(argv[3]);
        if (lv < 0 || lv >= a.nlevels) sr_die("no level %d", lv);
        const sr_level *l = &a.level[lv];
        printf("%s: %d rows (row 0 = start)\n", sr_level_name(lv), l->rows);
        for (int r = 0; r < l->rows; r++) {
            printf("%3d:", r);
            for (int c = 0; c < SR_ROAD_W; c++) printf(" %04x", l->tile[r][c]);
            putchar('\n');
        }
    } else {
        char path[SR_PATH_MAX];
        sr_image img[SR_MAX_RECORDS];
        int n;
        if (!sr_data_path(path, sizeof path, a.dir, argv[2])) sr_die("missing %s", path);
        if (strstr(argv[2], ".PCX") || strstr(argv[2], ".pcx")) n = sr_pcx_load(path, &img[0]);
        else n = sr_lzs_load_images(path, img, SR_MAX_RECORDS);
        for (int i = 0; i < n; i++) {
            const sr_image *r = &img[i];
            printf("[%d] @0x%05zx  %3d colours  %s%dx%d\n", i, r->file_off, r->ncolors, r->pix ? "" : "palette only ", r->w,
                   r->h);
            if (r->ncolors) {
                printf("     pal:");
                for (int k = 0; k < r->ncolors && k < 8; k++) printf(" %02x%02x%02x", r->pal[k][0], r->pal[k][1], r->pal[k][2]);
                printf("%s\n     ega:", r->ncolors > 8 ? " ..." : "");
                for (int k = 0; k < r->ncolors && k < 8; k++) printf(" %x/%x", r->unk[k][0], r->unk[k][1]);
                printf("%s\n", r->ncolors > 8 ? " ..." : "");
            }
        }
        if (argc > 4) {
            int rec = atoi(argv[3]);
            if (rec < 0 || rec >= n || !img[rec].pix) sr_die("no record %d with pixels", rec);
            dump_ppm(&img[rec], argv[4]);
        }
        for (int i = 0; i < n; i++) sr_image_free(&img[i]);
    }
    sr_assets_close(&a);
    return 0;
}
