/*
 * SkyRoads — SDL3 front-end. The only file that touches SDL.
 *
 *   skyroads <gamedir> [--level N] [--play|--demo] [--image FILE[:REC]] [--scale N]
 *            [--shot out.bmp] [--cam X,Y,Z] [--frames N] [--list]
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "game.h"
#include "pcx.h"
#include "render.h"

typedef struct {
    const char *dir;
    int level;
    int mode;
    const char *image;
    int image_rec;
    int scale;
    const char *shot;
    int frames;
    int list;
    int have_cam;
    double cam[3];
} options;

static void usage(void) {
    fputs("usage: skyroads <gamedir> [options]\n"
          "  --level N        start on level N (0 = demo road, 1 = Red Heat R1, ...)\n"
          "  --play           start in play mode (F2 toggles play / free camera)\n"
          "  --demo           replay DEMO.REC on the demo road\n"
          "  --image FILE[:R] show record R of an .LZS image file (or LOGO.PCX) full screen\n"
          "  --cam X,Y,Z      camera position (tiles across, blocks up, rows along)\n"
          "  --frames N       render N frames then quit (with --shot: save the last one)\n"
          "  --shot FILE.bmp  write a screenshot\n"
          "  --scale N        initial window scale (default 3)\n"
          "  --list           print the level table and quit\n",
          stderr);
}

static int parse_args(int argc, char **argv, options *o) {
    memset(o, 0, sizeof *o);
    o->scale = 3;
    o->level = 1;
    o->frames = -1;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--level") && i + 1 < argc) o->level = atoi(argv[++i]);
        else if (!strcmp(a, "--play")) o->mode = SR_MODE_PLAY;
        else if (!strcmp(a, "--demo")) {
            o->mode = SR_MODE_DEMO;
            o->level = 0;
        }
        else if (!strcmp(a, "--image") && i + 1 < argc) {
            o->image = argv[++i];
            char *colon = strrchr(o->image, ':');
            if (colon) {
                *colon = 0;
                o->image_rec = atoi(colon + 1);
            }
        } else if (!strcmp(a, "--scale") && i + 1 < argc) o->scale = atoi(argv[++i]);
        else if (!strcmp(a, "--shot") && i + 1 < argc) o->shot = argv[++i];
        else if (!strcmp(a, "--frames") && i + 1 < argc) o->frames = atoi(argv[++i]);
        else if (!strcmp(a, "--cam") && i + 1 < argc) {
            o->have_cam = sscanf(argv[++i], "%lf,%lf,%lf", &o->cam[0], &o->cam[1], &o->cam[2]) == 3;
        } else if (!strcmp(a, "--list")) o->list = 1;
        else if (!strcmp(a, "--help") || !strcmp(a, "-h")) {
            usage();
            return 0;
        } else if (a[0] == '-') {
            fprintf(stderr, "unknown option %s\n", a);
            usage();
            return 0;
        } else o->dir = a;
    }
    if (o->scale < 1) o->scale = 1;
    if (!o->dir) {
        usage();
        return 0;
    }
    return 1;
}

typedef struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *tex;
    sr_fb fb;
    u32 *rgb;
    bool fullscreen;
    bool integer;
} video;

static bool video_init(video *v, int scale) {
    memset(v, 0, sizeof *v);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        sr_warn("SDL_Init: %s", SDL_GetError());
        return false;
    }
    if (!SDL_CreateWindowAndRenderer("SkyRoads", SR_SCREEN_W * scale, SR_SCREEN_H * scale * 6 / 5,
                                     SDL_WINDOW_RESIZABLE, &v->win, &v->ren)) {
        sr_warn("SDL_CreateWindowAndRenderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(v->ren, 1);
    /* 320x200 shown at 4:3 like a VGA monitor: logical 320x240 with the frame stretched into it */
    SDL_SetRenderLogicalPresentation(v->ren, SR_SCREEN_W, SR_SCREEN_H * 6 / 5, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    v->tex = SDL_CreateTexture(v->ren, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, SR_SCREEN_W,
                               SR_SCREEN_H);
    if (!v->tex) {
        sr_warn("SDL_CreateTexture: %s", SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(v->tex, SDL_SCALEMODE_NEAREST);
    v->rgb = calloc((size_t)SR_SCREEN_W * SR_SCREEN_H, sizeof(u32));
    if (!v->rgb) sr_die("out of memory");
    return true;
}

static void video_present(video *v) {
    sr_fb_to_xrgb(&v->fb, v->rgb);
    SDL_UpdateTexture(v->tex, NULL, v->rgb, SR_SCREEN_W * (int)sizeof(u32));
    SDL_SetRenderDrawColor(v->ren, 0, 0, 0, 255);
    SDL_RenderClear(v->ren);
    SDL_RenderTexture(v->ren, v->tex, NULL, NULL);
    SDL_RenderPresent(v->ren);
}

static void video_screenshot(video *v, const char *explicit_path) {
    static int n = 0;
    char path[SR_PATH_MAX];
    if (explicit_path) snprintf(path, sizeof path, "%s", explicit_path);
    else snprintf(path, sizeof path, "screenshot%03d.bmp", n++);
    sr_fb_to_xrgb(&v->fb, v->rgb);
    SDL_Surface *s = SDL_CreateSurfaceFrom(SR_SCREEN_W, SR_SCREEN_H, SDL_PIXELFORMAT_XRGB8888, v->rgb,
                                           SR_SCREEN_W * (int)sizeof(u32));
    if (s && SDL_SaveBMP(s, path)) printf("saved %s\n", path);
    else sr_warn("screenshot: %s", SDL_GetError());
    if (s) SDL_DestroySurface(s);
}

static void video_quit(video *v) {
    free(v->rgb);
    if (v->tex) SDL_DestroyTexture(v->tex);
    if (v->ren) SDL_DestroyRenderer(v->ren);
    if (v->win) SDL_DestroyWindow(v->win);
    SDL_Quit();
}

static const char *run_result(const sr_ship *s) {
    if (s->finished) return "road completed";
    switch (s->state) {
    case SR_STATE_CRASHED: return "crashed";
    case SR_STATE_BURNED: return "burned";
    case SR_STATE_FELL: return "fell off";
    case SR_STATE_NO_FUEL: return "out of fuel";
    case SR_STATE_NO_OXYGEN: return "out of oxygen";
    default: return "";
    }
}

static void update_title(video *v, const sr_assets *a, const sr_game *g) {
    char t[200];
    const sr_level *lv = &a->level[g->level];
    if (g->mode == SR_MODE_FLY)
        snprintf(t, sizeof t, "SkyRoads — %d %s  (%d rows, gravity %d, fuel %d, O2 %d)  cam %.2f,%.2f,%.2f",
                 g->level, sr_level_name(g->level), lv->rows, sr_gravity_display(lv), lv->fuel, lv->oxygen,
                 g->cam.x / 65536.0, g->cam.y / 65536.0, g->cam.z / 65536.0);
    else
        snprintf(t, sizeof t, "SkyRoads — %d %s  %s  row %.2f/%d  x %04x y %04x  speed %d  fuel %u  O2 %u  %s",
                 g->level, sr_level_name(g->level), g->mode == SR_MODE_DEMO ? "demo" : "play",
                 g->ship.z / 65536.0, lv->rows, g->ship.x, g->ship.y, g->ship.speed, g->ship.fuel, g->ship.oxygen,
                 g->over ? run_result(&g->ship) : (g->ship.assist_shown ? "[jump-o-master]" : ""));
    SDL_SetWindowTitle(v->win, t);
}

/* --image: pick a record from a named file and show it with its own palette. */
static int show_image(video *v, const sr_assets *a, const char *name, int rec) {
    char path[SR_PATH_MAX];
    sr_image img[SR_MAX_RECORDS];
    int n;
    const sr_image *pick;
    if (!sr_data_path(path, sizeof path, a->dir, name)) {
        sr_warn("missing %s", path);
        return 0;
    }
    if (SDL_strcasecmp(name, "LOGO.PCX") == 0) {
        if (!sr_pcx_load(path, &img[0])) return 0;
        n = 1;
    } else n = sr_lzs_load_images(path, img, SR_MAX_RECORDS);
    if (rec < 0 || rec >= n || !img[rec].pix) {
        sr_warn("%s: no record %d with pixels (%d records)", name, rec, n);
        return 0;
    }
    pick = &img[rec];
    memset(v->fb.pal, 0, sizeof v->fb.pal);
    sr_fb_set_image_pal(&v->fb, 0, pick);
    sr_fb_clear(&v->fb, 0);
    sr_fb_blit(&v->fb, pick, (SR_SCREEN_W - pick->w) / 2, pick->h >= SR_SCREEN_H ? 0 : (SR_SCREEN_H - pick->h) / 2, 0,
               -1);
    printf("%s record %d: %dx%d, %d colours\n", name, rec, pick->w, pick->h, pick->ncolors);
    for (int i = 0; i < n; i++) sr_image_free(&img[i]);
    return 1;
}

int main(int argc, char **argv) {
    options opt;
    if (!parse_args(argc, argv, &opt)) return 2;

    sr_assets assets;
    if (!sr_assets_open(&assets, opt.dir)) return 1;

    if (opt.list) {
        printf("%2s  %-14s %4s %7s %4s %4s\n", "#", "level", "rows", "gravity", "fuel", "O2");
        for (int i = 0; i < assets.nlevels; i++) {
            const sr_level *l = &assets.level[i];
            printf("%2d  %-14s %4d %7d %4d %4d\n", i, sr_level_name(i), l->rows, sr_gravity_display(l), l->fuel,
                   l->oxygen);
        }
        sr_assets_close(&assets);
        return 0;
    }

    video vid;
    if (!video_init(&vid, opt.scale)) return 1;

    if (opt.image) {
        if (!show_image(&vid, &assets, opt.image, opt.image_rec)) return 1;
        bool running = true;
        int frames = 0;
        while (running) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT) running = false;
                if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) running = false;
                if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F12) video_screenshot(&vid, NULL);
            }
            video_present(&vid);
            if (opt.frames >= 0 && ++frames >= opt.frames) {
                if (opt.shot) video_screenshot(&vid, opt.shot);
                running = false;
            }
        }
        video_quit(&vid);
        sr_assets_close(&assets);
        return 0;
    }

    int level = opt.level;
    if (level < 0 || level >= assets.nlevels) level = 0;
    sr_game game;
    sr_game_start(&game, &assets.level[level], level, opt.mode);
    if (opt.have_cam) {
        game.cam.x = SR_FIX(opt.cam[0]);
        game.cam.y = SR_FIX(opt.cam[1]);
        game.cam.z = SR_FIX(opt.cam[2]);
    }
    sr_scene_palette(&vid.fb, &assets, level);
    update_title(&vid, &assets, &game);

    const bool *keys = SDL_GetKeyboardState(NULL);
    Uint64 last = SDL_GetTicksNS(), acc = 0;
    bool running = true;
    int frames = 0, shown = 0;
    sr_scene scene;
    int show_backdrop = 1, show_road = 1, show_dash = 1;

    while (running) {
        SDL_Event e;
        int delta = 0;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;
            if (e.type != SDL_EVENT_KEY_DOWN || e.key.repeat) continue;
            switch (e.key.key) {
            case SDLK_ESCAPE: running = false; break;
            case SDLK_PAGEDOWN: case SDLK_N: delta = 1; break;
            case SDLK_PAGEUP: case SDLK_P: delta = -1; break;
            case SDLK_HOME: sr_game_start(&game, &assets.level[level], level, game.mode); break;
            case SDLK_F2:
                sr_game_start(&game, &assets.level[level], level, game.mode == SR_MODE_FLY ? SR_MODE_PLAY : SR_MODE_FLY);
                break;
            case SDLK_F3:
                level = 0;
                sr_scene_palette(&vid.fb, &assets, level);
                sr_game_start(&game, &assets.level[level], level, SR_MODE_DEMO);
                break;
            case SDLK_1: show_backdrop = !show_backdrop; break;
            case SDLK_2: show_road = !show_road; break;
            case SDLK_3: show_dash = !show_dash; break;
            case SDLK_I:
                vid.integer = !vid.integer;
                SDL_SetRenderLogicalPresentation(vid.ren, SR_SCREEN_W, SR_SCREEN_H * 6 / 5,
                                                 vid.integer ? SDL_LOGICAL_PRESENTATION_INTEGER_SCALE
                                                             : SDL_LOGICAL_PRESENTATION_LETTERBOX);
                break;
            case SDLK_F11:
                vid.fullscreen = !vid.fullscreen;
                SDL_SetWindowFullscreen(vid.win, vid.fullscreen);
                break;
            case SDLK_F12: video_screenshot(&vid, NULL); break;
            default: break;
            }
        }
        if (delta) {
            level = (level + delta + assets.nlevels) % assets.nlevels;
            sr_game_start(&game, &assets.level[level], level, game.mode == SR_MODE_DEMO ? SR_MODE_PLAY : game.mode);
            sr_scene_palette(&vid.fb, &assets, level);
        }

        Uint64 now = SDL_GetTicksNS();
        acc += now - last;
        last = now;
        if (acc > SR_TICK_NS * 10) acc = SR_TICK_NS * 10;
        while (acc >= SR_TICK_NS) {
            acc -= SR_TICK_NS;
            unsigned in = 0;
            if (keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]) in |= SR_IN_LEFT;
            if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) in |= SR_IN_RIGHT;
            if (keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]) in |= SR_IN_UP;
            if (keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) in |= SR_IN_DOWN;
            if (keys[SDL_SCANCODE_SPACE]) in |= SR_IN_JUMP;
            if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) in |= SR_IN_FAST;
            if (keys[SDL_SCANCODE_Q] || keys[SDL_SCANCODE_R]) in |= SR_IN_RISE;
            if (keys[SDL_SCANCODE_E] || keys[SDL_SCANCODE_F]) in |= SR_IN_SINK;
            sr_game_tick(&game, &assets.level[level], &assets, in);
        }

        sr_game_scene(&game, &assets, &scene);
        scene.show_backdrop = show_backdrop;
        scene.show_road = show_road;
        scene.show_dash = show_dash;
        sr_render_scene(&vid.fb, &assets, &scene);
        video_present(&vid);
        if (++shown % 10 == 0) update_title(&vid, &assets, &game);

        if (opt.frames >= 0 && ++frames >= opt.frames) {
            if (opt.shot) video_screenshot(&vid, opt.shot);
            running = false;
        }
    }

    video_quit(&vid);
    sr_assets_close(&assets);
    return 0;
}
