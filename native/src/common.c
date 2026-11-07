#include "common.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

u8 *sr_read_file(const char *path, size_t *size) {
    *size = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);
    u8 *buf = malloc((size_t)n + 1);
    if (!buf) sr_die("out of memory reading %s", path);
    if (n > 0 && fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    buf[n] = 0;
    *size = (size_t)n;
    return buf;
}

int sr_data_path(char *out, size_t cap, const char *dir, const char *name) {
    size_t dl = strlen(dir);
    const char *sep = (dl > 0 && dir[dl - 1] != '/') ? "/" : "";
    snprintf(out, cap, "%s%s%s", dir, sep, name);
    FILE *f = fopen(out, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    char lower[64];
    size_t i;
    for (i = 0; name[i] && i < sizeof lower - 1; i++) lower[i] = (char)tolower((unsigned char)name[i]);
    lower[i] = 0;
    snprintf(out, cap, "%s%s%s", dir, sep, lower);
    f = fopen(out, "rb");
    if (f) {
        fclose(f);
        return 1;
    }
    snprintf(out, cap, "%s%s%s", dir, sep, name);
    return 0;
}

void sr_die(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("skyroads: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

void sr_warn(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fputs("skyroads: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}
