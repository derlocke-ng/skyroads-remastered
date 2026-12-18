#ifndef SR_ROADS_H
#define SR_ROADS_H

#include "common.h"

#define SR_ROAD_W     7
#define SR_MAX_ROWS   256 /* longest shipped road: Misty R2, 237 rows */
#define SR_MAX_LEVELS 32

/*
 * Tile word layout (ModdingWiki "SkyRoads level format", verified against
 * all 4,655 tiles of the shipped ROADS.LZS — bits 11–15 are never set):
 *
 *   bits 0–3   bottom (floor) block colour, 0 = no floor
 *   bits 4–7   top block colour override, 0 = default (palette 62–66)
 *   bit  8     tunnel (round pipe)
 *   bit  9     half-height top block
 *   bit 10     full-height top block
 *
 * The older AUDIT.md / JS prototype read bits 8–11 as a "height level";
 * that is wrong. See re/NOTES.md.
 */
#define SR_TILE_BOTTOM(t) ((t) & 0x0F)
#define SR_TILE_TOP(t)    (((t) >> 4) & 0x0F)
#define SR_TILE_TUNNEL    0x0100
#define SR_TILE_HALF      0x0200
#define SR_TILE_FULL      0x0400

/* Special floor nibbles (func_1B49 and the steering test at 2390). */
enum {
    SR_FLOOR_STICKY = 2,
    SR_FLOOR_SLIPPERY = 8,
    SR_FLOOR_SUPPLIES = 9,
    SR_FLOOR_BOOST = 10,
    SR_FLOOR_BURNING = 12,
};

/* Palette slots (1-based as on the wiki; subtract 1 for the array). */
enum {
    SR_PAL_BLACK = 1,
    SR_PAL_FLOOR_TOP = 2,    /* +colour-1, 15 entries */
    SR_PAL_FLOOR_FRONT = 17, /* +colour-1 */
    SR_PAL_FLOOR_RIGHT = 32, /* +colour-1 */
    SR_PAL_FLOOR_LEFT = 47,  /* +colour-1 */
    SR_PAL_TOP_TOP = 62,
    SR_PAL_TOP_FRONT = 63,
    SR_PAL_TOP_RIGHT = 64,
    SR_PAL_TOP_LEFT = 65,
    SR_PAL_TOP_INSIDE = 66,
    SR_PAL_PIPE_FRONT = 67,
    SR_PAL_PIPE_INSIDE = 68,
    SR_PAL_PIPE_TOP = 69,
    SR_PAL_PIPE_TOPSIDE = 70,
    SR_PAL_PIPE_SIDE = 71,
    SR_PAL_PIPE_EDGE = 72,
    SR_PAL_COUNT = 72,
};

typedef struct {
    u16 gravity_raw; /* 4 = 100, 5 = 200, ... as displayed in the game: (raw-3)*100 */
    u16 fuel;
    u16 oxygen;
    u8 pal[SR_PAL_COUNT][3]; /* 6-bit VGA DAC */
    int rows;
    u16 tile[SR_MAX_ROWS][SR_ROAD_W];
    u16 decompressed_size; /* from the header; should be rows*14 */
} sr_level;

/* Index 0 is the demo road; 1.. are world w road r at 1 + (w-1)*3 + (r-1). */
int sr_roads_load(const char *path, sr_level *levels, int max);
const char *sr_level_name(int index); /* "Demo", "Red Heat R1", ... */
const char *sr_world_name(int world); /* 0..9 */
int sr_level_world(int index);        /* background WORLDn.LZS to use */

static inline int sr_gravity_display(const sr_level *l) {
    return ((int)l->gravity_raw - 3) * 100;
}

#endif
