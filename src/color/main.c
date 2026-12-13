/* Tomb of the Mask: Color for the PSP -- the platform loop: data, input, the stage view, sounds, the save.
 * The rules are src/color/game.c on top of the TotM engine (src/arcade/); the renderer is src/arcade_view.c.
 * The game data (COLOR.DAT / DATA.PSAR) comes from the user's own package via the builder (color.py).
 * The splash, the game logo, then one stage after another through the screen overlay; death -> X revive
 * (50 coins) / O retry; START: the settings screen (music, sound). */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <psprtc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "audio.h"
#include "res.h"
#include "ui.h"
#include "mask.h"
#include "arcade_view.h"
#include "draw.h"
#include "data.h"
#include "sfx.h"
#include "color/game.h"
#include "color/hud.h"

PSP_MODULE_INFO("TombOfTheMaskColor", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

#define SAVE_GAME "TOMBOFTHEMASKCOLOR"   /* data_save_path: ms0 or ef0 */
static char save_file[96];
#ifdef COLOR_BOOT_TEST
#define SAVE_FILE data_save_path(save_file, sizeof save_file, SAVE_GAME, "PROGRESS_TEST.TXT")
#else
#define SAVE_FILE data_save_path(save_file, sizeof save_file, SAVE_GAME, "PROGRESS.TXT")
#endif

/* the whole stage drawn under the HUD */
#define VIEW_TOP HUD_BOTTOM
#define VIEW_BOTTOM 268

static int save_level, save_stage;
static uint32_t save_coins;
static int save_music = 1, save_sound = 1;   /* PopupSettingsController's music / sound toggles */
static int save_fps60 = 1;                   /* the port's 60 / 30 fps mode (60 by default, as in TotM) */

static void save_write(void)
{
    char b[128];
    int n = snprintf(b, sizeof b, "level %d\nstage %d\ncoins %u\nmusic %d\nsound %d\nfps60 %d\n", save_level,
                     save_stage, (unsigned)save_coins, save_music, save_sound, save_fps60);
    SceUID fd;
    data_save_mkdir(SAVE_GAME);
    fd = sceIoOpen(SAVE_FILE, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, b, n);
    sceIoClose(fd);
}

/* the progress (and with `settings` the music / sound / fps toggles) from SAVE_FILE; 0 if none */
static int save_read(int settings)
{
    char b[128];
    int n, l = 0, s = 0, m = 1, f = 1, h = 1;
    unsigned c = 0;
    SceUID fd = sceIoOpen(SAVE_FILE, PSP_O_RDONLY, 0);
    if (fd < 0) return 0;
    n = sceIoRead(fd, b, sizeof b - 1);
    sceIoClose(fd);
    if (n <= 0) return 0;
    b[n] = 0;
    /* music / sound / fps60 are absent in older saves: on */
    if (sscanf(b, "level %d stage %d coins %u music %d sound %d fps60 %d", &l, &s, &c, &m, &f, &h) >= 3 && l >= 0
        && l < color_level_count() && s >= 0 && s < 3) {
        save_level = l, save_stage = s, save_coins = c;
        if (settings) save_music = m != 0, save_sound = f != 0, save_fps60 = h != 0;
        return 1;
    }
    return 0;
}

/* ---- sounds: the TotM rules' moments (tm_sound_hook) -> the package's clips. Player clips are
 * PlayerController's fields (landAudio Landing, deathAudio Death, portalAudio Portal, tramplinAudio
 * Tramplin, coinAudio Coin, reviveAudio Revive, exitAudio Roulette_win), the traps GameController's
 * (shotCannonAudio, shotFishesAudio, shotFishesOutAudio); the rest go by the clip names. Screens:
 * GameStateController soundScreenFade Fade_zoom / soundBtnDown Button, LevelCompletedBlockController
 * popupSound PopUp, PopupReviveController popupAudio PopUp / saveAudio Rescue_yes / exitAudio Rescue_no. */
static const SfxClip *clip(const char *name)
{
    int i;
    for (i = 0; name && i < sfx_count; ++i)
        if (!strcmp(sfx_clips[i].name, name)) return &sfx_clips[i];
    return 0;
}

static void play(const char *name)
{
    const SfxClip *c = clip(name);
    if (c) audio_play_pcm(c->pcm, c->samples, 1);
}

/* a clip at a volume 0..1 (audio_play_pcm's 22050 Hz step and gain 96 at 1) */
static void play_vol(const char *name, double vol)
{
    const SfxClip *c = clip(name);
    if (c && vol > 0) audio_play_pcm_ex(c->pcm, c->samples, 0x8000, (unsigned)(96 * vol + 0.5));
}

/* a clip at a pitch (1 = as is): the 22050 Hz step scaled */
static void play_pitch(const char *name, double pitch)
{
    const SfxClip *c = clip(name);
    if (c) audio_play_pcm_ex(c->pcm, c->samples, (unsigned)(0x8000 * pitch + 0.5), 96);
}

/* PlayerController's coin pitch run, as the TotM port's pickup_pitch (src/app.c): each coin adds
 * 0.02 to the pitch before playing and restarts a 0.1 s timer; when it runs out the pitch goes
 * back to 1, so a quick chain of coins rises into one long sound */
static double coin_pitch(const tm_game *g)
{
    static float pitch = 1;
    static uint32_t last;
    if (g->tick < last || g->tick - last >= 6) pitch = 1;   /* 0.1 s = 6 steps; a new run */
    pitch += 0.02f;
    last = g->tick;
    return pitch;
}

static void on_sound(const tm_game *g, int snd, int32_t x, int32_t y)
{
    static const char *const names[TS_PW_NONE + 1] = {
        [TS_STOP] = "Landing", [TS_COIN] = "Coin", [TS_TELEPORT] = "Portal", [TS_TRAMP] = "Tramplin",
        [TS_DIE] = "Death", [TS_DOOR] = "Portal", [TS_BAT] = "Bat", [TS_ARROW] = "Cannon",
        [TS_TRAP_ON] = "Spikesinwalls_attack", [TS_TRAP_OFF] = "Spikesinwalls_off", [TS_MONKEY_SHOW] = "Monkey_in",
        [TS_MONKEY_HIDE] = "Monkey_out", [TS_MONKEY_BALL] = "Monkey_stone_drop", [TS_FISH_ATTACK] = "Hedgehogfish_attack",
        [TS_FISH_OFF] = "Hedgehogfish_off", [TS_SNAKE_APPEAR] = "Snake_prestart", [TS_SNAKE_RUN] = "Snake_start",
        [TS_TIMER_ON] = "Locked_cube_open", [TS_TIMER_OFF] = "Locked_cube",
    };
    (void)x; (void)y;
    if (snd == TS_MOVE) { play(mask_clip(mask_worn())); return; }
    /* GameController.UpdateTimers shoots every stage's fishes; Hedgehogfish_attack / _off play at
     * the volume the ones near the player set (fish_vol: 1 - d^2 / 2.25 within 1.5 units), so a
     * stage without fishes, or with them far off, stays silent (as the TotM port's app_tm_sound) */
    if (snd == TS_FISH_ATTACK || snd == TS_FISH_OFF) { play_vol(names[snd], g->fish_vol / 255.0); return; }
    if (snd == TS_COIN) { play_pitch(names[snd], coin_pitch(g)); return; }
    if (snd > 0 && snd <= TS_PW_NONE) play(names[snd]);
}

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
/* the port's popups as the TotM port runs them (src/app.c ChangeDisplayProgress, t_wait_popup):
 * pop_dp eases to 0.5 (the mask) and then to 1 (the box) while pop is wanted, back to 0.5
 * and 0 when not; a popup asked for while another shows takes its place at 0.5 */
static int pop, pop_want;   /* HUD_POP_* shown and wanted (0 none) */
/* the pad's pointer over the popups (nav_input below): screen pixels; hidden after a press;
 * the focused (D-pad) and pressed (X held) HUD_HIT_*, -1 none */
static float cur_x = 240, cur_y = 136;
static int cur_hidden = 1, cur_focus = -1, cur_pressed = -1;
static int nav_pressed(void);
static double pop_dp;

#ifdef COLOR_BOOT_TEST
static int test_overlay;   /* 1 revive, 2 the completed block, 3 settings, 4 credits, 5 the overlay: for a screenshot */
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
        color_game()->view_half = arcade_view_half(ms);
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
        HudSettings hs = {save_music, save_sound, save_fps60};
        if (pop) hud_draw_popup(pop, (float)pop_dp, nav_pressed(), &hs);
        /* the TotM port draws the pointer over any popup until a press hides it */
        if (!cur_hidden && (pop || (color_dead() && dead_time >= DEATH_PAUSE && !rv_end)))
            hud_draw_cursor(cur_x, cur_y, cur_focus);
#ifdef COLOR_BOOT_TEST
        if (test_overlay == 3) hud_draw_popup(HUD_POP_SETTINGS, 1, HUD_SET_FPS, &hs), hud_draw_cursor(0, 0, HUD_SET_MUSIC);
        if (test_overlay == 4) hud_draw_popup(HUD_POP_CREDITS, 1, -1, &hs);
        if (test_overlay == 6) hud_draw_popup(HUD_POP_LOAD, 1, HUD_HIT_OK, &hs), hud_draw_cursor(300, 120, -1);
        if (test_overlay == 7) hud_draw_popup(HUD_POP_SETTINGS, 0.8f, HUD_SET_LOAD, &hs);
#endif
    }
#ifdef COLOR_BOOT_TEST
    if (test_overlay == 1) hud_draw_revive(0.5, 0, 0, 0.7f, g->p.coins, COLOR_REVIVE_COST, 1, -1),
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
    play("Fade_zoom");   /* GameStateController.PlayFadeSound (RunNewLevel) */
    stage_time = won_time = dead_time = 0;
    rv_end = 0;
#ifdef COLOR_BOOT_TEST
    color_begin(save_level, save_stage, save_coins, 1);   /* fixed, so frame dumps compare byte for byte */
#else
    color_begin(save_level, save_stage, save_coins, (uint32_t)sceKernelGetSystemTimeLow());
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
    save_coins = color_game()->p.coins;
    if (++save_stage == 3) save_stage = 0, save_level = (save_level + 1) % color_level_count();
    save_write();
    start_stage();
}

/* a give-up: the level again from its first stage (the wallet kept) */
static void retry_level(void)
{
    save_coins = color_game()->p.coins;
    save_stage = 0;
    save_write();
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
    save_read(0);
    start_stage();
}

/* ResetGame: back to the first stage with no coins */
static void reset_stage(void)
{
    save_level = save_stage = 0;
    save_coins = 0;
    save_write();
    start_stage();
}

/* ---- the pad's pointer over the popups, as the TotM port's (src/main.c: focus_move,
 * stick_cursor, press_hides_cursor, draw_cursor, and ui_input's click on release): the D-pad
 * jumps to the nearest button in its direction and frames it in cyan, the analog stick moves a
 * free cross, X presses what is under it (Button_tap while held) and acts on the release over
 * it; O / triangle hide the pointer until the D-pad or the stick moves it (X keeps it and its focus). A popup opens with it
 * hidden in the screen's centre. Screen pixels. */
static void nav_reset(void)
{
    cur_x = 240; cur_y = 136;
    cur_hidden = 1; cur_focus = -1; cur_pressed = -1;
}

static int hit_at(float x, float y)
{
    const HudHit *h;
    int n = hud_hits(&h), i;
    for (i = n - 1; i >= 0; --i)
        if (fabsf(x - h[i].x) <= h[i].w / 2 && fabsf(y - h[i].y) <= h[i].h / 2) return h[i].id;
    return -1;
}

/* focus_move: the nearest button ahead (dy > 0 down the screen) */
static void nav_focus(int dx, int dy)
{
    const HudHit *h;
    int n = hud_hits(&h), i, best = -1;
    float bd = 1e9f;
    for (i = 0; i < n; ++i) {
        float vx = h[i].x - cur_x, vy = h[i].y - cur_y, along = vx * dx + vy * dy, side;
        if (along < 3) continue;   /* TotM's 4 stage units */
        side = fabsf(vx * dy) + fabsf(vy * dx);
        if (along + side * 2.5f < bd) bd = along + side * 2.5f, best = i;
    }
    if (best < 0) return;
    cur_x = h[best].x; cur_y = h[best].y;
    cur_focus = h[best].id; cur_hidden = 0;
}

/* this frame's input over the shown buttons; the button clicked (X let go over it), else -1 */
static int nav_input(const SceCtrlData *pad, unsigned down, unsigned held, double dt)
{
    int ax = (int)pad->Lx - 128, ay = (int)pad->Ly - 128, id = -1;
    if (ax * ax + ay * ay > 40 * 40) {   /* stick_cursor: 300 stage units a second */
        cur_x += ax / 128.0f * 300 * (272.0f / 360) * (float)dt;
        cur_y += ay / 128.0f * 300 * (272.0f / 360) * (float)dt;
        cur_focus = -1; cur_hidden = 0;
    }
    cur_x = cur_x < 0 ? 0 : cur_x > 480 ? 480 : cur_x;
    cur_y = cur_y < 0 ? 0 : cur_y > 272 ? 272 : cur_y;
    if (down & PSP_CTRL_UP) nav_focus(0, -1);
    if (down & PSP_CTRL_DOWN) nav_focus(0, 1);
    if (down & PSP_CTRL_LEFT) nav_focus(-1, 0);
    if (down & PSP_CTRL_RIGHT) nav_focus(1, 0);
    if (down & PSP_CTRL_CROSS) cur_pressed = hit_at(cur_x, cur_y);
    else if (!(held & PSP_CTRL_CROSS)) {
        if (cur_pressed >= 0 && hit_at(cur_x, cur_y) == cur_pressed) id = cur_pressed;
        cur_pressed = -1;
    }
    /* X keeps the pointer and its cyan focus: a settings toggle can be pressed again in place */
    if (down & (PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE)) cur_hidden = 1, cur_focus = -1;
    return id;
}

/* the pressed button while X is held over it */
static int nav_pressed(void) { return cur_pressed >= 0 && hit_at(cur_x, cur_y) == cur_pressed ? cur_pressed : -1; }

/* a click on the shown popup's button, O / START its close button */
static void pop_input(int click, unsigned down)
{
    if (pop != pop_want || pop_dp < 0.75) return;   /* clickable_popup: only an open one */
    if ((down & (PSP_CTRL_CIRCLE | PSP_CTRL_START)) || click == HUD_HIT_CLOSE) {
        play("Button");
        pop_want = 0;   /* ClosePopUp */
        return;
    }
    if (click < 0) return;
    play("Button");
    switch (click) {
    case HUD_SET_LOAD: pop_open(HUD_POP_LOAD); break;
    case HUD_SET_SAVE:
        save_coins = color_game()->p.coins;
        save_write();
        pop_open(HUD_POP_SAVED);
        break;
    case HUD_SET_RESET: pop_want = 0; fade_to(reset_stage); break;
    case HUD_SET_MUSIC: music_set((save_music = !save_music) ? (logo_t < 2.0 ? 3 : 2) : 0); save_write(); break;
    case HUD_SET_SOUND: audio_enable(save_sound = !save_sound); save_write(); break;
    case HUD_SET_FPS: gfx_set_interval((save_fps60 = !save_fps60) ? 1 : 2); save_write(); break;
    case HUD_SET_CREDITS: pop_open(HUD_POP_CREDITS); break;
    case HUD_HIT_CANCEL: pop_want = 0; break;
    case HUD_HIT_OK: pop_want = 0; fade_to(load_stage); break;
    }
}

/* ---- HOME: back to the XMB */
static int exit_callback(int a, int b, void *c)
{
    (void)a; (void)b; (void)c;
    sceKernelExitGame();
    return 0;
}

/* ---- sleep: the progress is saved on every change, so only the clock is set
 * again on resume in case the firmware brought it back to default */
static int power_callback(int unknown, int flags, void *arg)
{
    (void)unknown; (void)arg;
    if (flags & PSP_POWER_CB_RESUME_COMPLETE) scePowerSetClockFrequency(333, 333, 166);
    return 0;
}

static int callback_thread(SceSize args, void *argp)
{
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit Callback", exit_callback, NULL));
    scePowerRegisterCallback(-1, sceKernelCreateCallback("Power Callback", power_callback, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

#ifdef COLOR_BOOT_TEST
#include <pspdisplay.h>
static void boot_log(const char *s) { sceIoDevctl("emulator:", 2, (void *)s, strlen(s), 0, 0); }
/* the shown frame to host0:/<name>.raw (tools/psp_raw_shot.py makes a PNG) */
static void shot(const char *name)
{
    void *top; int width, format, y;
    SceUID fd;
    char path[64];
    gfx_present();
    sceDisplayGetFrameBuf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE);
    if (!top) return;
    snprintf(path, sizeof path, "host0:/%s.raw", name);
    fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, &format, 4);
    for (y = 0; y < 272; ++y)
        sceIoWrite(fd, (char *)((uintptr_t)top | 0x40000000u) + (size_t)y * width * (format == 3 ? 4 : 2),
                   480 * (format == 3 ? 4 : 2));
    sceIoClose(fd);
}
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
    scePowerSetClockFrequency(333, 333, 166);
    {
        int th = sceKernelCreateThread("exit_cb", callback_thread, 0x11, 0xFA0, 0, 0);
        if (th >= 0) sceKernelStartThread(th, 0, 0);
    }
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
    tm_sound_hook = on_sound;
    save_read(1);
    sceKernelDcacheWritebackAll();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    gfx_init();
    gfx_set_interval(save_fps60 ? 1 : 2);
    hud_init();
    audio_init();
    music_init();
    audio_enable(save_sound);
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
            if (frames == 30) shot("color_shot_splash");
            if (frames == 140) shot("color_shot_preloader");
            ++frames;
#endif
            continue;
        }
        if (logo_t < 0) {
            /* ProcessFirsRun: the logo with its jingle (gameLogoAudio Logo), the game's music
             * (bgMusic Story_music) after it; RunNewLevel's overlay fades out of the stage */
            logo_t = 0;
            fade_dir = -1; fade_t = 0;
            if (save_music) music_set(3);   /* music_logo.ogg, 2 s */
        } else {
            double was = logo_t;
            logo_t += dt;
            if (was < 13 / 20.0 && logo_t >= 13 / 20.0) play("PopUp");   /* GameLogoController.popupSound */
            if (was < 2.0 && logo_t >= 2.0 && save_music) music_set(2);   /* music_game.ogg */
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
            play("Button");   /* btnSettings */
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
                        play("Revive");   /* PlayerController.Resurrect: reviveAudio */
                        color_revive();
                        dead_time = 0; rv_end = 0;
                    } else if (!fade_dir) {
                        fade_to(retry_level);
                    }
                }
            } else if (rt < 0) {
            } else if (was < DEATH_PAUSE) {
                play("PopUp");   /* Initialize: popupAudio as the popup opens */
                nav_reset();
            } else if (rt >= HUD_RV_OPEN) {
                int click = nav_input(&pad, down, held, dt);
                if (click == HUD_HIT_REVIVE && can_revive()) {
                    play("Rescue_yes");
                    rv_end = 1; rv_end_t = 0;
                } else if (click == HUD_HIT_CLOSE || (down & PSP_CTRL_CIRCLE) || revive_left() <= 0) {
                    play("Rescue_no");
                    rv_end = 2; rv_end_t = 0;
                }
            }
        } else if (color_won()) {
            /* every stage (CheckIfLevelCompleted -> CompleteLevel + AnimateLevelComplete, no stage
             * test): the completed block, the stars, the mask rows, then TAP TO NEXT (X) */
            double was = won_time;
            if (was == 0) {
                play("Roulette_win");   /* PlayerController.exitAudio */
#ifdef COLOR_BOOT_TEST
                congrats = 0;
#else
                congrats = hud_congrats_count() > 0 ? (int)(sceKernelGetSystemTimeLow() % (unsigned)hud_congrats_count()) : 0;
#endif
            }
            won_time += dt;
            color_step(dt, -1);
#ifdef COLOR_BOOT_TEST
            if (was < 0.4 && won_time >= 0.4) shot("color_shot_won");
#endif
            /* LevelCompletedBlockController.popupSound after its 0.2 s delay */
            if (was < 0.2 && won_time >= 0.2) play("PopUp");
            if (won_time >= HUD_TAP_AT && (down & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE))) {
                play("Button");   /* btnTapToNext */
                fade_to(next_stage);
            }
        } else {
            /* ActivateStage: the first move hides the game logo */
            if (dir >= 0 && logo_t >= 0 && start_t < 0) start_t = 0;
            color_step(dt, dir);
        }
#ifdef COLOR_BOOT_TEST
        test_overlay = frames == 560 ? 1 : frames == 580 ? 2 : frames == 600 ? 3 : frames == 620 ? 4 : frames == 640 ? 5 : frames == 650 ? 6 : frames == 660 ? 7 : 0;
#endif
        draw();
#ifdef COLOR_BOOT_TEST
        if (frames == 230) shot("color_shot_logo");
        if (frames == 300) shot("color_shot_start");
        if (frames == 480) shot("color_shot_walk");
        if (frames == 560) shot("color_shot_revive");
        if (frames == 580) shot("color_shot_completed");
        if (frames == 600) shot("color_shot_settings");
        if (frames == 620) shot("color_shot_credits");
        if (frames == 640) shot("color_shot_overlay");
        if (frames == 650) shot("color_shot_load");
        if (frames == 660) shot("color_shot_popup_grow");
        if (++frames == 680) {
            const tm_game *g = color_game();
            snprintf(msg, sizeof msg, "COLOR_STAGE %d.%d %dx%d painted %d/%d\n", color_level() + 1, color_stage() + 1,
                     g->w, g->h, color_painted(), color_paintable());
            boot_log(msg);
            if (color_paintable() <= 0 || color_painted() <= 0) ok = 0;
            boot_log(ok ? "COLOR_BOOT_PASS\n" : "COLOR_BOOT_FAIL\n");
            sceKernelExitGame();
        }
#endif
    }
    return 0;
}
