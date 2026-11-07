#ifndef SR_ASSETS_H
#define SR_ASSETS_H

#include "gauge.h"
#include "lzs.h"
#include "roads.h"

#define SR_MAX_RECORDS 24

typedef struct {
    sr_image rec[SR_MAX_RECORDS];
    int n;
} sr_imageset;

/* Everything the original loads from its directory ("loading data files"). */
typedef struct {
    char dir[SR_PATH_MAX];

    sr_level level[SR_MAX_LEVELS];
    int nlevels;

    sr_imageset world[10]; /* WORLDn.LZS: 320x138 backdrop, record 0 */
    sr_imageset cars;      /* CARS.LZS: 24x2310 ship sprite sheet (77 frames of 24x30) */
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
    size_t sfx_len; /* SFX.SND: 12-byte offset header + 8-bit unsigned PCM, 11025 Hz */
    u8 *intro_snd;
    size_t intro_snd_len; /* INTRO.SND: raw 8-bit unsigned PCM */
    u8 *demo;
    size_t demo_len; /* DEMO.REC: one input byte per tick */
    u8 *trekdat;
    size_t trekdat_len; /* TREKDAT.LZS: decompressed draw-command tables (24,716 bytes) */
    u8 *muzax;
    size_t muzax_len; /* MUZAX.LZS: raw file, OPL2 music (format unknown) */
} sr_assets;

/* Load everything from dir. Returns 0 if ROADS.LZS is missing. Missing optional files only warn. */
int sr_assets_open(sr_assets *a, const char *dir);
void sr_assets_close(sr_assets *a);

/* First record with pixels in a set, or NULL. */
const sr_image *sr_imageset_first(const sr_imageset *s);

#endif
