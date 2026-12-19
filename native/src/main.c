/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native front end. SDL owns the clock, input, display, file dialog and audio device. */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "pcx.h"
#include "touch.h"
#include "ui.h"

typedef struct {
    const char *data, *shot, *image, *saves;
    int level, mode, scale, frames, list, rec, filter;
    double row;
    bool muted, roads, scale_set, touch;
} options;

static void usage(void) {
    puts("usage: skyroads [game.zip | gamedir | ROADS.LZS] [options]\n"
         "  No arguments     open the game or choose the DOS game ZIP or folder\n"
         "  --roads          show the road selector\n"
         "  --play           start driving (default level 1)\n"
         "  --level N        choose a road, 0 to 30 (viewer unless --play)\n"
         "  --at ROW         viewer position, fractions allowed\n"
         "  --demo           watch DEMO.REC\n"
         "  --list           list roads and quit\n"
         "  --image FILE[:N] inspect an image record or LOGO.PCX\n"
         "  --scale N        window scale (default 3)\n"
         "  --filter NAME    sharp, smooth, scale3x or sprites\n"
         "  --version        show the release version\n"
         "  --license        show the code license and source download location\n"
         "  --touch          preview the Android interface\n"
         "  --no-audio       do not open the sound device\n"
         "  --saves DIR      use this directory for settings and saves\n"
         "  --frames N       show N frames at one frame per tick, then quit\n"
         "  --shot FILE.bmp  save the last frame (or one frame if used alone)");
}

static int parse_args(int argc, char **argv, options *o) {
    *o = (options){.level = 1, .mode = -1, .scale = 3, .frames = -1, .filter = -1, .row = 3};
    for (int i = 1; i < argc; i++) {
        char *arg = argv[i];
        if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
            usage();
            return 0;
        } else if (!strcmp(arg, "--version")) {
            puts("SkyRoads Remastered v" SR_VERSION);
            return 0;
        } else if (!strcmp(arg, "--license")) {
            puts("SkyRoads Remastered v" SR_VERSION "\n"
                 "Copyright (C) 2026 SkyRoads Remastered contributors\n"
                 "You may redistribute and modify the project's original code under the GNU GPL\n"
                 "version 3 or any later version (GPL-3.0-or-later). There is no warranty.\n"
                 "This grant excludes the original DOS game. Third-party licenses still apply.\n"
                 "Get LICENSE and SkyRoads-Source.tar.gz from\n"
                 "https://github.com/derlocke-ng/skyroads-remastered/releases/tag/v" SR_VERSION);
            return 0;
        } else if (!strcmp(arg, "--play"))
            o->mode = SR_MODE_PLAY;
        else if (!strcmp(arg, "--list"))
            o->list = 1;
        else if (!strcmp(arg, "--roads"))
            o->roads = true;
        else if (!strcmp(arg, "--touch"))
            o->touch = true;
        else if (!strcmp(arg, "--no-audio"))
            o->muted = true;
        else if (!strcmp(arg, "--demo"))
            o->mode = SR_MODE_DEMO;
        else if (*arg != '-' && !o->data)
            o->data = arg;
        else if (i + 1 >= argc)
            return -1;
        else if (!strcmp(arg, "--level"))
            o->level = atoi(argv[++i]);
        else if (!strcmp(arg, "--at"))
            o->row = atof(argv[++i]);
        else if (!strcmp(arg, "--frames"))
            o->frames = atoi(argv[++i]);
        else if (!strcmp(arg, "--scale")) {
            o->scale = atoi(argv[++i]);
            o->scale_set = true;
        } else if (!strcmp(arg, "--saves"))
            o->saves = argv[++i];
        else if (!strcmp(arg, "--shot"))
            o->shot = argv[++i];
        else if (!strcmp(arg, "--filter")) {
            const char *name = argv[++i];
            if (!SDL_strcasecmp(name, "sharp"))
                o->filter = SR_SHARP;
            else if (!SDL_strcasecmp(name, "smooth"))
                o->filter = SR_SMOOTH;
            else if (!SDL_strcasecmp(name, "scale3x"))
                o->filter = SR_SCALE3X;
            else if (!SDL_strcasecmp(name, "sprites"))
                o->filter = SR_SPRITES;
            else
                return -1;
        } else if (!strcmp(arg, "--image")) {
            char *name = argv[++i], *colon = strrchr(name, ':');
            if (colon) {
                *colon = 0;
                o->rec = atoi(colon + 1);
            }
            o->image = name;
        } else
            return -1;
        if ((!strcmp(arg, "--level") || !strcmp(arg, "--at")) && o->mode < 0) o->mode = SR_MODE_FLY;
    }
    if (o->shot && o->frames < 0) o->frames = 1;
    if (o->mode == SR_MODE_DEMO) o->level = 0;
    if (o->scale < 1 || o->scale > 16 || !(o->row >= 0 && o->row <= SR_MAX_ROWS) || o->level < 0 ||
        o->level > 30 || o->frames < -1)
        return -1;
    return 1;
}

typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    sr_touch pad;
    sr_fb fb;
    u32 *rgb;
    int factor, filter, integer, fullscreen, resolution, scale;
} video;

static int video_apply(video *v, const sr_session *s, bool loaded) {
    const sr_profile *p = &s->profile;
    if (s->touch) {
        int w, h;
        SDL_GetRenderOutputSize(v->ren, &w, &h);
        int old_w = v->pad.w, old_h = v->pad.h;
        sr_touch_layout(&v->pad, w, h, s, loaded);
        if (v->pad.w != old_w || v->pad.h != old_h)
            SDL_SetRenderLogicalPresentation(v->ren, v->pad.w, v->pad.h, SDL_LOGICAL_PRESENTATION_STRETCH);
    }
    if (!s->touch && p->fullscreen != v->fullscreen) {
        SDL_SetWindowFullscreen(v->win, p->fullscreen != 0);
        v->fullscreen = p->fullscreen;
    }
    if (!s->touch && !v->fullscreen && v->resolution != p->resolution) {
        const int *size = sr_resolutions[p->resolution];
        if (SDL_GetWindowFlags(v->win) & SDL_WINDOW_MAXIMIZED) SDL_RestoreWindow(v->win);
        SDL_SetWindowSize(v->win, size[0] ? size[0] : 320 * v->scale, size[1] ? size[1] : 240 * v->scale);
        v->resolution = p->resolution;
    }
    if (!s->touch && p->integer != v->integer) {
        SDL_SetRenderLogicalPresentation(v->ren, 320, 240,
                                         p->integer ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
                                                    : SDL_LOGICAL_PRESENTATION_LETTERBOX);
        v->integer = p->integer;
    }
    int filter = p->filter == SR_SPRITES && !sr_session_in_game(s) ? SR_SHARP : p->filter;
    if (filter != v->filter) {
        if (v->tex) SDL_DestroyTexture(v->tex);
        v->factor = filter == SR_SCALE3X || filter == SR_SPRITES ? 3 : 1;
        v->tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING,
                                   320 * v->factor, 200 * v->factor);
        if (!v->tex) return 0;
        SDL_ScaleMode sampling = filter == SR_SMOOTH ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST;
#if SDL_VERSION_ATLEAST(3, 4, 0)
        /* Preserve pixel centres while reducing shimmer at fractional display scales. */
        if (v->factor == 3) sampling = SDL_SCALEMODE_PIXELART;
#endif
        SDL_SetTextureScaleMode(v->tex, sampling);
        v->filter = filter;
    }
    return 1;
}

static int video_init(video *v, int scale) {
    v->integer = v->filter = -1;
    v->scale = scale;
    if (!SDL_Init(SDL_INIT_VIDEO) ||
        !SDL_CreateWindowAndRenderer("SkyRoads Remastered", 320 * scale, 240 * scale,
                                     SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY, &v->win, &v->ren))
        return 0;
    SDL_SetWindowMinimumSize(v->win, 320, 240);
    SDL_SetRenderVSync(v->ren, 1);
    v->rgb = calloc(960 * 600, sizeof(u32));
    return v->rgb != NULL;
}

static void draw_pad(video *v) {
    SDL_Renderer *r = v->ren;
    unsigned held = sr_touch_held(&v->pad);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int i = 0; i < v->pad.count; i++) {
        const sr_button *b = &v->pad.button[i];
        SDL_FRect rect = {(float)b->x, (float)b->y, (float)b->w, (float)b->h};
        bool active = (held & b->key) != 0;
        if (active)
            SDL_SetRenderDrawColor(r, 36, 110, 169, 230);
        else
            SDL_SetRenderDrawColor(r, 9, 18, 46, 194);
        SDL_RenderFillRect(r, &rect);
        if (active)
            SDL_SetRenderDrawColor(r, 255, 205, 79, 255);
        else
            SDL_SetRenderDrawColor(r, 91, 214, 242, 222);
        SDL_RenderRect(r, &rect);
        float cx = rect.x + rect.w / 2, cy = rect.y + rect.h / 2;
        if (b->label) {
            SDL_RenderDebugText(r, cx - 4 * (int)strlen(b->label), cy - 4, b->label);
        } else {
            int dx = (b->key == SR_IN_RIGHT) - (b->key == SR_IN_LEFT);
            int dy = (b->key == SR_IN_DOWN) - (b->key == SR_IN_UP);
            for (int j = -6; j <= 6; j++) {
                int k = 4 - abs(j);
                SDL_FRect dot = {cx + k * dx + j * dy - 1, cy + k * dy + j * dx - 1, 3, 3};
                SDL_RenderFillRect(r, &dot);
            }
        }
    }
}

static void video_present(video *v) {
    if (v->factor == 3)
        sr_scale3x(&v->fb, v->rgb, v->filter == SR_SPRITES);
    else
        sr_fb_to_xrgb(&v->fb, v->rgb);
    SDL_UpdateTexture(v->tex, NULL, v->rgb, 320 * v->factor * (int)sizeof(u32));
    SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
    SDL_RenderClear(v->ren);
    if (v->pad.w) {
        SDL_FRect game = {(v->pad.w - 320) / 2.0f, (v->pad.h - 240) / 2.0f, 320, 240};
        SDL_RenderTexture(v->ren, v->tex, NULL, &game);
        draw_pad(v);
    } else
        SDL_RenderTexture(v->ren, v->tex, NULL, NULL);
    SDL_RenderPresent(v->ren);
}

static bool screenshot(video *v, const char *path) {
    static int n;
    char name[64];
    if (!path) {
        SDL_PathInfo info;
        do
            snprintf(name, sizeof name, "screenshot%03d.bmp", n++);
        while (SDL_GetPathInfo(name, &info));
        path = name;
    }
    int w = 320 * v->factor, h = 200 * v->factor;
    SDL_Surface *surface =
        SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_XRGB8888, v->rgb, w * (int)sizeof(u32));
    bool ok = surface && SDL_SaveBMP(surface, path);
    if (ok)
        printf("saved %s\n", path);
    else
        sr_warn("screenshot: %s", SDL_GetError());
    if (surface) SDL_DestroySurface(surface);
    return ok;
}
/* --image: pick a record from a named file and show it with its own palette. */
static int show_image(video *v, const sr_assets *a, const char *name, int rec) {
    sr_image img[SR_MAX_RECORDS];
    int n;
    const sr_image *pick;
    if (SDL_strcasecmp(name, "LOGO.PCX") == 0) {
        if (!sr_pcx_load(a->data, name, &img[0])) return 0;
        n = 1;
    } else
        n = sr_lzs_load_images(a->data, name, img, SR_MAX_RECORDS);
    if (rec < 0 || rec >= n || !img[rec].pix) {
        sr_warn("%s: no record %d with pixels (%d records)", name, rec, n);
        for (int i = 0; i < n; i++)
            sr_image_free(&img[i]);
        return 0;
    }
    pick = &img[rec];
    memset(v->fb.pal, 0, sizeof v->fb.pal);
    sr_fb_set_image_pal(&v->fb, 0, pick);
    sr_fb_clear(&v->fb, 0);
    sr_fb_blit(&v->fb, pick, (SR_SCREEN_W - pick->w) / 2,
               pick->h >= SR_SCREEN_H ? 0 : (SR_SCREEN_H - pick->h) / 2, 0, -1);
    printf("%s record %d: %dx%d, %d colours\n", name, rec, pick->w, pick->h, pick->ncolors);
    for (int i = 0; i < n; i++)
        sr_image_free(&img[i]);
    return 1;
}

typedef struct {
    SDL_Thread *thread;
    char *uri;
    char staging[SR_PATH_MAX];
} zip_import;

typedef struct {
    video v;
    sr_assets assets;
    sr_session session;
    SDL_Gamepad *pad;
    SDL_AudioStream *stream;
    sr_audio *mixer;
    Uint64 audio_retry_at;
    int audio_retries;
    int track;
    char *prefs;
    zip_import import;
    const char *error;
    bool browsing, capture, block_jump, volume_drag, audio_enabled;
    int gain;
    int axis[2];
} app;

/* All persistent files go in the remaster's preferences directory. */
static bool write_pref(const app *run, const char *name, const void *data, size_t size) {
    if (!run->prefs) return false;
    char path[SR_PATH_MAX], tmp[SR_PATH_MAX];
    if (SDL_snprintf(path, sizeof path, "%s/%s", run->prefs, name) >= (int)sizeof path ||
        SDL_snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp)
        return false;
    return SDL_SaveFile(tmp, data, size) && SDL_RenamePath(tmp, path);
}

static void *read_pref(const app *run, const char *name, size_t *size) {
    *size = 0;
    if (!run->prefs) return NULL;
    char path[SR_PATH_MAX];
    if (SDL_snprintf(path, sizeof path, "%s/%s", run->prefs, name) >= (int)sizeof path) return NULL;
    return SDL_LoadFile(path, size);
}

static bool audio_open(app *run) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_Log("Audio initialization failed: %s", SDL_GetError());
        return false;
    }
    const SDL_AudioSpec source = {SDL_AUDIO_S16, 2, SR_AUDIO_RATE};
    SDL_AudioSpec output = source;
#ifdef SDL_PLATFORM_ANDROID
    /* Request a standard phone output rate. SDL resamples the 43.2 kHz DOS
     * mixer without changing the music tempo or the pitch of effects. */
    output.freq = 48000;
#endif
    SDL_AudioStream *stream =
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &output, NULL, NULL);
    if (!stream || !SDL_SetAudioStreamFormat(stream, &source, NULL) ||
        !SDL_SetAudioStreamGain(stream, 0.0f) || !SDL_ResumeAudioStreamDevice(stream)) {
        SDL_Log("Audio playback failed (%s): %s", SDL_GetCurrentAudioDriver(), SDL_GetError());
        if (stream) SDL_DestroyAudioStream(stream);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    run->stream = stream;
    run->gain = -1;
#ifdef SDL_PLATFORM_ANDROID
    SDL_Log("SkyRoads audio opened with %s", SDL_GetCurrentAudioDriver());
#endif
    return true;
}

/* Wait for a valid game before opening playback. On Android the initial
 * document picker backgrounds the activity and can invalidate its device. */
static void audio_init(app *run) {
    sr_session *s = &run->session;
    s->audio_available = 0;
    run->audio_retry_at = 0;
    if (!run->audio_enabled || !run->assets.nlevels) return;
    if (!run->stream && !audio_open(run)) {
#ifdef SDL_PLATFORM_ANDROID
        /* SDL can initialize AAudio even when opening the output fails. */
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "openslES");
        audio_open(run);
        SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
        /* A fresh install can race Android's audio service registering the
         * app. Retry without sleeping in the render loop. */
        if (!run->stream && run->audio_retries < 3) {
            run->audio_retry_at = SDL_GetTicks() + (1000u << run->audio_retries++);
            return;
        }
#endif
        if (!run->stream) {
            sr_session_message(s, "AUDIO DEVICE UNAVAILABLE");
            return;
        }
    }
#ifdef SR_MUSIC
    if (run->assets.muzax_len) s->audio_available |= 1;
#endif
    if (run->assets.sfx_len) s->audio_available |= 2;
}

static void restore(app *run) {
    sr_session *s = &run->session;
    int touch = s->touch;
    sr_session_init(s);
    s->touch = touch;
    size_t size;
    void *save = read_pref(run, "profile.sav", &size);
    if (save) {
        if (!sr_session_unpack(s, &run->assets, save, size)) sr_session_message(s, "SAVE INCOMPATIBLE");
        SDL_free(save);
    } else
        sr_session_import_cfg(s, run->assets.cfg, run->assets.cfg_len);
    run->audio_retries = 0;
    audio_init(run);
}

static void persist(app *run) {
    sr_session *s = &run->session;
    if (!s->dirty) return;
    sr_savefile file;
    sr_session_pack(s, &run->assets, &file);
    if (!write_pref(run, "profile.sav", &file, sizeof file)) {
        sr_warn("Could not write save: %s", SDL_GetError());
        sr_session_message(s, "SAVE FAILED");
    }
    s->dirty = 0;
}

enum { MAX_ZIP_SIZE = 32 * 1024 * 1024 };
enum data_mode { USE_DATA, REMEMBER_PATH, IMPORT_ZIP };

static bool open_data(app *run, const char *path, enum data_mode mode, bool inspect) {
    if (!path || !*path || strlen(path) >= SR_PATH_MAX - 32) return false;
    char dir[SR_PATH_MAX];
    SDL_strlcpy(dir, path, sizeof dir);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(dir, &info)) return false;
    if (info.type == SDL_PATHTYPE_DIRECTORY && sr_data_is_zip(path)) SDL_strlcat(dir, "/", sizeof dir);
    if (info.type == SDL_PATHTYPE_FILE && sr_data_is_zip(path) && info.size > MAX_ZIP_SIZE) return false;
    if (info.type == SDL_PATHTYPE_FILE && !sr_data_is_zip(path)) {
        char *sep = strrchr(dir, '/');
        char *back = strrchr(dir, '\\');
        if (back && (!sep || back > sep)) sep = back;
        if (sep)
            sep[1] = 0;
        else
            SDL_strlcpy(dir, ".", sizeof dir);
    }
    sr_assets *a = calloc(1, sizeof *a);
    if (!a) sr_die("out of memory");
    bool ok = sr_assets_open(a, dir);
    if (ok && !inspect) {
        /* Gameplay needs no open files. Release Windows file locks before renaming. */
        sr_data_close(a->data);
        a->data = NULL;
        ok = a->nlevels == 31 && a->trekdat.loaded && sr_imageset_first(&a->cars) &&
             sr_imageset_first(&a->dashboard);
        for (int i = 0; i < 10; i++)
            if (!sr_imageset_first(&a->world[i])) ok = false;
        for (int i = 0; i < a->nlevels; i++)
            if (!a->level[i].gravity_raw || a->level[i].rows < 4) ok = false;
    }
    /* A document provider's URI can expire. Only promote an import after it
     * passes the same game checks as a desktop drop. */
    if (ok && mode == IMPORT_ZIP) {
        char saved[SR_PATH_MAX];
        ok = SDL_snprintf(saved, sizeof saved, "%s/game.zip", run->prefs) < (int)sizeof saved &&
             SDL_RenamePath(dir, saved);
    }
    if (ok) {
        sr_audio_effect(run->mixer, NULL, 0);
        run->track = -2;
        sr_assets_close(&run->assets);
        run->assets = *a;
        restore(run);
        if (mode == REMEMBER_PATH) write_pref(run, "data-path.txt", dir, strlen(dir));
        run->error = NULL;
    } else
        sr_assets_close(a);
    free(a);
    return ok;
}

static bool discover(app *run, const options *o) {
    bool inspect = o->list || o->image;
    if (o->data) return open_data(run, o->data, USE_DATA, inspect);
    if (o->touch) {
        char path[SR_PATH_MAX];
        return run->prefs && SDL_snprintf(path, sizeof path, "%s/game.zip", run->prefs) < (int)sizeof path &&
               open_data(run, path, USE_DATA, inspect);
    }
    size_t len;
    char *last = read_pref(run, "data-path.txt", &len);
    bool ok = open_data(run, last, USE_DATA, inspect);
    SDL_free(last);
    if (ok) return true;
    const char *bases[] = {"", SDL_GetBasePath()};
    const char *names[] = {"skyroads-dos", ".", "skyroads.zip", "SKYROADS.ZIP", "skyroads-dos.zip"};
    for (size_t i = 0; i < SDL_arraysize(bases) && bases[i]; i++)
        for (size_t j = 0; j < SDL_arraysize(names); j++) {
            char local[SR_PATH_MAX];
            if (SDL_snprintf(local, sizeof local, "%s%s", bases[i], names[j]) < (int)sizeof local &&
                open_data(run, local, USE_DATA, inspect))
                return true;
        }
    return false;
}

/* SDL's dialog callback can be on a different thread. Defer all game and
 * window changes to the event loop, and copy the short-lived path. */
static void SDLCALL chosen(void *unused, const char *const *files, int filter) {
    SDL_Event e;
    SDL_zero(e);
    e.type = SDL_EVENT_USER;
    e.user.data1 = files && files[0] ? SDL_strdup(files[0]) : NULL;
    e.user.code = files == NULL;
    if (!SDL_PushEvent(&e)) SDL_free(e.user.data1);
}

static void browse(app *run, bool folder) {
    if (run->browsing) return;
    run->browsing = true;
    static const SDL_DialogFileFilter filters[] = {{"SkyRoads ZIP or ROADS.LZS", "zip;lzs"},
                                                   {"All files", "*"}};
    if (run->session.touch)
        SDL_ShowOpenFileDialog(chosen, NULL, run->v.win, NULL, 0, NULL, false);
    else if (folder)
        SDL_ShowOpenFolderDialog(chosen, NULL, run->v.win, NULL, false);
    else
        SDL_ShowOpenFileDialog(chosen, NULL, run->v.win, filters, SDL_arraysize(filters), NULL, false);
}

/* The Android picker can point to a slow content provider. Stream the selected
 * document on a worker, with one bounded, app-private staging file. */
static int SDLCALL copy_zip(void *arg) {
    zip_import *job = arg;
    SDL_IOStream *src = SDL_IOFromFile(job->uri, "rb");
    if (!src) return 0;
    SDL_IOStream *dst = SDL_IOFromFile(job->staging, "wb");
    bool ok = false;
    if (dst) {
        u8 buf[32768];
        size_t total = 0;
        for (;;) {
            size_t n = SDL_ReadIO(src, buf, sizeof buf);
            if (!n) {
                ok = total && SDL_GetIOStatus(src) == SDL_IO_STATUS_EOF;
                break;
            }
            total += n;
            if (total > MAX_ZIP_SIZE || SDL_WriteIO(dst, buf, n) != n) break;
        }
        if (!SDL_CloseIO(dst)) ok = false;
    }
    SDL_CloseIO(src);
    return ok;
}

static void data_error(app *run, const char *message) {
    run->error = message;
    if (run->assets.nlevels) sr_session_message(&run->session, message);
}

static void select_data(app *run, const char *path) {
    if (!run->session.touch) {
        if (!open_data(run, path, REMEMBER_PATH, false))
            data_error(run, "CHOOSE A COMPLETE DOS GAME ZIP OR FOLDER");
        return;
    }
    zip_import *job = &run->import;
    if (job->thread) return;
    if (run->prefs && SDL_snprintf(job->staging, sizeof job->staging, "%s/import.zip", run->prefs) <
                          (int)sizeof job->staging) {
        job->uri = SDL_strdup(path);
        if (job->uri) job->thread = SDL_CreateThread(copy_zip, "ZIP import", job);
    }
    if (job->thread) {
        run->browsing = true;
        data_error(run, "READING GAME ZIP...");
    } else {
        SDL_free(job->uri);
        job->uri = NULL;
        data_error(run, "CANNOT OPEN GAME ZIP");
    }
}

static void finish_import(app *run, bool quitting) {
    zip_import *job = &run->import;
    if (!job->thread || (!quitting && SDL_GetThreadState(job->thread) != SDL_THREAD_COMPLETE)) return;
    int copied;
    SDL_WaitThread(job->thread, &copied);
    SDL_free(job->uri);
    run->browsing = false;
    if (quitting || !copied || !open_data(run, job->staging, IMPORT_ZIP, false)) {
        SDL_RemovePath(job->staging);
        data_error(run, "CHOOSE A COMPLETE DOS GAME ZIP");
    }
    SDL_zero(*job);
}

/* Queue short blocks on the main thread. No callback reads mutable assets or game state. */
static void pump_audio(app *run) {
    if (run->audio_retry_at && SDL_GetTicks() >= run->audio_retry_at) audio_init(run);
    if (!run->stream || !run->assets.nlevels) return;
    sr_session *s = &run->session;
    int volume = s->profile.muted ? 0 : s->profile.volume;
    if (run->gain != volume) {
        /* Stream gain applies to already queued music and effects too. */
        if (!SDL_SetAudioStreamGain(run->stream, volume / 100.0f)) return;
        run->gain = volume;
    }
    bool driving = sr_session_in_game(s);
    int target = driving ? 1 + (s->game.level + 2) % 9 : 2;
    if (!s->profile.music || !(s->audio_available & 1)) target = -1;
    if (target != run->track) {
        run->track = target;
        if (!sr_audio_track(run->mixer, &run->assets, target)) sr_warn("Could not play track %d", target);
        SDL_ClearAudioStream(run->stream);
    }
    if (!s->profile.effects || s->rewinding || !driving) sr_audio_effect(run->mixer, NULL, 0);
    i16 pcm[480 * 2];
    int queued = SDL_GetAudioStreamQueued(run->stream);
    for (int i = 0; i < 4 && queued >= 0 && queued < (int)sizeof pcm * 4; i++) {
        sr_audio_mix(run->mixer, pcm, 480);
        if (!SDL_PutAudioStreamData(run->stream, pcm, sizeof pcm)) break;
        queued += sizeof pcm;
    }
}

static void update_title(app *run) {
    sr_session *s = &run->session;
    sr_game *g = &s->game;
    char title[160];
    if (s->screen == SR_ROADS)
        SDL_snprintf(title, sizeof title, "SkyRoads Remastered  -  %s  -  Arrows to select, Enter to fly",
                     sr_level_name(s->road));
    else if (s->screen != SR_DRIVE)
        SDL_strlcpy(title, "SkyRoads Remastered", sizeof title);
    else if (g->mode == SR_MODE_FLY)
        SDL_snprintf(title, sizeof title, "SkyRoads Remastered  -  %s  -  Viewer  %.3f / %d  -  F2 to play",
                     sr_level_name(g->level), g->view_z / 65536.0, run->assets.level[g->level].rows);
    else
        SDL_snprintf(title, sizeof title, "SkyRoads Remastered  -  %s  -  %u:%02u", sr_level_name(g->level),
                     g->tick / SR_TICK_HZ / 60, g->tick / SR_TICK_HZ % 60);
    SDL_SetWindowTitle(run->v.win, title);
}

static void action(app *run, enum sr_action key) {
    sr_session *s = &run->session;
    if (!run->assets.nlevels) {
        if (key == SR_OK) browse(run, false);
        if (key == SR_BACK) s->quit = 1;
        return;
    }
    if (run->browsing || s->binding) return;
    if (key == SR_OK && s->screen != SR_DRIVE) run->block_jump = true;
    sr_session_action(s, &run->assets, key);
    if (key == SR_FILTER && s->screen == SR_DRIVE) sr_session_message(s, sr_filter_names[s->profile.filter]);
}

static const int default_inputs[2][SR_BINDINGS] = {
    {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_SPACE,
     SDL_SCANCODE_BACKSPACE},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_UP,
     SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}};

static int input_id(const sr_session *s, int pad, int i) {
    int id = (pad ? s->profile.buttons : s->profile.keys)[i] - 1;
    return id >= 0 && id < (pad ? SDL_GAMEPAD_BUTTON_COUNT : SDL_SCANCODE_COUNT) ? id
                                                                                 : default_inputs[pad][i];
}

static void binding_names(sr_session *s) {
    static const char *names[] = {"A",     "B",        "X",          "Y",          "BACK",
                                  "GUIDE", "START",    "LS",         "RS",         "LB",
                                  "RB",    "D-PAD UP", "D-PAD DOWN", "D-PAD LEFT", "D-PAD RIGHT"};
    for (int i = 0; i < SR_BINDINGS; i++) {
        int b = input_id(s, 1, i);
        SDL_strlcpy(s->names[i][0], SDL_GetScancodeName((SDL_Scancode)input_id(s, 0, i)),
                    sizeof s->names[i][0]);
        if (b < (int)SDL_arraysize(names))
            SDL_strlcpy(s->names[i][1], names[b], sizeof s->names[i][1]);
        else
            SDL_snprintf(s->names[i][1], sizeof s->names[i][1], "BUTTON %d", b);
    }
}

/* Swap a conflicting assignment. Menu navigation and Esc/Start are fixed,
 * so a control change cannot lock the player out of Settings. */
static void bind_input(sr_session *s, int pad, int id) {
    if ((!pad && id == SDL_SCANCODE_ESCAPE) || (pad && id == SDL_GAMEPAD_BUTTON_START)) {
        s->binding = 0;
        return;
    }
    if (pad != s->device || id < 0 || s->cursor >= SR_BINDINGS) return;
    if (!pad && (id == SDL_SCANCODE_UNKNOWN || (id >= SDL_SCANCODE_F1 && id <= SDL_SCANCODE_F12) ||
                 id == SDL_SCANCODE_M || id == SDL_SCANCODE_MINUS || id == SDL_SCANCODE_EQUALS ||
                 id == SDL_SCANCODE_KP_PLUS || id == SDL_SCANCODE_KP_MINUS || id == SDL_SCANCODE_HOME ||
                 id == SDL_SCANCODE_PAGEUP || id == SDL_SCANCODE_PAGEDOWN ||
                 !*SDL_GetScancodeName((SDL_Scancode)id))) {
        sr_session_message(s, "CHOOSE A DIFFERENT KEY");
        return;
    }
    u16 *map = pad ? s->profile.buttons : s->profile.keys;
    int old = input_id(s, pad, s->cursor);
    for (int i = 0; i < SR_BINDINGS; i++)
        if (input_id(s, pad, i) == id) map[i] = (u16)(old + 1);
    map[s->cursor] = (u16)(id + 1);
    s->dirty = 1;
    s->binding = s->toast_ticks = 0;
}

static void keyboard(app *run, const SDL_KeyboardEvent *key) {
    sr_session *s = &run->session;
    if (s->binding) {
        if (!key->repeat) bind_input(s, 0, key->scancode);
        return;
    }
    if (s->screen == SR_DRIVE && s->game.mode == SR_MODE_PLAY)
        for (int i = 0; i < SR_BINDINGS; i++)
            if (input_id(s, 0, i) == (int)key->scancode) return;
    bool adjusting = s->screen == SR_SETTINGS && s->cursor == SR_SET_VOLUME;
    switch (key->key) {
    case SDLK_M:
        if (!key->repeat) action(run, SR_MUTE);
        return;
    case SDLK_MINUS:
    case SDLK_UNDERSCORE:
    case SDLK_KP_MINUS: action(run, SR_QUIETER); return;
    case SDLK_PLUS:
    case SDLK_EQUALS:
    case SDLK_KP_PLUS: action(run, SR_LOUDER); return;
    default: break;
    }
    if (key->repeat && key->key != SDLK_UP && key->key != SDLK_DOWN &&
        !(adjusting && (key->key == SDLK_LEFT || key->key == SDLK_RIGHT)))
        return;
    switch (key->key) {
    case SDLK_AC_BACK:
    case SDLK_ESCAPE: action(run, SR_BACK); break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE: action(run, SR_OK); break;
    case SDLK_UP:
    case SDLK_W: action(run, SR_UP); break;
    case SDLK_DOWN:
    case SDLK_S: action(run, SR_DOWN); break;
    case SDLK_LEFT:
    case SDLK_A: action(run, SR_LEFT); break;
    case SDLK_RIGHT:
    case SDLK_D: action(run, SR_RIGHT); break;
    case SDLK_HOME: action(run, SR_RESTART); break;
    case SDLK_PAGEDOWN:
    case SDLK_N: action(run, SR_NEXT); break;
    case SDLK_PAGEUP:
    case SDLK_P: action(run, SR_PREV); break;
    case SDLK_F1: action(run, SR_OPTIONS); break;
    case SDLK_F2: action(run, SR_VIEWER); break;
    case SDLK_F3: action(run, SR_DEMO); break;
    case SDLK_F4: action(run, SR_FILTER); break;
    case SDLK_F5: action(run, SR_QUICKSAVE); break;
    case SDLK_F9: action(run, SR_QUICKLOAD); break;
    case SDLK_F11: action(run, SR_FULLSCREEN); break;
    case SDLK_F12: run->capture = true; break;
    case SDLK_1: s->backdrop ^= 1; break;
    case SDLK_2: s->road_visible ^= 1; break;
    case SDLK_3: s->dashboard ^= 1; break;
    case SDLK_I: action(run, SR_INTEGER); break;
    case SDLK_F:
        if (!run->assets.nlevels) browse(run, true);
        break;
    case SDLK_O:
        if ((key->mod & SDL_KMOD_CTRL) && s->screen == SR_TITLE)
            browse(run, (key->mod & SDL_KMOD_SHIFT) != 0);
        break;
    default: break;
    }
}

static void controller(app *run, int button) {
    sr_session *s = &run->session;
    if (s->binding) {
        bind_input(s, 1, button);
        return;
    }
    if (s->screen == SR_DRIVE && s->game.mode == SR_MODE_PLAY)
        for (int i = 0; i < SR_BINDINGS; i++)
            if (input_id(s, 1, i) == button) return;
    switch (button) {
    case SDL_GAMEPAD_BUTTON_DPAD_UP: action(run, SR_UP); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: action(run, SR_DOWN); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: action(run, SR_LEFT); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: action(run, SR_RIGHT); break;
    case SDL_GAMEPAD_BUTTON_SOUTH: action(run, SR_OK); break;
    case SDL_GAMEPAD_BUTTON_START: action(run, run->session.screen == SR_TITLE ? SR_OK : SR_BACK); break;
    case SDL_GAMEPAD_BUTTON_EAST: action(run, SR_BACK); break;
    case SDL_GAMEPAD_BUTTON_WEST: action(run, SR_RESTART); break;
    default: break;
    }
}

static void pointer(app *run, uint64_t id, float x, float y, bool click, bool held) {
    sr_session *s = &run->session;
    if (run->browsing) return;
    if (s->binding && click) {
        s->binding = 0;
        return;
    }
    if (s->touch) {
        sr_touch *pad = &run->v.pad;
        if (click || (held && s->screen == SR_DRIVE)) {
            unsigned key = sr_touch_press(pad, id, (int)x, (int)y);
            if (click && key == SR_TOUCH_BACK) action(run, SR_BACK);
            if (click && key == SR_TOUCH_ZIP) browse(run, false);
            if (key) return;
        }
        x -= (pad->w - 320) / 2.0f;
        y -= (pad->h - 240) / 2.0f;
    }
    int row = (int)(y * 5 / 6);
    if (s->screen == SR_SETTINGS && (click || run->volume_drag) &&
        sr_ui_volume_at(s, (int)x, row, run->volume_drag)) {
        run->volume_drag = true;
        return;
    }
    if (!run->assets.nlevels) {
        if (click) browse(run, !s->touch && row >= 111 && row < 134 && x >= 160);
    } else if (s->touch && s->screen == SR_CONTROLS && row >= 30 && row < 49 && click)
        action(run, SR_RIGHT);
    else if (sr_ui_point(s, (int)x, row) && click)
        action(run, SR_OK);
}

static void events(app *run, bool image) {
    SDL_Event e;
    sr_session *s = &run->session;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) s->quit = 1;
        if (image) {
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) s->quit = 1;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F12) run->capture = true;
            continue;
        }
        switch (e.type) {
        case SDL_EVENT_USER:
        case SDL_EVENT_DROP_FILE: {
            bool dialog = e.type == SDL_EVENT_USER;
            const char *path = dialog ? e.user.data1 : e.drop.data;
            if (dialog) run->browsing = false;
            if (s->screen == SR_TITLE && path) select_data(run, path);
            if (dialog && e.user.code) data_error(run, "FILE PICKER UNAVAILABLE");
            if (dialog) SDL_free(e.user.data1);
            break;
        }
#ifdef SDL_PLATFORM_ANDROID
        /* SDL only sends application lifecycle events to event watchers.
         * The corresponding window events reach SDL_PollEvent on Android. */
        case SDL_EVENT_WINDOW_RESTORED:
        case SDL_EVENT_AUDIO_DEVICE_REMOVED:
            if (e.type == SDL_EVENT_AUDIO_DEVICE_REMOVED && e.adevice.recording) break;
            /* A disconnected default device can consume samples silently.
             * Rebind both music and effects to the current output route. */
            if (run->stream) {
                SDL_DestroyAudioStream(run->stream);
                run->stream = NULL;
                SDL_QuitSubSystem(SDL_INIT_AUDIO);
            }
            run->audio_retries = 0;
            audio_init(run);
            break;
#endif
        case SDL_EVENT_WINDOW_MINIMIZED:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            run->volume_drag = false;
            sr_touch_clear(&run->v.pad);
            action(run, SR_FOCUS_LOST);
            break;
        case SDL_EVENT_KEY_DOWN: keyboard(run, &e.key); break;
        case SDL_EVENT_GAMEPAD_ADDED:
            if (!run->pad) run->pad = SDL_OpenGamepad(e.gdevice.which);
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            if (run->pad && e.gdevice.which == SDL_GetGamepadID(run->pad)) {
                SDL_CloseGamepad(run->pad);
                run->pad = NULL;
                run->axis[0] = run->axis[1] = 0;
                action(run, SR_FOCUS_LOST);
            }
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            if (run->pad && e.gbutton.which == SDL_GetGamepadID(run->pad)) controller(run, e.gbutton.button);
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            int k = e.gaxis.axis;
            if (k > 1 || !run->pad || e.gaxis.which != SDL_GetGamepadID(run->pad)) break;
            int value = e.gaxis.value;
            int sign = (value > 16000) - (value < -16000);
            if (sign && sign != run->axis[k])
                action(run, k ? (sign < 0 ? SR_UP : SR_DOWN) : (sign < 0 ? SR_LEFT : SR_RIGHT));
            if (sign || abs(value) < 8000) run->axis[k] = sign;
            break;
        }
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
            if (s->touch && e.tfinger.touchID != SDL_MOUSE_TOUCHID)
                pointer(run, e.tfinger.fingerID, e.tfinger.x * run->v.pad.w, e.tfinger.y * run->v.pad.h,
                        e.type == SDL_EVENT_FINGER_DOWN, true);
            break;
        case SDL_EVENT_FINGER_CANCELED:
        case SDL_EVENT_FINGER_UP:
            sr_touch_release(&run->v.pad, e.tfinger.fingerID);
            run->volume_drag = false;
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            sr_touch_release(&run->v.pad, UINT64_MAX);
            run->volume_drag = false;
            break;
        case SDL_EVENT_MOUSE_MOTION:
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            bool click = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            if (click && e.button.button == SDL_BUTTON_RIGHT) {
                action(run, SR_BACK);
                break;
            }
            float x, y;
            if (!SDL_RenderCoordinatesFromWindow(run->v.ren, click ? e.button.x : e.motion.x,
                                                 click ? e.button.y : e.motion.y, &x, &y))
                break;
            pointer(run, UINT64_MAX, x, y, click, click || (e.motion.state & SDL_BUTTON_LMASK));
            break;
        }
        default: break;
        }
    }
}

static bool button(app *run, SDL_GamepadButton b) {
    return run->pad && SDL_GetGamepadButton(run->pad, b);
}

static void tick(app *run) {
    sr_session *s = &run->session;
    const bool *keys = SDL_GetKeyboardState(NULL);
    int x = run->pad ? SDL_GetGamepadAxis(run->pad, SDL_GAMEPAD_AXIS_LEFTX) : 0;
    int y = run->pad ? SDL_GetGamepadAxis(run->pad, SDL_GAMEPAD_AXIS_LEFTY) : 0;
    unsigned in = 0;
    bool held[SR_BINDINGS], defaults = true;
    for (int i = 0; i < SR_BINDINGS; i++) {
        held[i] = keys[input_id(s, 0, i)] || button(run, (SDL_GamepadButton)input_id(s, 1, i));
        if (s->profile.keys[i]) defaults = false;
    }
    if (held[0] || (defaults && keys[SDL_SCANCODE_A]) || x < -10000) in |= SR_IN_LEFT;
    if (held[1] || (defaults && keys[SDL_SCANCODE_D]) || x > 10000) in |= SR_IN_RIGHT;
    if (held[2] || (defaults && keys[SDL_SCANCODE_W]) || y < -10000) in |= SR_IN_UP;
    if (held[3] || (defaults && keys[SDL_SCANCODE_S]) || y > 10000) in |= SR_IN_DOWN;
    if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) in |= SR_IN_FAST;
    if (!held[4])
        run->block_jump = false;
    else if (!run->block_jump)
        in |= SR_IN_JUMP;
    unsigned touch = sr_touch_tick(&run->v.pad);
    in |= touch & ~SR_TOUCH_REWIND;
    unsigned mask = sr_session_tick(s, &run->assets, in, held[5] || (touch & SR_TOUCH_REWIND));
    if (mask && run->stream) sr_audio_effect(run->mixer, &run->assets, mask);
}

static int play(app *run, const options *o) {
    sr_session *s = &run->session;
    sr_assets *a = &run->assets;
    if (o->filter >= 0) s->profile.filter = (u8)o->filter;
    if (o->scale_set) run->v.resolution = s->profile.resolution;
    if (o->image && !show_image(&run->v, a, o->image, o->rec)) return 1;
    if (o->roads)
        s->screen = SR_ROADS;
    else if (o->mode >= 0) {
        sr_session_start(s, a, o->level, o->mode);
        if (o->mode == SR_MODE_FLY) s->game.view_z = (i32)(o->row * 65536);
    }
    Uint64 last = SDL_GetTicksNS(), acc = 0;
    int frames = 0;
    enum sr_screen previous = SR_TITLE;
    while (!s->quit) {
        events(run, o->image != NULL);
        finish_import(run, false);
        Uint64 now = SDL_GetTicksNS();
        if (o->frames >= 0)
            acc = frames ? SR_TICK_NS : 0;
        else
            acc += now - last;
        last = now;
        if (acc > SR_TICK_NS * 10) acc = SR_TICK_NS * 10;
        while (acc >= SR_TICK_NS) {
            acc -= SR_TICK_NS;
            if (a->nlevels && !o->image) tick(run);
        }
        if (!video_apply(&run->v, s, a->nlevels != 0)) {
            sr_warn("Video: %s", SDL_GetError());
            return 1;
        }
        if (!o->image) {
            if (!a->nlevels)
                sr_ui_setup(&run->v.fb, run->error, s->touch);
            else {
                pump_audio(run);
                persist(run);
                if (previous != s->screen || frames % 12 == 0) update_title(run);
                if (previous != s->screen) {
                    if (s->screen == SR_DRIVE)
                        SDL_HideCursor();
                    else
                        SDL_ShowCursor();
                }
                previous = s->screen;
                if (s->screen == SR_CONTROLS) binding_names(s);
                sr_ui_draw_at(&run->v.fb, a, s, o->frames < 0 ? (u32)acc : SR_TICK_NS);
            }
        }
        video_present(&run->v);
        if (run->capture) {
            screenshot(&run->v, NULL);
            run->capture = false;
        }
        if (++frames >= o->frames && o->frames >= 0) return o->shot && !screenshot(&run->v, o->shot) ? 1 : 0;
        if (o->frames < 0 && SDL_GetTicksNS() - now < 4000000) SDL_Delay(4);
    }
    return 0;
}

int main(int argc, char **argv) {
    options o;
    int parsed = parse_args(argc, argv, &o);
    if (parsed < 0) {
        usage();
        return 2;
    }
    if (!parsed) return 0;
    static app run;
    int status = 0;
    sr_session_init(&run.session);
#ifdef SDL_PLATFORM_ANDROID
    o.touch = true;
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_STREAM_ROLE, "Game");
#endif
    run.session.touch = o.touch;
    if (o.touch) SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    run.mixer = sr_audio_new();
    if (o.saves) {
        if (SDL_CreateDirectory(o.saves)) run.prefs = SDL_strdup(o.saves);
    } else
        run.prefs = SDL_GetPrefPath("derlocke-ng", "SkyRoads Remastered");
    if (!o.list) {
        if (!video_init(&run.v, o.scale)) {
            sr_warn("Video: %s", SDL_GetError());
            status = 1;
            goto cleanup;
        }
        if (o.frames >= 0) SDL_SetRenderVSync(run.v.ren, 0);
#ifdef SDL_PLATFORM_ANDROID
        SDL_SetWindowFullscreen(run.v.win, true);
#endif
        SDL_InitSubSystem(SDL_INIT_GAMEPAD);
        run.audio_enabled = !o.muted && !o.image;
    }
    if (!discover(&run, &o)) {
        if (o.list || o.image || o.mode >= 0 || o.roads || (o.data && o.frames >= 0)) {
            sr_warn("Could not load game data. Supply the DOS ZIP or folder with ROADS.LZS and TREKDAT.LZS.");
            status = 1;
            goto cleanup;
        }
        if (o.data) run.error = "CHOOSE A COMPLETE DOS GAME ZIP OR FOLDER";
    }
    if (o.list) {
        printf("%2s  %-18s %4s %7s %4s %4s\n", "#", "level", "rows", "gravity", "fuel", "O2");
        for (int i = 0; i < run.assets.nlevels; i++) {
            const sr_level *l = &run.assets.level[i];
            printf("%2d  %-18s %4d %7d %4d %4d\n", i, sr_level_name(i), l->rows, sr_gravity_display(l),
                   l->fuel, l->oxygen);
        }
    } else
        status = play(&run, &o);
cleanup:
    finish_import(&run, true);
    if (run.pad) SDL_CloseGamepad(run.pad);
    if (run.stream) SDL_DestroyAudioStream(run.stream);
    sr_audio_free(run.mixer);
    sr_assets_close(&run.assets);
    SDL_free(run.prefs);
    free(run.v.rgb);
    if (run.v.tex) SDL_DestroyTexture(run.v.tex);
    if (run.v.ren) SDL_DestroyRenderer(run.v.ren);
    if (run.v.win) SDL_DestroyWindow(run.v.win);
    SDL_Quit();
    return status;
}
