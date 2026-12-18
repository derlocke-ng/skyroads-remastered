#include "common.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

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
