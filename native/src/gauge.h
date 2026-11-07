#ifndef SR_GAUGE_H
#define SR_GAUGE_H

#include "common.h"

/*
 * FUL_DISP.DAT / OXY_DISP.DAT / SPEED.DAT: pre-rendered needle/bar states
 * stamped onto the dashboard.
 *
 *   u16le offset[N]          relative to the end of the table
 *   per state: u16le vga_offset (y*320+x), u8 w, u8 h, u8 mask[w*h]
 *
 * mask 0 = transparent, 1 and 2 = two colours (dark / bright; the exact
 * palette indices come from the EXE and are not known yet).
 *
 * N is not stored; it is recovered by finding the table length for which
 * the states tile the file exactly (10, 10 and 34 for the shipped files).
 */
#define SR_GAUGE_MAX_STATES 64

typedef struct {
    int x, y, w, h;
    const u8 *mask; /* into sr_gauge.data */
} sr_gauge_state;

typedef struct {
    int n;
    sr_gauge_state st[SR_GAUGE_MAX_STATES];
    u8 *data;
} sr_gauge;

int sr_gauge_load(const char *path, sr_gauge *g); /* 1 on success */
void sr_gauge_free(sr_gauge *g);

#endif
