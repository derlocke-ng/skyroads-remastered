#include "pcx.h"

#include <stdlib.h>
#include <string.h>

/* LOGO.PCX: version 5, 8 bpp, 1 plane, RLE, 256-colour palette appended after 0x0C. */
int sr_pcx_load(sr_data *data, const char *path, sr_image *img) {
    memset(img, 0, sizeof *img);
    size_t len;
    u8 *d = sr_data_read(data, path, &len);
    if (!d) return 0;
    if (len < 128 + 769 || d[0] != 0x0A || d[3] != 8 || d[65] != 1 || d[len - 769] != 0x0C) {
        sr_warn("%s: not an 8-bit PCX", path);
        free(d);
        return 0;
    }
    int x0 = rd16le(d + 4), y0 = rd16le(d + 6), x1 = rd16le(d + 8), y1 = rd16le(d + 10);
    int bpl = rd16le(d + 66);
    if (x1 < x0 || y1 < y0 || x1 - x0 >= SR_SCREEN_W || y1 - y0 >= SR_SCREEN_H || bpl < x1 - x0 + 1) {
        free(d);
        return 0;
    }
    img->w = x1 - x0 + 1;
    img->h = y1 - y0 + 1;
    img->ncolors = 256;
    const u8 *pal = d + len - 768;
    for (int i = 0; i < 256; i++)
        for (int k = 0; k < 3; k++) img->pal[i][k] = pal[i * 3 + k] >> 2; /* 8-bit -> 6-bit DAC */

    img->pix = calloc((size_t)img->w * img->h, 1);
    if (!img->pix) sr_die("out of memory");
    size_t p = 128, end = len - 769;
    for (int y = 0; y < img->h; y++) {
        int x = 0;
        while (x < bpl && p < end) {
            int v = d[p++], run = 1;
            if ((v & 0xC0) == 0xC0) {
                run = v & 0x3F;
                if (p >= end) break;
                v = d[p++];
            }
            for (int i = 0; i < run; i++, x++)
                if (x < img->w) img->pix[(size_t)y * img->w + x] = (u8)v;
        }
    }
    free(d);
    return 1;
}
