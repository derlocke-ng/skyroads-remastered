#ifndef SR_UI_H
#define SR_UI_H

#include "session.h"

void sr_ui_setup(sr_fb *fb, const char *error, int touch);
void sr_ui_draw(sr_fb *fb, const sr_assets *a, const sr_session *s);
void sr_ui_draw_at(sr_fb *fb, const sr_assets *a, const sr_session *s, u32 elapsed);
/* In 320x200 pixels. Selects the item under the pointer, returns 1 for a hit. */
int sr_ui_point(sr_session *s, int x, int y);
int sr_ui_volume_at(sr_session *s, int x, int y, int dragging);

#endif
