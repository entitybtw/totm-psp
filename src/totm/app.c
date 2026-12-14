#include <ctype.h>
/* The Stage, Intro, Game UI (screens and popups) and Sounds sprites of
 * the reference project, rewritten in C. Scripts that wait ("wait until",
 * "wait N seconds") are written as small tasks stepped every frame. */
#include "app.h"
#include "app_audio.h"
#include "app_draw.h"
#include "app_home.h"
#include "app_hud.h"
#include "app_intro.h"
#include "app_map.h"
#include "app_popup.h"
#include "app_roulette.h"
#include "app_save.h"
#include "app_screen.h"
#include "app_stage.h"
#include "app_tasks.h"
#include <pspdisplay.h>
#include <psputility.h>
#include "engine.h"
#include "level.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "platform/data.h"
#include "common/ui.h"
#include "host.h"
#include "story.h"
#include "platform/sfx.h"
#include "common/arcade_view.h"
#include "arcade/game.h"
#include "arcade/inner.h"
#include "platform/audio.h"
#include "common/mask.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

TotmApp A;
AppHost host;

static SV S(const char *s) { return sv_s(s); }

static int ieq(const char *a, const char *b) { return sv_eq(S(a), S(b)); }
static double rnd(double lo, double hi) { return lo + (hi - lo) * (rand() / (RAND_MAX + 1.0)); }
static int rndi(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

int engine_random_int(int lo, int hi) { return rndi(lo, hi); }
double engine_random_unit(void) { return rnd(0, 1); }


/* GameOverController.BtnPlayArcadePressed -> HideContent(2, StartArcade):
 * HideContentCoroutine (WebGL func 55101) scales the ArcadeNode to 1.1 in
 * 0.05 s (ease out), then PlayPopupSound(1.4) and down to 0 in 0.15 s (ease
 * in), then the run starts. ar_hide: A.TIMER at the press, or -1. */
double ar_hide = -1;
static int ar_snd;
/* HideContent's music fade (0.3 s from the press): A.TIMER of it, or -1 */
static double ar_fade = -1;
#define AR_FADE 0.3
/* PSP: BlockTop / BlockBottom slide out with the node (WebGL MoveTo off
 * screen; here one ease-in over the whole hide) and stay out while the
 * screen change to the run plays. 0 in place .. 1 off screen. */
float ar_slide(void)
{
    double u;
    if (ar_hide < 0) return !strcmp(A.Transition, "Arcade") ? 1.0f : 0.0f;
    u = fmin(1, (A.TIMER - ar_hide) / (AR_GROW + AR_SHRINK));
    return (float)(u * u);
}

/* ------------------------------------------------------------ backdrops */
static void enter_backdrop(const char *name);

void app_switch_backdrop(const char *name)
{
    snprintf(A.backdrop, sizeof A.backdrop, "%s", name);
    enter_backdrop(name);
}


static void t_wait_popup(Task *t)  /* PopUp? 0, wait until DP < 0.501, then load popup #arg */
{
    static const char *const ids[] = {"#Credits", "#SaveGameProgress", "#LoadGameProgress"};
    if (!dp_below(0.501)) return;
    PopUp_Load(ids[(int)t->arg]);
    A.PopUp = 1;
    t->fn = 0;
}

/* ------------------------------------------------------------ broadcasts */
/* the player's level (LevelProgress), 1 without the arcade progress */
tm_progress *app_powerups(void) { return host.powerups ? (tm_progress *)host.powerups() : 0; }
void app_powerups_save(void) { if (host.powerups_save) host.powerups_save(); }

unsigned player_level(void)
{
    const tm_progress *p = host.powerups ? (const tm_progress *)host.powerups() : 0;
    return p ? tm_level(p->xp) : 1;
}

/* 'MaskBuy<i>' or 'Mask<i>': buy (MaskData.unlockCost, once the level allows it) and wear, or wear */
static void mask_click(const char *c)
{
    int buy = !strncmp(c, "MaskBuy", 7), i = atoi(c + (buy ? 7 : 4));
    if (buy) {
        if (mask_state(i, player_level()) != MASK_BUY || tm_masks[i].cost > E.Coins) return;
        E.Coins -= tm_masks[i].cost;
        mask_give(i);
        engine_sound("Buy");
    }
    mask_wear(i);
    save_progress();
}

static void reset_game(void);
static void home_scroll_sync(void);

static void app_broadcast(const char *b)
{
    if (ieq(b, "GoMapTab") || ieq(b, "GoShopTab") || ieq(b, "GoArcadeTab")) app_focus_release();
    if (ieq(b, "GoMapTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "map");
    else if (ieq(b, "GoShopTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "shop");
    else if (ieq(b, "GoArcadeTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "arcade");
    else if (ieq(b, "SettingsPopUp")) {
        PopUp_Load("#Settings");
        A.PopUp = 1;
    } else if (ieq(b, "ClosePopUp") && rl_nocoins) {
        /* PopupNoCoins sits on top of whatever opened it (stage info,
         * revive, chest, shop): O closes it first */
        rl_nocoins = 0; play_sound("PopUpHide");
    } else if (ieq(b, "ClosePopUp") && nl_open) {
        new_level_close();
    } else if (ieq(b, "ClosePopUp") && ms_open) {
        missions_close();
    } else if ((ieq(b, "ClosePopUp") && rv_open) || ieq(b, "ReviveNo")) {
        revive_no();
    } else if (ieq(b, "ReviveCoins")) {
        revive_coins();
    } else if ((ieq(b, "ClosePopUp") && si_open) || ieq(b, "StageInfoClose")) {
        stage_info_close(0);
    } else if (ieq(b, "StageInfoBuy")) {
        shop_buy(-1);
    } else if (ieq(b, "StageInfoPlay")) {
        stage_info_close(1);
#ifdef TOTM_BOOT_TEST
    } else if (stage_test(b)) {
    } else if (ieq(b, "TestCredits")) { PopUp_Load("#Credits"); A.PopUp = 1;
#endif
    } else if (ieq(b, "UseShield")) {
        if (!strcmp(A.backdrop, "Game") && E.GameStatus >= 0 && E.GameStatus <= 1 && !A.PopUp) {
            story_use_shield();     /* the engine's ProcessDblTap: a shield or "none left", its sound */
        }
    } else if ((ieq(b, "ClosePopUp") && pz_open) || ieq(b, "PauseResume")) {
        pause_resume();
    } else if (ieq(b, "ResultsNext")) {
        results_close("HomeNextLevel");
    } else if (ieq(b, "ResultsClose") || (ieq(b, "ClosePopUp") && sr_open)) {
        results_close("LeaveEditor");
    } else if (ieq(b, "ClosePopUp") && roulette_open) {
        app_broadcast("RouletteClose");
    } else if (ieq(b, "ClosePopUp")) {
        /* O must not resume a game that has ended (GameStatus 5 win, 6 death):
         * the win popup has no close button */
        if (!strcmp(A.backdrop, "Game") && E.GameStatus >= 5) return;
        A.PopUp = 0;
        if (!strcmp(A.backdrop, "Game")) stage_resume();
    } else if (ieq(b, "ToogleMusic")) {
        app_set_setting("music", !app_setting("music"));
        music(!strcmp(A.backdrop, "Game") ? 2 : 1);
        save_progress();
    } else if (ieq(b, "ToogleEffects")) {
        app_set_setting("effects", !app_setting("effects"));
        save_progress();
    } else if (ieq(b, "Toogle60fps")) {
        app_set_setting("60 fps", !app_setting("60 fps"));
        save_progress();
    } else if (ieq(b, "HomeLevel")) {
        stage_info_open();
    } else if (ieq(b, "HomeStartGame")) {
        /* WebGL: the stage popup's PLAY goes through PopupStageInfo (shields) */
        A.PopUp = 0;
        si_open = 1;
    } else if (ieq(b, "GamePause")) {
        game_pause();
    } else if (ieq(b, "GameRestart") && pause_arcade_close(2)) {
    } else if (ieq(b, "LeaveEditor") && pause_arcade_close(3)) {
    } else if (ieq(b, "GameRestart")) {
        stage_restart();
    } else if (ieq(b, "LeaveEditor")) {
        stage_leave();
    } else if (ieq(b, "GameWin") || ieq(b, "GameDie")) {
        stage_end(ieq(b, "GameWin"));
    } else if (ieq(b, "HomeNextLevel")) {
        A.PopUp = 0;
        stage_next();
    } else if (ieq(b, "NextLanguage")) {                  /* PSP: cycles the APK's languages */
        lang_set((lang_current() + 1) % lang_count());
        save_progress();
    } else if (ieq(b, "ViewCredits")) { A.PopUp = 0; task_start(t_wait_popup, 0); }
    else if (ieq(b, "SaveGameProgress")) { save_progress(); A.PopUp = 0; task_start(t_wait_popup, 1); }
    else if (ieq(b, "LoadGameProgress")) { A.PopUp = 0; task_start(t_wait_popup, 2); }
    else if (ieq(b, "GameProgress : Load")) {
        A.PopUp = 0;
        if (host.load_save) host.load_save();
        home_scroll_sync();
    }
    else if (ieq(b, "ResetGame")) { reset_game(); }
    else if (ieq(b, "BenchSize1") || ieq(b, "BenchSize2") || ieq(b, "BenchSize3")) {
        E.MapZoom = sv_num(sv_letter(S(b), 10));
        A.PopUp = 0;          /* BenchmarkGo: the benchmark stage is not ported */
    } else if (!strncmp(b, "WallStyle", 9)) {
        A.WallStyle = sv_num(S(b + 9));
    } else if (ieq(b, "NewLevelClose")) {
        new_level_close();
    } else if (ieq(b, "MissionsOpen")) {
        missions_open();
    } else if (ieq(b, "MissionsClose")) {
        missions_close();
    } else if (!strncmp(b, "MissionClaim", 12)) {
        mission_claim(b[12] - '0');
    } else if (ieq(b, "RouletteOpen")) {
        if (!roulette_open) roulette_open_popup();
    } else if (ieq(b, "RouletteClose")) {
        roulette_close();
    } else if (ieq(b, "RouletteSpin")) {
        roulette_spin();
    } else if (ieq(b, "RouletteNoCoinsOk")) {
        if (rl_nocoins) { rl_nocoins = 0; play_sound("PopUpHide"); }
    } else if (ieq(b, "RouletteClaim")) {
        roulette_claim();
    } else if (ieq(b, "OpenArcade")) {
        if (ar_hide < 0) { ar_hide = ar_fade = A.TIMER; ar_snd = 0; }
    } else if (sv_contains(b, "HomeLevel") && strlen(b) > 9) {
        /* CurrentLevel = letters 10.. of 'HomeLevelNNN' */
        A.CurrentLevel = sv_num(S(b + 9));
        app_broadcast("HomeLevel");
    } else if (!strncmp(b, "ShopTab", 7)) {
        shop_show(b[7] == '1', 0);
    } else if (ieq(b, "ShopBuyShield")) {
        shop_buy(-1);
    } else if (!strncmp(b, "ShopUpgrade", 11)) {
        shop_buy(b[11] - '0');
    } else if (sv_contains(b, "Mask")) {
        mask_click(b);
    }
}

static void fire(const char *action) { app_broadcast(action); }

/* Sounds: wait until CurrentClick is set and not a scroll, UIClick; wait
 * until it is empty again (so a click sounds when pressed, once) */
void click_sound(void)
{
    static int clicked;
    const char *c = ui_current_click();
    if (!clicked && c[0] && !strstr(c, "Scroll")) { clicked = 1; play_sound("UIClick"); }
    else if (clicked && !c[0]) clicked = 0;
}

/* ------------------------------------------------------------ Welcome */
static void draw_welcome(void)
{
    if (behind_black()) return;
    ui_set_fx(33, 0, 0);
    ui_print("", "", 3, 'c', tr_or("port.welcome.title", "Welcome to tomb of the mask !"), "", 140);
    ui_set_fx(100, 0, 0);
    ui_print("", "", 2, 'c', tr_or("port.welcome.madeBy", "PSP version, made by entitybtw"), "", 112);
    ui_set_fx(160, 0, 0);
    ui_print("", "", 3, 'c', tr_or("port.welcome.controls", "controls"), "", 78);
    ui_set_fx(33, 0, 0);
    ui_print("", "", 2, 'c', tr_or("port.welcome.move", "D-pad: move, select"), "", 50);
    ui_print("", "", 2, 'c', tr_or("port.welcome.press", "X: press, X X: shield"), "", 30);
    ui_print("", "", 2, 'c', tr_or("port.welcome.back", "O: back, START: pause"), "", 10);
    ui_print("", "", 2, 'c', tr_or("port.welcome.tabs", "L / R: menu tabs, triangle: chest"), "", -10);
    ui_print("", "", 2, 'c', tr_or("port.welcome.stick", "analog stick: the cursor"), "", -30);
    ui_action_button(0, -135, 160, 50, 1, 0xfbff00, 0x000000, "text", lang_current() ? tr_or("str.play", "play") : "play", A.DisplayProgress < 0.5 && A.PopUp == 0,
                     "Leaveeditor", 0);
}

/* ------------------------------------------------------------ Home */
int menu_clickable(void) { return A.DisplayProgress < 0.5 && !strcmp(A.Transition, "0") && ar_hide < 0 && A.PopUp == 0 && !rl_nocoins && !si_open && !rv_open && !pz_open && !ms_open && !nl_open && !su_active(); }

/* ------------------------------------------------------------ backdrops: entering */
/* Home's shop and map scrolled to the current mask and level */
static void home_scroll_sync(void)
{
    shop_show(0, (mask_worn() - 1) * 97.0);   /* clamped by draw_shop */
    A.HomeLevelScroll = A.HomeLevelScrollProgress = sm_scroll_for((int)fmin(A.UnlockedLevels, A.level_count) - 1 - (su_pending() > 0));
}

/* A run (a stage or the arcade) starting: the Home popups have no frames
 * there to finish their hide in, so they go now (a reached level waits for
 * Home again, a chest prize is claimed). */
static void drop_home_popups(void)
{
    roulette_drop();
    home_popups_drop();
    si_open = rl_nocoins = 0;
}

static void enter_backdrop(const char *name)
{
    snprintf(A.Transition, sizeof A.Transition, "0");
    A.PopUp = 0;
    if (!strcmp(name, "StartGame")) {
        A.DisplayProgress = 0.5;
        intro_reset();
    } else if (!strcmp(name, "Home")) {
        home_scroll_sync();
        snprintf(A.MenuTab, sizeof A.MenuTab, "map");
        play_sound("PopUpShow");
        music(1);
        E.in_game_backdrop = 0;
    } else if (!strcmp(name, "Game")) {
        drop_home_popups();
        E.GameStatus = 0;
        E.previous_temp_collision = S("wall");
        E.in_game_backdrop = 1;
        music(2);
    } else if (!strcmp(name, "Welcome")) {
        music(1);
    }
}

/* Reset wipes both saves: the reference progress (coins, levels, masks, stars)
 * and the arcade one in ARCADE.BIN (player level/xp, arcade best, missions,
 * shop, stage stars), plus the chest and wheel state kept here. */
static void reset_game(void)
{
    progress_defaults();
    chest_free = 1; chest_stamp = 0; A.wheel_plays = 0;
    if (host.powerups) {
        tm_new_progress((tm_progress *)host.powerups());
        if (host.powerups_save) host.powerups_save();
    }
    su_reset(); ns_reset();
    home_reset();
    save_progress();
    app_switch_backdrop("StartGame");
}

/* ------------------------------------------------------------ init, frame, draw */
/* the PSP system language as a package language (lang_art.py LANGS), English
 * for one the package has no strings for (Dutch, Simplified Chinese) */
static int system_lang(void)
{
    static const char *const codes[] = {"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko", "zh-CHT", "zh-CHS"};
    int v = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH, i;
    if (sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &v) < 0) return 0;
    i = lang_find(v >= 0 && v < (int)(sizeof codes / sizeof *codes) ? codes[v] : "en");
    return i < 0 ? 0 : i;
}


void app_init(const AppHost *h, int level_count)
{
    memset(&A, 0, sizeof A);
    host = *h;
    A.level_count = level_count > 0 ? level_count : 1;
    engine_init_lists();
    sl_init(&A.popup, "UI | PopUp", 64);
    sl_init(&A.level_stats, "LevelStatistics", 600);
    sl_init(&A.settings, "TotM Settings", 8);
    progress_defaults();
    if (!app_load_progress()) lang_set(system_lang());   /* the first run: the PSP's language */
    A.WallStyle = 1; A.WallColor = 165; A.WallBrightness = 0;
    A.GameSpeed = 1;
    E.FPS = 60;
    snprintf(A.Transition, sizeof A.Transition, "0");
    snprintf(A.MenuTab, sizeof A.MenuTab, "map");
    app_switch_backdrop("StartGame");
}

int app_take_arcade_request(void)
{
    int r;
    if (ar_fade >= 0 && host.music_gain)
        host.music_gain((int)(256 * fmax(0, 1 - (A.TIMER - ar_fade) / AR_FADE)));
    if (ar_hide >= 0) {
        if (!ar_snd && A.TIMER - ar_hide >= AR_GROW) { ar_snd = 1; play_apk_pitch("PopUp", 1.4); }
        /* then the screen change as a stage's (t_start_game): the glitch
         * mask to black, the run starts behind it and fades in */
        if (A.TIMER - ar_hide >= AR_GROW + AR_SHRINK) { ar_hide = -1; snprintf(A.Transition, sizeof A.Transition, "Arcade"); }
    }
    if (!strcmp(A.Transition, "Arcade") && dp_above(0.999)) {
        snprintf(A.Transition, sizeof A.Transition, "0");
        drop_home_popups();
        A.open_arcade = 1;
        ar_fade = -1;                      /* main.c starts GameMusic at full volume */
    }
    r = A.open_arcade;
    A.open_arcade = 0;
    return r;
}

/* back on Home from the run: it fades in from black like a screen change */
void app_back_from_arcade(void)
{
    pause_arcade_reset();   /* a run left from its pause (boot test) */
    music(1); screen_open(); home_after_arcade();
}

/* the run's fade-in under the same glitch mask (Popup_and_Loading_Layer):
 * main.c skips app_frame while the run is on, so it steps here */
void app_arcade_fade(double dt)
{
    screen_tick(dt);
    ChangeDisplayProgress(dt);
    if (A.DisplayProgress > 0.0001) {
        float f = (float)(A.DisplayProgress * 2);
        glitch_mask(0.784f * (f > 1 ? 1 : f), f);
    }
    screen_window();
}

void app_frame(double dt, float mx, float my, int down, const int arrows[4], int click_now)
{
    int on_stage_game = !strcmp(A.backdrop, "Game");
    if (dt > 0.1) dt = 0.1;
    /* Stage timers */
    E.FPS = dt > 0 ? sv_round(1 / dt) : 60;
    if (E.FPS < 20) { if (A.GameSpeed > 0.3) A.GameSpeed -= 0.2; }
    if (E.FPS > 20) { if (A.GameSpeed < 0.975) A.GameSpeed += 0.05; }
    if ((E.GameStatus == 1 || E.GameStatus == 0) && !E.EditorMode)
        E.GameTIMER += dt * (on_stage_game ? A.GameSpeed : 1);
    A.TIMER += dt;
    screen_tick(dt);
    /* ColorEffects */
    A.color_wall = A.WallColor + 3 * sin(360 * A.TIMER * 3.14159265358979 / 180);
    A.color_elements = 50 * (sin((720 * A.TIMER + 180) * 3.14159265358979 / 180) + 1);
    A.color_ennemies = 50 * (sin(720 * A.TIMER * 3.14159265358979 / 180) + 1);
    /* the click loop, then the screens' scripts */
    if (!strcmp(A.backdrop, "StartGame")) { if (click_now) intro_click(); }
    ui_input(mx, my, down, fire);
    click_sound();
    E.key_up = arrows[0]; E.key_down = arrows[1]; E.key_left = arrows[2]; E.key_right = arrows[3];
    /* Home: the up/down arrow keys scroll the stage map by 100 */
    tasks_step();
    if (on_stage_game) stage_step(dt, arrows);
    if (roulette_open) roulette_step(dt);
    ChangeDisplayProgress(dt);
    /* Sounds sprite: wait until PopUp? = 1 and DisplayProgress > 0.5, PopUpShow;
     * wait until PopUp? = 0 and DisplayProgress < 0.65, PopUpHide */
    {
        static int popup_shown;
        if (!popup_shown && A.PopUp == 1 && A.DisplayProgress > 0.5) { popup_shown = 1; play_sound("PopUpShow"); }
        else if (popup_shown && A.PopUp == 0 && A.DisplayProgress < 0.65) { popup_shown = 0; play_sound("PopUpHide"); }
    }
}

/* ------------------------------------------------------------ PSP controls
 * Port additions (the original is touch only): L / R walk the Home tabs in
 * their on-screen order, TRIANGLE opens the chest where its button shows. */
void app_home_tab(int dir)
{
    static const char *const tab[3] = {"shop", "map", "arcade"};
    static const char *const go[3] = {"GoShopTab", "GoMapTab", "GoArcadeTab"};
    int i, n;
    if (strcmp(A.backdrop, "Home") || !menu_clickable()) return;
    for (i = 0; i < 3 && strcmp(A.MenuTab, tab[i]); ++i) {}
    n = (i < 3 ? i : 1) + dir;
    if (n < 0 || n > 2) return;
    play_sound("UIClick");
    app_broadcast(go[n]);
}

void app_home_chest(void)
{
    if (strcmp(A.backdrop, "Home") || !menu_clickable() || !strcmp(A.MenuTab, "shop")) return;
    play_sound("UIClick");
    app_broadcast("RouletteOpen");
}

/* Button hints: an HB_SZ x HB_SZ black badge with the button's 7 x 7 mark
 * (PSP pixels, l / t its top-left), its label in yellow on black to the right. */
enum { HB_CROSS, HB_CIRCLE, HB_TRIANGLE, HB_L, HB_R };
#define HB_SZ 11                        /* badge side: the 7 x 7 mark and 2 px of black around it */
#define HB_PAD ((HB_SZ - 7) / 2)
#define HB_LPAD 3                       /* black left and right of a label */
static void hint_badge(int b, float l, float t)
{
    static const char *const mark[3][7] = {
        {"X.....X", ".X...X.", "..X.X..", "...X...", "..X.X..", ".X...X.", "X.....X"},
        {"..XXX..", ".X...X.", "X.....X", "X.....X", "X.....X", ".X...X.", "..XXX.."},
        {"...X...", "...X...", "..X.X..", "..X.X..", ".X...X.", ".X...X.", "XXXXXXX"},
    };
    int x, y;
    dr_rect(l, t, HB_SZ, HB_SZ, rl_rgb(0));
    if (b > HB_TRIANGLE) {
        rl_text(b == HB_L ? "L" : "R", l + HB_SZ / 2.0f - 240, 136 - (t + HB_SZ / 2.0f), 1, RL_YELLOW);
        return;
    }
    for (y = 0; y < 7; ++y)
        for (x = 0; x < 7; ++x)
            if (mark[b][y][x] == 'X') dr_rect(l + HB_PAD + x, t + HB_PAD + y, 1, 1, rl_rgb(RL_YELLOW));
}

/* the hint row at the bottom right: pairs of a badge and its label */
static void hint_row(int n, const int *b, const char *const *label)
{
    float x = 476, t = 272 - 4 - HB_SZ;
    int i;
    for (i = n - 1; i >= 0; --i) {
        int w = rl_text_w(label[i], 1);
        x -= w + HB_LPAD;
        dr_rect(x - HB_LPAD, t, w + 2 * HB_LPAD, HB_SZ, rl_rgb(0));
        rl_text(label[i], x - 240 + w / 2.0f, 136 - (t + HB_SZ / 2.0f), 1, RL_YELLOW);
        x -= HB_LPAD + HB_SZ;           /* the badge joins the label's black */
        hint_badge(b[i], x, t);
        x -= 8;
    }
}

void app_draw_hints(void)
{
    if (!strcmp(A.backdrop, "StartGame") || (A.DisplayProgress > 0.5 && !revive_arcade())) return;
    popup_view(1, 0);
    if (rv_open) {
        static const int b[2] = {HB_CROSS, HB_CIRCLE};
        const char *l[2] = {tr_or("port.hint.select", "SELECT"),
                            rl_nocoins ? tr_or("port.hint.back", "BACK") : tr_or("port.hint.giveUp", "GIVE UP")};
        if (revive_waiting()) hint_row(2, b, l);
    } else if (roulette_open || rl_nocoins || A_popup()) {
        static const int b[2] = {HB_CROSS, HB_CIRCLE};
        const char *l[2] = {tr_or("port.hint.select", "SELECT"), tr_or("port.hint.back", "BACK")};
        hint_row(2, b, l);
    } else if (!strcmp(A.backdrop, "Home") && menu_clickable()) {
        /* L / R on the outer tabs' top corners, TRIANGLE on the chest button */
        float top = floorf(res_sy(-120)) + 3, l, t, w;
        if (strcmp(A.MenuTab, "shop")) hint_badge(HB_L, floorf(res_sx(-1.5f * TAB_W)) + 3, top);
        if (strcmp(A.MenuTab, "arcade")) hint_badge(HB_R, floorf(res_sx(1.5f * TAB_W)) - 3 - HB_SZ, top);
        if (strcmp(A.MenuTab, "shop")) {
            chest_button_rect(&l, &t, &w);
            hint_badge(HB_TRIANGLE, l + w - HB_SZ - 8, t + floorf((CHEST_H - HB_SZ) / 2.0f));
        }
    }
}

void app_draw(void)
{
    static double last;
    double dt = A.TIMER - last;
    last = A.TIMER;
    ui_invalidate_texture();          /* the GE state may have been changed by gfx.c */
    ui_frame_begin();
    if (!strcmp(A.backdrop, "StartGame")) draw_intro(dt);
    else if (!strcmp(A.backdrop, "Welcome")) draw_welcome();
    else if (!strcmp(A.backdrop, "Home")) draw_home();
    else if (!strcmp(A.backdrop, "Game")) draw_game();
    if (roulette_open) { draw_roulette(); popup_view(1, 0); }
    else if (strcmp(A.backdrop, "StartGame")) Popup_and_Loading_Layer();
    if (si_open) draw_stage_info();
    if (ms_open) draw_missions();
    if (nl_open) draw_new_level();
    if (sr_open) draw_results();
    if (pz_open) draw_pause();
    if (rv_open) draw_revive();
    app_draw_hints();
    popup_view(1, 0);
    screen_window();
    ui_flush();
}


const char *A_backdrop(void) { return A.backdrop; }
int A_popup(void) { return A.PopUp || si_open || rv_open || pz_open || sr_open || ms_open || nl_open; }
void app_action(const char *name) { app_broadcast(name); }

void engine_broadcast(const char *name) { app_broadcast(name); }


double app_coins(void) { return E.Coins; }
double app_map_size(void) { return E.MapZoom; }
void app_set_coins(double c) { E.Coins = c; save_progress(); }
