#include "assets.h"
#include "pcx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void load_set(sr_assets *a, const char *name, sr_imageset *s, int required) {
    char path[SR_PATH_MAX];
    if (!sr_data_path(path, sizeof path, a->dir, name)) {
        if (required) sr_die("missing %s", path);
        sr_warn("missing %s", path);
        s->n = 0;
        return;
    }
    s->n = sr_lzs_load_images(path, s->rec, SR_MAX_RECORDS);
    if (s->n == 0) sr_warn("%s: no CMAP/PICT records", path);
}

static void free_set(sr_imageset *s) {
    for (int i = 0; i < s->n; i++) sr_image_free(&s->rec[i]);
    s->n = 0;
}

static u8 *load_raw(sr_assets *a, const char *name, size_t *len) {
    char path[SR_PATH_MAX];
    *len = 0;
    if (!sr_data_path(path, sizeof path, a->dir, name)) {
        sr_warn("missing %s", path);
        return NULL;
    }
    return sr_read_file(path, len);
}

static void load_gauge(sr_assets *a, const char *name, sr_gauge *g) {
    char path[SR_PATH_MAX];
    if (!sr_data_path(path, sizeof path, a->dir, name) || !sr_gauge_load(path, g)) sr_warn("missing %s", path);
}

const sr_image *sr_imageset_first(const sr_imageset *s) {
    for (int i = 0; i < s->n; i++)
        if (s->rec[i].pix) return &s->rec[i];
    return NULL;
}

int sr_assets_open(sr_assets *a, const char *dir) {
    memset(a, 0, sizeof *a);
    snprintf(a->dir, sizeof a->dir, "%s", dir);

    char path[SR_PATH_MAX];
    if (!sr_data_path(path, sizeof path, dir, "ROADS.LZS")) {
        sr_warn("%s: ROADS.LZS not found", dir);
        return 0;
    }
    a->nlevels = sr_roads_load(path, a->level, SR_MAX_LEVELS);
    if (a->nlevels == 0) {
        sr_warn("%s: no levels", path);
        return 0;
    }

    for (int i = 0; i < 10; i++) {
        char name[16];
        snprintf(name, sizeof name, "WORLD%d.LZS", i);
        load_set(a, name, &a->world[i], 0);
    }
    load_set(a, "CARS.LZS", &a->cars, 0);
    load_set(a, "DASHBRD.LZS", &a->dashboard, 0);
    load_set(a, "MAINMENU.LZS", &a->mainmenu, 0);
    load_set(a, "GOMENU.LZS", &a->gomenu, 0);
    load_set(a, "HELPMENU.LZS", &a->helpmenu, 0);
    load_set(a, "SETMENU.LZS", &a->setmenu, 0);
    load_set(a, "INTRO.LZS", &a->intro, 0);
    load_set(a, "ANIM.LZS", &a->anim, 0);

    if (sr_data_path(path, sizeof path, dir, "LOGO.PCX")) sr_pcx_load(path, &a->logo);
    else sr_warn("missing %s", path);

    load_gauge(a, "FUL_DISP.DAT", &a->fuel);
    load_gauge(a, "OXY_DISP.DAT", &a->oxygen);
    load_gauge(a, "SPEED.DAT", &a->speed);

    a->sfx = load_raw(a, "SFX.SND", &a->sfx_len);
    a->intro_snd = load_raw(a, "INTRO.SND", &a->intro_snd_len);
    a->demo = load_raw(a, "DEMO.REC", &a->demo_len);
    a->muzax = load_raw(a, "MUZAX.LZS", &a->muzax_len);

    size_t tlen;
    u8 *t = load_raw(a, "TREKDAT.LZS", &tlen);
    if (t && tlen > 4) {
        /* u16le decompressed size, u16le unknown (18072), then the LZSS stream */
        size_t want = rd16le(t);
        a->trekdat = malloc(want ? want : 1);
        if (!a->trekdat) sr_die("out of memory");
        a->trekdat_len = sr_lzss_decompress(t + 4, tlen - 4, a->trekdat, want);
        if (a->trekdat_len != want) sr_warn("TREKDAT.LZS: decompressed %zu of %zu bytes", a->trekdat_len, want);
    }
    free(t);
    return 1;
}

void sr_assets_close(sr_assets *a) {
    for (int i = 0; i < 10; i++) free_set(&a->world[i]);
    free_set(&a->cars);
    free_set(&a->dashboard);
    free_set(&a->mainmenu);
    free_set(&a->gomenu);
    free_set(&a->helpmenu);
    free_set(&a->setmenu);
    free_set(&a->intro);
    free_set(&a->anim);
    sr_image_free(&a->logo);
    sr_gauge_free(&a->fuel);
    sr_gauge_free(&a->oxygen);
    sr_gauge_free(&a->speed);
    free(a->sfx);
    free(a->intro_snd);
    free(a->demo);
    free(a->muzax);
    free(a->trekdat);
    memset(a, 0, sizeof *a);
}
