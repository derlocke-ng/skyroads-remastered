#include "roads.h"
#include "lzs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* GOMENU.LZS, down the left column first (func_5180). */
static const char *world_names[10] = {"Red Heat",  "Into the Sun",  "Blue Planet", "Satellite",
                                      "Misty",     "Asteroid Belt", "Crab Nebula", "Over the Base",
                                      "The Earth", "Druidia"};

int sr_roads_load(sr_data *data, sr_level *levels, int max) {
    size_t len;
    u8 *d = sr_data_read(data, "ROADS.LZS", &len);
    if (!d) return 0;
    if (len < 4) {
        free(d);
        return 0;
    }

    size_t first = rd16le(d);
    if (first > len || first % 4) {
        free(d);
        return 0;
    }
    int n = (int)(first / 4);
    if (n > max) n = max;

    for (int i = 0; i < n; i++) {
        sr_level *lv = &levels[i];
        memset(lv, 0, sizeof *lv);
        size_t off = rd16le(d + (size_t)i * 4);
        lv->decompressed_size = rd16le(d + (size_t)i * 4 + 2);
        size_t end = (i + 1 < n) ? rd16le(d + (size_t)(i + 1) * 4) : len;
        if (off + 6 + SR_PAL_COUNT * 3 > end || end > len) {
            sr_warn("ROADS.LZS: level %d header out of range", i);
            free(d);
            return 0;
        }
        lv->gravity_raw = rd16le(d + off);
        lv->fuel = rd16le(d + off + 2);
        lv->oxygen = rd16le(d + off + 4);
        const u8 *pal = d + off + 6;
        for (int c = 0; c < SR_PAL_COUNT; c++)
            for (int k = 0; k < 3; k++)
                lv->pal[c][k] = pal[c * 3 + k] & 0x3F;

        size_t comp = off + 6 + SR_PAL_COUNT * 3;
        size_t want = lv->decompressed_size;
        if (want > sizeof lv->tile) {
            sr_warn("ROADS.LZS: level %d claims %zu bytes, clamping", i, want);
            want = sizeof lv->tile;
        }
        u8 *raw = malloc(want ? want : 1);
        if (!raw) sr_die("out of memory");
        size_t got = sr_lzss_decompress(d + comp, end - comp, raw, want);
        if (got != want) sr_warn("ROADS.LZS: level %d decompressed %zu of %zu bytes", i, got, want);
        lv->rows = (int)(got / (2 * SR_ROAD_W));
        for (int r = 0; r < lv->rows; r++)
            for (int c = 0; c < SR_ROAD_W; c++)
                lv->tile[r][c] = rd16le(raw + ((size_t)r * SR_ROAD_W + c) * 2);
        free(raw);
    }
    free(d);
    return n;
}

const char *sr_world_name(int world) {
    return (world >= 0 && world < 10) ? world_names[world] : "?";
}

int sr_level_world(int index) {
    if (index <= 0) return 0; /* 0277: demo calls func_5387 with WORLD0 */
    return (index - 1) / 3;
}

const char *sr_level_name(int index) {
    static char buf[32];
    if (index <= 0) return "Demo";
    snprintf(buf, sizeof buf, "%s R%d", sr_world_name((index - 1) / 3), (index - 1) % 3 + 1);
    return buf;
}
