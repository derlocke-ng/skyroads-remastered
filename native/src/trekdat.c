#include "trekdat.h"
#include "lzs.h"

#include <stdlib.h>
#include <string.h>

static int parse_phase(sr_trekphase *ph, const u8 *d, size_t len) {
    if (len < 624) return 0;

    /* first pass: count spans */
    size_t p = 624, nspans = 0;
    for (int n = 0; n < SR_TREK_LISTS; n++) {
        p += 3;
        while (p < len && d[p] != 0xFF) {
            p += 2;
            nspans++;
        }
        p++;
    }
    if (p > len) return 0;
    ph->spans = malloc(nspans * 2 + 2);
    if (!ph->spans) sr_die("out of memory");
    ph->nspans = nspans;

    /* second pass: lists, and translate the table's expanded-layout offsets
     * (func_3A96 rewrites 2-byte spans as 3 bytes) into list indices */
    size_t eo = 624, sp = 0;
    p = 624;
    for (int n = 0; n < SR_TREK_LISTS; n++) {
        sr_treklist *l = &ph->list[n];
        l->colour = d[p];
        l->base = rd16le(d + p + 1);
        l->first = (u16)sp;
        p += 3;
        size_t start_eo = eo;
        eo += 3;
        while (d[p] != 0xFF) {
            ph->spans[sp * 2] = d[p];
            ph->spans[sp * 2 + 1] = d[p + 1];
            sp++;
            p += 2;
            eo += 3;
        }
        l->count = (u16)(sp - l->first);
        p++;
        eo++;
        /* Verify that every group has the lists the tile routines will read. */
        static const int group[6] = {0, 3, 4, 6, 9, 17};
        for (int g = 0; g < 6; g++) {
            if (n % 20 != group[g]) continue;
            int e = n / 20;
            if (rd16le(d + (e * 6 + g) * 2) != start_eo) return 0;
            ph->entry[e][g] = (u16)n;
        }
    }
    return 1;
}

int sr_trekdat_load(sr_trekdat *t, const u8 *file, size_t len) {
    memset(t, 0, sizeof *t);
    size_t p = 0;
    for (int i = 0; i < SR_TREK_PHASES; i++) {
        if (p + 4 > len) {
            sr_warn("TREKDAT.LZS: only %d records", i);
            sr_trekdat_free(t);
            return 0;
        }
        size_t want = rd16le(file + p + 2);
        u8 *buf = malloc(want ? want : 1);
        if (!buf) sr_die("out of memory");
        size_t used;
        size_t got = sr_lzss_decompress2(file + p + 4, len - p - 4, buf, want, &used);
        int ok = got == want && parse_phase(&t->phase[i], buf, got);
        free(buf);
        if (!ok) {
            sr_warn("TREKDAT.LZS: record %d is damaged", i);
            sr_trekdat_free(t);
            return 0;
        }
        p += 4 + used;
    }
    t->loaded = 1;
    return 1;
}

void sr_trekdat_free(sr_trekdat *t) {
    for (int i = 0; i < SR_TREK_PHASES; i++)
        free(t->phase[i].spans);
    memset(t, 0, sizeof *t);
}
