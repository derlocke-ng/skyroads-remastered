#include "audio.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                                                     \
    do {                                                                                                     \
        if (!(condition)) {                                                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                  \
            exit(1);                                                                                         \
        }                                                                                                    \
    } while (0)

/* With no arguments this test uses only generated, featureless roads. */
static sr_session session;
static sr_assets assets;
static sr_fb fb;

static void press(enum sr_action key) {
    sr_session_action(&session, &assets, key);
    sr_ui_draw(&fb, &assets, &session);
}

static void test_menu(void) {
    sr_session_init(&session);
    sr_ui_draw(&fb, &assets, &session);
    press(SR_OK);
    CHECK(session.screen == SR_ROADS);
    press(SR_UP);
    CHECK(session.road == 30);
    press(SR_OPTIONS);
    CHECK(session.screen == SR_SETTINGS && !sr_session_in_game(&session));
    press(SR_BACK);
    CHECK(session.screen == SR_ROADS && session.road == 30 && sr_completed(&session) == 0);
    press(SR_LEFT);
    CHECK(session.road == 15);
    CHECK(sr_ui_point(&session, 222, 14) && session.road == 16);
    CHECK(!sr_ui_point(&session, 2, 199));
    for (int i = 0; i < 30; i++) {
        CHECK(sr_ui_point(&session, 75 + i / 15 * 160, 15 + i % 3 * 9 + (i % 15) / 3 * 39));
        CHECK(session.road == i + 1);
        press(SR_OK);
        CHECK(session.screen == SR_DRIVE && session.game.level == i + 1);
        for (int k = 0; k < 10; k++) {
            sr_session_tick(&session, &assets, SR_IN_UP, 0);
            sr_ui_draw(&fb, &assets, &session);
        }
        press(SR_BACK);
        CHECK(session.screen == SR_PAUSE);
        for (int k = 0; k < 5; k++)
            press(SR_DOWN);
        press(SR_OK);
        CHECK(session.screen == SR_ROADS);
    }
    press(SR_BACK);
    press(SR_OPTIONS);
    CHECK(session.screen == SR_SETTINGS);
    CHECK(session.cursor == SR_SET_VOLUME && session.profile.volume == 10 && !session.profile.muted);
    press(SR_LEFT);
    CHECK(session.profile.volume == 5);
    press(SR_LEFT);
    press(SR_LEFT);
    CHECK(session.profile.volume == 0);
    press(SR_MUTE);
    CHECK(session.profile.volume == 10 && !session.profile.muted);
    press(SR_RIGHT);
    press(SR_OK);
    CHECK(session.profile.muted && session.profile.volume == 15);
    sr_savefile settings;
    sr_session_pack(&session, &assets, &settings);
    sr_session_init(&session);
    CHECK(sr_session_unpack(&session, &assets, &settings, sizeof settings));
    CHECK(session.profile.muted && session.profile.volume == 15);
    press(SR_MUTE);
    CHECK(!session.profile.muted && session.profile.volume == 15);
    press(SR_OPTIONS);
    CHECK(sr_ui_volume_at(&session, 182, 50, 0) && session.profile.volume == 50);
    CHECK(sr_ui_volume_at(&session, 280, 80, 1) && session.profile.volume == 100);
    press(SR_LOUDER);
    CHECK(session.profile.volume == 100);
    press(SR_QUIETER);
    CHECK(session.profile.volume == 95);
    press(SR_DOWN);
    press(SR_RIGHT);
    CHECK(session.profile.filter == SR_SMOOTH);
    press(SR_LEFT);
    press(SR_LEFT);
    CHECK(session.profile.filter == SR_SCALE3X);
    u32 *scaled = malloc(960 * 600 * sizeof(u32));
    CHECK(scaled);
    sr_scale3x(&fb, scaled);
    CHECK(scaled[0] >> 24 == 255 && scaled[960 * 600 - 1] >> 24 == 255);
    free(scaled);
    press(SR_BACK);
    CHECK(session.screen == SR_TITLE);
    press(SR_OPTIONS);
    for (int i = 0; i < SR_SET_CONTROLS; i++)
        press(SR_DOWN);
    press(SR_OK);
    CHECK(session.screen == SR_CONTROLS);
    press(SR_RIGHT);
    CHECK(session.device == 1);
    press(SR_BACK);
    CHECK(session.screen == SR_SETTINGS && session.cursor == SR_SET_CONTROLS);
    press(SR_BACK);
    CHECK(session.screen == SR_TITLE);
}

static void test_saves(void) {
    sr_session_init(&session);
    sr_session_start(&session, &assets, 1, SR_MODE_PLAY);
    for (int i = 0; i < 45; i++)
        sr_session_tick(&session, &assets, SR_IN_UP | SR_IN_JUMP, 0);
    sr_game checkpoint = session.game;
    press(SR_FOCUS_LOST);
    for (int i = 0; i < 12; i++)
        sr_session_tick(&session, &assets, SR_IN_DOWN, 0);
    CHECK(session.screen == SR_PAUSE && !memcmp(&checkpoint, &session.game, sizeof checkpoint));
    press(SR_DOWN);
    press(SR_DOWN);
    for (int i = 0; i < SR_SLOTS; i++) {
        press(SR_OK);
        CHECK(session.screen == SR_SAVE);
        if (i) press(SR_DOWN);
        press(SR_OK);
        CHECK(session.screen == SR_PAUSE && session.profile.last_slot == i);
        CHECK(!memcmp(&checkpoint, &session.profile.slot[i], sizeof checkpoint));
    }
    press(SR_OK);
    press(SR_UP);
    press(SR_OK);
    CHECK(session.screen == SR_CONFIRM);
    press(SR_BACK);
    CHECK(session.cursor == 1 && session.profile.last_slot == 2);
    press(SR_BACK);
    press(SR_BACK);
    CHECK(session.screen == SR_DRIVE);
    sr_savefile save;
    sr_session_pack(&session, &assets, &save);
    for (int i = 0; i < 35; i++)
        sr_session_tick(&session, &assets, SR_IN_UP, 0);
    sr_game future = session.game;
    for (int i = 0; i < 35; i++)
        CHECK(sr_session_tick(&session, &assets, 0, 1) == 0);
    CHECK(!memcmp(&checkpoint, &session.game, sizeof checkpoint));
    sr_session_init(&session);
    CHECK(!sr_session_unpack(&session, &assets, &save, sizeof save - 1));
    save.profile.slot[0].ship.x++;
    CHECK(!sr_session_unpack(&session, &assets, &save, sizeof save));
    save.profile.slot[0].ship.x--;
    assets.level[1].fuel++;
    CHECK(!sr_session_unpack(&session, &assets, &save, sizeof save));
    assets.level[1].fuel--;
    CHECK(sr_session_unpack(&session, &assets, &save, sizeof save));
    press(SR_QUICKLOAD);
    CHECK(!session.count && !memcmp(&checkpoint, &session.game, sizeof checkpoint));
    for (int i = 0; i < 35; i++)
        sr_session_tick(&session, &assets, SR_IN_UP, 0);
    CHECK(!memcmp(&future, &session.game, sizeof future));
    press(SR_RESTART);
    for (int i = 0; i < SR_HISTORY + 67; i++)
        sr_session_tick(&session, &assets, 0, 0);
    CHECK(session.count == SR_HISTORY);
    for (int i = 0; i <= SR_HISTORY; i++)
        sr_session_tick(&session, &assets, 0, 1);
    CHECK(!session.count && session.game.tick == 67);
}

static void test_synthetic(void) {
    sr_session_init(&session);
    u8 cfg[66] = {0};
    cfg[6] = 2;
    u16 sum = 0;
    for (int i = 1; i <= 32; i++)
        sum += rd16le(&cfg[i * 2]) ^ i;
    cfg[0] = (u8)sum;
    cfg[1] = (u8)(sum >> 8);
    CHECK(sr_session_import_cfg(&session, cfg, sizeof cfg));
    CHECK(session.profile.completed[0] == 2);
    cfg[6] = 7;
    CHECK(!sr_session_import_cfg(&session, cfg, sizeof cfg));
    CHECK(session.profile.completed[0] == 2);
    assets.level[1].tile[199][3] = 0x101;
    sr_session_start(&session, &assets, 1, SR_MODE_PLAY);
    session.game.ship.z = (199 << 16) + 0x9000;
    sr_session_tick(&session, &assets, 0, 0);
    CHECK(session.screen == SR_RESULT && session.game.ship.finished && session.dirty);
    CHECK(session.profile.completed[0] == 3 && !session.count);
    press(SR_OK);
    CHECK(session.game.level == 2 && session.screen == SR_DRIVE);
    assets.level[2].tile[3][3] = 12;
    for (int i = 0; i < 50; i++)
        sr_session_tick(&session, &assets, 0, 0);
    CHECK(session.screen == SR_RESULT && session.game.ship.state == SR_STATE_BURNED);
    for (int i = 0; i < 50; i++)
        sr_session_tick(&session, &assets, 0, 1);
    CHECK(session.screen == SR_DRIVE && !session.game.ship.dead);
    CHECK(sr_completed(&session) == 1);
}

static void test_audio(void) {
    sr_audio *sound = sr_audio_new();
    i16 pcm[2 * 480];
    for (unsigned i = 0; i < 5; i++) {
        sr_audio_effect(sound, &assets, 1u << i);
        sr_audio_mix(sound, pcm, 480);
        int peak = 0;
        for (int j = 0; j < 960; j++)
            if (abs(pcm[j]) > peak) peak = abs(pcm[j]);
        CHECK(peak > 100);
    }
    sr_audio_effect(sound, NULL, 0);
#ifdef SR_MUSIC
    for (int track = 0; track < 10; track++) {
        CHECK(sr_audio_track(sound, &assets, track));
        int peak = 0;
        for (int t = 0; t < 180; t++) {
            sr_audio_mix(sound, pcm, 480);
            for (int j = 0; j < 960; j++)
                if (abs(pcm[j]) > peak) peak = abs(pcm[j]);
        }
        CHECK(peak > 50);
    }
    CHECK(!sr_audio_track(sound, &assets, 10));
#endif
    CHECK(sr_audio_track(sound, &assets, -1));
    sr_audio_mix(sound, pcm, 480);
    for (int j = 0; j < 960; j++)
        CHECK(!pcm[j]);
    sr_audio_free(sound);
}

int main(int argc, char **argv) {
    if (argc > 1) {
        CHECK(sr_assets_open(&assets, argv[1]));
        CHECK(assets.nlevels == 31 && assets.trekdat.loaded);
    } else {
        assets.nlevels = 31;
        for (int i = 0; i < 31; i++) {
            sr_level *lv = &assets.level[i];
            lv->gravity_raw = 8;
            lv->fuel = 150;
            lv->oxygen = 120;
            lv->rows = 200;
            for (int j = 0; j < lv->rows; j++)
                lv->tile[j][3] = 1;
        }
    }
    test_menu();
    test_saves();
    if (argc > 1) {
        sr_session_init(&session);
        press(SR_DEMO);
        for (int i = 0; i < 1703; i++) {
            CHECK(session.screen == SR_DRIVE);
            sr_session_tick(&session, &assets, 0, 0);
            sr_ui_draw(&fb, &assets, &session);
        }
        CHECK(session.screen == SR_TITLE && session.game.ship.finished && !sr_completed(&session));
        test_audio();
    } else
        test_synthetic();
    sr_assets_close(&assets);
    puts("Session tests passed");
    return 0;
}
