#ifndef SR_PCX_H
#define SR_PCX_H

#include "lzs.h"

/* Decode an 8-bit PCX (LOGO.PCX) into an sr_image with its own 256-colour palette. */
int sr_pcx_load(sr_data *data, const char *path, sr_image *img);

#endif
