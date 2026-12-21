/* Tomb of the Mask for the PSP: the menus, story and everything else
 * rewritten in C from the reference project, the NumPlay arcade (GPL-3.0)
 * as the arcade, levels, art and sounds read at run time from the data the
 * builder (builder/) packs into the EBOOT (see README.md for the credits). */
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspiofilemgr.h>
#include <psprtc.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include "platform/gfx.h"
#include "common/pak.h"
#include "platform/audio.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/ui.h"
#include "host.h"
#include "app.h"
#include "arcade_mode.h"
#include "common/arcade_view.h"
#include "story.h"
#include "platform/data.h"
#include "platform/system.h"
#include "platform/sfx.h"
#ifdef TOTM_BOOT_TEST
#include <pspdisplay.h>
#include <time.h>
#include "arcade/inner.h"
#include "app_popup.h"
#include "app_roulette.h"
#include "app_save.h"
#endif

PSP_MODULE_INFO("TombOfTheMask", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
/* all free user memory but 1 MB for thread stacks: a fixed 12 MB stopped
 * fitting once the embedded data grew (sceKernelAllocPartitionMemory failed
 * in PPSSPP, crash at boot) */
PSP_HEAP_SIZE_KB(-1024);
#ifndef FORCE60
#define FORCE60 0   /* test builds: -DFORCE60=1 runs at 60 fps whatever the setting */
#endif


static Pak pak;
static int in_arcade;

#define SAVE_GAME "TOMBOFTHEMASK"   /* the save folder, on ms0 or ef0 */
#ifdef TOTM_BOOT_TEST
#define SAVE_NAME "PROGRESS_TEST.TXT"   /* the scripted run starts fresh */
#else
#define SAVE_NAME "PROGRESS.TXT"
#endif

/* ------------------------------------------------------------ host services */
static void host_music(int track) { music_set(track); }

static int host_load_level(int index)
{
    Grid grid = {0};
    int ok;
    if (index < 0 || (unsigned)index >= pak.hdr->n_levels) return 0;
    if (grid_load(&pak, index, &grid) != 0) return 0;
    ok = story_begin(grid.cells, grid.w, grid.h, pak.index[index].flag, index);
    grid_free(&grid);
    return ok;
}

/* Settings > Load: both saves, as at boot */
static void host_load_save(void) { arcade_mode_load(); app_load_progress(); }

static void host_arcade_icon(float x, float y, float size)
{
    const PakAnim *a;
    const PakRect *r;
    if (UI_MISSION_ARCADE >= pak.hdr->n_ui) return;
    a = &pak.ui[UI_MISSION_ARCADE];
    if (!a->count) return;
    r = &pak.rects[a->first];
    gfx_sprite_texture(0);
    gfx_sprites_begin();
    gfx_sprite(r->x, r->y, r->w, r->h, x - size / 2, y - size / 2, size, size * r->h / r->w,
               GFX_RGB(0, 0, 0));
    gfx_sprites_flush();
    ui_invalidate_texture();
}

static int host_save_write(const char *text, int len) { return data_save_write(SAVE_GAME, SAVE_NAME, text, len); }

static void host_draw_story(double map_size) { arcade_view_draw_zoom(story_game(), &pak, map_size); }

static void pak_ui_sprite(int obj, int ui, float x, float y, float size, float angle, uint32_t c)
{
    const PakAnim *a;
    const PakRect *r;
    if (obj >= 0) { if ((unsigned)obj >= pak.hdr->n_objs) return; a = &pak.objs[obj]; }
    else { if ((unsigned)ui >= pak.hdr->n_ui) return; a = &pak.ui[ui]; }
    if (!a->count) return;
    r = &pak.rects[a->first];
    gfx_sprite_texture(0);
    gfx_sprites_begin();
    if (angle == 0)
        gfx_sprite(r->x, r->y, r->w, r->h, x - size / 2, y - size * r->h / r->w / 2, size, size * r->h / r->w, c);
    else
        gfx_sprite_angle(r->x, r->y, r->w, r->h, x - size / 2, y - size / 2, size, size, x, y, angle, c);
    gfx_sprites_flush();
    ui_invalidate_texture();
}

static void host_wheel_art(float x, float y, float size, float angle)
{
    pak_ui_sprite(OBJ_WHEEL, 0, x, y, size, angle, GFX_RGB(255, 246, 0));
}

static void host_chest_icon(float x, float y, float size, int pressed)
{
    pak_ui_sprite(-1, UI_HUB_CHEST, x, y + (pressed ? 2 : 0), size, 0, GFX_RGB(255, 255, 255));
}

static void host_add_shield(void)
{
    tm_progress *p = arcade_mode_progress();
    if (p->shields < 10) p->shields++;
    arcade_mode_save();
}

static void *host_powerups(void) { return arcade_mode_progress(); }
static void host_powerups_save(void) { arcade_mode_save(); }


static int host_save_read(char *buf, int cap) { return data_save_read(SAVE_GAME, SAVE_NAME, buf, cap); }

/* ------------------------------------------------------------ PSP input -> reference mouse */
static float cur_x, cur_y;          /* stage units */
static int focus_valid;
static int cursor_hidden;           /* after a press, until the D-pad or stick moves it */
static float focus_x, focus_y, focus_w, focus_h;

/* the nearest registered clickable in a direction (D-pad focus) */
static int focus_move(int dx, int dy)
{
    const UiClickable *c;
    int n = ui_clickables(&c), best = ui_focus_nearest(c, n, sizeof *c, cur_x, cur_y, dx, dy, 4);
    if (best < 0) return 0;
    cur_x = c[best].x; cur_y = c[best].y;
    focus_valid = 1; cursor_hidden = 0;
    focus_x = c[best].x; focus_y = c[best].y; focus_w = c[best].w; focus_h = c[best].h;
    return 1;
}

/* the analog stick moves the free cursor */
static void stick_cursor(const SceCtrlData *pad, double dt)
{
    int ax = (int)pad->Lx - 128, ay = (int)pad->Ly - 128;
    if (ax * ax + ay * ay > 40 * 40) {
        cur_x += ax / 128.0f * 300 * (float)dt;
        cur_y -= ay / 128.0f * 300 * (float)dt;
        focus_valid = 0; cursor_hidden = 0;
        app_focus_release();
    }
    if (cur_x < -RES_HALF_W) cur_x = -RES_HALF_W;
    if (cur_x > RES_HALF_W) cur_x = RES_HALF_W;
    if (cur_y < -180) cur_y = -180;
    if (cur_y > 180) cur_y = 180;
}

/* the selection is gone once pressed: X acts on it, O closes its popup */
static void press_hides_cursor(unsigned down)
{
    if (down & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE)) {
        cursor_hidden = 1; focus_valid = 0; app_focus_release();
    }
}

static void draw_cursor(void)
{
    float x = res_sx(cur_x), y = res_sy(cur_y);
    if (focus_valid) {
        float l = res_sx(focus_x - focus_w / 2), t = res_sy(focus_y + focus_h / 2);
        float w = focus_w * RES_SCALE, h = focus_h * RES_SCALE;
        uint32_t c = GFX_RGBA(0, 255, 255, 200);
        gfx_rect(l - 2, t - 2, w + 4, 2, c); gfx_rect(l - 2, t + h, w + 4, 2, c);
        gfx_rect(l - 2, t, 2, h, c); gfx_rect(l + w, t, 2, h, c);
    } else {
        gfx_rect(x - 1, y - 6, 2, 12, GFX_RGB(255, 255, 255));
        gfx_rect(x - 6, y - 1, 12, 2, GFX_RGB(255, 255, 255));
        gfx_rect(x - 1, y - 1, 2, 2, GFX_RGB(0, 0, 0));
    }
}


/* Frame-time overlay (L + SELECT toggles it): CPU time of the last frame
 * (logic + building the display list), the GE wait and the vblank wait at
 * the last present, draw calls and vertices. PPSSPP's times are not the
 * PSP's; read it on the console. */
static int perf_on, in_arcade_now;
static unsigned perf_t0, perf_cpu_us, perf_logic_us;
static void perf_logic_done(void) { perf_logic_us = sceKernelGetSystemTimeLow() - perf_t0; }
static void perf_frame_start(void) { perf_t0 = sceKernelGetSystemTimeLow(); }
static void perf_overlay(void)
{
    char b[128];
    /* this frame's begin presented the previous one: its waits are not CPU work */
    perf_cpu_us = sceKernelGetSystemTimeLow() - perf_t0 - gfx_perf.ge_wait_us - gfx_perf.vblank_wait_us;
#ifdef TOTM_BOOT_TEST
    {
        static int n;
        if (++n % 120 == 0) {
            int k;
            k = snprintf(b, sizeof b, "PERF cpu %uus logic %uus ge %uus vbl %uus draws %u verts %u list %uK %s\n", perf_cpu_us, perf_logic_us,
                             gfx_perf.ge_wait_us, gfx_perf.vblank_wait_us, gfx_perf.draws, gfx_perf.verts,
                             gfx_perf.list_bytes / 1024, in_arcade_now ? "arcade" : app_backdrop_name());
            sceIoDevctl("emulator:", 2, b, k, 0, 0);
        }
    }
#endif
    if (!perf_on) return;
    snprintf(b, sizeof b, "CPU %u.%u GE %u.%u VB %u.%u D %u V %u", perf_cpu_us / 1000, perf_cpu_us / 100 % 10,
             gfx_perf.ge_wait_us / 1000, gfx_perf.ge_wait_us / 100 % 10, gfx_perf.vblank_wait_us / 1000,
             gfx_perf.vblank_wait_us / 100 % 10, gfx_perf.draws, gfx_perf.verts);
    ui_flush();
    gfx_rect(0, 0, 480, 10, GFX_RGBA(0, 0, 0, 200));
    gfx_text(2, 1, b, GFX_RGB(255, 255, 0), 1);
    ui_invalidate_texture();
}

int main(int argc, char **argv)
{
    DataBlob game, sections, respak, tables, sfx, economy;
    SceCtrlData pad;
    unsigned previous = 0;
    u64 last_tick, resolution;
    AppHost host = {host_music, host_load_level, host_load_save, host_arcade_icon,
                    host_save_write, host_save_read, arcade_mode_scores, host_draw_story,
                    host_wheel_art, host_chest_icon, host_add_shield, host_powerups, host_powerups_save,
                    music_gain};
#ifdef TOTM_BOOT_TEST
    int frames = 0, ok = 1;
#ifdef TOTM_BOOT_TEST
    int title_pre = 0;           /* boot test: frames before the PRESS X label */
    int post_reset = 0;          /* boot test: frames since the Reset (RS1), 0 before it */
#endif
    int arc_f0 = 2052;             /* boot test: the frame the arcade run began */
    double chest_coins0 = 0;
#define AF(n) (arc_f0 + (n) - 2052)
#endif
    /* the top of the official clock range (the PSP boots homebrew at 222 MHz):
     * 60 fps needs the headroom */
    system_start(arcade_mode_save);   /* the reference progress is saved on every change */
    /* the screen is ours from here: until gfx_init the display still scans out
     * whatever framebuffer the previous program left set up */
    gfx_init();
    data_load(argc > 0 ? argv[0] : 0, "TOTM.DAT");
#ifdef TOTM_BOOT_TEST
    {
        char b[300];
        snprintf(b, sizeof b, "ARGV0 %s\n", argc > 0 ? argv[0] : "(none)");
        sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
    }
#endif
    game = data_get("game.pak"); sections = data_get("sections.bin"); respak = data_get("res.pak");
    tables = data_get("tables"); sfx = data_get("sfx"); economy = data_get("economy");
    {
    /* the first step that fails names it in the boot test's log */
    const char *failed = !game.ptr || !sections.ptr || !respak.ptr || !tables.ptr || !sfx.ptr || !economy.ptr
                             ? "data entries"
                         : !tm_economy_load(economy.ptr, economy.size) ? "economy"
                         : pak_open_mem(&pak, (void *)game.ptr, game.size) != 0 ? "game.pak"
                         : !res_open(respak.ptr, respak.size) ? "res.pak"
                         : !res_open_tables(tables.ptr, tables.size) ? "tables"
                         : !sfx_open(sfx.ptr, sfx.size) ? "sfx"
                         : !arcade_mode_init(sections.ptr, sections.size) ? "sections.bin" : 0;
    if (failed) {
#ifdef TOTM_BOOT_TEST
        char msg[64];
        snprintf(msg, sizeof msg, "TOTM_BOOT_FAIL\nfailed: %s\n", failed);
        sceIoDevctl("emulator:", 2, (void *)msg, strlen(msg), 0, 0);
#endif
        pspDebugScreenInit();
        pspDebugScreenPrintf("\n  Tomb of the Mask: the game data is missing or damaged.\n\n"
                             "  This EBOOT.PBP has no game data. Build a complete one with\n"
                             "  the Tomb of the Mask PSP builder from your own copy of the\n"
                             "  game (see README.md).\n\n  Press HOME to quit.\n");
        sceKernelSleepThread();
        return 1;
    }
    }
    sceKernelDcacheWritebackAll();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    gfx_load_tiles(pak.atlas_rgba, pak.hdr->atlas_w, pak.hdr->atlas_h);
    gfx_load_font(pak.font_rgba, pak.hdr->font_w, pak.hdr->font_h);
    gfx_font_set((const GfxGlyph *)pak.glyphs, pak.hdr->n_glyphs,
                 pak.hdr->font_ascent, pak.hdr->font_cap, pak.hdr->font_line);
    audio_init();
    music_init();
#ifdef TOTM_BOOT_TEST
    data_save_remove(SAVE_GAME, SAVE_NAME);
#endif
    app_init(&host, (int)pak.hdr->n_levels);
#ifdef TOTM_TEST_LANG
    lang_set(lang_find(TOTM_TEST_LANG));   /* the boot test in another language (make test-lang) */
#endif
    resolution = sceRtcGetTickResolution();
    sceRtcGetCurrentTick(&last_tick);
    uint32_t dbl_ms = 0;                /* the double-X (shield) window left */
    for (;;) {
        unsigned down, held;
        u64 now;
        double dt;
        int arrows[4];
        gfx_set_interval(app_setting("60 fps") || FORCE60 ? 1 : 2);
        perf_frame_start();
        sceRtcGetCurrentTick(&now);
        dt = (double)(now - last_tick) / (double)resolution;
        last_tick = now;
#ifdef TOTM_BOOT_TEST
        dt = 1.0 / 60.0;
#endif
        if (dt > 0.1) dt = 0.1;
        sceCtrlPeekBufferPositive(&pad, 1);
        held = pad.Buttons;
#ifdef TOTM_BOOT_TEST
        /* scripted run: title, Home, stage 1 popup, play, a dash, pause, home, arcade */
        held = 0;
        pad.Lx = pad.Ly = 128;
        if (frames >= 50 && frames < 54) held = PSP_CTRL_CROSS;           /* the label shown 0.8 s */
        if (frames == 194) { cur_x = 0; cur_y = -135; }                          /* Welcome: play (after the 2 s reveal shots) */
        if (frames >= 195 && frames < 199) held = PSP_CTRL_CROSS;
        if (frames == 300) { cur_x = -198 / RES_SCALE; cur_y = 49 / RES_SCALE; focus_valid = 0; }   /* stage 1 (ScrollLevels, pixels) */
        if (frames >= 301 && frames < 305) held = PSP_CTRL_CROSS;
        if (frames == 400) { cur_x = 0; cur_y = -60; }                           /* popup: play */
        if (frames >= 401 && frames < 405) held = PSP_CTRL_CROSS;
        if (frames == 440 && !strcmp(app_backdrop_name(), "Home") && app_popup_open()) app_action("HomeStartGame");
        if (frames == 448) app_action("StageInfoPlay");
        if (frames >= 700 && frames < 710) held = PSP_CTRL_RIGHT;
        if (frames >= 763 && frames < 767) held = PSP_CTRL_CROSS;                /* pause: Play (scaled) */
        if (in_arcade && frames == AF(2293)) held = PSP_CTRL_DOWN;     /* revive: focus @200 */
        if (in_arcade && frames >= AF(2295) && frames < AF(2298)) held = PSP_CTRL_CROSS;   /* revive @200 */
        if (post_reset) {
            /* RS1 script: the title's PRESS X, Welcome's play, the arcade tab */
            static int title_x, welcome_x;
            held = 0;
            if (post_reset >= 158 && post_reset < 161) held = PSP_CTRL_CROSS;   /* Settings > Reset */
            if (post_reset > 170 && !strcmp(app_backdrop_name(), "StartGame") && app_title_ready() && !title_x) title_x = post_reset;
            if (title_x && post_reset >= title_x + 10 && post_reset < title_x + 14) held = PSP_CTRL_CROSS;
            if (!welcome_x && !strcmp(app_backdrop_name(), "Welcome")) welcome_x = post_reset;
            if (welcome_x && post_reset == welcome_x + 60) { cur_x = 0; cur_y = -135; focus_valid = 0; }
            if (welcome_x && post_reset >= welcome_x + 61 && post_reset < welcome_x + 65) held = PSP_CTRL_CROSS;
        }
        /* the arcade pause menu for 3 frames after shot_arc_resumed (shot_arc_pause) */
        if (in_arcade && (frames == AF(2366) || frames == AF(2369))) held |= PSP_CTRL_START;
#endif
        down = held & ~previous;
        if ((down & PSP_CTRL_SELECT) && (held & PSP_CTRL_LTRIGGER)) perf_on = !perf_on;
        previous = held;
        in_arcade_now = in_arcade;
        if (in_arcade) {
            /* the run's popups (revive) take the story's pointer: D-pad
             * focus or the stick cursor, X held = the touch */
            static int was_popup;
            int popup = arcade_mode_popup();
            if (popup && !was_popup) { cur_x = cur_y = 0; focus_valid = 0; cursor_hidden = 1; }
            was_popup = popup;
            if (popup) {
                stick_cursor(&pad, dt);
                if (down & PSP_CTRL_UP) focus_move(0, 1);
                if (down & PSP_CTRL_DOWN) focus_move(0, -1);
                if (down & PSP_CTRL_LEFT) focus_move(-1, 0);
                if (down & PSP_CTRL_RIGHT) focus_move(1, 0);
            }
            if (!arcade_mode_frame(down, cur_x, cur_y, !!(held & PSP_CTRL_CROSS), (uint32_t)(dt * 1000.0 + 0.5))) {
                in_arcade = 0;
                app_set_coins(arcade_mode_progress()->coins);   /* one wallet */
                app_back_from_arcade();
            }
            if (popup) press_hides_cursor(down);
            perf_logic_done();
#ifdef TOTM_BOOT_TEST
            if (frames == AF(2060)) {
                char b[64];
                int n = snprintf(b, sizeof b, "NL_DEFER popup=%d pending=%d\n", app_popup_open(), app_new_level_pending());
                sceIoDevctl("emulator:", 2, (void *)b, n, 0, 0);
                if (app_popup_open() || !app_new_level_pending()) ok = 0;
            }
            if (frames == AF(2096)) {
                /* gameplay feedback shot (shot_arc_fx): a running shield (ShieldEffect, dot
                 * colour), a star's IceDestroyEffect 0.15 s in, a jolt (ShakeGame 1) */
                tm_game *tg = (tm_game *)arcade_mode_game();
                tg->pw_time[PW_SHIELD] = tg->pw_full[PW_SHIELD] = 600;
                tm_fx(tg, FX_ICE, tg->x + 2 * TT, tg->y + 2 * TT, 0, 0);
                /* the powerup name banner alone (no powerup): in its hold by shot_arcade */
                tg->pw_name = PW_BOOST + 1, tg->pw_name_t = 0;
            }
            if (frames == AF(2104)) tm_shake((tm_game *)arcade_mode_game(), 10, false);
            if (frames == AF(2111)) {
                /* arcade objects (shot_arc_objs): the bonus door and the four
                 * powerups in WebGL art, a row 3 cells off the player */
                tm_game *tg = (tm_game *)arcade_mode_game();
                static const uint8_t ob[5] = {T_DOOR, T_ADDICT, T_FREEZE, T_MAGNET, T_BOOST};
                int bx = tm_cell(tg->x) - 2, by = tm_cell(tg->y) - 3, k;
                for (k = 0; k < 5; ++k) tm_set(tg, bx + k, by, ob[k]);
                {   /* and a row of pickups below it: dot, coin, star, exit, ice, zone exit */
                    static const uint8_t pk[6] = {T_DOT, T_COIN, T_STAR, T_EXIT, T_ICE, T_ZONE_EXIT};
                    for (k = 0; k < 6; ++k) tm_set(tg, bx + k - 1, by - 1, pk[k]);
                }
                /* a portal (tile 49) and a PortalEnterEffect next to it */
                tm_set(tg, bx + 5, by - 1, 49);
                tm_fx(tg, FX_PORTAL, (bx + 6) * TT, (by - 1) * TT, 0, 0);
                {   /* cannons R, U, D, L (row by - 2; Cannon_1 in the wall colour, the
                     * shooting: Cannon_2 green) and right of each a
                     * CannonAttackEffect (right), a BulletBangEffect (up), a
                     * bullet (left) and a BulletBangEffect (down) */
                    static const int cd[4][2] = {{1, 0}, {0, 1}, {0, -1}, {-1, 0}};
                    static const uint8_t ct[4] = {T_CANNON_R, T_CANNON_U, T_CANNON_D, T_CANNON_L};
                    tm_actor *b;
                    for (k = 0; k < 4; ++k) tm_set(tg, bx - 1 + 2 * k, by - 2, ct[k]);
                    tm_fx(tg, FX_CANNON, bx * TT, (by - 2) * TT, cd[0][0], cd[0][1]);
                    tm_fx(tg, FX_SHOT, (bx + 2) * TT, (by - 2) * TT, cd[1][0], cd[1][1]);
                    b = tm_spawn(tg, A_BULLET, (bx + 4) * TT, (by - 2) * TT, cd[3][0], cd[3][1]);
                    if (b) b->timer = 1;
                    tm_fx(tg, FX_SHOT, (bx + 6) * TT, (by - 2) * TT, cd[2][0], cd[2][1]);
                }
                /* two fishes in the row above the powerups, mid-attack (all fishes share one
                 * state: attack_3 in green, FishSpikes on) */
                tm_set(tg, bx, by + 1, T_FISH), tm_set(tg, bx + 2, by + 1, T_FISH);
                tg->fish_anim = 1, tg->fish_frame = 2, tg->fish_green = 1, tg->fish_spikes = 1;
                tg->fish_attack = 30, tg->fish_frame_timer = 120;
            }
            if (frames == AF(2120)) {
                /* trap spikes check: four extended traps round one cell
                 * (4, 3) cells from the player; all spikes must point away
                 * from it (shot_traps) */
                tm_game *tg = (tm_game *)arcade_mode_game();
                static const int d4[4][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
                int bx = tm_cell(tg->x) + 4, by = tm_cell(tg->y) + 3, k;
                for (k = 0; k < 4; ++k) {
                    tm_actor *a = tm_spawn(tg, A_SPIKESM, (bx + d4[k][0]) * TT, (by + d4[k][1]) * TT,
                                           d4[k][0], d4[k][1]);
                    if (a) a->wait = 1000, a->frame = 2;
                }
            }
            if (frames == AF(2123)) {
                /* snakes (shot_snakes): one running right, its head 6 cells out
                 * (left SnakeExitEffect on), one running left past its last
                 * part (mirrored right SnakeExitEffect on); rows below the player;
                 * one running up a column right of the player (story levels' vertical lines) */
                tm_game *tg = (tm_game *)arcade_mode_game();
                tm_snake_line ln[3];
                int k;
                memset(ln, 0, sizeof ln);
                ln[0].x = tm_cell(tg->x) - 7, ln[0].y = tm_cell(tg->y) - 3, ln[0].dx = 1, ln[0].n = 12;
                ln[1].x = tm_cell(tg->x) + 6, ln[1].y = tm_cell(tg->y) - 5, ln[1].dx = -1, ln[1].n = 8;
                ln[2].x = tm_cell(tg->x) + 3, ln[2].y = tm_cell(tg->y) - 7, ln[2].dy = 1, ln[2].n = 10;
                for (k = 0; k < TM_SNAKE_LEN; ++k) ln[0].open[k] = ln[1].open[k] = ln[2].open[k] = 1;
                tm_remove_snakes(tg);
                for (k = 0; k < 3; ++k) {
                    tm_add_snake_lines(tg, &ln[k], 1);
                    tg->snake[k].delay = 0, tg->snake[k].q = k == 1 ? 9 * TT : 6 * TT;
                }
            }
            if (frames == AF(2126)) {
                /* monkeys and rocks (shot_monkeys): two monkeys hanging at the
                 * sway height, the right one has thrown (Monkey_no_rock); a rock
                 * 3 cells right of the player; RockController.OnRemove effects in
                 * green (left) and the freeze colour (right) below the player */
                tm_game *tg = (tm_game *)arcade_mode_game();
                int32_t low = (int32_t)(((int64_t)tg->view_half * 75 + 69) / 139);
                int k;
                for (k = 0; k < 2; ++k) {
                    tm_actor *m = tm_spawn(tg, A_MONKEY, tg->x + (k ? 2 : -2) * TT, tg->cam_y + low, 0, -1);
                    if (m) m->aux = low, m->state = k ? 4 : 3, m->wait = 600;
                }
                tm_spawn(tg, A_ROCK, tg->x + 3 * TT, tg->y + TT, 0, -1);
                tm_fx(tg, FX_ROCK, tg->x - 2 * TT, tg->y - 2 * TT, 0, 0);
                tm_fx(tg, FX_ROCK, tg->x + 2 * TT, tg->y - 2 * TT, 1, 0);
            }
            if (frames == AF(2129)) {
                /* bats (shot_bats): one flying left, one up (frozen colour),
                 * 3 cells above the player; BatController.OnRemove effects
                 * (green to activeColor left, freeze colour right) below */
                tm_game *tg = (tm_game *)arcade_mode_game();
                tm_actor *b = tm_spawn(tg, A_BAT, tg->x - 2 * TT, tg->y - 3 * TT, -1, 0);
                tm_actor *u = tm_spawn(tg, A_BAT, tg->x + 2 * TT, tg->y - 3 * TT, 0, -1);
                (void)b;
                if (u) u->frozen = 1;
                tm_fx(tg, FX_BAT, tg->x - 2 * TT, tg->y + 2 * TT, 0, 0);
                tm_fx(tg, FX_BAT, tg->x + 2 * TT, tg->y + 2 * TT, 1, 0);
            }
#endif
            gfx_begin_frame();
            gfx_sprite_texture(0);          /* the Android atlas, not a reference page */
            arcade_view_set_map_size(app_map_size());
            arcade_mode_draw(&pak);
            if (popup && !cursor_hidden) draw_cursor();
            perf_overlay();
            gfx_submit();
            ui_invalidate_texture();
#ifdef TOTM_BOOT_TEST
            if (frames == AF(2120)) gfx_shot("shot_traps");
            if (frames == AF(2125)) gfx_shot("shot_snakes");
            if (frames == AF(2128)) gfx_shot("shot_monkeys");
            if (frames == AF(2129)) gfx_shot("shot_bats");
            if (frames == AF(2114)) gfx_shot("shot_arc_objs");
            if (frames == AF(2110)) gfx_shot("shot_arcade");
            if (frames == AF(2105)) gfx_shot("shot_arc_fx");
            if (frames == AF(2062)) gfx_shot("shot_arc_gates");
            if (frames == AF(2056)) gfx_shot("shot_arc_fadein");   /* the screen change fading in */   /* the gates closing */
            if (frames + 1 == AF(2130)) {
                /* entity check: stages with traps (5), cannons (16, 17), fish
                 * (20), ball triggers (24), timer walls (101), rotors (110),
                 * the late tiles 25-27 (351): 3 s idle each, then a shot */
                static const int st[8] = {4, 15, 16, 19, 23, 100, 109, 350};
                int k, f;
                for (k = 0; k < 8; ++k) {
                    char nm[32];
                    if (!host_load_level(st[k])) continue;
                    for (f = 0; f < 180; ++f) story_step(1 / 60.0, -1);
                    gfx_begin_frame();
                    gfx_sprite_texture(0);
                    host_draw_story(app_map_size());
                    gfx_end_frame();
                    ui_invalidate_texture();
                    snprintf(nm, sizeof nm, "shot_stage%d", st[k] + 1);
                    gfx_shot(nm);
                }
                /* a rotor mid quarter turn (stage 110): its parts drawn turned,
                 * not blinked out (NumPlay empties their cells while turning) */
                if (host_load_level(109)) {
                    const tm_game *rg = story_game();
                    int r, found = -1;
                    char b[48];
                    for (f = 0; f < 600 && found < 0; ++f) {
                        story_step(1 / 60.0, -1);
                        for (r = 0; r < TM_ROTORS; ++r)
                            if (rg->rotor[r].active && rg->rotor[r].turning && rg->rotor[r].timer == 3) found = r;
                    }
                    gfx_begin_frame();
                    gfx_sprite_texture(0);
                    host_draw_story(app_map_size());
                    gfx_end_frame();
                    ui_invalidate_texture();
                    gfx_shot("shot_rotor_turn");
                    snprintf(b, sizeof b, "ROTOR_TURN rotor=%d step=%d\n", found, f);
                    sceIoDevctl("emulator:", 2, b, strlen(b), 0, 0);
                    if (found < 0) ok = 0;
                }
            }
            if (frames + 1 == AF(2130)) {
                /* a real arcade death: 2 s, PopupSaveGame (shot_arc_revive),
                 * X = @200, the popup hides, the run goes on (shot_arc_resumed) */
                tm_game *tg = (tm_game *)arcade_mode_game();
                if (!tg->alive || tg->tick < 30) ok = 0;
                tg->p.coins = 1000;
                tg->pw_time[PW_SHIELD] = 0;
                tm_hurt(tg, tg->x, tg->y);
            }
            if (frames == AF(2136)) gfx_shot("shot_arc_blink");   /* BlinkGame, ~6 ticks in */
            if (frames == AF(2290)) gfx_shot("shot_arc_revive");
            if (frames == AF(2294)) gfx_shot("shot_arc_revive_focus");   /* D-pad focus on @200 */
            if (frames == AF(2365)) gfx_shot("shot_arc_resumed");
            if (frames == AF(2367)) gfx_shot("shot_arc_pause");
            {
                static int sf;   /* the Resurrect effect: 5 frames in */
                if (!sf && arcade_view_save_effect_on()) sf = frames;
                if (sf && frames == sf + 5) {
                    char b[48];
                    int n = snprintf(b, sizeof b, "SAVE_FX frame %d\n", sf);
                    sceIoDevctl("emulator:", 2, b, n, 0, 0);
                    gfx_shot("shot_arc_savefx");
                }
            }
            if (frames == AF(2369)) {
                /* START closed the pause: the 3-2-1 runs, no popup (P1) */
                char b[48];
                int n = snprintf(b, sizeof b, "ARC_PAUSE popup=%d count=%d\n", app_popup_open(), app_arcade_pause_counting());
                sceIoDevctl("emulator:", 2, b, n, 0, 0);
                if (app_popup_open() || !app_arcade_pause_counting()) ok = 0;
                gfx_shot("shot_arc_resume");
            }
            if (++frames == AF(2370)) {
                const tm_game *ag = arcade_mode_game();
                const char *msg;
                char b[96];
                snprintf(b, sizeof b, "ARC_REVIVE alive=%d coins=%u revives=%d\n", ag->alive,
                         (unsigned)ag->p.coins, (int)ag->revives);
                sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                if (!ag->alive || ag->p.coins != 1000u - tm_eco.revive_cost || ag->revives != 1) ok = 0;   /* 1000 given at frame 620 */
                {
                    /* heap headroom: the heap is all free memory but 1 MB */
                    struct mallinfo mi = mallinfo();
                    snprintf(b, sizeof b, "HEAP arena=%dK used=%dK free_max=%dK\n", mi.arena / 1024,
                             mi.uordblks / 1024, (int)(sceKernelMaxFreeMemSize() / 1024));
                    sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                }
                {
                    /* Settings > Reset wipes the arcade save too: player level, best, missions */
                    tm_progress *rp = arcade_mode_progress();
                    rp->xp = 5000; rp->best = 1234; rp->mission_progress[0] = 7; rp->stars[0] = 3;
                    app_action("ResetGame");
                    snprintf(b, sizeof b, "RESET xp=%u best=%u mission=%u stars=%d coins=%g\n",
                             (unsigned)rp->xp, (unsigned)rp->best, (unsigned)rp->mission_progress[0],
                             rp->stars[0], app_coins());
                    sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                    if (rp->xp || rp->best || rp->mission_progress[0] || rp->stars[0] || app_coins() != 0) ok = 0;
                }
                /* RS1: after the Reset, back to Home and through the title
                 * and Welcome to the arcade tab (post-reset script below) */
                in_arcade = 0;
                app_set_coins(arcade_mode_progress()->coins);
                app_back_from_arcade();
                post_reset = 1;
                (void)msg;
            }
#endif
            continue;
        }
        stick_cursor(&pad, dt);
        memset(arrows, 0, sizeof arrows);
        if (strcmp(app_backdrop_name(), "Game") || app_popup_open()) dbl_ms = 0;   /* the double-X window only runs in play */
        if (!strcmp(app_backdrop_name(), "Game") && !app_popup_open()) {
            arrows[0] = !!(held & PSP_CTRL_UP); arrows[1] = !!(held & PSP_CTRL_DOWN);
            arrows[2] = !!(held & PSP_CTRL_LEFT); arrows[3] = !!(held & PSP_CTRL_RIGHT);
            if (down & (PSP_CTRL_START | PSP_CTRL_CIRCLE)) app_action("GamePause");
            if (tm_dbl_tap(&dbl_ms, !!(down & PSP_CTRL_CROSS), (uint32_t)(dt * 1000))) app_action("UseShield");
        } else {
            if ((down & PSP_CTRL_UP) && !app_shop_nav(0, 1, cur_x, cur_y)) focus_move(0, 1);
            if ((down & PSP_CTRL_DOWN) && !app_shop_nav(0, -1, cur_x, cur_y)) focus_move(0, -1);
            if ((down & PSP_CTRL_LEFT) && !app_shop_nav(-1, 0, cur_x, cur_y) && !focus_move(-1, 0))
                app_home_scroll(-1);
            if ((down & PSP_CTRL_RIGHT) && !app_shop_nav(1, 0, cur_x, cur_y) && !focus_move(1, 0))
                app_home_scroll(1);
            if (down & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) {   /* the Home tabs */
                app_home_tab(down & PSP_CTRL_LTRIGGER ? -1 : 1);
                focus_valid = 0; cursor_hidden = 1; app_focus_release();
            }
            if (down & PSP_CTRL_TRIANGLE) app_home_chest();
            if ((down & PSP_CTRL_CIRCLE) && app_popup_open()) app_action("ClosePopUp");
            /* START toggles the pause: closing it starts the 3-2-1 resume */
            else if ((down & PSP_CTRL_START) && app_popup_open() && !strcmp(app_backdrop_name(), "Game"))
                app_action("PauseResume");   /* only the pause: not the revive or results */
        }
        app_frame(dt, cur_x, cur_y, !!(held & PSP_CTRL_CROSS), arrows, !!(down & PSP_CTRL_CROSS));
        press_hides_cursor(down);
        perf_logic_done();
        if (app_take_arcade_request()) {
            in_arcade = 1;
#ifdef TOTM_BOOT_TEST
            arc_f0 = frames;
#endif
            arcade_mode_progress()->coins = (uint32_t)app_coins();
#ifdef TOTM_BOOT_TEST
            now = 1;                     /* a fixed run, so frame dumps compare byte for byte */
#endif
            arcade_mode_begin((unsigned)now);
            music_set(2);
            continue;
        }
        gfx_begin_frame();
        gfx_rect(0, 0, 480, 272, GFX_RGB(0, 0, 0));
        app_draw();
        {
            float fx, fy, fw, fh;   /* the shop's selected block follows its scroll */
            if (!cursor_hidden && app_focus_hint(&fx, &fy, &fw, &fh)) {
                cur_x = focus_x = fx; cur_y = focus_y = fy; focus_w = fw; focus_h = fh;
                focus_valid = 1;
            }
        }
        if (!cursor_hidden && strcmp(app_backdrop_name(), "StartGame") && !(!strcmp(app_backdrop_name(), "Game") && !app_popup_open()))
            draw_cursor();
        perf_overlay();
        gfx_submit();
#ifdef TOTM_BOOT_TEST
        {
            /* the title before the label: the script's frames wait at 0
             * (title_pre counts); the Logo over the opaque mask, then the
             * mask 0.5 s and 1.5 s into its fade out */
            static int rv0;
            if (title_pre == 40) gfx_shot("shot_splash");          /* the credits, held */
            if (title_pre == 150) gfx_shot("shot_title_logo");
            if (!rv0 && app_reveal_active()) {
                char b[40];
                int n = snprintf(b, sizeof b, "REVEAL title frame %d\n", title_pre);
                rv0 = title_pre;
                sceIoDevctl("emulator:", 2, b, n, 0, 0);
            }
            if (rv0 && title_pre == rv0 + 30) gfx_shot("shot_title_reveal_a");
            if (rv0 && title_pre == rv0 + 90) gfx_shot("shot_title_reveal_b");
        }
        if (frames == 48) gfx_shot("shot_title");
        if (frames == 75) gfx_shot("shot_title_zoom");     /* 0.42 s after the tap */
        if (frames == 125) gfx_shot("shot_home_reveal");   /* the mask ~0.5 s over Home */
        {   /* the screen opening like a popup after the title (app.c screen_window) */
            static int welcome_at;
            if (!welcome_at && !strcmp(app_backdrop_name(), "Welcome")) welcome_at = frames;
            if (welcome_at && frames == welcome_at + 1) gfx_shot("shot_screen_open");
        }
        if (frames == 140) gfx_shot("shot_welcome");
        if (frames == 290) gfx_shot("shot_home");
        if (frames == 390) gfx_shot("shot_popup");
        if (frames == 446) { gfx_shot("shot_stageinfo"); popup_set_scale(2); }
        if (frames == 447) { gfx_shot("shot_stageinfo2x"); popup_set_scale(1); }
        if (frames == 340) gfx_shot("shot_stageinfo_in");    /* ShowContent: cells sliding in (~0.55 s) */
        if (frames == 456) gfx_shot("shot_stageinfo_out");   /* HideContentAnimated (~0.13 s) */
        if (frames == 560) app_action("TestReviveShow3"); /* no revives left: GAME OVER */
        if (frames == 596) gfx_shot("shot_revive3");
        if (frames == 599) app_action("TestReviveHide");
        if (frames == 600) app_action("TestReviveShow");   /* the overlay only (no death) */
        if (frames == 618) gfx_shot("shot_revive_in");        /* the box growing (0.3 s) */
        if (frames == 652) { gfx_shot("shot_revive"); popup_set_scale(2); }
        if (frames == 653) { gfx_shot("shot_revive2x"); popup_set_scale(1); }
        if (frames == 654) app_action("TestReviveHide");
        if (frames == 660) gfx_shot("shot_game");
        if (frames == 662) app_action("TestShake");        /* the death shake alone */
        if (frames == 671) gfx_shot("shot_shake");
        /* a real story death: BlinkGame on the app's timer (the stage stops
         * ticking), the die sprites at the player, no frozen effects */
        if (frames == 672) app_action("TestDie");
        if (frames == 675) gfx_shot("shot_die_a");
        if (frames == 686) gfx_shot("shot_die_b");
        if (frames == 698) gfx_shot("shot_die_c");
        if (frames == 699) app_action("TestUndie");
        if (!strcmp(app_backdrop_name(), "Game") && frames < 660) {
            /* the stage start (reference Display Map | Run entry, map fade-in) */
            static int ent;
            if (++ent == 15) gfx_shot("shot_entry_a");
            if (ent == 45) gfx_shot("shot_entry_b");
            if (ent == 130) gfx_shot("shot_entry_c");
        }
        if (frames == 760) gfx_shot("shot_game2");
        if (frames == 140 && strcmp(app_backdrop_name(), "Welcome")) ok = 0;
        if (frames == 290 && strcmp(app_backdrop_name(), "Home")) ok = 0;
        if (frames == 690 && strcmp(app_backdrop_name(), "Game")) ok = 0;
        if (frames == 720) app_action("GamePause");
        if (frames == 760) { gfx_shot("shot_pause"); popup_set_scale(2); }
        if (frames == 761) gfx_shot("shot_pause2x");
        /* the pause popup (popup_view, scaled by popup_fit): a real cursor click on its Play
         * button at (35, -40) must resume */
        if (frames == 762) {   /* pause Play button, scaled with the popup (button centre 35, -27) */
            float pk = popup_fit(114, 94);
            cur_x = 35 * pk / RES_SCALE; cur_y = -27 * pk / RES_SCALE; focus_valid = 0;
        }
        if (frames == 768 || frames == 775) {
            char b[48];
            int n = snprintf(b, sizeof b, "ZOOM_CLICK frame %d popup %d\n", frames, app_popup_open());
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
            if (frames == 775 && app_popup_open()) ok = 0;
            if (frames == 775) popup_set_scale(1);   /* the close click ran in compact x2 */
        }
        if (frames == 785) gfx_shot("shot_resume");   /* the 3-2-1 countdown */
        if (frames == 789) app_action("TestStars3");
        if (frames == 790) app_action("TestWin");
        /* the exit's BlinkGame: the background flashes yellow and fades */
        if (frames == 793) gfx_shot("shot_exit_a");
        if (frames == 805) gfx_shot("shot_exit_b");
        /* the win stars: StageStarEffect one by one (Star_get_1..10, 30 fps, 0.3 s apart) */
        if (frames >= 888 && frames <= 924 && frames % 6 == 0) {   /* win at 790 + 1.0 s */
            char n[24];
            snprintf(n, sizeof n, "shot_winstar_%d", frames);
            { char b[80]; int k = snprintf(b, sizeof b, "WINSTAR %d t %.3f dp %.3f pop %d st %g\n", frames, A.TIMER, A.DisplayProgress, A.PopUp, Stage.CollectedStars);
              sceIoDevctl("emulator:", 2, b, k, 0, 0); }
            gfx_shot(n);
        }
        if (frames == 960) { gfx_shot("shot_win"); popup_set_scale(2); }
        /* ShowNodePrize: dots bar out right, the prize row in from the left */
        if (frames == 961) { gfx_shot("shot_win2x"); popup_set_scale(1); app_action("TestNodePrize"); }
        if (frames == 962) gfx_shot("shot_nodeprize_a");
        if (frames == 964) gfx_shot("shot_nodeprize_b");
        /* the win popup's Next (BtnNextStagePressed): back to the map, the
         * stage 2 info opens there after the unlock; its close stays on Home */
        if (frames == 965) app_action("ResultsNext");
        if (frames >= 1100 && frames <= 1210 && frames % 7 == 0) {
            char b[64];
            int n = snprintf(b, sizeof b, "NEXTSTAGE %d bd %s pop %d lvl %g\n", frames, app_backdrop_name(), app_popup_open(), A.CurrentLevel);
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
        }
        if (frames == 1210) {
            gfx_shot("shot_nextstage");
            if (!app_popup_open() || A.CurrentLevel != 2 || strcmp(app_backdrop_name(), "Home")) ok = 0;
            app_action("StageInfoClose");
        }
        if (frames == 1245 && (app_popup_open() || strcmp(app_backdrop_name(), "Home"))) ok = 0;
        /* the map's end: the last stage and NodeComingSoon (the draw clamps the target) */
        if (frames == 1246) A.HomeLevelScrollProgress = 1e6;
        if (frames == 1247) A.HomeLevelScroll = A.HomeLevelScrollProgress;
        if (frames == 1248) gfx_shot("shot_map_end");
        if (frames == 1249) A.HomeLevelScroll = A.HomeLevelScrollProgress = 0;
        if (frames == 972 || frames == 980 || frames == 990 || frames == 1004) {   /* Game -> Home transition */
            char n[24]; snprintf(n, sizeof n, "shot_leave_%d", frames); gfx_shot(n);
        }
        /* AnimateLastStage on the map after the stage 1 win (stage 2 unlocks) */
        if (frames == 1014) gfx_shot("shot_unlock_a");   /* stars set one by one */
        if (frames == 1040) gfx_shot("shot_unlock_b");   /* border shrunk, MoveTo */
        if (frames == 1056) gfx_shot("shot_unlock_c");   /* the lock pops */
        if (frames == 1088) gfx_shot("shot_unlock_d");   /* stage 2 open, border on it */
        if (frames == 1250) app_action("GoArcadeTab");
        /* the shop's D-pad: RIGHT x3 at x 0: block 2 then 4 (CYCLOP) selected,
         * scrolled into view, the focus box on its button; ShopTab0 then
         * resets the list for shot_shop */
        if (frames == 1251) app_action("GoShopTab");
        {
            static int nav_at, r;   /* the first frame the shop takes the D-pad */
            if (frames >= 1252 && frames < 1286 && !nav_at && app_shop_nav(1, 0, 0, -50)) {
                int i;
                char b[48];
                nav_at = frames;
                for (r = 1, i = 0; i < 2; ++i) r += app_shop_nav(1, 0, 0, -50);
                i = snprintf(b, sizeof b, "SHOP_NAV frame %d used %d/3\n", frames, r);
                sceIoDevctl("emulator:", 2, b, i, 0, 0);
            }
            if (frames == 1286 && r != 3) ok = 0;
        }
        if (frames == 1288) {
            float fx = 0, fy = 0, fw = 0, fh = 0;
            char b[80];
            int h = app_focus_hint(&fx, &fy, &fw, &fh), n;
            n = snprintf(b, sizeof b, "SHOP_FOCUS %d %.1f %.1f %.1f %.1f valid %d\n", h, fx, fy, fw, fh, focus_valid);
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
            gfx_shot("shot_shop_nav");
        }
        if (frames == 1289) app_action("ShopTab0");
        if (frames == 1290) gfx_shot("shot_shop");
        if (frames == 1292) app_action("ShopTab1");
        if (frames == 1298) gfx_shot("shot_powerups");
        if (frames == 1300) app_action("GoArcadeTab");
        if (frames == 1302) app_action("SettingsPopUp");
        if (frames == 1303) {
            /* the map and popup scale actions cycle and persist (defaults: map x2, popup x1) */
            int i, bad = (int)(app_map_size() + 0.5) != 2, badp = popup_get_scale() != 1;
            static const int maps_after[3] = {3, 1, 2};
            char b[80];
            for (i = 0; i < 3; ++i) { app_action("NextMapZoom"); bad |= (int)(app_map_size() + 0.5) != maps_after[i]; }
            app_action("NextMapZoom");
            app_action("NextPopupScale");
            badp |= popup_get_scale() != 2;
            Stage.MapZoom = 1;
            popup_set_scale(1);
            app_load_progress();
            bad |= (int)(app_map_size() + 0.5) != 3;
            badp |= popup_get_scale() != 2;
            app_action("NextMapZoom");
            app_action("NextMapZoom");
            app_action("NextPopupScale");
            snprintf(b, sizeof b, "SCALE zoom=%d popup=%d\n", (int)(app_map_size() + 0.5), popup_get_scale());
            sceIoDevctl("emulator:", 2, b, strlen(b), 0, 0);
            if (bad || badp) ok = 0;
        }
        if (frames == 1330) gfx_shot("shot_settings");
        if (frames == 1331) app_action("TestCredits");   /* swaps the open popup's rows */
        if (frames == 1333) gfx_shot("shot_credits");
        if (frames == 1334) app_action("ClosePopUp");
        if (frames == 1340) app_action("RouletteOpen");
        if (frames == 1365) {
            char b[96];
            int n = snprintf(b, sizeof b, "CHEST_OPEN free=%d coins=%.0f\n", chest_is_free(), app_coins());
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
            if (!chest_is_free()) ok = 0;
            chest_coins0 = app_coins();
            gfx_shot("shot_chest");
        }
        if (frames == 1366) app_action("RouletteSpin");
        if (frames == 1372) {
            /* the free chest spin must not cost coins and must save chestfree=0 */
            char b[128], save[512];
            int n = snprintf(b, sizeof b, "CHEST_SPIN free=%d coins=%.0f stamp=%lld\n", chest_is_free(), app_coins(), chest_stamp);
            int ns = host_save_read(save, sizeof save - 1), got;
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
            save[ns > 0 ? ns : 0] = 0;
            got = ns > 0 && strstr(save, "chestfree=0") && strstr(save, "cheststamp=");
            if (chest_is_free() || app_coins() != chest_coins0 || chest_stamp <= 0 || !got) ok = 0;
        }
        if (frames == 1373) {
            /* the chest state survives a reload; 10 s before the cooldown ends it is
             * still locked, after the cooldown it becomes free again and saves that */
            long long stamp = chest_stamp, now = (long long)time(NULL);
            char b[160];
            int bad = 0;
            chest_free = 1; chest_stamp = 0;
            if (!app_load_progress() || chest_is_free() || chest_stamp != stamp) bad |= 1;
            chest_stamp = now - (TM_CHEST_WAIT - 10);
            save_progress();
            chest_free = 1; chest_stamp = 0;
            if (!app_load_progress() || chest_is_free() || chest_stamp != now - (TM_CHEST_WAIT - 10)) bad |= 2;
            chest_stamp = now - TM_CHEST_WAIT - 5;
            save_progress();
            chest_free = 1; chest_stamp = 0;
            if (!app_load_progress() || !chest_is_free()) bad |= 4;
            /* leave the cooldown from the spin in place for the rest of the walk */
            chest_free = 0; chest_stamp = stamp; save_progress();
            snprintf(b, sizeof b, "CHEST_PERSIST bad=%d free=%d\n", bad, chest_is_free());
            sceIoDevctl("emulator:", 2, b, strlen(b), 0, 0);
            if (bad) ok = 0;
        }
        if (frames == 1410) gfx_shot("shot_roulette");
        if (frames == 1740) gfx_shot("shot_roulette2");
        if (frames == 1940) { gfx_shot("shot_reward"); popup_set_scale(2); }
        if (frames == 1941) { gfx_shot("shot_reward2x"); popup_set_scale(1); }
        if (frames == 1945) app_action("RouletteClose");   /* on the prize panel: claims it */
        /* the chest again: no free one now, OPEN @200; with too few coins
         * PopupNoCoins comes up (shot_nocoins), O closes it, then the chest */
        if (frames == 1970) app_action("RouletteOpen");
        if (frames == 1995) gfx_shot("shot_chest2");
        if (frames == 1996) app_action("RouletteSpin");
        if (frames == 2015) gfx_shot("shot_nocoins");
        if (frames == 2017) app_action("ClosePopUp");
        if (frames == 2019) app_action("ClosePopUp");
        if (frames == 2037) {                         /* slot 0 done: BtnMissions' badge "1" on the next shot */
            tm_progress *mp = arcade_mode_progress();
            if (!tm_mission_ready(mp, 0)) mp->mission_progress[0] = tm_mission_goal_of(mp, 0);
        }
        if (frames == 2039) gfx_shot("shot_arcade_tab");   /* ArcadeNode, no run yet */
        /* PopupMissions from BtnMissions: the chest above counted for
         * "OPEN CHEST" missions; a done one is claimed */
        if (frames == 2041) app_action("MissionsOpen");
        if (frames == 2093) {                         /* slot 0 done, so the shot shows its CLAIM button */
            tm_progress *mp = arcade_mode_progress();
            if (!tm_mission_ready(mp, 0)) mp->mission_progress[0] = tm_mission_goal_of(mp, 0);
        }
        if (frames == 2093) popup_set_scale(2);
        if (frames == 2094) { gfx_shot("shot_missions2x"); popup_set_scale(1); }
        if (frames == 2095) {
            tm_progress *mp = arcade_mode_progress();
            int r = 0, k;
            for (k = 0; k < 3; ++k) r += tm_mission_ready(mp, k);
            char b[96];
            snprintf(b, sizeof b, "MISSIONS open=%d ready=%d types=%d,%d,%d xp=%u coins=%.0f\n", app_popup_open(), r,
                     mp->mission_type[0], mp->mission_type[1], mp->mission_type[2], (unsigned)mp->xp, app_coins());
            sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
            gfx_shot("shot_missions");
            for (k = 0; k < 3; ++k)
                if (tm_mission_ready(mp, k)) { char a[16]; snprintf(a, sizeof a, "MissionClaim%d", k); app_action(a); break; }
        }
        if (frames == 2100) {
            tm_progress *mp = arcade_mode_progress();
            char b[96];
            snprintf(b, sizeof b, "MISSIONS claimed coins=%.0f types=%d,%d,%d open=%d\n", app_coins(),
                     mp->mission_type[0], mp->mission_type[1], mp->mission_type[2], app_popup_open());
            sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
            app_action("MissionsClose");
        }
        /* a level's worth of points: UpdateScore's count, then PopupNewLevel */
        if (frames == 2105) {                         /* the next level's threshold (the save persists) */
            tm_progress *mp = arcade_mode_progress();
            unsigned lv = tm_level(mp->xp);
            if (lv < 20) mp->xp = tm_level_xp[lv];
        }
        if (frames == 2150) gfx_shot("shot_lvcount");
        if (frames == 2215) gfx_shot("shot_nl_eagle");      /* PopupNewLevel: the eagle clip (opens ~2195) */
        if (frames == 2345) {                         /* the box live (eagle 0.9 s + 0.76 s) */
            char b[64];
            int n = snprintf(b, sizeof b, "NEWLEVEL popup=%d\n", app_popup_open());
            sceIoDevctl("emulator:", 2, (void *)b, n, 0, 0);
            gfx_shot("shot_newlevel");
            popup_set_scale(2);
        }
        if (frames == 2346) { gfx_shot("shot_newlevel2x"); popup_set_scale(1); app_action("NewLevelClose"); }
        /* NAV1: a level reached while the arcade starts: the count runs out
         * under the transition, so PopupNewLevel must wait for Home, not
         * block the arcade's input (checked at AF(2060)) */
        if (frames == 2385) {
            tm_progress *mp = arcade_mode_progress();
            unsigned lv = tm_level(mp->xp);
            if (lv < 20) mp->xp = tm_level_xp[lv];
        }
        if (frames == 2420) {
            char b[48];
            int n = snprintf(b, sizeof b, "NL_ARC popup=%d disp=%s\n", app_popup_open(), app_backdrop_name());
            sceIoDevctl("emulator:", 2, (void *)b, n, 0, 0);
            app_action("OpenArcade");
        }
        if (post_reset) {
            static int home_at, reset_done;
            ++post_reset;
            /* Settings > Reset as on the device: on Home's arcade tab, the
             * Settings popup open */
            if (post_reset == 120) app_action("SettingsPopUp");
            if (post_reset == 156) {   /* Settings > Reset pressed with X, as on the device */
                const UiClickable *c;
                int n = ui_clickables(&c), i;
                for (i = 0; i < n; ++i)
                    if (!strcmp(c[i].action, "ResetGame")) { cur_x = c[i].x; cur_y = c[i].y; focus_valid = 0; }
            }
            if (post_reset == 166) {
                reset_done = !strcmp(app_backdrop_name(), "StartGame");
                if (!reset_done) { sceIoDevctl("emulator:", 2, "RESET click missed\n", 19, 0, 0); ok = 0; }
            }
            if (post_reset == 168) {
                /* Settings > Load after the Reset: unsaved arcade progress
                 * goes back to the ARCADE.BIN the Reset wrote */
                char b[80];
                tm_progress *lp = arcade_mode_progress();
                lp->xp = 777; lp->best = 99;      /* in memory only (no arcade_mode_save) */
                app_action("GameProgress : Load");
                snprintf(b, sizeof b, "LOAD xp=%u best=%u\n", (unsigned)lp->xp, (unsigned)lp->best);
                sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                if (lp->xp || lp->best) ok = 0;
            }
            if (reset_done && !home_at && !strcmp(app_backdrop_name(), "Home") && !app_popup_open()) {
                home_at = post_reset;
                app_action("GoArcadeTab");
            }
            if (home_at && post_reset == home_at + 90) {
                /* the arcade tab after a Reset: its background must stay black */
                static uint32_t px[2];
                const char *msg;
                char b[96];
                void *top;
                int bw, pf, i, bad = 0;
                gfx_shot("shot_reset_arcade");
                sceDisplayGetFrameBuf(&top, &bw, &pf, PSP_DISPLAY_SETBUF_IMMEDIATE);
                for (i = 0; i < 2; ++i) {       /* 5551 pixels: summed 5-bit channels */
                    static const int at[2][2] = {{100, 150}, {420, 70}};
                    uint16_t v = ((uint16_t *)((uintptr_t)top | 0x40000000u))[at[i][1] * bw + at[i][0]];
                    px[i] = v & 0x7fff;
                    if ((v & 31) + ((v >> 5) & 31) + ((v >> 10) & 31) > 12) bad = 1;
                }
                snprintf(b, sizeof b, "RESET_ARCADE tab=%s bg=%04x,%04x\n", bad ? "BAD" : "ok",
                         (unsigned)px[0], (unsigned)px[1]);
                sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                if (bad) ok = 0;
                /* the Reset keeps the defaults: 60 fps, music, effects */
                snprintf(b, sizeof b, "RESET_SETTINGS fps60=%d music=%d effects=%d zoom=%d popup=%d\n",
                         app_setting("60 fps"), app_setting("music"), app_setting("effects"),
                         (int)(app_map_size() + 0.5), popup_get_scale());
                sceIoDevctl("emulator:", 2, (void *)b, strlen(b), 0, 0);
                if (!app_setting("60 fps") || !app_setting("effects") || (int)(app_map_size() + 0.5) != 2
                    || popup_get_scale() != 1) ok = 0;
#ifdef TOTM_USAGE
                { extern void res_usage_dump(void); res_usage_dump(); }
#endif
                msg = ok ? "TOTM_BOOT_PASS\n" : "TOTM_BOOT_FAIL\n";
                sceIoDevctl("emulator:", 2, (void *)msg, strlen(msg), 0, 0);
                sceKernelExitGame();
                return ok ? 0 : 1;
            }
            if (post_reset > 3000) { sceIoDevctl("emulator:", 2, "RESET_ARCADE stuck\n", 19, 0, 0); ok = 0; }
        }
        if (frames == 2428) gfx_shot("shot_arcade_hide");  /* HideContentCoroutine shrinking */
        if (frames == 2442) gfx_shot("shot_arc_fadeout");  /* the glitch mask closing over Home */
        if (app_title_ready()) ++frames;
        else ++title_pre;
#endif
    }
}
