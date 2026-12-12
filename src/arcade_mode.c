/* The arcade run on PSP: NumPlay's arcade flow (games/tombofthemask/src/main.c,
 * GPL-3.0): 60 steps a second, a dash per arrow pressed, the shield on a double X, 1 s
 * (win) or 2 s (death) before the revive popup (app.c PopupSaveGame, as in
 * the story) or the results, the pause (app.c PopupPause and its 3-2-1).
 * Sounds come from the Android game's own SFX via the effect hook. */
#include "arcade_mode.h"
#include "data.h"
#include "arcade_view.h"
#include "draw.h"
#include "arcade/data.h"
#include "audio.h"
#include "gfx.h"
#include "ui.h"
#include "host.h"
#include "app.h"
#include "mask.h"
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <stddef.h>

#include <stdio.h>
#include <string.h>

enum { AV_PLAY, AV_PAUSE, AV_REVIVE, AV_CLOSING, AV_RESULTS };

static tm_game game;
static int view, ready, sound_on = 1;
static uint32_t ended_at, acc_ms, rng = 0x1234567u;
static int want_dir = -1, want_shield;
static uint32_t dbl_ms;                /* the double-X window left */
static uint32_t last_score;
static int last_record;

#define SAVE_GAME "TOMBOFTHEMASK"   /* data_save_path: ms0 or ef0 */
static char save_path[96];
#define SAVE_PATH data_save_path(save_path, sizeof save_path, SAVE_GAME, "ARCADE.BIN")
#define SAVE_MAGIC 0x4D544F54u

typedef struct { uint32_t magic, size; tm_progress p; uint32_t sum; } SaveFile;

static uint32_t fnv(const void *d, uint32_t n)
{
    const uint8_t *b = d;
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *b++) * 16777619u;
    return h;
}

static void save(void)
{
    SaveFile f;
    SceUID fd;
    f.magic = SAVE_MAGIC; f.size = sizeof f.p; f.p = game.p;
    f.sum = fnv(&f, (uint32_t)offsetof(SaveFile, sum));
    data_save_mkdir(SAVE_GAME);
    fd = sceIoOpen(SAVE_PATH, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd >= 0) { sceIoWrite(fd, &f, sizeof f); sceIoClose(fd); }
}

/* game.p from ARCADE.BIN; left as it was when the file is missing or bad */
static int load(void)
{
    SaveFile f;
    SceUID fd = sceIoOpen(SAVE_PATH, PSP_O_RDONLY, 0);
    int ok = 0;
    if (fd >= 0) {
        ok = sceIoRead(fd, &f, sizeof f) == (int)sizeof f && f.magic == SAVE_MAGIC &&
             f.size == sizeof f.p && f.sum == fnv(&f, (uint32_t)offsetof(SaveFile, sum)) &&
             tm_progress_ok(&f.p);
        sceIoClose(fd);
    }
    if (ok) {
        int i;
        game.p = f.p;
        for (i = 0; i < 4; ++i)               /* a save from an APK with more upgrade levels */
            if (game.p.upgrades[i] > tm_upgrade_count) game.p.upgrades[i] = (uint8_t)tm_upgrade_count;
    }
    return ok;
}

/* NumPlay's effects -> the reference's sounds (app.c) */
void app_game_sounds(const tm_game *g, int reset);
void app_game_sounds_pause(int paused);
void app_tm_sound(const tm_game *g, int snd, int32_t x, int32_t y);
static void on_sound(const tm_game *g, int snd, int32_t x, int32_t y) { if (sound_on) app_tm_sound(g, snd, x, y); }

int arcade_mode_init(const uint8_t *sections, uint32_t size)
{
    if (!tm_load_sections(sections, size)) return 0;
    tm_sound_hook = on_sound;          /* stages and the arcade */
    if (!load()) tm_new_progress(&game.p);
    ready = 1;
    return 1;
}

int arcade_mode_ready(void) { return ready; }

void arcade_mode_begin(uint32_t seed)
{
    rng = rng * 1664525u + 1013904223u + seed;
    game.mask = mask_worn_info();               /* the worn mask's APK features */
    tm_start(&game, -1, rng | 1);
    app_game_sounds(&game, 1);
    view = AV_PLAY; ended_at = 0; acc_ms = 0; want_dir = -1; want_shield = 0; dbl_ms = 0;
}

const tm_game *arcade_mode_game(void) { return &game; }

/* PopupSaveGame's @200 (app.c): SaveGame takes the 200 coins itself */
static int do_revive(void)
{
    if (!tm_revive(&game)) return 0;
    save();
    return 1;
}

static void finish(void)
{
    uint32_t old_best = game.p.best;
    app_game_sounds(&game, 1);
    tm_end_run(&game);
    last_score = game.score;
    last_record = game.p.best > old_best;
    save();
    app_screen_close();                 /* the screen closes like a popup, then Home opens */
    view = AV_CLOSING;
}

static double fade_dt;                 /* time for app_arcade_fade since the last draw */

int arcade_mode_popup(void) { return view == AV_REVIVE || (view == AV_PAUSE && !app_arcade_pause_counting()); }

int arcade_mode_frame(unsigned hit, float mx, float my, int down, uint32_t dt_ms)
{
    int steps = 0;
    if (dt_ms > 100) dt_ms = 100;
    fade_dt += dt_ms / 1000.0;
    switch (view) {
    case AV_PLAY:
        if (hit & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT | PSP_CTRL_UP | PSP_CTRL_DOWN))
            want_dir = (hit & PSP_CTRL_LEFT) ? 0 : (hit & PSP_CTRL_RIGHT) ? 1 : (hit & PSP_CTRL_UP) ? 2 : 3;
        if (tm_dbl_tap(&dbl_ms, !!(hit & PSP_CTRL_CROSS), dt_ms)) want_shield = 1;   /* ProcessDblTap */
        /* PSP: no touchesEnabled wait for CloseGates (maintainer AP1): the run takes input at once */
        acc_ms += dt_ms * 60;
        while (acc_ms >= 1000 && steps < 4) {
            acc_ms -= 1000; ++steps;
            game.view_half = arcade_view_half(app_map_size());
            tm_step(&game, want_dir, want_shield != 0);
            if (sound_on) app_game_sounds(&game, 0);
            want_dir = -1; want_shield = 0;
            if (!ended_at && (game.ev_dead || game.ev_won)) ended_at = game.tick ? game.tick : 1;
        }
        if (acc_ms >= 1000) acc_ms = 0;
        if (ended_at && game.tick - ended_at >= (game.ev_won ? 60u : 120u)) {
            /* death: the story's PopupSaveGame (ScreenType 3 GAME OVER when no
             * revive is left), then the results */
            if (game.ev_dead) {
                view = AV_REVIVE;
                app_arcade_revive_open(tm_revives_left(&game), game.p.coins, do_revive);
            } else finish();
        } else if (hit & PSP_CTRL_START) {
            view = AV_PAUSE; save();
            app_game_sounds_pause(1);
            app_arcade_pause_open();   /* the story's PopupPause */
        }
        break;
    case AV_PAUSE:
        switch (app_arcade_pause_frame(dt_ms / 1000.0, mx, my, down, !!(hit & (PSP_CTRL_CIRCLE | PSP_CTRL_START)))) {
        case 1: view = AV_PLAY; acc_ms = 0; app_game_sounds_pause(0); break;
        case 2: app_game_sounds_pause(-1); arcade_mode_begin(game.tick); break;
        case 3: app_game_sounds_pause(-1); finish(); break;
        }
        break;
    case AV_REVIVE:
        switch (app_arcade_revive_frame(dt_ms / 1000.0, mx, my, down, !!(hit & PSP_CTRL_CIRCLE))) {
        case 1: ended_at = 0; acc_ms = 0; view = AV_PLAY; arcade_view_save_effect(&game); break;
        case 2: finish(); break;
        }
        break;
    case AV_CLOSING:
        if (app_screen_closed()) { view = AV_RESULTS; return 0; }
        break;
    case AV_RESULTS:
        /* WebGL: the run ends on ScreenMain (GameOverController.PrepareToShow:
         * the arcade tab with the score, the level and the missions), not on
         * a results box */
        return 0;
    }
    return 1;
}

/* the overlays as the reference's popups: yellow box with pixel corners, black text */
void arcade_mode_draw(const Pak *pak)
{
    ui_flush();
    dr_scene_rotation(-arcade_view_shake(&game));     /* Unity z is anticlockwise */
    arcade_view_draw(&game, pak);
    ui_flush();
    dr_scene_rotation(0);
    app_arcade_hud(&game);
    app_arcade_fade(fade_dt);
    fade_dt = 0;
    if (view == AV_PAUSE) {
        ui_flush();
        app_arcade_pause_draw();
    } else if (view == AV_REVIVE) {
        ui_flush();
        app_arcade_revive_draw();
    }
    ui_flush();
}

void arcade_mode_sound(int on) { sound_on = on; }

tm_progress *arcade_mode_progress(void) { return &game.p; }
void arcade_mode_save(void) { save(); }
void arcade_mode_load(void) { load(); }

void arcade_mode_scores(unsigned *score, unsigned *best, int *record)
{
    *score = last_score; *best = game.p.best; *record = last_record;
}
