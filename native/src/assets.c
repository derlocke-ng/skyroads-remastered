#include "assets.h"
#include "pcx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void load_set(sr_assets *a, const char *name, sr_imageset *s) {
    s->n = sr_lzs_load_images(a->data, name, s->rec, SR_MAX_RECORDS);
    if (!s->n) sr_warn("cannot load %s", name);
}

static void free_set(sr_imageset *s) {
    for (int i = 0; i < s->n; i++) sr_image_free(&s->rec[i]);
    s->n = 0;
}

static u8 *load_raw(sr_assets *a, const char *name, size_t *len) {
    u8 *buf = sr_data_read(a->data, name, len);
    if (!buf) sr_warn("missing %s", name);
    return buf;
}

static void load_gauge(sr_assets *a, const char *name, sr_gauge *g) {
    if (!sr_gauge_load(a->data, name, g)) sr_warn("cannot load %s", name);
}

const sr_image *sr_imageset_first(const sr_imageset *s) {
    for (int i = 0; i < s->n; i++)
        if (s->rec[i].pix) return &s->rec[i];
    return NULL;
}

int sr_assets_open(sr_assets *a, const char *path) {
    memset(a, 0, sizeof *a);
    a->data = sr_data_open(path);
    if (!a->data) return 0;
    a->nlevels = sr_roads_load(a->data, a->level, SR_MAX_LEVELS);
    if (!a->nlevels) {
        sr_assets_close(a);
        return 0;
    }

    for (int i = 0; i < 10; i++) {
        char name[16];
        snprintf(name, sizeof name, "WORLD%d.LZS", i);
        load_set(a, name, &a->world[i]);
    }
    load_set(a, "CARS.LZS", &a->cars);
    load_set(a, "DASHBRD.LZS", &a->dashboard);
    load_set(a, "MAINMENU.LZS", &a->mainmenu);
    load_set(a, "GOMENU.LZS", &a->gomenu);
    load_set(a, "HELPMENU.LZS", &a->helpmenu);
    load_set(a, "SETMENU.LZS", &a->setmenu);
    load_set(a, "INTRO.LZS", &a->intro);
    load_set(a, "ANIM.LZS", &a->anim);

    if (!sr_pcx_load(a->data, "LOGO.PCX", &a->logo)) sr_warn("cannot load LOGO.PCX");

    load_gauge(a, "FUL_DISP.DAT", &a->fuel);
    load_gauge(a, "OXY_DISP.DAT", &a->oxygen);
    load_gauge(a, "SPEED.DAT", &a->speed);

    a->sfx = load_raw(a, "SFX.SND", &a->sfx_len);
    a->intro_snd = load_raw(a, "INTRO.SND", &a->intro_snd_len);
    a->demo = load_raw(a, "DEMO.REC", &a->demo_len);
    a->cfg = sr_data_read(a->data, "SKYROADS.CFG", &a->cfg_len);
    a->muzax = load_raw(a, "MUZAX.LZS", &a->muzax_len);

    size_t tlen;
    u8 *t = load_raw(a, "TREKDAT.LZS", &tlen);
    if (t) sr_trekdat_load(&a->trekdat, t, tlen);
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
    free(a->cfg);
    free(a->muzax);
    sr_trekdat_free(&a->trekdat);
    sr_data_close(a->data);
    memset(a, 0, sizeof *a);
}
