#ifndef SR_TOUCH_H
#define SR_TOUCH_H

#include "session.h"

/* The low five bits are the ordinary driving inputs. */
enum { SR_TOUCH_REWIND = 1 << 5, SR_TOUCH_BACK = 1 << 6, SR_TOUCH_ZIP = 1 << 7 };

typedef struct {
    int x, y, w, h;
    unsigned key;
    const char *label;
} sr_button;

typedef struct {
    int w, h; /* The 320x240 game is centred inside these logical bounds. */
    sr_button button[8];
    int count;
    struct {
        uint64_t id;
        unsigned keys;
    } fingers[8];
    unsigned pressed;
    enum sr_screen screen;
} sr_touch;

void sr_touch_layout(sr_touch *pad, int width, int height, const sr_session *s, int loaded);
void sr_touch_clear(sr_touch *pad);
unsigned sr_touch_held(const sr_touch *pad);
unsigned sr_touch_tick(sr_touch *pad);
/* Press or move a finger. Returns the button mask under it. */
unsigned sr_touch_press(sr_touch *pad, uint64_t id, int x, int y);
void sr_touch_release(sr_touch *pad, uint64_t id);

#endif
