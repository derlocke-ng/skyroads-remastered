#include "touch.h"

#include <string.h>

static void add(sr_touch *pad, int x, int y, int w, int h, unsigned key, const char *label) {
    pad->button[pad->count++] = (sr_button){x, y, w, h, key, label};
}

void sr_touch_clear(sr_touch *pad) {
    memset(pad->fingers, 0, sizeof pad->fingers);
    pad->pressed = 0;
}

void sr_touch_layout(sr_touch *pad, int width, int height, const sr_session *s, int loaded) {
    if (width <= 0 || height <= 0) return;
    if (s->screen != pad->screen && !(s->screen == SR_DRIVE && s->rewinding)) sr_touch_clear(pad);
    pad->screen = s->screen;
    pad->w = 320;
    pad->h = 240;
    if (width * 3 >= height * 4)
        pad->w = width * 240 / height;
    else
        pad->h = height * 320 / width;
    pad->count = 0;
    if (!loaded) return;
    int right = pad->w - 12, bottom = pad->h - 14;
    if (s->screen == SR_TITLE)
        add(pad, right - 46, 10, 46, 27, SR_TOUCH_ZIP, "ZIP");
    else if (s->screen == SR_DRIVE && s->game.mode != SR_MODE_DEMO) {
        add(pad, right - 48, 10, 48, 27, SR_TOUCH_BACK, "PAUSE");
        add(pad, 43, bottom - 94, 30, 30, SR_IN_UP, NULL);
        add(pad, 11, bottom - 62, 30, 30, SR_IN_LEFT, NULL);
        add(pad, 75, bottom - 62, 30, 30, SR_IN_RIGHT, NULL);
        add(pad, 43, bottom - 30, 30, 30, SR_IN_DOWN, NULL);
        add(pad, right - 65, bottom - 69, 65, 60, SR_IN_JUMP, "JUMP");
    } else
        add(pad, right - 42, 10, 42, 27, SR_TOUCH_BACK, "BACK");

    if ((s->screen == SR_DRIVE || (s->screen == SR_RESULT && s->count)) && s->profile.rewind &&
        s->game.mode == SR_MODE_PLAY)
        add(pad, right - 58, bottom - 116, 58, 33, SR_TOUCH_REWIND, "<< REW");
}

static unsigned hit(const sr_touch *pad, int x, int y) {
    for (int i = 0; i < pad->count; i++) {
        const sr_button *b = &pad->button[i];
        if (!b->label) {
            /* The whole square works, including both axes in the corners. */
            int dx = x - 58, dy = y - (pad->h - 61);
            if (dx < -56 || dx > 56 || dy < -56 || dy > 56) continue;
            unsigned key = dx < -15 ? SR_IN_LEFT : dx > 15 ? SR_IN_RIGHT : 0;
            return key | (dy < -15 ? SR_IN_UP : dy > 15 ? SR_IN_DOWN : 0);
        }
        if (x >= b->x - 3 && x < b->x + b->w + 3 && y >= b->y - 3 && y < b->y + b->h + 3) return b->key;
    }
    return 0;
}

void sr_touch_release(sr_touch *pad, uint64_t id) {
    for (int i = 0; i < 8; i++)
        if (pad->fingers[i].id == id) pad->fingers[i].keys = 0;
}

unsigned sr_touch_press(sr_touch *pad, uint64_t id, int x, int y) {
    sr_touch_release(pad, id);
    unsigned keys = hit(pad, x, y);
    if (!keys || keys == SR_TOUCH_BACK || keys == SR_TOUCH_ZIP) return keys;
    for (int i = 0; i < 8; i++)
        if (!pad->fingers[i].keys) {
            pad->fingers[i].id = id;
            pad->fingers[i].keys = keys;
            /* A quick tap can begin and end between two 36 Hz ticks. */
            pad->pressed |= keys & SR_IN_JUMP;
            break;
        }
    return keys;
}

unsigned sr_touch_held(const sr_touch *pad) {
    unsigned keys = 0;
    for (int i = 0; i < 8; i++)
        keys |= pad->fingers[i].keys;
    return keys;
}

unsigned sr_touch_tick(sr_touch *pad) {
    unsigned keys = sr_touch_held(pad) | pad->pressed;
    pad->pressed = 0;
    return keys;
}
