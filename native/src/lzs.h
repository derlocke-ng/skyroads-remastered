#ifndef SR_LZS_H
#define SR_LZS_H

#include "common.h"

/*
 * SkyRoads LZSS ("SkyRoads compression" on the ModdingWiki).
 *
 * src points at the 3-byte header (count width, short-distance width, extra
 * long-distance bits) followed by the bit stream. Decompresses until dstlen
 * bytes are produced or the input is exhausted. Returns the number of bytes
 * written.
 */
size_t sr_lzss_decompress(const u8 *src, size_t srclen, u8 *dst, size_t dstlen);
/* Same, also reporting how many input bytes were consumed (rounded up to a whole byte). */
size_t sr_lzss_decompress2(const u8 *src, size_t srclen, u8 *dst, size_t dstlen, size_t *consumed);

/* One CMAP (+ optional PICT) record from an image file. */
typedef struct {
    int ncolors;    /* CMAP entry count */
    u8 pal[256][3]; /* 6-bit VGA DAC values */
    u8 unk[256][2]; /* the "unkData" that follows the RGB triplets; meaning unknown */
    int w, h;       /* 0x0 when the record is palette-only */
    u8 *pix;        /* w*h palette indices, NULL when palette-only */
    size_t file_off;
} sr_image;

/*
 * Parse every CMAP/PICT record in an .LZS image file (WORLDn, CARS, DASHBRD,
 * the menus, INTRO, ANIM). Records are located by scanning for the "CMAP" /
 * "ANIM" signatures exactly like tools/skyroads_extractor.py so the two stay
 * in agreement. Returns the number of records written to out (<= max).
 */
int sr_lzs_parse_images(const u8 *data, size_t len, sr_image *out, int max);
void sr_image_free(sr_image *img);

/* Load a file and parse it. Returns record count, 0 if the file is missing. */
int sr_lzs_load_images(sr_data *data, const char *path, sr_image *out, int max);

#endif
