#ifndef SR_AUDIO_H
#define SR_AUDIO_H

#include "assets.h"

#define SR_AUDIO_RATE 43200 /* 240 stereo frames per DOS timer interrupt */

typedef struct sr_audio sr_audio;

sr_audio *sr_audio_new(void);
void sr_audio_free(sr_audio *a);
int sr_audio_track(sr_audio *a, const sr_assets *assets, int track); /* 0..9, -1 stops */
void sr_audio_effect(sr_audio *a, const sr_assets *assets, unsigned mask);
void sr_audio_mix(sr_audio *a, i16 *stereo, int frames);

#endif
