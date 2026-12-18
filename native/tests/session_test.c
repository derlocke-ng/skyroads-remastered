#include "audio.h"
#include "touch.h"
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

static void test_touch(void) {
    sr_touch pad = {0};
    sr_session_init(&session);
    session.touch = 1;
    sr_ui_setup(&fb, NULL, 1);
    sr_touch_layout(&pad, 1920, 1080, &session, 0);
    CHECK(pad.count == 0);
    sr_touch_layout(&pad, 1920, 1080, &session, 1);
    CHECK(sr_touch_press(&pad, 1, pad.w - 30, 25) == SR_TOUCH_ZIP);
    press(SR_OPTIONS);
    CHECK(sr_session_choices(&session) == 7 && sr_setting_at(&session, 2) == SR_SET_MUSIC);
    press(SR_UP);
    press(SR_UP);
    press(SR_OK);
    CHECK(session.screen == SR_CONTROLS);
    press(SR_BACK);
    CHECK(session.screen == SR_SETTINGS && sr_setting_at(&session, session.cursor) == SR_SET_CONTROLS);
    press(SR_BACK);
    press(SR_OK);
    press(SR_OK);
    CHECK(session.screen == SR_DRIVE);
    sr_touch_layout(&pad, 1920, 1080, &session, 1);
    sr_touch_press(&pad, 0, 25, 144);
    sr_touch_press(&pad, 2, pad.w - 50, 180);
    sr_touch_release(&pad, 2);
    CHECK(sr_touch_tick(&pad) == (SR_IN_LEFT | SR_IN_UP | SR_IN_JUMP));
    CHECK(sr_touch_tick(&pad) == (SR_IN_LEFT | SR_IN_UP));
    sr_touch_press(&pad, 0, 84, 210);
    CHECK(sr_touch_tick(&pad) == (SR_IN_RIGHT | SR_IN_DOWN));
    sr_touch_release(&pad, 0);
    CHECK(!sr_touch_tick(&pad));
    CHECK(sr_touch_press(&pad, 1, pad.w - 30, 130) == SR_TOUCH_REWIND);
    CHECK(sr_touch_press(&pad, 2, pad.w - 30, 25) == SR_TOUCH_BACK);
    press(SR_FOCUS_LOST);
    sr_touch_layout(&pad, 1280, 960, &session, 1);
    CHECK(!sr_touch_tick(&pad) && session.screen == SR_PAUSE);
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
    CHECK(session.profile.filter == SR_SPRITES);
    press(SR_DOWN);
    CHECK(session.cursor == SR_SET_RESOLUTION && session.profile.resolution == 0);
    press(SR_LEFT);
    CHECK(sr_resolutions[session.profile.resolution][0] == 3840);
    sr_session_pack(&session, &assets, &settings);
    sr_session_init(&session);
    CHECK(sr_session_unpack(&session, &assets, &settings, sizeof settings));
    CHECK(session.profile.resolution == SR_RESOLUTIONS - 1 && session.profile.filter == SR_SPRITES);
    press(SR_OPTIONS);
    press(SR_DOWN);
    press(SR_LEFT);
    CHECK(session.profile.filter == SR_SCALE3X);
    u32 *scaled = malloc(960 * 600 * sizeof(u32));
    CHECK(scaled);
    sr_scale3x(&fb, scaled, 0);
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

static void test_display(void) {
    /* A falling ship and an explosion must stop at the cockpit rim. */
    u8 pixels[SR_CAR_FRAME_W * SR_CAR_FRAME_H] = {0};
    memset(pixels, 1, sizeof pixels);
    sr_image test = {.w = SR_CAR_FRAME_W, .h = SR_CAR_FRAME_H, .pix = pixels};
    sr_fb_clear(&fb, 0);
    sr_fb_blit_car(&fb, &test, 0, 144, 130);
    CHECK(fb.px[137 * 320 + 144] == SR_PALBASE_CARS + 1);
    for (int i = SR_WORLD_H * 320; i < 320 * 200; i++)
        CHECK(!fb.px[i]);

    /* One road and one hull corner in identical arrangements. */
    sr_fb_clear(&fb, 0);
    memset(fb.pal, 0, sizeof fb.pal);
    fb.pal[1][0] = fb.pal[73][0] = 63;
    fb.px[1] = fb.px[320] = 1;
    fb.px[5] = fb.px[324] = 73;
    u32 *rgb = malloc(960 * 600 * sizeof *rgb);
    CHECK(rgb);
    sr_scale3x(&fb, rgb, 1);
    CHECK(rgb[3 * 960 + 3] == 0xff000000 && rgb[3 * 960 + 15] == 0xffff0000);
    sr_scale3x(&fb, rgb, 0);
    CHECK(rgb[3 * 960 + 3] == 0xffff0000);
    free(rgb);

    sr_session_init(&session);
    sr_session_start(&session, &assets, 1, SR_MODE_PLAY);
    sr_session_tick(&session, &assets, SR_IN_UP | SR_IN_JUMP, 0);
    sr_scene a, b, mid;
    sr_game_scene(&session.previous, &assets, &a);
    sr_game_scene(&session.game, &assets, &b);
    sr_game_scene_at(&session.previous, &session.game, &assets, SR_TICK_NS / 2, &mid);
    CHECK(a.ship_y > mid.ship_y && mid.ship_y > b.ship_y && a.z < mid.z && mid.z < b.z);
    press(SR_RESTART);
    sr_game_scene_at(&session.previous, &session.game, &assets, 0, &mid);
    CHECK(mid.ship_y == a.ship_y && mid.z == a.z);
}

static void test_overlays(void) {
    static sr_fb base;
    for (int i = 1; i <= 30; i++) {
        sr_session_init(&session);
        sr_session_start(&session, &assets, i, SR_MODE_PLAY);
        sr_ui_draw(&base, &assets, &session);
        sr_session_message(&session, "MUTED");
        sr_ui_draw(&fb, &assets, &session);
        for (int j = 20 * 320; j < 200 * 320; j++)
            CHECK(!memcmp(base.pal[base.px[j]], fb.pal[fb.px[j]], 3));
    }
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

    /* The ending is for the final distinct road, in any order. */
    memset(session.profile.completed, 3, 30);
    session.profile.completed[0] = 0;
    for (int i = 0; i < 3; i++) {
        sr_session_start(&session, &assets, 1, SR_MODE_PLAY);
        session.game.ship.z = (199 << 16) + 0x9000;
        sr_session_tick(&session, &assets, 0, 0);
        CHECK(session.screen == SR_RESULT && session.all_cleared == (i == 0));
        CHECK(sr_completed(&session) == 30 && session.profile.completed[0] == i + 1);
    }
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
    test_touch();
    test_menu();
    test_display();
    test_saves();
    if (argc > 1) {
        test_overlays();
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
