#ifndef SR_SESSION_H
#define SR_SESSION_H

#include "game.h"

#define SR_HISTORY        (12 * SR_TICK_HZ)
#define SR_SLOTS          3
#define SR_BINDINGS       6 /* left, right, accelerate, brake, jump, rewind */
#define SR_DEFAULT_VOLUME 10
#define SR_VOLUME_STEP    5

enum sr_screen {
    SR_TITLE,
    SR_ROADS,
    SR_DRIVE,
    SR_PAUSE,
    SR_RESULT,
    SR_SETTINGS,
    SR_CONTROLS,
    SR_HELP,
    SR_LOAD,
    SR_SAVE,
    SR_CONFIRM
};
enum sr_action {
    SR_UP,
    SR_DOWN,
    SR_LEFT,
    SR_RIGHT,
    SR_OK,
    SR_BACK,
    SR_RESTART,
    SR_NEXT,
    SR_PREV,
    SR_VIEWER,
    SR_DEMO,
    SR_OPTIONS,
    SR_FILTER,
    SR_INTEGER,
    SR_FULLSCREEN,
    SR_QUICKSAVE,
    SR_QUICKLOAD,
    SR_MUTE,
    SR_QUIETER,
    SR_LOUDER,
    SR_FOCUS_LOST
};
enum { SR_SHARP, SR_SMOOTH, SR_SCALE3X, SR_SPRITES, SR_FILTERS };
enum { SR_RESOLUTIONS = 8 };
extern const int sr_resolutions[SR_RESOLUTIONS][2];
extern const char *const sr_filter_names[SR_FILTERS];
enum sr_setting {
    SR_SET_VOLUME,
    SR_SET_FILTER,
    SR_SET_RESOLUTION,
    SR_SET_INTEGER,
    SR_SET_FULLSCREEN,
    SR_SET_MUSIC,
    SR_SET_EFFECTS,
    SR_SET_REWIND,
    SR_SET_CONTROLS,
    SR_SET_BACK,
    SR_SETTINGS_COUNT
};

typedef struct {
    u8 filter, integer, fullscreen, music, effects, rewind;
    u8 completed[30], last_slot, resolution;     /* resolution occupies the padding byte in v1/v2 */
    u16 keys[SR_BINDINGS], buttons[SR_BINDINGS]; /* platform ID + 1, zero uses the defaults */
    u8 volume, muted;                            /* occupy the two alignment bytes before slot in v1 */
    sr_game slot[SR_SLOTS];                      /* mode 0 means empty */
} sr_profile;

/* Saves are local to the same engine layout and road data. No process
 * addresses, SDL objects or game data are serialized. */
typedef struct {
    u32 version, roads;
    sr_profile profile;
    u32 checksum;
} sr_savefile;

typedef struct {
    sr_game game, previous, history[SR_HISTORY];
    int head, count, rewinding;
    sr_profile profile;
    enum sr_screen screen, parent;
    int cursor, parent_cursor, road, help_page, pending_slot;
    int dirty, quit, audio_available, all_cleared;
    int device, binding, touch;
    char names[SR_BINDINGS][2][13];
    int toast_ticks;
    const char *toast;
    char volume_text[24];
    int backdrop, road_visible, dashboard;
} sr_session;

void sr_session_init(sr_session *s);
void sr_session_start(sr_session *s, const sr_assets *a, int level, int mode);
void sr_session_action(sr_session *s, const sr_assets *a, enum sr_action action);
unsigned sr_session_tick(sr_session *s, const sr_assets *a, unsigned input, int rewind);
int sr_session_choices(const sr_session *s);
int sr_setting_at(const sr_session *s, int row);
int sr_session_in_game(const sr_session *s);
void sr_session_message(sr_session *s, const char *message);
void sr_session_volume(sr_session *s, int percent);
void sr_session_pack(const sr_session *s, const sr_assets *a, sr_savefile *out);
int sr_session_unpack(sr_session *s, const sr_assets *a, const void *data, size_t size);
int sr_session_import_cfg(sr_session *s, const u8 *data, size_t size);
int sr_completed(const sr_session *s);

#endif
