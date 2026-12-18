#include "session.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* Retain the original profile layout, including saves made before volume control. */
_Static_assert(offsetof(sr_profile, slot) == 64, "save slot layout changed");
_Static_assert(offsetof(sr_profile, keys) == 38, "key binding layout changed");

const char *const sr_filter_names[SR_FILTERS] = {"SHARP", "SMOOTH", "SCALE3X", "SPRITES 3X"};
const int sr_resolutions[SR_RESOLUTIONS][2] = {{0, 0},      {640, 480},   {960, 720},   {1280, 720},
                                               {1280, 960}, {1920, 1080}, {2560, 1440}, {3840, 2160}};

enum { PROFILE_V1 = 0x53520001, PROFILE_VOLUME, PROFILE_RESOLUTION };

static u32 hash_bytes(const void *p, size_t n) {
    const u8 *bytes = p;
    u32 h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ bytes[i]) * 16777619u;
    return h;
}

static u32 road_hash(const sr_assets *a) {
    return hash_bytes(a->level, (size_t)a->nlevels * sizeof(sr_level));
}

void sr_session_pack(const sr_session *s, const sr_assets *a, sr_savefile *out) {
    memset(out, 0, sizeof *out);
    out->version = PROFILE_RESOLUTION;
    out->roads = road_hash(a);
    out->profile = s->profile;
    out->checksum = hash_bytes(out, offsetof(sr_savefile, checksum));
}

int sr_session_unpack(sr_session *s, const sr_assets *a, const void *data, size_t size) {
    if (!data || size != sizeof(sr_savefile)) return 0;
    sr_savefile file;
    memcpy(&file, data, size);
    const sr_profile *p = &file.profile;
    if (file.version < PROFILE_V1 || file.version > PROFILE_RESOLUTION || file.roads != road_hash(a) ||
        file.checksum != hash_bytes(data, offsetof(sr_savefile, checksum)) || p->last_slot >= SR_SLOTS ||
        p->filter >= SR_FILTERS)
        return 0;
    if (file.version < PROFILE_VOLUME) {
        file.profile.volume = SR_DEFAULT_VOLUME;
        file.profile.muted = 0;
    }
    if (file.version < PROFILE_RESOLUTION) file.profile.resolution = 0;
    if (p->volume > 100 || p->muted > 1 || p->resolution >= SR_RESOLUTIONS) return 0;
    for (int i = 0; i < SR_SLOTS; i++) {
        const sr_game *g = &p->slot[i];
        if (!g->mode) continue;
        if (g->mode != SR_MODE_PLAY || g->over || g->level < 0 || g->level >= a->nlevels || g->ship.z < 0 ||
            g->ship.z > (SR_MAX_ROWS + 32) * 65536 || g->ship.speed < 0 || g->ship.speed > 0x2aaa ||
            g->ship.gravity >= 0 || g->ship.gravity_raw != a->level[g->level].gravity_raw)
            return 0;
    }
    s->profile = *p;
    return 1;
}

/* 56DF / 5737: 33 little-endian words. Read progress, leave DOS settings
 * and the original file alone. The road counters begin at DS:451C. */
int sr_session_import_cfg(sr_session *s, const u8 *data, size_t size) {
    if (!data || size != 66) return 0;
    u16 sum = 0;
    for (int i = 1; i <= 32; i++)
        sum += rd16le(data + i * 2) ^ i;
    if (sum != rd16le(data)) return 0;
    for (int i = 0; i < 30; i++) {
        int n = rd16le(data + 6 + i * 2);
        s->profile.completed[i] = n > 7 ? 7 : (u8)n;
    }
    return 1;
}

int sr_completed(const sr_session *s) {
    int total = 0;
    for (int i = 0; i < 30; i++)
        total += s->profile.completed[i] != 0;
    return total;
}

void sr_session_init(sr_session *s) {
    memset(s, 0, sizeof *s);
    s->screen = SR_TITLE;
    s->road = 1;
    s->backdrop = s->road_visible = s->dashboard = 1;
    s->profile.effects = s->profile.rewind = 1;
    s->profile.volume = SR_DEFAULT_VOLUME;
#ifdef SR_MUSIC
    s->profile.music = 1;
#endif
}

void sr_session_message(sr_session *s, const char *message) {
    s->toast = message;
    s->toast_ticks = SR_TICK_HZ * 2;
}

static void volume_changed(sr_session *s) {
    s->dirty = 1;
    if (s->screen == SR_SETTINGS) return;
    snprintf(s->volume_text, sizeof s->volume_text, "VOLUME %u%%", (unsigned)s->profile.volume);
    sr_session_message(s, s->profile.muted ? "MUTED" : s->volume_text);
}

void sr_session_volume(sr_session *s, int percent) {
    s->profile.volume = (u8)(percent < 0 ? 0 : percent > 100 ? 100 : percent);
    s->profile.muted = 0;
    volume_changed(s);
}

static void mute(sr_session *s) {
    if (!s->profile.volume)
        sr_session_volume(s, SR_DEFAULT_VOLUME);
    else {
        s->profile.muted ^= 1;
        volume_changed(s);
    }
}

static void enter(sr_session *s, enum sr_screen screen, int cursor) {
    s->previous = s->game;
    s->screen = screen;
    s->cursor = cursor;
    s->binding = s->rewinding = s->toast_ticks = 0;
}

static void submenu(sr_session *s, enum sr_screen screen, int cursor) {
    s->parent = s->screen;
    s->parent_cursor = s->cursor;
    enter(s, screen, cursor);
}

static void resume(sr_session *s) {
    s->count = s->head = 0;
    s->all_cleared = 0;
    if (s->game.level) s->road = s->game.level;
    enter(s, SR_DRIVE, 0);
}

void sr_session_start(sr_session *s, const sr_assets *a, int level, int mode) {
    if (level < 0 || level >= a->nlevels) return;
    if (mode == SR_MODE_DEMO && !a->demo_len) {
        sr_session_message(s, "DEMO.REC MISSING");
        return;
    }
    sr_game_start(&s->game, &a->level[level], level, mode);
    resume(s);
}

/* Menus opened over a run keep its backdrop and music. */
int sr_session_in_game(const sr_session *s) {
    enum sr_screen screen = s->screen;
    if (screen == SR_LOAD || screen == SR_SAVE || screen == SR_SETTINGS || screen == SR_CONTROLS ||
        screen == SR_CONFIRM)
        screen = s->parent;
    return screen == SR_DRIVE || screen == SR_PAUSE || screen == SR_RESULT;
}

/* Touch mode fills the display and has no window size settings. */
static const int touch_settings[] = {SR_SET_VOLUME, SR_SET_FILTER,   SR_SET_MUSIC, SR_SET_EFFECTS,
                                     SR_SET_REWIND, SR_SET_CONTROLS, SR_SET_BACK};

int sr_setting_at(const sr_session *s, int row) {
    return s->touch ? touch_settings[row] : row;
}

int sr_session_choices(const sr_session *s) {
    switch (s->screen) {
    case SR_TITLE: return 6;
    case SR_PAUSE: return 7;
    case SR_RESULT: return 3;
    case SR_SETTINGS:
        return s->touch ? (int)(sizeof touch_settings / sizeof *touch_settings) : SR_SETTINGS_COUNT;
    case SR_CONTROLS: return SR_BINDINGS + 2;
    case SR_LOAD:
    case SR_SAVE: return SR_SLOTS + 1;
    case SR_CONFIRM: return 2;
    default: return 0;
    }
}

static void save(sr_session *s, int slot) {
    s->profile.slot[slot] = s->game;
    s->profile.last_slot = (u8)slot;
    s->dirty = 1;
    enter(s, s->parent, s->parent_cursor);
    sr_session_message(s, "GAME SAVED");
}

static void load(sr_session *s, int slot) {
    if (s->profile.slot[slot].mode != SR_MODE_PLAY) {
        sr_session_message(s, "EMPTY SLOT");
        return;
    }
    s->game = s->profile.slot[slot];
    s->profile.last_slot = (u8)slot;
    s->dirty = 1;
    resume(s);
    sr_session_message(s, "GAME LOADED");
}

static void toggle(sr_session *s, int item, int delta) {
    sr_profile *p = &s->profile;
    switch (item) {
    case SR_SET_VOLUME: sr_session_volume(s, (p->muted ? 0 : p->volume) + delta * SR_VOLUME_STEP); return;
    case SR_SET_FILTER: p->filter = (u8)((p->filter + SR_FILTERS + delta) % SR_FILTERS); break;
    case SR_SET_RESOLUTION:
        p->resolution = (u8)((p->resolution + SR_RESOLUTIONS + delta) % SR_RESOLUTIONS);
        break;
    case SR_SET_INTEGER: p->integer ^= 1; break;
    case SR_SET_FULLSCREEN: p->fullscreen ^= 1; break;
    case SR_SET_MUSIC:
        if (s->audio_available & 1) p->music ^= 1;
        break;
    case SR_SET_EFFECTS:
        if (s->audio_available & 2) p->effects ^= 1;
        break;
    case SR_SET_REWIND:
        p->rewind ^= 1;
        s->count = s->head = 0;
        break;
    default: return;
    }
    s->dirty = 1;
}

static void back(sr_session *s) {
    switch (s->screen) {
    case SR_TITLE: s->quit = 1; break;
    case SR_RESULT:
    case SR_ROADS: enter(s, SR_TITLE, 0); break;
    case SR_DRIVE:
        if (s->game.mode == SR_MODE_PLAY)
            enter(s, SR_PAUSE, 0);
        else
            enter(s, SR_TITLE, 0);
        break;
    case SR_PAUSE: enter(s, SR_DRIVE, 0); break;
    case SR_CONFIRM: enter(s, SR_SAVE, s->pending_slot); break;
    case SR_CONTROLS:
        enter(s, SR_SETTINGS, 0);
        s->cursor = sr_session_choices(s) - 2; /* Controls is immediately above Back. */
        break;
    default: enter(s, s->parent, s->parent_cursor); break;
    }
}

static void choose(sr_session *s, const sr_assets *a) {
    int n = s->cursor;
    int slot = s->profile.last_slot;
    switch (s->screen) {
    case SR_TITLE:
        switch (n) {
        case 0: enter(s, SR_ROADS, 0); break;
        case 1: submenu(s, SR_LOAD, slot); break;
        case 2: sr_session_start(s, a, 0, SR_MODE_DEMO); break;
        case 3: submenu(s, SR_SETTINGS, 0); break;
        case 4:
            s->help_page = 0;
            submenu(s, SR_HELP, 0);
            break;
        case 5: s->quit = 1; break;
        }
        break;
    case SR_HELP:
        if (++s->help_page == 3) back(s);
        break;
    case SR_ROADS: sr_session_start(s, a, s->road, SR_MODE_PLAY); break;
    case SR_DRIVE:
        if (s->game.mode == SR_MODE_DEMO) back(s);
        break;
    case SR_PAUSE:
        switch (n) {
        case 0: back(s); break;
        case 1: sr_session_start(s, a, s->game.level, SR_MODE_PLAY); break;
        case 2: submenu(s, SR_SAVE, slot); break;
        case 3: submenu(s, SR_LOAD, slot); break;
        case 4: submenu(s, SR_SETTINGS, 0); break;
        case 5: enter(s, SR_ROADS, 0); break;
        case 6: enter(s, SR_TITLE, 0); break;
        }
        break;
    case SR_SAVE:
        if (n == SR_SLOTS)
            back(s);
        else if (s->profile.slot[n].mode) {
            s->pending_slot = n;
            enter(s, SR_CONFIRM, 0);
        } else
            save(s, n);
        break;
    case SR_CONFIRM:
        if (n == 1)
            save(s, s->pending_slot);
        else
            back(s);
        break;
    case SR_LOAD:
        if (n == SR_SLOTS)
            back(s);
        else
            load(s, n);
        break;
    case SR_SETTINGS:
        n = sr_setting_at(s, n);
        if (n == SR_SET_BACK)
            back(s);
        else if (n == SR_SET_CONTROLS)
            enter(s, SR_CONTROLS, 0);
        else if (n == SR_SET_VOLUME)
            mute(s);
        else
            toggle(s, n, 1);
        break;
    case SR_CONTROLS:
        if (n < SR_BINDINGS)
            s->binding = 1;
        else if (n == SR_BINDINGS) {
            memset(s->profile.keys, 0, sizeof s->profile.keys);
            memset(s->profile.buttons, 0, sizeof s->profile.buttons);
            s->dirty = 1;
        } else
            back(s);
        break;
    case SR_RESULT:
        if (n == 2 || (s->all_cleared && n == 0))
            enter(s, SR_TITLE, 0);
        else if (n == 1)
            enter(s, SR_ROADS, 0);
        else if (s->game.ship.finished && s->game.level + 1 < a->nlevels)
            sr_session_start(s, a, s->game.level + 1, SR_MODE_PLAY);
        else
            sr_session_start(s, a, s->game.level, SR_MODE_PLAY);
        break;
    }
}

void sr_session_action(sr_session *s, const sr_assets *a, enum sr_action action) {
    int delta = (action == SR_UP || action == SR_LEFT || action == SR_PREV) ? -1 : 1;
    int driving = s->screen == SR_DRIVE || s->screen == SR_RESULT;
    int count = sr_session_choices(s);
    sr_game *g = &s->game;
    switch (action) {
    case SR_FOCUS_LOST:
        if (s->screen == SR_DRIVE && g->mode == SR_MODE_PLAY) enter(s, SR_PAUSE, 0);
        break;
    case SR_BACK: back(s); break;
    case SR_OK: choose(s, a); break;
    case SR_LEFT:
    case SR_RIGHT:
    case SR_UP:
    case SR_DOWN:
        if (s->screen == SR_ROADS) {
            if (action == SR_LEFT || action == SR_RIGHT) delta *= 15;
            int roads = a->nlevels - 1;
            if (roads > 0) s->road = 1 + (s->road - 1 + delta % roads + roads) % roads;
        } else if (s->screen == SR_HELP)
            s->help_page = (s->help_page + delta + 3) % 3;
        else if (action == SR_UP || action == SR_DOWN) {
            if (count) s->cursor = (s->cursor + delta + count) % count;
        } else if (s->screen == SR_SETTINGS)
            toggle(s, sr_setting_at(s, s->cursor), delta);
        else if (s->screen == SR_CONTROLS)
            s->device ^= 1;
        break;
    case SR_OPTIONS:
        if (s->screen == SR_SETTINGS)
            back(s);
        else if (driving || s->screen == SR_PAUSE || s->screen == SR_TITLE || s->screen == SR_ROADS)
            submenu(s, SR_SETTINGS, SR_SET_VOLUME);
        break;
    case SR_RESTART:
        if (driving || s->screen == SR_PAUSE) sr_session_start(s, a, g->level, g->mode);
        break;
    case SR_PREV:
    case SR_NEXT:
        if (driving)
            sr_session_start(s, a, (g->level + a->nlevels + delta) % a->nlevels,
                             g->mode == SR_MODE_FLY ? SR_MODE_FLY : SR_MODE_PLAY);
        break;
    case SR_VIEWER:
        sr_session_start(s, a, driving ? g->level : s->road,
                         driving && g->mode == SR_MODE_FLY ? SR_MODE_PLAY : SR_MODE_FLY);
        break;
    case SR_DEMO: sr_session_start(s, a, 0, SR_MODE_DEMO); break;
    case SR_FILTER: toggle(s, SR_SET_FILTER, 1); break;
    case SR_INTEGER: toggle(s, SR_SET_INTEGER, 1); break;
    case SR_FULLSCREEN: toggle(s, SR_SET_FULLSCREEN, 1); break;
    case SR_MUTE: mute(s); break;
    case SR_QUIETER: toggle(s, SR_SET_VOLUME, -1); break;
    case SR_LOUDER: toggle(s, SR_SET_VOLUME, 1); break;
    case SR_QUICKSAVE:
        if (s->screen == SR_DRIVE && g->mode == SR_MODE_PLAY) {
            submenu(s, SR_SAVE, s->profile.last_slot);
            save(s, s->profile.last_slot);
        }
        break;
    case SR_QUICKLOAD:
        if (driving || s->screen == SR_TITLE) load(s, s->profile.last_slot);
        break;
    }
}

unsigned sr_session_tick(sr_session *s, const sr_assets *a, unsigned input, int rewind) {
    if (s->toast_ticks) s->toast_ticks--;
    sr_game *g = &s->game;
    int can_rewind = s->profile.rewind && g->mode == SR_MODE_PLAY;
    if (can_rewind && rewind && (s->screen == SR_DRIVE || s->screen == SR_RESULT)) {
        if (s->count) {
            enter(s, SR_DRIVE, 0);
            s->head = (s->head + SR_HISTORY - 1) % SR_HISTORY;
            *g = s->history[s->head];
            s->count--;
        }
        s->rewinding = 1;
        return 0;
    }
    s->rewinding = 0;
    if (s->screen != SR_DRIVE) return 0;
    if (can_rewind) {
        s->history[s->head] = *g;
        s->head = (s->head + 1) % SR_HISTORY;
        if (s->count < SR_HISTORY) s->count++;
    }
    s->previous = *g;
    sr_game_tick(g, &a->level[g->level], a, input);
    if (g->over) {
        if (g->mode == SR_MODE_DEMO)
            enter(s, SR_TITLE, 2);
        else {
            if (g->ship.finished && g->level > 0 && g->level <= 30) {
                u8 *wins = &s->profile.completed[g->level - 1];
                s->all_cleared = !*wins && sr_completed(s) == 29;
                if (*wins < 7) (*wins)++;
                s->dirty = 1;
                s->head = s->count = 0; /* a finish commits the road once */
            }
            enter(s, SR_RESULT, 0);
        }
    }
    return s->profile.effects ? g->sfx_mask : 0;
}
