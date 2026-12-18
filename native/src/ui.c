#include "ui.h"

#include <stdio.h>
#include <string.h>

/* The menus need eight colours. Some worlds use the whole upper palette,
 * so relocate those pixels before drawing a banner or dimming the scene. */
enum { INK = 248, NAVY, STEEL, BLUE, CYAN, ICE, GOLD, WHITE };
static const u8 ui_pal[8][3] = {{1, 2, 7},    {3, 6, 14},   {9, 16, 27},  {9, 26, 42},
                                {18, 56, 60}, {39, 49, 59}, {63, 52, 19}, {62, 63, 63}};

static void reserve_overlay(sr_fb *fb) {
    u8 used[256] = {0}, replacement[8] = {0};
    for (size_t i = 0; i < sizeof fb->px; i++)
        used[fb->px[i]] = 1;
    int slot = 1;
    for (int i = INK; i < 256; i++) {
        if (!used[i]) continue;
        /* Don't move scenery into the ship range used by the sprite filter. */
        while (slot < INK && (used[slot] || (slot >= SR_PALBASE_CARS && slot < SR_PALBASE_DASH)))
            slot++;
        if (slot == INK) break;
        memcpy(fb->pal[slot], fb->pal[i], 3);
        replacement[i - INK] = (u8)slot++;
    }
    for (size_t i = 0; i < sizeof fb->px; i++)
        if (fb->px[i] >= INK) fb->px[i] = replacement[fb->px[i] - INK];
    sr_fb_set_pal(fb, INK, ui_pal, 8);
}

/* Five-pixel capitals. Bits within each row run from left to right. */
static const u8 font[][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {15, 16, 16, 16, 16, 16, 15},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {15, 16, 16, 19, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14},
    {7, 2, 2, 2, 2, 18, 12},      {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 25, 21, 19, 19, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
    {0, 0, 0, 0, 0, 0, 0},        {1, 1, 2, 4, 8, 16, 16},      {0, 0, 0, 31, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 4},        {0, 4, 0, 0, 0, 4, 0},        {8, 4, 2, 1, 2, 4, 8},
    {2, 4, 8, 16, 8, 4, 2},       {25, 26, 2, 4, 8, 11, 19},    {0, 4, 4, 31, 4, 4, 0},
    {14, 17, 1, 2, 4, 0, 4}};

static void text(sr_fb *fb, int x, int y, const char *label, int color) {
    for (; *label; x += 6, label++) {
        char c = *label;
        if (c >= 'a' && c <= 'z') c -= 32;
        const char *chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 /-.:><%+?";
        const char *p = strchr(chars, c);
        if (!p) continue;
        const u8 *glyph = font[p - chars];
        for (int j = 0; j < 7; j++)
            for (int i = 0; i < 5; i++)
                if (glyph[j] & (16 >> i)) sr_fb_fill_rect(fb, x + i, y + j, 1, 1, (u8)color);
    }
}

static void center(sr_fb *fb, int y, const char *label, int color) {
    text(fb, 160 - (int)strlen(label) * 3, y, label, color);
}

static void panel(sr_fb *fb, int x, int y, int w, int h) {
    sr_fb_fill_rect(fb, x + 3, y + 3, w, h, INK);
    sr_fb_fill_rect(fb, x + 2, y, w - 4, h, STEEL);
    sr_fb_fill_rect(fb, x, y + 2, w, h - 4, STEEL);
    sr_fb_fill_rect(fb, x + 1, y + 2, w - 2, h - 4, NAVY);
    sr_fb_fill_rect(fb, x + 2, y + 1, w - 4, h - 2, NAVY);
    sr_fb_fill_rect(fb, x + 3, y, w - 6, 1, CYAN);
    sr_fb_fill_rect(fb, x + 3, y + h - 1, w - 6, 1, BLUE);
}

static void banner(sr_fb *fb, int y, const char *label) {
    int w = 12 + (int)strlen(label) * 6;
    sr_fb_fill_rect(fb, 160 - w / 2, y - 2, w, 11, INK);
    center(fb, y, label, GOLD);
}

void sr_ui_setup(sr_fb *fb, const char *error, int touch) {
    sr_fb_set_pal(fb, INK, ui_pal, 8);
    sr_fb_clear(fb, INK);
    for (int i = 1; i < 150; i++)
        sr_fb_fill_rect(fb, i * 419 % 320, i * i * 13 % 199, 1, 1, i % 8 ? STEEL : CYAN);
    for (int i = -6; i <= 6; i++)
        for (int y = 0; y < 70; y++)
            sr_fb_fill_rect(fb, 160 + i * (y + 6), 130 + y, 2, 1, BLUE);
    for (int y = 1; y < 9; y++)
        sr_fb_fill_rect(fb, 0, 130 + y * y, 320, 1, BLUE);
    panel(fb, 24, 37, 272, 106);
    center(fb, 49, "S K Y R O A D S", WHITE);
    center(fb, 62, "REMASTERED", CYAN);
    if (touch) {
        center(fb, 84, "CHOOSE YOUR ORIGINAL DOS GAME ZIP", ICE);
        center(fb, 96, "THE APP KEEPS A PRIVATE COPY", ICE);
        panel(fb, 94, 110, 132, 23);
        center(fb, 118, "OPEN GAME ZIP", GOLD);
    } else {
        center(fb, 84, "DROP YOUR DOS GAME ZIP OR FOLDER HERE", ICE);
        center(fb, 96, "OR CHOOSE ROADS.LZS FROM THE GAME", ICE);
        panel(fb, 43, 112, 111, 19);
        panel(fb, 166, 112, 111, 19);
        text(fb, 51, 118, "ENTER  OPEN FILE", GOLD);
        text(fb, 180, 118, "F  OPEN FOLDER", GOLD);
    }
    if (error) banner(fb, 166, error);
}

static void backdrop(sr_fb *fb, const sr_assets *a, int title) {
    const sr_image *bg = sr_imageset_first(&a->intro);
    sr_fb_clear(fb, 0);
    if (bg) {
        sr_fb_set_image_pal(fb, 0, bg);
        sr_fb_blit(fb, bg, 0, 0, 0, -1);
    }
    if (!title) return;
    if (a->intro.n > 2 && a->intro.rec[2].pix) {
        const sr_image *logo = &a->intro.rec[2];
        sr_fb_set_image_pal(fb, 50, logo);
        sr_fb_blit(fb, logo, 0, 5, 50, 0);
    } else
        center(fb, 34, "S K Y R O A D S", WHITE);
    sr_fb_fill_rect(fb, 53, 67, 43, 1, CYAN);
    sr_fb_fill_rect(fb, 224, 67, 43, 1, CYAN);
    center(fb, 64, "R E M A S T E R E D", CYAN);
}

static void road_select(sr_fb *fb, const sr_assets *a, const sr_session *s) {
    const sr_image *bg = sr_imageset_first(&a->gomenu);
    sr_fb_clear(fb, 0);
    if (bg) {
        sr_fb_set_image_pal(fb, 0, bg);
        sr_fb_blit(fb, bg, 0, 0, 0, -1);
    }
    if (a->gomenu.n >= 2) sr_fb_set_image_pal(fb, 230, &a->gomenu.rec[1]);
    for (int i = 0; i < 30; i++) {
        int x = (i / 15) * 160, y = (i % 15) / 3 * 39 + 13 + (i % 3) * 9;
        if (!bg) {
            if (!(i % 3)) text(fb, x + 3, y - 10, sr_world_name(i / 3), WHITE);
            char label[] = "ROAD 1";
            label[5] += i % 3;
            text(fb, x + 64, y, label, ICE);
        }
        if (i + 1 == s->road) {
            for (int j = y - 1; j <= y + 7; j++)
                for (int k = x + 61; k < x + 111; k++) {
                    u8 *p = &fb->px[320 * j + k];
                    *p = (*p == 2 || *p == ICE) ? GOLD : INK;
                }
            text(fb, x + 1, y, ">", GOLD);
            int top = y - (i % 3) * 9 - 1;
            sr_fb_fill_rect(fb, x + 8, top, 52, 1, GOLD);
            sr_fb_fill_rect(fb, x + 8, top + 26, 52, 1, GOLD);
            sr_fb_fill_rect(fb, x + 8, top, 1, 27, GOLD);
            sr_fb_fill_rect(fb, x + 59, top, 1, 27, GOLD);
        }
        for (int j = 0; j < s->profile.completed[i] && j < 7; j++)
            if (a->gomenu.n >= 2)
                sr_fb_blit(fb, &a->gomenu.rec[1], x + 112 + j * 7, y + 1, 230, 0);
            else
                sr_fb_fill_rect(fb, x + 112 + j * 7, y + 1, 5, 5, GOLD);
    }
}

static const char *result(const sr_ship *ship) {
    if (ship->finished) return "ROAD COMPLETED";
    switch (ship->state) {
    case SR_STATE_NO_FUEL: return "OUT OF FUEL";
    case SR_STATE_NO_OXYGEN: return "OUT OF OXYGEN";
    case SR_STATE_FELL: return "FELL OFF THE ROAD";
    case SR_STATE_BURNED: return "BURNING TILE";
    default: return "SHIP DESTROYED";
    }
}

static const char *onoff(int enabled) {
    return enabled ? "ON" : "OFF";
}

static int row_y(const sr_session *s) {
    return s->screen == SR_TITLE ? 87 : 112 - 7 * sr_session_choices(s);
}

enum { VOLUME_X = 142, VOLUME_W = 80 };

int sr_ui_volume_at(sr_session *s, int x, int y, int dragging) {
    if (s->screen != SR_SETTINGS) return 0;
    if (!dragging &&
        (x < VOLUME_X - 3 || x > VOLUME_X + VOLUME_W + 3 || y < row_y(s) - 3 || y >= row_y(s) + 10))
        return 0;
    s->cursor = SR_SET_VOLUME;
    int step = VOLUME_W * SR_VOLUME_STEP / 100;
    int value = ((x - VOLUME_X + step / 2) / step) * SR_VOLUME_STEP;
    value = value < 0 ? 0 : value > 100 ? 100 : value;
    if (s->profile.muted || s->profile.volume != value) sr_session_volume(s, value);
    return 1;
}

static void menu(sr_fb *fb, const sr_session *s, const sr_assets *a) {
    const sr_profile *p = &s->profile;
    const sr_game *g = &s->game;
    static const char *main_menu[] = {"SELECT ROAD", "LOAD GAME",   "WATCH DEMO",
                                      "SETTINGS",    "HOW TO PLAY", "QUIT"};
    static const char *paused[] = {"RESUME",   "RESTART ROAD", "SAVE GAME", "LOAD GAME",
                                   "SETTINGS", "SELECT ROAD",  "MAIN MENU"};
    static const char *settings[SR_SETTINGS_COUNT] = {
        "VOLUME", "FILTER",        "RESOLUTION", "INTEGER SCALE", "FULLSCREEN",
        "MUSIC",  "SOUND EFFECTS", "REWIND",     "CONTROLS",      "BACK"};
    static const char *bindings[] = {"LEFT", "RIGHT",  "THRUST",         "BRAKE",
                                     "JUMP", "REWIND", "RESET DEFAULTS", "BACK"};
    int n = sr_session_choices(s), y = row_y(s);
    int title = s->screen == SR_TITLE;
    int w = title ? 140 : 222, x = 160 - w / 2;
    char buf[64];
    const char *heading = "";
    switch (s->screen) {
    case SR_TITLE:
        snprintf(buf, sizeof buf, "%02d / 30 ROADS CLEARED", sr_completed(s));
        banner(fb, 183, buf);
        break;
    case SR_PAUSE: heading = sr_level_name(g->level); break;
    case SR_RESULT: heading = s->all_cleared ? "THE END  /  30 ROADS CLEARED" : result(&g->ship); break;
    case SR_SETTINGS: heading = "SETTINGS"; break;
    case SR_CONTROLS: heading = s->device ? "< GAMEPAD >" : "< KEYBOARD >"; break;
    case SR_LOAD: heading = "LOAD GAME"; break;
    case SR_SAVE: heading = "SAVE GAME"; break;
    case SR_CONFIRM:
        snprintf(buf, sizeof buf, "REPLACE SLOT %d?", s->pending_slot + 1);
        heading = buf;
        break;
    default: return;
    }
    if (title)
        panel(fb, x, y - 7, w, n * 14 + 7);
    else {
        panel(fb, x, y - 27, w, n * 14 + 27);
        center(fb, y - 19, heading, CYAN);
        sr_fb_fill_rect(fb, x + 8, y - 7, w - 16, 1, STEEL);
    }
    for (int i = 0; i < n; i++, y += 14) {
        const char *left = "", *right = NULL;
        switch (s->screen) {
        case SR_TITLE: left = main_menu[i]; break;
        case SR_PAUSE: left = paused[i]; break;
        case SR_RESULT:
            if (i == 0)
                left = s->all_cleared                      ? "FINISH"
                       : g->ship.finished && g->level < 30 ? "NEXT ROAD"
                                                           : "TRY AGAIN";
            else
                left = i == 1 ? "SELECT ROAD" : "MAIN MENU";
            break;
        case SR_CONFIRM: left = i ? "REPLACE SAVE" : "CANCEL"; break;
        case SR_CONTROLS:
            left = bindings[i];
            if (i < SR_BINDINGS)
                right = s->binding && i == s->cursor ? "PRESS INPUT" : s->names[i][s->device];
            break;
        case SR_SETTINGS: {
            int item = sr_setting_at(s, i);
            left = settings[item];
            if (item == SR_SET_VOLUME) {
                snprintf(buf, sizeof buf, "%u%%", (unsigned)p->volume);
                right = p->muted ? "MUTED" : buf;
            }
            if (item == SR_SET_FILTER) right = sr_filter_names[p->filter];
            if (item == SR_SET_RESOLUTION) {
                const int *size = sr_resolutions[p->resolution];
                snprintf(buf, sizeof buf, "%d X %d", size[0], size[1]);
                right = p->resolution ? buf : "AUTO";
            }
            if (item == SR_SET_INTEGER) right = onoff(p->integer);
            if (item == SR_SET_FULLSCREEN) right = onoff(p->fullscreen);
            if (item == SR_SET_MUSIC)
                right = !a->muzax_len              ? "NO MUZAX.LZS"
                        : (s->audio_available & 1) ? onoff(p->music)
                                                   : "UNAVAILABLE";
            if (item == SR_SET_EFFECTS)
                right = !a->sfx_len                ? "NO SFX.SND"
                        : (s->audio_available & 2) ? onoff(p->effects)
                                                   : "UNAVAILABLE";
            if (item == SR_SET_REWIND) right = onoff(p->rewind);
            break;
        }
        case SR_SAVE:
        case SR_LOAD:
            if (i == SR_SLOTS)
                left = "BACK";
            else {
                const sr_game *saved = &p->slot[i];
                snprintf(buf, sizeof buf, "%d  %s", i + 1,
                         saved->mode ? sr_level_name(saved->level) : "EMPTY");
                left = buf;
                if (saved->mode) {
                    unsigned sec = saved->tick / SR_TICK_HZ;
                    snprintf(buf + 40, 24, "%u:%02u", sec / 60, sec % 60);
                    right = buf + 40;
                }
            }
            break;
        default: break;
        }
        int active = s->cursor == i;
        if (active) {
            sr_fb_fill_rect(fb, x + 5, y - 3, w - 10, 13, BLUE);
            sr_fb_fill_rect(fb, x + 5, y - 3, 2, 13, GOLD);
            text(fb, x + 12, y, ">", GOLD);
        }
        text(fb, x + 24, y, left, active ? GOLD : WHITE);
        if (right) text(fb, x + w - 14 - 6 * (int)strlen(right), y, right, active ? GOLD : CYAN);
        if (s->screen == SR_SETTINGS && i == SR_SET_VOLUME) {
            int fill = p->muted ? 0 : VOLUME_W * p->volume / 100;
            sr_fb_fill_rect(fb, VOLUME_X, y + 2, VOLUME_W, 3, STEEL);
            sr_fb_fill_rect(fb, VOLUME_X, y + 2, fill, 3, CYAN);
            sr_fb_fill_rect(fb, VOLUME_X + fill - 1, y, 3, 7, active ? GOLD : WHITE);
        }
    }
    if (s->screen == SR_RESULT && !g->ship.finished && s->profile.rewind && s->count)
        banner(fb, 168,
               s->touch || p->keys[5] || p->buttons[5] ? "HOLD REWIND TO RETRY"
                                                       : "HOLD BACKSPACE OR LB TO REWIND");
    if (s->screen == SR_PAUSE) banner(fb, 178, "PAUSED");
    if (s->screen == SR_SETTINGS && s->cursor == SR_SET_VOLUME)
        banner(fb, 189, s->touch ? "DRAG TO ADJUST   TAP VOLUME TO MUTE" : "LEFT / RIGHT ADJUST    M MUTE");
    if (!s->touch && s->screen == SR_SETTINGS && s->cursor == SR_SET_RESOLUTION)
        banner(fb, 189, p->fullscreen ? "APPLIES IN WINDOWED MODE" : "LEFT / RIGHT CHANGE WINDOW SIZE");
    if (s->screen == SR_CONTROLS)
        banner(fb, 178,
               s->binding ? "CANCEL WITH BACK"
               : s->touch ? "TAP HEADING TO SWITCH DEVICE"
                          : "LEFT / RIGHT CHANGES DEVICE");
}

static void help(sr_fb *fb, const sr_assets *a, const sr_session *s) {
    if (s->help_page && a->helpmenu.n >= s->help_page) {
        const sr_image *page = &a->helpmenu.rec[s->help_page - 1];
        sr_fb_set_image_pal(fb, 0, page);
        sr_fb_blit(fb, page, 0, 0, 0, -1);
        return;
    }
    panel(fb, 18, 19, 284, 160);
    center(fb, 30, "REACH THE FINAL TUNNEL", CYAN);
    if (s->touch) {
        center(fb, 51, "SLIDE YOUR LEFT THUMB ON THE PAD", WHITE);
        center(fb, 67, "UP FOR THRUST / DOWN TO BRAKE", ICE);
        center(fb, 81, "MOVE DIAGONALLY TO STEER AND THRUST", ICE);
        center(fb, 102, "TAP JUMP WITH YOUR RIGHT THUMB", WHITE);
        center(fb, 116, "HOLD REW TO REWIND AFTER A CRASH", ICE);
        center(fb, 137, "PAUSE TO SAVE OR CHANGE SETTINGS", ICE);
        center(fb, 161, "TAP FOR ORIGINAL HELP", GOLD);
        return;
    }
    static const char *lines[] = {
        "STEER      LEFT / RIGHT    D-PAD",      "THRUST     UP              STICK UP",
        "BRAKE      DOWN            STICK DOWN", "JUMP       SPACE           A",
        "REWIND     BACKSPACE       LB",         "PAUSE      ESC             START",
        "SAVE/LOAD  F5 / F9         PAUSE MENU", "FILTER     F4              SETTINGS",
        "VOLUME     - / +   M MUTE  SETTINGS"};
    for (int i = 0; i < 9; i++)
        text(fb, 40, 48 + i * 12, lines[i], WHITE);
    center(fb, 161, "SPACE / A FOR ORIGINAL HELP", GOLD);
}

void sr_ui_draw(sr_fb *fb, const sr_assets *a, const sr_session *s) {
    sr_ui_draw_at(fb, a, s, SR_TICK_NS);
}

void sr_ui_draw_at(sr_fb *fb, const sr_assets *a, const sr_session *s, u32 elapsed) {
    const sr_game *g = &s->game;
    memset(fb->pal, 0, sizeof fb->pal);
    sr_fb_set_pal(fb, INK, ui_pal, 8);
    if (sr_session_in_game(s)) {
        sr_scene scene;
        if (s->screen == SR_DRIVE && !s->rewinding)
            sr_game_scene_at(&s->previous, g, a, elapsed, &scene);
        else
            sr_game_scene(g, a, &scene);
        scene.show_backdrop = s->backdrop;
        scene.show_road = s->road_visible;
        scene.show_dash = s->dashboard;
        sr_scene_palette(fb, a, g->level);
        sr_render_scene(fb, a, &scene);
        if (s->screen == SR_DRIVE && !s->rewinding && !s->toast_ticks) return;
        if (s->screen != SR_DRIVE)
            for (int i = 0; i < 256; i++)
                for (int c = 0; c < 3; c++)
                    fb->pal[i][c] = fb->pal[i][c] * 2 / 5;
        reserve_overlay(fb);
    } else if (s->screen == SR_ROADS)
        road_select(fb, a, s);
    else if (s->screen == SR_HELP)
        help(fb, a, s);
    else
        backdrop(fb, a, s->screen == SR_TITLE);
    menu(fb, s, a);
    if (s->rewinding) {
        banner(fb, 8, "<< REWIND");
        sr_fb_fill_rect(fb, 100, 19, 120, 2, INK);
        sr_fb_fill_rect(fb, 100, 19, 120 * s->count / SR_HISTORY, 2, CYAN);
    } else if (s->toast_ticks)
        banner(fb, 9, s->toast);
}

int sr_ui_point(sr_session *s, int x, int y) {
    if (s->binding) return 0;
    if (x < 0 || y < 0 || x >= 320 || y >= 200) return 0;
    if (s->screen == SR_HELP) return 1;
    if (s->screen == SR_ROADS) {
        int dy = y % 39 - 12;
        if (dy < 0 || y >= 195 || x % 160 < 7) return 0;
        s->road = 1 + x / 160 * 15 + y / 39 * 3 + dy / 9;
        return 1;
    }
    int w = s->screen == SR_TITLE ? 140 : 222;
    int dy = y - row_y(s) + 3;
    if (dy < 0 || dy / 14 >= sr_session_choices(s) || x < 160 - w / 2 || x >= 160 + w / 2) return 0;
    s->cursor = dy / 14;
    return 1;
}
