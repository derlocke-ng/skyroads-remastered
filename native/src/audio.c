#include "audio.h"

#include <stdlib.h>
#include <string.h>

#ifdef SR_MUSIC
#include "opl3.h"
#endif

struct sr_audio {
    const u8 *pcm;
    size_t left;
    u32 fraction, rate;
#ifdef SR_MUSIC
    opl3_chip chip;
    u8 song[16384];
    u8 instrument[11], drums;
    int pos, loop, end, instruments, delay, samples;
#endif
};

sr_audio *sr_audio_new(void) {
    sr_audio *a = calloc(1, sizeof *a);
    if (!a) sr_die("out of memory");
    return a;
}

void sr_audio_free(sr_audio *a) {
    free(a);
}

/* func_03C2 replaces the previous Sound Blaster sample. Each effect begins
 * with the DSP time constant sent by 5B76, not a byte of waveform data. */
void sr_audio_effect(sr_audio *a, const sr_assets *assets, unsigned mask) {
    a->left = 0;
    if (!assets || assets->sfx_len < 12) return;
    for (int i = 0; i < 5; i++) {
        if (!(mask & (1u << i))) continue;
        const u8 *data = assets->sfx;
        int from = rd16le(data + 2 * i), end = rd16le(data + 2 * i + 2);
        if (from < 12 || end <= from + 1 || (size_t)end > assets->sfx_len) return;
        a->pcm = data + from + 1;
        a->left = end - from - 1;
        a->rate = 1000000 / (256 - data[from]);
        a->fraction = 0;
        return;
    }
}

#ifdef SR_MUSIC
/* Register destinations for the six melodic channels and five percussion voices.
 * A percussion voice with a single operator has no carrier or feedback register. */
static const u8 modulator[] = {0, 1, 2, 8, 9, 10, 16, 20, 18, 21, 17};
static const u8 carrier[] = {3, 4, 5, 11, 12, 13, 19, 255, 255, 255, 255};
static const u8 channel[] = {0, 1, 2, 3, 4, 5, 6, 7, 255, 8, 255};

static void reg(sr_audio *a, int addr, int value) {
    OPL3_WriteRegBuffered(&a->chip, (u16)addr, (u8)value);
}

static void key_off(sr_audio *a, int v) {
    if (v < 6)
        reg(a, 0xb0 + v, 0);
    else {
        a->drums &= ~(0x10 >> (v - 6));
        reg(a, 0xbd, a->drums);
    }
}

static void set_instrument(sr_audio *a, int v, int n) {
    static const u8 op[] = {0x20, 0x40, 0x60, 0x80, 0xe0};
    const u8 *patch = a->song + 16 * n;
    key_off(a, v);
    a->instrument[v] = (u8)n;
    for (int i = 0; i < 5; i++)
        reg(a, op[i] + modulator[v], patch[i]);
    if (carrier[v] != 255)
        for (int i = 0; i < 5; i++)
            reg(a, op[i] + carrier[v], patch[i + 5]);
    if (channel[v] != 255) reg(a, 0xc0 + channel[v], patch[10]);
}

static void note(sr_audio *a, int v, int n) {
    static const int fnum[] = {172, 182, 193, 205, 217, 230, 243, 258, 273, 290, 307, 325};
    key_off(a, v);
    if (v <= 6) {
        int f = fnum[n % 12];
        int b = (f >> 8) | ((n / 12 + 2) << 2);
        reg(a, 0xa0 + v, f);
        reg(a, 0xb0 + v, v < 6 ? b | 0x20 : b);
    }
    if (v >= 6) {
        a->drums |= 0x10 >> (v - 6);
        reg(a, 0xbd, a->drums);
    }
}

static void volume(sr_audio *a, int op, u8 level, int value) {
    static const u8 attenuation[] = {63, 20, 16, 14, 12, 10, 9, 8, 7, 6, 6, 5, 5, 4, 4, 4,
                                     4,  4,  3,  3,  3,  3,  2, 2, 2, 1, 1, 1, 1, 0, 0};
    int gain = (level & 63) + attenuation[value];
    reg(a, 0x40 + op, (level & 0xc0) | (gain > 63 ? 63 : gain));
}

/* func_5A55. A delay includes the interrupt that encounters it. Bound the
 * burst as well as the stream in case a damaged loop has no delay. */
static int interrupt(sr_audio *a) {
    for (int i = 0; i < 256; i++) {
        if (a->delay) {
            a->delay--;
            return 1;
        }
        if (a->pos + 2 > a->end) return 0;
        int cmd = a->song[a->pos++], arg = a->song[a->pos++];
        int v = cmd >> 4;
        if (v >= 11) return 0;
        switch (cmd & 7) {
        case 0: a->delay = arg; break;
        case 1:
            if (arg >= a->instruments) return 0;
            set_instrument(a, v, arg);
            break;
        case 2: note(a, v, arg); break;
        case 3: key_off(a, v); break;
        case 4: {
            if (arg > 30) return 0;
            const u8 *patch = a->song + 16 * a->instrument[v];
            if (carrier[v] != 255) volume(a, carrier[v], patch[6], arg);
            if (carrier[v] == 255 || (patch[10] & 1)) volume(a, modulator[v], patch[1], arg);
            break;
        }
        case 5: a->pos = a->loop; break;
        case 6: a->loop = a->pos; break;
        case 7: break; /* intro animation sync */
        }
    }
    return 0;
}
#endif

int sr_audio_track(sr_audio *a, const sr_assets *assets, int track) {
#ifdef SR_MUSIC
    a->end = 0;
    if (track < 0) return 1;
    if (!assets || assets->muzax_len < 60 || track >= 10) return 0;
    const u8 *entry = assets->muzax + track * 6;
    size_t start = rd16le(entry), size = rd16le(entry + 4);
    size_t end = track == 9 ? assets->muzax_len : rd16le(entry + 6);
    int n = rd16le(entry + 2);
    if (start < 60 || start >= end || end > assets->muzax_len || size > sizeof a->song || n < 1 ||
        (size_t)n * 16 >= size)
        return 0;
    if (sr_lzss_decompress(assets->muzax + start, end - start, a->song, size) != size) return 0;
    a->end = (int)size;
    a->instruments = n;
    a->pos = a->loop = n * 16;
    memset(a->instrument, 0, sizeof a->instrument);
    a->samples = a->delay = 0;
    OPL3_Reset(&a->chip, SR_AUDIO_RATE);
    reg(a, 1, 0x20);
    a->drums = 0xe0;
    reg(a, 0xbd, a->drums);
    reg(a, 0xa8, 0xac);
    reg(a, 0xb8, 0x0c);
    reg(a, 0xa7, 2);
    reg(a, 0xb7, 0x0d);
    return 1;
#else
    return track < 0;
#endif
}

void sr_audio_mix(sr_audio *a, i16 *stereo, int frames) {
    memset(stereo, 0, (size_t)frames * 2 * sizeof *stereo);
#ifdef SR_MUSIC
    for (int i = 0; i < frames && a->end;) {
        if (!a->samples) {
            if (!interrupt(a)) {
                a->end = 0;
                break;
            }
            a->samples = SR_AUDIO_RATE / 180;
        }
        int count = a->samples < frames - i ? a->samples : frames - i;
        OPL3_GenerateStream(&a->chip, stereo + 2 * i, count);
        i += count;
        a->samples -= count;
    }
#endif
    for (int i = 0; i < frames; i++) {
        int effect = 0;
        if (a->left) {
            effect = ((int)*a->pcm - 128) * 112;
            a->fraction += a->rate;
            while (a->fraction >= SR_AUDIO_RATE && a->left) {
                a->fraction -= SR_AUDIO_RATE;
                a->pcm++;
                a->left--;
            }
        }
        for (int c = 2 * i; c < 2 * i + 2; c++)
            stereo[c] = (i16)(stereo[c] / 2 + effect);
    }
}
