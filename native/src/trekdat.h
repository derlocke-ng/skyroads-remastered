#ifndef SR_TREKDAT_H
#define SR_TREKDAT_H

#include "common.h"

/*
 * TREKDAT.LZS: the pre-projected road polygons (func_00BB loads it,
 * func_3A96 expands it, func_2D1F draws with it).
 *
 * The file is 8 records (u16 block size, u16 data size, LZSS stream), one
 * per 1/8-row phase of the ship's position. Each record decompresses to a
 * 624-byte table of 312 u16 offsets followed by 1,040 draw lists:
 *
 *   u8  colour        level-palette index, patched by the renderer for some lists
 *   u16 base          screen offset (y * 320 + 160) inside the road area, which
 *                     starts at screen row 32; x = 160 is also the mirror axis
 *   { u8 left, u8 count }*   one span per scanline downward from base
 *   0xFF
 *
 * The table is 52 entries x 6 words: 11 rows (far = ship row + 7 ... near =
 * ship row - 3) x 4 columns (0..3; columns 6..4 reuse them mirrored), then
 * two extra rows for the ship's own row: behind the ship and in front of it.
 * Each entry owns 20 consecutive lists: floor top/side/front (3), pipe inside
 * (1), half-block top/side (2), front faces (3), pipe faces (8), full-block
 * top/side/front (3). The 6 words point at the start of each group.
 */
#define SR_TREK_PHASES  8
#define SR_TREK_ENTRIES 52
#define SR_TREK_LISTS   1040
#define SR_TREK_ROWS    11

typedef struct {
    u8 colour;
    u16 base;
    u16 first; /* index of the first span */
    u16 count; /* spans */
} sr_treklist;

typedef struct {
    sr_treklist list[SR_TREK_LISTS];
    u16 entry[SR_TREK_ENTRIES][6]; /* list index for each of the 6 groups */
    u8 *spans;                     /* left, count pairs */
    size_t nspans;
} sr_trekphase;

typedef struct {
    sr_trekphase phase[SR_TREK_PHASES];
    int loaded;
} sr_trekdat;

int sr_trekdat_load(sr_trekdat *t, const u8 *file, size_t len);
void sr_trekdat_free(sr_trekdat *t);

#endif
