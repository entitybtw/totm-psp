/* Tomb of the Mask: Color for the PSP -- the platform loop: data, input, the stage view, sounds, the save.
 * The rules are src/color/game.c on top of the TotM engine (src/arcade/); the renderer is src/common/arcade_view.c.
 * The game data (COLOR.DAT / DATA.PSAR) comes from the user's own package via the builder (color/extract.py).
 * The splash, the game logo, then one stage after another through the screen overlay; death -> X revive
 * (50 coins) / O retry; START: the settings screen (music, sound, 60 fps, the
 * map scale x1/x2/x3/auto, credits, language). */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform/gfx.h"
#include "platform/audio.h"
#include "common/res.h"
#include "common/ui.h"
#include "common/mask.h"
#include "common/lang.h"
#include "common/arcade_view.h"
#include "common/draw.h"
#include "platform/data.h"
#include "platform/system.h"
#include "platform/sfx.h"
#include "color/game.h"
#include "arcade/hooks.h"
#include "color/hud.h"
#include "color/save.h"
#include "color/nav.h"
#include "color/audio.h"

PSP_MODULE_INFO("TombOfTheMaskColor", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

/* the stage viewport under the HUD: every stage is fitted whole inside it */
#define VIEW_TOP HUD_BOTTOM
#define VIEW_BOTTOM 272

/* ---- the screen */
static double ui_clock;                           /* seconds since boot */
static double stage_time, won_time, dead_time;   /* seconds on the stage, since the win, since the death */
/* the revive popup's end (PopupReviveController.ProcessGameSaving): 0 waiting, 1 revived, 2 gave
 * up; seconds since */
static int rv_end;
static double rv_end_t;
static double logo_t = -1, start_t = -1;         /* the game logo (ProcessFirsRun), the first move (ActivateStage) */
static int congrats;                             /* the completed level's congratulation */
/* the screen overlay: fading in (1) to run `then` at black, or out (-1) of a new stage, or idle (0) */
static int fade_dir;
static double fade_t;
static void (*fade_then)(void);
/* the port's popups as the TotM port runs them (src/totm/app_screen.c ChangeDisplayProgress, t_wait_popup):
 * pop_dp eases to 0.5 (the mask) and then to 1 (the box) while pop is wanted, back to 0.5
 * and 0 when not; a popup asked for while another shows takes its place at 0.5 */
static int pop, pop_want;   /* HUD_POP_* shown and wanted (0 none) */
static double pop_dp;

#ifdef COLOR_BOOT_TEST
static int test_overlay;   /* 1 revive, 2 completed, 3 settings, 4 credits, 5 overlay, 6 load, 7 grow,
                              8/9/10 the same in compact x2: for a screenshot */
#endif
#define DEATH_PAUSE 2.0   /* GameController.ProcessPlayerDeath: Invoke(ShowSaveDialog, 2 s) */

static int can_revive(void)
{
    return color_revives_left() > 0 && color_game()->p.coins >= COLOR_REVIVE_COST;
}

/* the time bar drains over reviveTimeout from ActivateTimer (HUD_RV_OPEN after the popup opened) */
static float revive_left(void)
{
    double left = 1.0 - (dead_time - DEATH_PAUSE - HUD_RV_OPEN) / COLOR_REVIVE_TIMEOUT;
    return left < 0 ? 0.0f : left > 1 ? 1.0f : (float)left;
}

static float overlay_alpha(void)
{
    if (fade_dir > 0) return fade_t / HUD_FADE_IN < 1 ? (float)(fade_t / HUD_FADE_IN) : 1.0f;
    if (fade_dir < 0) return fade_t < HUD_FADE_WAIT ? 1.0f : 1.0f - (float)((fade_t - HUD_FADE_WAIT) / HUD_FADE_OUT);
    return 0;
}

static void draw(void)
{
    const tm_game *g = color_game();
    HudState h;
    hud_set_popup_scale(color_save.popup_scale);
    gfx_begin_frame();
    if (ui_clock < HUD_SPLASH_END) {
        gfx_sprite_texture(0);
        hud_draw_splash(ui_clock);
        dr_flush();
        gfx_submit();
        ui_invalidate_texture();
        return;
    }
    gfx_sprite_texture(0);
    arcade_view_set_story(1, stage_time, color_entry_x(), color_entry_y(), 0);
    arcade_view_set_paint(color_paint_map(), color_paint_rgb());
    {
        double ms = color_view(VIEW_TOP, VIEW_BOTTOM);
        color_game()->view_half = color_view_half();
        arcade_view_set_map_size(ms);
        arcade_view_draw_zoom(g, NULL, ms);
    }
    h.clock = ui_clock;
    h.level = color_level();
    h.lit = color_stage() + (color_won() ? 1 : 0);   /* set_index on CompleteLevel */
    h.lit_t = color_won() ? won_time : -1;
    h.rgb = color_paint_rgb();
    h.logo_t = logo_t;
    h.start_t = start_t;
    h.won_t = color_won() ? won_time : -1;
    h.congrats = congrats;
    hud_draw(&h);
    if (color_dead() && dead_time >= DEATH_PAUSE)
        hud_draw_revive(dead_time - DEATH_PAUSE, rv_end, rv_end_t, revive_left(), g->p.coins, COLOR_REVIVE_COST, can_revive(), nav_pressed());
    {
        HudSettings hs = {color_save.music, color_save.sound, color_save.fps60, color_save.level_scale};
        if (pop) hud_draw_popup(pop, (float)pop_dp, nav_pressed(), &hs);
        /* the TotM port draws the pointer over any popup until a press hides it */
        nav_draw_cursor(pop || (color_dead() && dead_time >= DEATH_PAUSE && !rv_end));
#ifdef COLOR_BOOT_TEST
        if (test_overlay == 3 || test_overlay == 9) hud_draw_popup(HUD_POP_SETTINGS, 1, HUD_SET_FPS, &hs), hud_draw_cursor(0, 0, HUD_SET_MUSIC);
        if (test_overlay == 4) hud_draw_popup(HUD_POP_CREDITS, 1, -1, &hs);
        if (test_overlay == 6 || test_overlay == 10) hud_draw_popup(HUD_POP_LOAD, 1, HUD_HIT_OK, &hs), hud_draw_cursor(300, 120, -1);
        if (test_overlay == 7) hud_draw_popup(HUD_POP_SETTINGS, 0.8f, HUD_SET_LOAD, &hs);
#endif
    }
#ifdef COLOR_BOOT_TEST
    if (test_overlay == 1 || test_overlay == 8)
        hud_draw_revive(0.5, 0, 0, 0.7f, g->p.coins, COLOR_REVIVE_COST, 1, -1),
                        hud_draw_cursor(0, 0, HUD_HIT_REVIVE);
    if (test_overlay == 2) {
        h.won_t = 1.6; h.lit = 3; h.lit_t = 0.1;
        hud_draw(&h);
    }
#endif
    hud_draw_overlay(overlay_alpha(), ui_clock);
#ifdef COLOR_BOOT_TEST
    if (test_overlay == 5) hud_draw_overlay(0.5f, ui_clock);
#endif
    dr_flush();
    gfx_submit();
    ui_invalidate_texture();
}

static void start_stage(void)
{
    color_play("Fade_zoom");   /* GameStateController.PlayFadeSound (RunNewLevel) */
    stage_time = won_time = dead_time = 0;
    rv_end = 0;
#ifdef COLOR_BOOT_TEST
    color_begin(color_save.level, color_save.stage, color_save.coins, 1);   /* fixed, so frame dumps compare byte for byte */
#else
    color_begin(color_save.level, color_save.stage, color_save.coins, (uint32_t)sceKernelGetSystemTimeLow());
#endif
    fade_dir = -1; fade_t = 0;   /* RunNewLevel: the overlay waits 0.1 s, then fades out over 0.6 s */
}

/* ProcessNewLevel(WithInter): the overlay fades in over 0.4 s, then the stage is built */
static void fade_to(void (*then)(void))
{
    fade_dir = 1; fade_t = 0; fade_then = then;
}

static void next_stage(void)
{
    color_save.coins = color_game()->p.coins;
    if (++color_save.stage == 3) color_save.stage = 0, color_save.level = (color_save.level + 1) % color_level_count();
    color_save_write();
    start_stage();
}

/* a give-up: the level again from its first stage (the wallet kept) */
static void retry_level(void)
{
    color_save.coins = color_game()->p.coins;
    color_save.stage = 0;
    color_save_write();
    start_stage();
}

/* ---- the port's popups (see pop above) */
static void pop_open(int which)
{
    pop_want = which;
    if (!pop) pop = which, pop_dp = 0;
}

static void pop_step(double dt)
{
    int i, n = (int)ceil(dt * 60 - 1e-6);
    for (i = 0; i < (n < 1 ? 1 : n) && pop; ++i) {
        if (pop == pop_want) pop_dp += ((pop_dp > 0.499 ? 1 : 0.5) - pop_dp) / 4;
        else if (pop_dp >= 0.501) pop_dp += (0.5 - pop_dp) / 4;
        else if (pop_want) pop = pop_want, pop_dp = 0.5;   /* t_wait_popup: the next one */
        else if ((pop_dp += (0 - pop_dp) / 4) < 0.001) pop = 0, pop_dp = 0;
    }
}

/* LoadGameProgress -> "GameProgress : Load": the saved stage again, the toggles kept */
static void load_stage(void)
{
    color_save_read(0);
    start_stage();
}

/* ResetGame: back to the first stage with no coins */
static void reset_stage(void)
{
    color_save.level = color_save.stage = 0;
    color_save.coins = 0;
    color_save_write();
    start_stage();
}

/* the Settings map button cycles x1 -> x2 -> x3 -> Auto -> x1 */
static int next_map_scale(int scale)
{
    switch (scale) {
    case COLOR_SCALE_X1: return COLOR_SCALE_X2;
    case COLOR_SCALE_X2: return COLOR_SCALE_X3;
    case COLOR_SCALE_X3: return COLOR_SCALE_AUTO;
    default: return COLOR_SCALE_X1;
    }
}

/* a click on the shown popup's button, O / START its close button */
static void pop_input(int click, unsigned down)
{
    if (pop != pop_want || pop_dp < 0.75) return;   /* clickable_popup: only an open one */
    if ((down & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) || click == HUD_HIT_CLOSE) {
        color_play("Button");
        pop_want = 0;   /* ClosePopUp */
        return;
    }
    if (click < 0) return;
    color_play("Button");
    switch (click) {
    case HUD_SET_LOAD: pop_open(HUD_POP_LOAD); break;
    case HUD_SET_SAVE:
        color_save.coins = color_game()->p.coins;
        color_save_write();
        pop_open(HUD_POP_SAVED);
        break;
    case HUD_SET_RESET: pop_want = 0; fade_to(reset_stage); break;
    case HUD_SET_MUSIC: music_set((color_save.music = !color_save.music) ? (logo_t < 2.0 ? 3 : 2) : 0); color_save_write(); break;
    case HUD_SET_SOUND: audio_enable(color_save.sound = !color_save.sound); color_save_write(); break;
    case HUD_SET_FPS: gfx_set_interval((color_save.fps60 = !color_save.fps60) ? 1 : 2); color_save_write(); break;
    case HUD_SET_MAP:
        color_save.level_scale = next_map_scale(color_save.level_scale);
        color_set_scale(color_save.level_scale);
        color_save_write();
        break;
    case HUD_SET_POPUP:
        color_save.popup_scale = color_save.popup_scale == 1 ? 2 : 1;
        hud_set_popup_scale(color_save.popup_scale);
        color_save_write();
        break;
    case HUD_SET_CREDITS: pop_open(HUD_POP_CREDITS); break;
    case HUD_SET_LANG:
        lang_set((lang_current() + 1) % lang_count());
        color_save_write();
        break;
    case HUD_HIT_CANCEL: pop_want = 0; break;
    case HUD_HIT_OK: pop_want = 0; fade_to(load_stage); break;
    }
}

#ifdef COLOR_BOOT_TEST
static void boot_log(const char *s) { sceIoDevctl("emulator:", 2, (void *)s, strlen(s), 0, 0); }
#endif

int main(int argc, char *argv[])
{
    DataBlob levels, palettes, masks, respak, sfx, font, ui, tables;
    SceCtrlData pad;
    unsigned old = 0;
    int dir = -1;
    u64 last;
#ifdef COLOR_BOOT_TEST
    int frames = 0, ok = 1;
    char msg[128];
#endif
    const char *failed;
    system_start(0);   /* the progress is saved on every change */
    /* the screen is ours from here: until gfx_init the display still scans out
     * whatever framebuffer the previous program left set up */
    gfx_init();
    data_load(argc > 0 ? argv[0] : 0, "COLOR.DAT");
    levels = data_get("levels"); palettes = data_get("palettes"); masks = data_get("masks");
    respak = data_get("res.pak"); sfx = data_get("sfx"); font = data_get("font"); ui = data_get("ui");
    tables = data_get("tables");   /* the splash logos (res_images) */
    failed = !levels.ptr || !palettes.ptr || !masks.ptr || !respak.ptr || !sfx.ptr || !font.ptr || !ui.ptr || !tables.ptr ? "data"
           : !color_load(levels.ptr, levels.size, palettes.ptr, palettes.size, masks.ptr, masks.size) ? "levels/palettes/masks"
           : !res_open(respak.ptr, respak.size) ? "res.pak"
           : !res_open_tables(tables.ptr, tables.size) ? "tables"
           : !sfx_open(sfx.ptr, sfx.size) ? "sfx"
           : !hud_load(font.ptr, font.size, ui.ptr, ui.size) ? "font/ui" : 0;
    if (failed) {
#ifdef COLOR_BOOT_TEST
        snprintf(msg, sizeof msg, "COLOR_BOOT_FAIL\nfailed: %s\n", failed);
        boot_log(msg);
        sceKernelExitGame();
#endif
        pspDebugScreenInit();
        pspDebugScreenPrintf("\n  Tomb of the Mask: Color: the game data is missing or damaged (%s).\n\n"
                             "  Build the EBOOT with the builder from your own copy of the\n"
                             "  game (see README.md).\n\n  Press HOME to quit.\n", failed);
        sceKernelSleepThread();
        return 1;
    }
    mask_reset();
    tm_sound_hook = color_sound_hook;
#ifdef COLOR_BOOT_TEST
    color_save_remove();
#endif
    if (!color_save_read(1)) lang_set(color_system_lang());   /* the first run: the PSP's language */
    color_set_scale(color_save.level_scale);             /* the first run: x2 */
    hud_set_popup_scale(color_save.popup_scale);         /* the first run: original x1 popups */
#ifdef COLOR_TEST_LANG
    lang_set(lang_find(COLOR_TEST_LANG));   /* the boot test in another language (make test-color-lang) */
#endif
    sceKernelDcacheWritebackAll();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    gfx_set_interval(color_save.fps60 ? 1 : 2);
    hud_init();
    audio_init();
    music_init();
    audio_enable(color_save.sound);
    start_stage();
    fade_dir = 0;   /* the splash covers the first stage; the overlay starts with the game logo */
    sceRtcGetCurrentTick(&last);

    for (;;) {
        unsigned held, down;
        double dt;
        u64 now;
        sceCtrlPeekBufferPositive(&pad, 1);
        held = pad.Buttons;
#ifdef COLOR_BOOT_TEST
        /* a scripted walk: right, up, left, down, over and over (it paints what it passes) */
        {
            static const unsigned keys[4] = {PSP_CTRL_RIGHT, PSP_CTRL_UP, PSP_CTRL_LEFT, PSP_CTRL_DOWN};
            held = frames >= 240 && frames % 30 < 3 ? keys[(frames / 30) % 4] : 0;
        }
#endif
        down = held & ~old;
        old = held;
        if (down & PSP_CTRL_LEFT) dir = 0;
        else if (down & PSP_CTRL_RIGHT) dir = 1;
        else if (down & PSP_CTRL_UP) dir = 2;
        else if (down & PSP_CTRL_DOWN) dir = 3;
        else dir = -1;

        sceRtcGetCurrentTick(&now);
        dt = (double)(now - last) / sceRtcGetTickResolution();
        last = now;
#ifdef COLOR_BOOT_TEST
        dt = 1.0 / 60;                 /* the scripted run counts frames, not time */
#endif
        if (dt > 0.1) dt = 0.1;
        ui_clock += dt;
        if (ui_clock < HUD_SPLASH_END) {
            /* SplashScreen: nothing to press while it shows */
            draw();
#ifdef COLOR_BOOT_TEST
            if (frames == 30) gfx_shot("color_shot_splash");
            if (frames == 140) gfx_shot("color_shot_preloader");
            ++frames;
#endif
            continue;
        }
        if (logo_t < 0) {
            /* ProcessFirsRun: the logo with its jingle (gameLogoAudio Logo), the game's music
             * (bgMusic Story_music) after it; RunNewLevel's overlay fades out of the stage */
            logo_t = 0;
            fade_dir = -1; fade_t = 0;
            if (color_save.music) music_set(3);   /* music_logo.ogg, 2 s */
        } else {
            double was = logo_t;
            logo_t += dt;
            if (was < 13 / 20.0 && logo_t >= 13 / 20.0) color_play("PopUp");   /* GameLogoController.popupSound */
            if (was < 2.0 && logo_t >= 2.0 && color_save.music) music_set(2);   /* music_game.ogg */
        }
        if (start_t >= 0) start_t += dt;
        stage_time += dt;
        if (fade_dir) fade_t += dt;
        if (fade_dir > 0 && fade_t >= HUD_FADE_IN) {
            void (*then)(void) = fade_then;
            fade_then = 0;
            if (then) then();
        } else if (fade_dir < 0 && fade_t >= HUD_FADE_WAIT + HUD_FADE_OUT)
            fade_dir = 0;

        pop_step(dt);
        if (fade_dir > 0) {
            /* the screen is going dark: nothing moves or answers */
        } else if (pop) {
            /* a popup holds the stage (ASSUMPTION: as the settings popup did) */
            pop_input(nav_input(&pad, down, held, dt), down);
        } else if ((down & PSP_CTRL_START) && !color_dead() && !color_won()) {
            color_play("Button");   /* btnSettings */
            pop_open(HUD_POP_SETTINGS);
            nav_reset();
        } else if (color_dead()) {
            /* the revive popup (PopupReviveController): the coin button revives; btnClose, O or the
             * time running out gives up; the man's animation plays, then the popup is destroyed
             * (ClosePopup, no sound) and the revive or the level again follows. The buttons take
             * the pad's pointer (nav_input) */
            double was = dead_time, rt;
            dead_time += dt;
            rt = dead_time - DEATH_PAUSE;
            color_step(dt, -1);   /* the death animation runs on */
            if (rv_end) {
                rv_end_t += dt;
                if (rv_end_t >= (rv_end == 1 ? HUD_RV_HAPPY : HUD_RV_SAD)) {
                    if (rv_end == 1) {
                        color_play("Revive");   /* PlayerController.Resurrect: reviveAudio */
                        color_revive();
                        dead_time = 0; rv_end = 0;
                    } else if (!fade_dir) {
                        fade_to(retry_level);
                    }
                }
            } else if (rt < 0) {
            } else if (was < DEATH_PAUSE) {
                color_play("PopUp");   /* Initialize: popupAudio as the popup opens */
                nav_reset();
            } else if (rt >= HUD_RV_OPEN) {
                int click = nav_input(&pad, down, held, dt);
                if (click == HUD_HIT_REVIVE && can_revive()) {
                    color_play("Rescue_yes");
                    rv_end = 1; rv_end_t = 0;
                } else if (click == HUD_HIT_CLOSE || (down & PSP_CTRL_CIRCLE) || revive_left() <= 0) {
                    color_play("Rescue_no");
                    rv_end = 2; rv_end_t = 0;
                }
            }
        } else if (color_won()) {
            /* every stage (CheckIfLevelCompleted -> CompleteLevel + AnimateLevelComplete, no stage
             * test): the completed block, the stars, the mask rows, then TAP TO NEXT (X) */
            double was = won_time;
            if (was == 0) {
                color_play("Roulette_win");   /* PlayerController.exitAudio */
#ifdef COLOR_BOOT_TEST
                congrats = 0;
#else
                congrats = hud_congrats_count() > 0 ? (int)(sceKernelGetSystemTimeLow() % (unsigned)hud_congrats_count()) : 0;
#endif
            }
            won_time += dt;
            color_step(dt, -1);
#ifdef COLOR_BOOT_TEST
            if (was < 0.4 && won_time >= 0.4) gfx_shot("color_shot_won");
#endif
            /* LevelCompletedBlockController.popupSound after its 0.2 s delay */
            if (was < 0.2 && won_time >= 0.2) color_play("PopUp");
            if (won_time >= HUD_TAP_AT && (down & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE))) {
                color_play("Button");   /* btnTapToNext */
                fade_to(next_stage);
            }
        } else {
            /* ActivateStage: the first move hides the game logo */
            if (dir >= 0 && logo_t >= 0 && start_t < 0) start_t = 0;
            color_step(dt, dir);
        }
#ifdef COLOR_BOOT_TEST
        /* revive, the completed block, settings, credits, the overlay, load and the
         * growing box are part of the boot walk */
        if (frames == 562 || frames == 602 || frames == 652) color_save.popup_scale = 2;
        test_overlay = frames == 560 ? 1 : frames == 562 ? 8 : frames == 580 ? 2 : frames == 600 ? 3
                     : frames == 602 ? 9 : frames == 620 ? 4 : frames == 640 ? 5 : frames == 650 ? 6
                     : frames == 652 ? 10 : frames == 660 ? 7 : 0;
#endif
        draw();
#ifdef COLOR_BOOT_TEST
        if (frames == 230) gfx_shot("color_shot_logo");
        if (frames == 300) gfx_shot("color_shot_start");
        if (frames == 480) gfx_shot("color_shot_walk");
        if (frames == 560) {
            /* the release x1 revive hits (70 x 22 coin button, 31 x 31 close zone) fit the screen */
            const HudHit *hh;
            int nh = hud_hits(&hh), i, close = 0, revive = 0;
            if (nh <= 0) ok = 0;
            for (i = 0; i < nh; ++i) {
                if (hh[i].x - hh[i].w / 2 < 0 || hh[i].x + hh[i].w / 2 > 480 ||
                    hh[i].y - hh[i].h / 2 < 0 || hh[i].y + hh[i].h / 2 > 272) ok = 0;
                if (hh[i].id == HUD_HIT_REVIVE) {
                    revive = 1;
                    if (fabsf(hh[i].w - 70) > 0.5f || fabsf(hh[i].h - 22) > 0.5f) ok = 0;
                }
                if (hh[i].id == HUD_HIT_CLOSE) {
                    close = 1;
                    if (fabsf(hh[i].w - 31) > 0.5f || fabsf(hh[i].h - 31) > 0.5f) ok = 0;
                }
            }
            if (!close || !revive) ok = 0;
            gfx_shot("color_shot_revive");
        }
        if (frames == 580) gfx_shot("color_shot_completed");
        if (frames == 600) gfx_shot("color_shot_settings");
#ifdef COLOR_BOOT_TEST
        /* release x1 popup hit zones (a 20 x 20 close zone, 54-wide load
         * buttons) stay on screen */
        if (frames == 600 || frames == 650) {
            const HudHit *hh;
            int nh = hud_hits(&hh), i, close = 0, cancel = 0, loadb = 0, popupbtn = 0;
            if (nh <= 0) ok = 0;
            for (i = 0; i < nh; ++i) {
                if (hh[i].x - hh[i].w / 2 < 0 || hh[i].x + hh[i].w / 2 > 480 ||
                    hh[i].y - hh[i].h / 2 < 0 || hh[i].y + hh[i].h / 2 > 272) ok = 0;
                if (frames == 600 && hh[i].id == HUD_SET_POPUP) popupbtn = 1;
                if (frames == 600 && hh[i].id == HUD_HIT_CLOSE) {
                    close = 1;
                    if (fabsf(hh[i].w - 20) > 0.01f || fabsf(hh[i].h - 20) > 0.01f) ok = 0;
                }
                if (frames == 650 && hh[i].id == HUD_HIT_CANCEL) {
                    cancel = 1;
                    if (fabsf(hh[i].w - 54) > 0.01f) ok = 0;
                }
                if (frames == 650 && hh[i].id == HUD_HIT_OK) {
                    loadb = 1;
                    if (fabsf(hh[i].w - 54) > 0.01f) ok = 0;
                }
            }
            if (frames == 600 && (!close || !popupbtn)) ok = 0;
            if (frames == 650 && (!cancel || !loadb)) ok = 0;
        }
        /* compact x2 overlays: 2x hit sizes (settings/load 40 close, 108 buttons;
         * revive 140 x 44 coin button, 60 x 60 close) stay on screen */
        if (frames == 562 || frames == 602 || frames == 652) {
            const HudHit *hh;
            int nh = hud_hits(&hh), i, close = 0, revive = 0, cancel = 0, loadb = 0, popupbtn = 0;
            if (nh <= 0) ok = 0;
            for (i = 0; i < nh; ++i) {
                if (hh[i].x - hh[i].w / 2 < 0 || hh[i].x + hh[i].w / 2 > 480 ||
                    hh[i].y - hh[i].h / 2 < 0 || hh[i].y + hh[i].h / 2 > 272) ok = 0;
                if (frames == 562 && hh[i].id == HUD_HIT_REVIVE) {
                    revive = 1;
                    if (fabsf(hh[i].w - 140) > 0.01f || fabsf(hh[i].h - 44) > 0.01f) ok = 0;
                }
                if (frames == 562 && hh[i].id == HUD_HIT_CLOSE) {
                    close = 1;
                    if (fabsf(hh[i].w - 60) > 0.01f || fabsf(hh[i].h - 60) > 0.01f) ok = 0;
                }
                if (frames == 602 && hh[i].id == HUD_SET_POPUP) popupbtn = 1;
                if ((frames == 602 || frames == 652) && hh[i].id == HUD_HIT_CLOSE) {
                    close = 1;
                    if (fabsf(hh[i].w - 40) > 0.01f || fabsf(hh[i].h - 40) > 0.01f) ok = 0;
                }
                if (frames == 652 && hh[i].id == HUD_HIT_CANCEL) {
                    cancel = 1;
                    if (fabsf(hh[i].w - 108) > 0.01f) ok = 0;
                }
                if (frames == 652 && hh[i].id == HUD_HIT_OK) {
                    loadb = 1;
                    if (fabsf(hh[i].w - 108) > 0.01f) ok = 0;
                }
            }
            if (frames == 562 && (!close || !revive)) ok = 0;
            if (frames == 602 && (!close || !popupbtn)) ok = 0;
            if (frames == 652 && (!close || !cancel || !loadb)) ok = 0;
            if (frames == 562) gfx_shot("color_shot_revive2x");
            if (frames == 602) gfx_shot("color_shot_settings2x");
            if (frames == 652) gfx_shot("color_shot_load2x");
            color_save.popup_scale = 1;
        }
#endif
        if (frames == 620) gfx_shot("color_shot_credits");
        if (frames == 640) gfx_shot("color_shot_overlay");
        if (frames == 650) gfx_shot("color_shot_load");
        if (frames == 660) gfx_shot("color_shot_popup_grow");
        if (frames == 675) {
            /* the scale tokens round-trip through PROGRESS.TXT (map default x2, popup default x1) */
            ColorSave saved = color_save;
            int bad = hud_popup_scale() != 1 || color_save.popup_scale != 1
                      || color_save.level_scale != COLOR_SCALE_X2 || color_get_scale() != COLOR_SCALE_X2;
            color_save.level_scale = COLOR_SCALE_AUTO;
            color_save.popup_scale = 2;
            color_save_write();
            color_save.level_scale = COLOR_SCALE_X2;
            color_save.popup_scale = 1;
            bad |= !color_save_read(1) || color_save.level_scale != 0 || color_get_scale() != 0
                   || color_save.popup_scale != 2 || hud_popup_scale() != 2;
            color_save.level_scale = COLOR_SCALE_X1;
            color_save.popup_scale = 1;
            color_save_write();
            color_save.level_scale = COLOR_SCALE_X2;
            color_save.popup_scale = 2;
            bad |= !color_save_read(1) || color_save.level_scale != 1 || color_get_scale() != 1
                   || color_save.popup_scale != 1 || hud_popup_scale() != 1;
            color_save.level_scale = COLOR_SCALE_X3;
            color_save.popup_scale = 2;
            color_save_write();
            color_save.level_scale = COLOR_SCALE_X2;
            color_save.popup_scale = 1;
            bad |= !color_save_read(1) || color_save.level_scale != 3 || color_get_scale() != 3
                   || color_save.popup_scale != 2 || hud_popup_scale() != 2;
            snprintf(msg, sizeof msg, "COLOR_SCALE level=%d popup=%d\n", color_save.level_scale,
                     color_save.popup_scale);
            boot_log(msg);
            if (bad) ok = 0;
            color_save = saved;
            color_set_scale(saved.level_scale);
            hud_set_popup_scale(saved.popup_scale);
            color_save_write();
        }
        if (++frames == 680) {
            const tm_game *g = color_game();
            snprintf(msg, sizeof msg, "COLOR_STAGE %d.%d %dx%d painted %d/%d\n", color_level() + 1, color_stage() + 1,
                     g->w, g->h, color_painted(), color_paintable());
            boot_log(msg);
            snprintf(msg, sizeof msg, "COLOR_LANG %s\n", lang_code(lang_current()));
            boot_log(msg);
            if (color_paintable() <= 0 || color_painted() <= 0) ok = 0;
            boot_log(ok ? "COLOR_BOOT_PASS\n" : "COLOR_BOOT_FAIL\n");
            sceKernelExitGame();
        }
#endif
    }
    return 0;
}
