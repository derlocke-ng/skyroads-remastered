#ifndef SR_ASSETS_H
#define SR_ASSETS_H

#include "gauge.h"
#include "lzs.h"
#include "roads.h"
#include "trekdat.h"

#define SR_MAX_RECORDS 24

typedef struct {
    sr_image rec[SR_MAX_RECORDS];
    int n;
} sr_imageset;

/* Everything the original loads from one folder or ZIP. */
typedef struct {
    sr_data *data;

    sr_level level[SR_MAX_LEVELS];
    int nlevels;

    sr_imageset world[10]; /* WORLDn.LZS: 320x138 backdrop, record 0 */
    sr_imageset cars;      /* CARS.LZS: 77 column-major frames of 30x24 */
    sr_imageset dashboard; /* DASHBRD.LZS: 320x71, drawn at y = 129 */
    sr_imageset mainmenu;  /* MAINMENU.LZS: 68x57 selection frame */
    sr_imageset gomenu;    /* GOMENU.LZS: 320x200 + 6x5 cursor */
    sr_imageset helpmenu;  /* HELPMENU.LZS: 3 x 320x200 */
    sr_imageset setmenu;   /* SETMENU.LZS: 320x200 + 77x50 selector */
    sr_imageset intro;     /* INTRO.LZS: 320x200 backdrop + title + credit overlays */
    sr_imageset anim;      /* ANIM.LZS: explosion frames */
    sr_image logo;         /* LOGO.PCX */

    sr_gauge fuel, oxygen, speed; /* FUL_DISP / OXY_DISP / SPEED .DAT */

    u8 *sfx;
    size_t sfx_len; /* SFX.SND: six offsets, then five DSP time constants + unsigned PCM */
    u8 *intro_snd;
    size_t intro_snd_len; /* INTRO.SND: raw 8-bit unsigned PCM */
    u8 *demo;
    size_t demo_len; /* DEMO.REC: one input byte per 0x666 units of z */
    u8 *cfg;
    size_t cfg_len; /* Optional DOS progress, imported only without a local profile. */
    sr_trekdat trekdat; /* TREKDAT.LZS: the pre-projected road polygons, 8 phases */
    u8 *muzax;
    size_t muzax_len; /* MUZAX.LZS: ten compressed AdLib tracks */
} sr_assets;

/* Returns 0 if ROADS.LZS cannot be loaded. Missing optional files only warn. */
int sr_assets_open(sr_assets *a, const char *path);
void sr_assets_close(sr_assets *a);

/* First record with pixels in a set, or NULL. */
const sr_image *sr_imageset_first(const sr_imageset *s);

#endif
