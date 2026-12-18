#include "lzs.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    const u8 *p;
    size_t len;
    size_t pos; /* byte index */
    int bit;    /* bits already consumed from p[pos]; the stream is MSB-first */
} bitreader;

/*
 * Big-endian bit stream: the first bit read is the MSB of each byte. (The
 * MATLAB reference on the wiki reverses every byte first only because its
 * 'ubit1' reads are LSB-first; the two reversals cancel.)
 */
static inline int rbit(bitreader *r) {
    if (r->pos >= r->len) return -1;
    int b = (r->p[r->pos] >> (7 - r->bit)) & 1;
    if (++r->bit == 8) {
        r->bit = 0;
        r->pos++;
    }
    return b;
}

static inline int rbits(bitreader *r, int n, int *ok) {
    int v = 0;
    for (int i = 0; i < n; i++) {
        int b = rbit(r);
        if (b < 0) {
            *ok = 0;
            return 0;
        }
        v = (v << 1) | b;
    }
    return v;
}

size_t sr_lzss_decompress(const u8 *src, size_t srclen, u8 *dst, size_t dstlen) {
    size_t used;
    return sr_lzss_decompress2(src, srclen, dst, dstlen, &used);
}

size_t sr_lzss_decompress2(const u8 *src, size_t srclen, u8 *dst, size_t dstlen, size_t *consumed) {
    *consumed = srclen;
    if (srclen < 3) return 0;
    int w1 = src[0], w2 = src[1], w3 = src[2];
    if (w1 > 16 || w2 > 16 || w3 > 16) return 0;
    bitreader r = {src, srclen, 3, 0};
    size_t out = 0;
    int ok = 1;

    while (out < dstlen && r.pos < r.len) {
        int b = rbit(&r);
        if (b < 0) break;
        size_t dist, count;
        if (b == 0) {
            dist = (size_t)rbits(&r, w2, &ok) + 2;
            count = (size_t)rbits(&r, w1, &ok) + 2;
        } else {
            b = rbit(&r);
            if (b < 0) break;
            if (b == 0) {
                dist = (size_t)rbits(&r, w3, &ok) + ((size_t)1 << w2) + 2;
                count = (size_t)rbits(&r, w1, &ok) + 2;
            } else {
                int v = rbits(&r, 8, &ok);
                if (!ok) break;
                dst[out++] = (u8)v;
                continue;
            }
        }
        if (!ok) break;
        if (dist > out) break; /* corrupt stream */
        for (size_t i = 0; i < count && out < dstlen; i++, out++) dst[out] = dst[out - dist];
    }
    *consumed = r.pos + (r.bit ? 1 : 0);
    return out;
}

static size_t find_sig(const u8 *d, size_t len, size_t from, const char *sig) {
    for (size_t i = from; i + 4 <= len; i++)
        if (memcmp(d + i, sig, 4) == 0) return i;
    return (size_t)-1;
}

int sr_lzs_parse_images(const u8 *data, size_t len, sr_image *out, int max) {
    int n = 0;
    size_t off = 0;

    while (off < len && n < max) {
        size_t cmap = find_sig(data, len, off, "CMAP");
        if (cmap == (size_t)-1) {
            size_t anim = find_sig(data, len, off, "ANIM");
            if (anim == (size_t)-1) break;
            cmap = find_sig(data, len, anim + 4, "CMAP");
            if (cmap == (size_t)-1) break;
        }
        off = cmap;
        if (off + 5 > len) break;

        sr_image *img = &out[n];
        memset(img, 0, sizeof *img);
        img->file_off = off;
        img->ncolors = data[off + 4];
        size_t pal = off + 5;
        for (int i = 0; i < img->ncolors; i++) {
            size_t q = pal + (size_t)i * 3;
            if (q + 2 >= len) break;
            img->pal[i][0] = data[q] & 0x3F;
            img->pal[i][1] = data[q + 1] & 0x3F;
            img->pal[i][2] = data[q + 2] & 0x3F;
        }
        size_t after_pal = pal + (size_t)img->ncolors * 3;
        size_t after_unk = after_pal + (size_t)img->ncolors * 2;
        for (int i = 0; i < img->ncolors; i++) {
            size_t q = after_pal + (size_t)i * 2;
            if (q + 1 >= len) break;
            img->unk[i][0] = data[q];
            img->unk[i][1] = data[q + 1];
        }

        size_t pict = find_sig(data, len, after_pal, "PICT");
        if (pict == (size_t)-1 || pict > after_unk + 16) {
            /* palette-only record (intro text overlays carry a CMAP for palette cycling) */
            off = after_pal;
            n++;
            continue;
        }
        size_t p = pict + 4;
        if (p + 6 > len) break;
        img->h = rd16le(data + p + 2);
        img->w = rd16le(data + p + 4);
        size_t comp = p + 6;

        size_t end = len;
        size_t next = find_sig(data, len, comp, "CMAP");
        if (next != (size_t)-1 && next < end) end = next;
        next = find_sig(data, len, comp, "ANIM");
        if (next != (size_t)-1 && next < end) end = next;

        size_t want = (size_t)img->w * (size_t)img->h;
        if (!want || want > 65536) break;
        img->pix = calloc(want ? want : 1, 1);
        if (!img->pix) sr_die("out of memory");
        size_t got = sr_lzss_decompress(data + comp, end - comp, img->pix, want);
        if (got != want) sr_warn("PICT at 0x%zx: %dx%d, decompressed %zu of %zu bytes", pict, img->w, img->h, got, want);

        off = end;
        n++;
    }
    return n;
}

void sr_image_free(sr_image *img) {
    free(img->pix);
    img->pix = NULL;
    img->w = img->h = 0;
}

int sr_lzs_load_images(sr_data *data, const char *path, sr_image *out, int max) {
    size_t len;
    u8 *d = sr_data_read(data, path, &len);
    if (!d) return 0;
    int n = sr_lzs_parse_images(d, len, out, max);
    free(d);
    return n;
}
