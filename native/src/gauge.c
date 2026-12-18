#include "gauge.h"

#include <stdlib.h>
#include <string.h>

static int try_parse(const u8 *d, size_t len, int n, sr_gauge *g) {
    size_t base = (size_t)n * 2;
    if (base > len || rd16le(d) != 0) return 0;
    for (int i = 0; i < n; i++) {
        size_t p = base + rd16le(d + (size_t)i * 2);
        if (p + 4 > len) return 0;
        u16 vga = rd16le(d + p);
        int w = d[p + 2], h = d[p + 3];
        size_t end = p + 4 + (size_t)w * h;
        if (end > len) return 0;
        if (i + 1 < n && base + rd16le(d + (size_t)(i + 1) * 2) != end) return 0;
        if (i + 1 == n && end != len) return 0;
        g->st[i].x = vga % SR_SCREEN_W;
        g->st[i].y = vga / SR_SCREEN_W;
        g->st[i].w = w;
        g->st[i].h = h;
        g->st[i].mask = d + p + 4;
    }
    g->n = n;
    return 1;
}

int sr_gauge_load(sr_data *data, const char *path, sr_gauge *g) {
    memset(g, 0, sizeof *g);
    size_t len;
    u8 *d = sr_data_read(data, path, &len);
    if (!d) return 0;
    g->data = d;
    for (int n = 1; n <= SR_GAUGE_MAX_STATES; n++)
        if (try_parse(d, len, n, g)) return 1;
    sr_warn("%s: no consistent state table found", path);
    sr_gauge_free(g);
    return 0;
}

void sr_gauge_free(sr_gauge *g) {
    free(g->data);
    memset(g, 0, sizeof *g);
}
