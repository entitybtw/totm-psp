/* The TotM stage screens (app_stage.c): the stage run's tasks, PopupStageInfo,
 * PopupSaveGame (revive), PopupPause, PopupStageResults and the game view. */
#include "app_stage.h"
#include "app.h"
#include "app_backdrop.h"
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
#include "app_tasks.h"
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

static SV S(const char *s) { return sv_s(s); }

static const char *coins_label(const char *pre, int n)   /* "@200": a price from the APK data */
{
    static char b[4][16];
    static int k;
    k = (k + 1) & 3;
    snprintf(b[k], sizeof b[k], "%s%d", pre, n);
    return b[k];
}

/* The win popup's StageStarEffect (StageResultsController.AnimateStageProgress,
 * StageStarController.AnimateImage of the WebGL build): each earned star is a
 * StageStarEffect instance on the star, Star_get_1..10 at 30 fps, its clip
 * 1_star..3_star with it; the empty star shows under it until the last frame.
 * sa_fx_t: when each star's effect started, -1 none (draw_results). */
static double sa_fx_t[3] = {-1, -1, -1};
#define SA_FX_FRAMES 10
static int sa_fx_frame(int number)   /* 0..9 while playing, else -1 */
{
    double el;
    if (number < 0 || number > 2 || sa_fx_t[number] < 0) return -1;
    el = (A.TIMER - sa_fx_t[number]) * 30;
    return el < SA_FX_FRAMES ? (int)fmax(0, el) : -1;
}

/* PopupStageResults/StarsEffect: the whole screen (stage units), rate 30 */
static const SeRect se_results = {0, 0, 2 * RES_HALF_W, 360, 30, 6};

/* PopupStageInfo (the shield offer before a stage) and PopupSaveGame (revive) */
int si_open, rv_open, pz_open;
static int rv_declined;   /* pz: PopupPause (WebGL) */
/* PopupPause over the arcade run (app_arcade_pause_*): pz_result 1 resumed after
 * the 3-2-1, 2 restart, 3 exit; pz_count 3..1 while the countdown runs */
static int pz_arcade, pz_result, pz_count;
static double pz_end;
/* PopupStageInfo's PopupController timeline (draw_stage_info): si_t0 = open,
 * si_hide = Close (-1 while shown), si_play = BtnPlayPressed (DestroyPopup
 * then starts the stage instead of returning to the map), si_snd = the
 * PlayPopupSound of the show already played. */
static double si_t0, si_hide = -1;
static int si_play, si_snd;
/* PopupSaveGame (SaveGameController, see research/revive-popup.md):
 * rv_type = ScreenType 0 (revive for coins) or 3
 * (no revives left: GAME OVER skull); rv_end = what ends it (RV_*), rv_t0 its
 * start; rv_hide = the hide animation's start; rv_time = the timer (runs only
 * while waiting, stops under PopupNoCoins); rv_hudsnd = the HUD hide sound
 * of a give-up has played. */
enum { RV_WAIT, RV_SAD, RV_HAPPY, RV_SKULL };
static int rv_type, rv_end, rv_revived, rv_popsnd, rv_hudsnd;
static double rv_start, rv_t0, rv_hide, rv_time, rv_prev;
#define RV_TIME ((double)tm_eco.revive_timeout)   /* DataManager.get_reviveTimeout */
/* the arcade uses the same popup (WebGL: one SaveGameController for both):
 * rv_arcade on, its revives left, the run's revive (tm_revive) and the
 * result once hidden (1 revived, 2 declined) */
static int rv_arcade, rv_arcade_left, rv_result;
static int (*rv_arcade_revive)(void);
static int rv_left(void) { return rv_arcade ? rv_arcade_left : story_revives_left(); }

static void revive_open(void);
static void shake_start(void);

/* ------------------------------------------------------------ tasks of the handlers */
static void ResetMap_Game(void);

/* the pause timer's tick: GameHudController.ShowTimer plays its timerSound (Coin_3 in 1.15.1
 * and 1.2.28) on 3, 2 and 1 at pitch 2.4 - 0.2 * n, volume 1, nothing on 0 */
static void resume_tick(int n) { play_apk_pitch("Coin_3", 2.4 - 0.2 * n); }

/* the GameStatus to go back to after the 3-2-1 */
static int resume_status;

/* resumegame (Status, time): 3, 2, 1 then back to the game */
static void t_resume(Task *t)
{
    double end = t->arg;
    switch (t->step) {
    case 0: Stage.GameStatus = 4; resume_tick(3); t->step = 1; /* fallthrough */
    case 1: if (end - A.TIMER < 1.67) { Stage.GameStatus = 3; resume_tick(2); t->step = 2; } break;
    case 2: if (end - A.TIMER < 0.83) { Stage.GameStatus = 2; resume_tick(1); t->step = 3; } break;
    case 3: if (end - A.TIMER < 0.01) { audio_hold_all(0); play_sound("Resume0"); Stage.GameStatus = resume_status; t->fn = 0; } break;
    }
}

static void t_leave(Task *t)       /* LeaveEditor: back to Home */
{
    if (t->step == 0 && dp_below(0.501)) { snprintf(A.Transition, sizeof A.Transition, "Home"); screen_close(); t->step = 1; }
    else if (t->step == 1 && screen_closed()) { app_switch_backdrop("Home"); screen_open(); t->fn = 0; }
}

static void t_restart(Task *t)     /* GameRestart */
{
    if (dp_below(0.6)) { ResetMap_Game(); t->fn = 0; }
}

static void load_level(void)
{
    if (host.load_level) host.load_level((int)A.CurrentLevel - 1);
}

static void t_start_game(Task *t)  /* HomeStartGame + LoadLevelFromDefault */
{
    switch (t->step) {
    case 0:
        if (!dp_below(0.501)) break;
        snprintf(A.Transition, sizeof A.Transition, "Game");
        t->step = 1;
        break;
    case 1:
        if (!dp_above(0.5)) break;
        load_level();
        snprintf(A.Transition, sizeof A.Transition, "0");
        ResetMap_Game();
        if (strcmp(A.backdrop, "Game")) app_switch_backdrop("Game");
        t->fn = 0;
        break;
    }
}

void stage_info_open(void)
{
    /* WebGL: a stage opens PopupStageInfo directly (stars, dots, shield, PLAY);
     * the reference's #HomeLevel popup is not shown any more */
    si_open = 1; si_t0 = A.TIMER; si_hide = -1; si_play = 0; si_snd = 0;
}

/* PopupController.Close (StageInfoController.BtnPlayPressed sets the play
 * flag first): once, with PlayPopupSound(1.4); HideContentAnimated runs in
 * draw_stage_info and DestroyPopup ends it. */
void stage_info_close(int play)
{
    if (!si_open || si_hide >= 0) return;
    si_hide = A.TIMER; si_play = play;
    play_apk_pitch("PopUp", 1.4);
}

/* HomeNextLevel = WebGL StageResultsController.BtnNextStagePressed (func
 * 55305): select min(stage + 1, stagesCount), GameStateController.PrepareToExit
 * and close -> back on the map, where the next stage's PopupStageInfo opens
 * (after AnimateLastStage, if a stage was unlocked). Closing that popup then
 * leaves the player on the map. */
static int ns_stage;               /* the stage whose info opens on the map, 0 none */
static void t_next_level(Task *t)
{
    ns_stage = (int)fmin(A.CurrentLevel + 1, A.level_count);
    t_leave(t);
}

/* called each Home map frame after su_update */
void ns_update(void)
{
    if (!ns_stage || su_pending() || !home_idle()) return;
    A.CurrentLevel = ns_stage;
    ns_stage = 0;
    stage_info_open();
}

/* PopupStageResults (StageResultsController of the WebGL build;
 * GameController.StageCompleted).
 * StageCompleted, before the popup: unless the stage's prize was taken
 * (DataManager.StageSpinGained) the dots cell is shown (DataManager field 45),
 * and if every dot was collected the prize is granted at once:
 * get_prizeIndex = (stage index % 3 == 2) ? 2 : 1, i.e. stages 3, 6, 9, ...
 * give one shield (set_pwShieldsCount + 1), the others ChangeCoinsCountBy(25).
 * The popup then shows: header "STAGE n" + close, CLEAR + line, the 3 stars,
 * cell_dots (DOTS COLLECTED, the DotsProgress bar with the prize icon at its
 * right end), cell_nextStage (NEXT STAGE). cell_chest is always inactive.
 * sr_stars = stars earned, sr_dots = cell_dots shown, sr_full = all dots
 * (prize granted), sr_prize = 1 coins / 2 shield, sr_frac = dots collected /
 * dots in the stage, sr_ev = timeline events already fired, sr_action = the
 * broadcast run once the popup is destroyed (Close / BtnNextStagePressed). */
int sr_open;
static int sr_snd, sr_ev, sr_stars, sr_dots, sr_full, sr_prize;
static double sr_t0, sr_hide = -1, sr_frac;
static const char *sr_action;

static int stage_prize(double stage) { return ((int)stage - 1) % 3 == 2 ? 2 : 1; }

static void results_open(void)
{
    const tm_game *g = story_game();
    SV stat = sl_item(&A.level_stats, A.CurrentLevel);
    sr_open = 1; sr_t0 = A.TIMER; sr_hide = -1; sr_snd = 0; sr_ev = 0; sr_action = 0;
    sa_fx_t[0] = sa_fx_t[1] = sa_fx_t[2] = -1;
    sr_stars = (int)fmin(3, Stage.CollectedStars);
    sr_prize = stage_prize(A.CurrentLevel);
    sr_dots = strcmp(sv_letter(stat, 2).s, "1") != 0;
    sr_frac = g->dots_all ? fmin(1, (double)g->dots / g->dots_all) : 0;
    sr_full = sr_dots && g->dots_all && g->dots >= g->dots_all;
    if (sr_full) {
        char v[16];
        snprintf(v, sizeof v, "%s1", sv_letter(stat, 1).s);     /* SetStageSpinGained */
        sl_replace(&A.level_stats, A.CurrentLevel, S(v));
        if (sr_prize == 2) { if (host.add_shield) host.add_shield(); }
        else Stage.Coins += 25;
    }
}

/* AnimateStageProgress runs when the content is live (0.76 s, popup_anim_at):
 * the stars 0.1 s in and 0.3 s apart, then StartDotProgressAnimation (if
 * cell_dots is shown) 0.3 s after the last star; the bar fills over 1 s
 * (dotProgressTime 1 -> 0, factor 1). In s after sr_t0. */
#define SR_LIVE 0.76
static double results_star_time(int k) { return SR_LIVE + 0.1 + 0.3 * k; }
static double results_dots_start(void) { return results_star_time(sr_stars); }

/* PopupController.Close: the hide animation, then sr_action */
void results_close(const char *action)
{
    if (!sr_open || sr_hide >= 0) return;
    sr_hide = A.TIMER; sr_action = action;
    play_apk_pitch("PopUp", 1.4);
}

/* SaveGameResults for a stage (a win, or a give-up after the death): the
 * level points and the missions into the player's progress, once a run */
static void story_save_results(void)
{
    if (!host.powerups || !story_game() || story_game()->played) return;
    story_end((tm_progress *)host.powerups());
    if (host.powerups_save) host.powerups_save();
}

static void t_game_end(Task *t)    /* GameWin (arg 1) / GameDie (arg 0) */
{
    /* death: ProcessPlayerDeath's Invoke(..., 2.0 s) in every mode (APK
     * 0x9873b4); win: ProcessStageCompleted's Invoke("StageCompleted", 1.0 s)
     * (WebGL func 29486), which then opens the results popup at once */
    if (A.TIMER - t->t < (t->arg ? 1.0 : 2.0)) return;
    t->fn = 0;
    if (strcmp(A.backdrop, "Game")) {
        Stage.CollectedStars = 0;
        Stage.GameTIMER = 0;
        Stage.GameStatus = 1;
        return;
    }
    if (t->arg == 0) {
        /* PSP: no PopupStageDefeat; a declined revive already left for the map */
        if (!rv_declined) revive_open();
        return;
    }
    if (A.UnlockedLevels == A.CurrentLevel) {
        A.UnlockedLevels += 1;
        if (A.UnlockedLevels <= A.level_count) su_queue((int)A.UnlockedLevels);
    }
    if (Stage.CollectedStars > sv_num(sv_letter(sl_item(&A.level_stats, A.CurrentLevel), 1))) {
        char v[16];
        snprintf(v, sizeof v, "%g%s", Stage.CollectedStars, sv_letter(sl_item(&A.level_stats, A.CurrentLevel), 2).s);
        sl_replace(&A.level_stats, A.CurrentLevel, S(v));
    }
    results_open();
    save_progress();
}

static int story_coins_seen, story_end_sent;

/* ResetMap (game): the story stage starts again on the NumPlay rules */
static void ResetMap_Game(void)
{
    if (host.powerups) story_set_loadout((const tm_progress *)host.powerups());
    story_restart();
    rv_declined = 0; rv_open = 0;
    app_game_sounds(story_game(), 1);
    play_sound("LevelEntry");          /* Sounds: when I receive TotM : ResetMap : Game */
    story_coins_seen = (int)story_game()->p.coins;
    story_end_sent = 0;
    Stage.CollectedStars = 0;
    Stage.GameStatus = 0;
    A.TIMER = 0;
    A.GameSpeed = 0.2;
}

/* PopupSaveGame radialBar: img_background grown by 8 (sizeDelta 8, 8) =
 * a Radial_bar mask (12 x 12 sprite, Sliced, 5 px border, mask graphic
 * hidden) over a yellow progressBar of type Filled, Radial360, origin Top,
 * counter-clockwise (WebGL prefab bytes), fillAmount f. The sprite's opaque
 * band is only 2 px: its outer edge sits 4 px outside the popup, leaving a
 * 2 px dark gap between the ring and the yellow background. Drawn by
 * sampling the 9-sliced alpha over the 5 px border band, 1 px steps. */
static const unsigned short rl_radial_bar[5] = {   /* corner cell rows, bit x = col x */
    0x18, 0x1c, 0x0e, 0x07, 0x03
};
static int rl_radial_bar_px(int x, int w)          /* sliced column/row index 0..4 or 5 (middle) */
{
    return x < 5 ? x : x >= w - 5 ? w - 1 - x : 5;
}
static void rl_radial_ring(float f, float hw, float hh, float cy, uint32_t rgb)
{
    int w = (int)(hw * 2), h = (int)(hh * 2), x, y;
    float x0 = RX(0) - hw, y0 = RY(cy) - hh;
    uint32_t c = rl_rgb(rgb);
    if (f <= 0) return;
    for (y = 0; y < h; ++y)
        for (x = 0; x < w; ++x) {
            int sx = rl_radial_bar_px(x, w), sy = rl_radial_bar_px(y, h), on;
            float dx, dy, a;
            if (sx == 5 && sy == 5) { x = w - 6; continue; }   /* skip the hollow middle */
            if (sx == 5) on = sy < 2;                          /* straight edges: 2 px band */
            else if (sy == 5) on = sx < 2;
            else on = (rl_radial_bar[sy] >> sx) & 1;
            if (!on) continue;
            dx = x + 0.5f - hw; dy = y + 0.5f - hh;            /* y grows down */
            a = atan2f(-dx, -dy);                              /* 0 up, +pi/2 left (counter-clockwise) */
            if (a < 0) a += 2 * 3.14159265f;
            if (a / (2 * 3.14159265f) < f) dr_rect(x0 + x, y0 + y, 1, 1, c);
        }
}


static void revive_open(void)
{
    rv_open = 1; rv_start = rv_prev = A.TIMER; rv_time = 0; rv_hide = 0; rv_revived = 0; rv_popsnd = 0; rv_hudsnd = 0;
    rv_end = RV_WAIT;
    rv_type = rv_left() > 0 ? 0 : 3;                /* revivesRest <= 0 -> ScreenType 3 */
}

/* an AnimationClip of 1/12 s sprite keys from the WebGL bundle: frame k
 * shows key 1 for the first two steps, then key k, and key 0 once it ends
 * (ReviveManHappy 8 keys, ReviveManSad 12, ReviveSkull 11) */
static int rv_clip_key(double t, int keys)
{
    int k = (int)(t * 12);
    return k < 2 ? 1 : k < keys ? k : 0;
}

/* PopupSaveGame as SaveGameController runs it (notes in
 * research/revive-popup.md; prefab from the package UI data):
 * - Start: ScreenType 0 (revives left) or 3 (none: GAME OVER); img_background
 *   sizes[type] = 114 x 124 / 114 x 76, its top at y 68, first 300 x 2;
 *   content moved out sideways by 200 (the man block and the buttons from
 *   the right/left, the header from the left, the close button +200).
 * - ShowContent: ScreenMask fade (0.3 s), +0.2 s background on, +0.1 s
 *   PopUp sound and resize to (w - 6, h + 8) in 0.06 s, then to (w, h) with
 *   the content sliding in, 0.06 s (+0.03 s settle); then the radialBar and
 *   the timer (5 s; the bar fills 0 -> 1) or, for type 3, ReviveSkull with
 *   the Game_over sound and Close after 1 s.
 * - Close (X, O, timeout): ReviveManSad + Rescue_no, hide after 1 s.
 *   Save (@200): ReviveManHappy + Rescue_yes, revives - 1, hide after 0.6 s.
 *   Hide: PopUp at pitch 1.4, the show run backwards; after a revive the
 *   player's Resurrect plays reviveAudio (WebGL clip "Revive", APK Revive_2).
 * Content (cells_container, VerticalLayoutGroup middle centre, no spacing):
 * cell_icon 50 (img_player 40 x 40: ReviveManIdle Revive_pop_1..5 at 10 fps;
 * revives_counter; btn_close at the corner), cell_header 30 ("REVIVE" /
 * "GAME OVER" at +5), cell_coins 34 (yellow 70 x 22 "@200"). The PSP has no
 * adverts, so btn_continueVideo (cell_video) is left out. ASSUMED: the
 * cells keep the type-0 top (57) for type 3 too, so the skull takes the
 * man's place (centred, its header would fall under the 76-unit box). */
void draw_revive(void)
{
    char n[24];
    double el = A.TIMER - rv_start, he = rv_hide > 0 ? A.TIMER - rv_hide : -1, k, dim;
    /* PSP layout, compact like the PopupPause: no video cell, so the box is
     * 114 x 92 (prefab 114 x 124); the man at y 45, the header at 14 and the
     * prefab's 70 x 22 coins button centred at -9 (box top 68, bottom -24) */
    float bh = rv_type == 3 ? 76 : 92, bw = 114, bcy, w, h, slide, man_y = 45;
    int waiting = rv_end == RV_WAIT && el >= 0.45 && he < 0;
    /* the timer (Update: only while timeoutActive and no coins shop) */
    if (waiting && rv_type == 0 && !rl_nocoins) rv_time += A.TIMER - rv_prev;
    rv_prev = A.TIMER;
    if (waiting && rv_type == 0 && rv_time >= RV_TIME) {
        rv_time = RV_TIME; rv_end = RV_SAD; rv_t0 = A.TIMER; play_apk("Rescue_no");
    }
    if (rv_type == 3 && rv_end == RV_WAIT && el >= 0.45) {
        rv_end = RV_SKULL; rv_t0 = A.TIMER; play_apk("Game_over");
    }
    /* every give-up (timeout, X, no revives) also runs GiveUp ->
     * GameStateController.PrepareToExit -> GameHudController.FadeOutContent-
     * AndEnableGates: the HUD pulses (0.05 s), waits 0.05 s and hides with
     * PlayPopupSound(1.4) (WebGL reference) */
    if (!rv_hudsnd && (rv_end == RV_SAD || rv_end == RV_SKULL) && A.TIMER - rv_t0 >= 0.05) {
        rv_hudsnd = 1; play_apk_pitch("PopUp", 1.4);
    }
    if (rv_hide <= 0 && rv_end != RV_WAIT && A.TIMER - rv_t0 >= (rv_end == RV_HAPPY ? 0.6 : 1.0)) {
        rv_hide = A.TIMER; he = 0; play_apk_pitch("PopUp", 1.4);
    }
    if (he >= 0.3) {                                   /* hidden: what comes next */
        rv_open = 0;
        if (rv_arcade) {
            rv_result = rv_revived ? 1 : 2;
            if (rv_revived) play_apk("Revive_2");
            return;
        }
        if (rv_revived) {                              /* PlayerController.Resurrect: reviveAudio, save effect */
            Stage.GameStatus = 1; play_apk("Revive_2");
            if (story_game()) arcade_view_save_effect(story_game());
        }
        /* PSP: a give-up goes straight back to the map (LeaveEditor's
         * transition) instead of PopupStageDefeat */
        else { rv_declined = 1; story_save_results(); app_action("LeaveEditor"); }
        return;
    }
    if (!rv_popsnd && el >= 0.3) { rv_popsnd = 1; play_apk("PopUp"); }   /* PlayPopupSound(1) */
    /* time along the show (0 .. 0.45), or backwards along the hide */
    k = he >= 0 ? 0.45 - he * 1.5 : el;
    dim = he >= 0 ? 1 - he / 0.3 : el / 0.3;
    if (dim > 1) dim = 1;
    if (dim < 0) dim = 0;
    glitch_mask(0.784f * (float)dim, (float)dim);
    if (k < 0.2) return;                               /* the background still off */
    bcy = 68 - bh / 2;
    popup_view(popup_fit(bw, bh), bcy);          /* PSP: the box centred on the screen */
    if (k < 0.3) { w = 300; h = 2; }
    else if (k < 0.36) { float p = (float)((k - 0.3) / 0.06); w = 300 + (bw - 6 - 300) * p; h = 2 + (bh + 8 - 2) * p; }
    else if (k < 0.42) { float p = (float)((k - 0.36) / 0.06); w = bw - 6 + 6 * p; h = bh + 8 - 8 * p; }
    else { w = bw; h = bh; }
    popup_bg(w, h, bcy);
    if (k < 0.36) return;                              /* the content still out at +-200 */
    slide = k < 0.42 ? (float)(200 * (1 - (k - 0.36) / 0.06)) : 0;
    if (rv_type == 0 && k >= 0.45 && he < 0)
        rl_radial_ring((float)(rv_time / RV_TIME), bw / 2 + 4, bh / 2 + 4, bcy, RL_YELLOW);
    /* cell_icon: the man (or the skull), from the right */
    if (rv_type == 3) {
        int key = rv_end == RV_SKULL ? rv_clip_key(A.TIMER - rv_t0, 11) : 1;
        snprintf(n, sizeof n, "GameOver_%d", key + 1);
    } else if (rv_end == RV_HAPPY) snprintf(n, sizeof n, "Revive_%d", rv_clip_key(A.TIMER - rv_t0, 8) + 1);
    else if (rv_end == RV_SAD) snprintf(n, sizeof n, "Give_up_%d", rv_clip_key(A.TIMER - rv_t0, 12) + 1);
    else snprintf(n, sizeof n, "Revive_pop_%d", 1 + (int)(el * 10) % 5);
    rl_sprite(n, slide, man_y, 1, RL_YELLOW);
    if (rv_type == 0) {
        /* revives_counter at (17, -19) of the icon, pivot (0, 0), 13 x 13 */
        dr_rect(fm_floorf(RX(17 + slide)), RY(man_y - 19 + 13), 13, 13, rl_rgb(0x000000));
        snprintf(n, sizeof n, "%d", rv_left());
        rl_text(n, 17 + slide + 6.5f + 0.5f, man_y - 19 + 6.5f, 1, RL_YELLOW);
        ui_click_zone((47 + slide) / RES_SCALE, 58 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "ReviveNo",
                      waiting && !rl_nocoins);
        rl_sprite("Close", 47 + slide, 58, 1, 0x000000);
    }
    rl_text(rv_type == 3 ? tr_or("str.gameOver", "GAME OVER") : tr_or("str.revive", "REVIVE"), -slide, 14, 1, 0x000000);
    if (rv_type == 0)                                  /* cell_coins */
        rl_button(-slide, -20, 70, 22, RL_YELLOW, coins_label("@", tm_eco.revive_cost), "ReviveCoins",
                  waiting && !rl_nocoins);
    if (rl_nocoins) draw_nocoins();
}

/* PopupSaveGame for the arcade run (arcade_mode.c): the same pointer as the
 * story's popups (main.c: D-pad focus or stick cursor, X held = touch),
 * O closes (the NoCoins popup first, then ReviveNo). */
void app_arcade_revive_open(int revives_left, double coins, int (*revive)(void))
{
    ui_input(-1000, -1000, 0, 0);       /* no stale press from the menus */
    rv_arcade = 1; rv_arcade_left = revives_left; rv_arcade_revive = revive; rv_result = 0;
    rl_nocoins = 0;
    Stage.Coins = coins;
    revive_open();
}

int app_arcade_revive_frame(double dt, float mx, float my, int down, int o)
{
    if (dt > 0.1) dt = 0.1;
    A.TIMER += dt;
    if (rv_result) { int r = rv_result; rv_arcade = 0; rv_result = 0; return r; }
    ui_input(mx, my, down, app_action);
    click_sound();
    if (o) app_action("ClosePopUp");
    return 0;
}

void app_arcade_revive_draw(void)
{
    if (rv_open) draw_revive();
    app_draw_hints();
    popup_view(1, 0);
}


void app_arcade_pause_open(void)
{
    ui_input(-1000, -1000, 0, 0);       /* no stale press from the run */
    pz_arcade = 1; pz_open = 1; pz_result = 0; pz_count = 0;
    rl_nocoins = 0;
}

/* the story's t_resume timing for the arcade: 3 at once, 2 and 1 then play */
int app_arcade_pause_frame(double dt, float mx, float my, int down, int close)
{
    if (dt > 0.1) dt = 0.1;
    A.TIMER += dt;
    if (pz_count == 3 && pz_end - A.TIMER < 1.67) { pz_count = 2; resume_tick(2); }
    if (pz_count == 2 && pz_end - A.TIMER < 0.83) { pz_count = 1; resume_tick(1); }
    if (pz_count == 1 && pz_end - A.TIMER < 0.01) { play_sound("Resume0"); pz_count = 0; pz_result = 1; }
    if (pz_result) { int r = pz_result; pz_arcade = 0; pz_result = 0; return r; }
    if (!pz_open) return 0;
    ui_input(mx, my, down, app_action);
    click_sound();
    if (close) app_action("ClosePopUp");
    return 0;
}

int app_arcade_pause_counting(void) { return pz_count != 0; }

void app_arcade_pause_draw(void)
{
    if (pz_open) draw_pause();
    if (pz_count) hud_countdown(pz_count);
    app_draw_hints();
    popup_view(1, 0);
}

/* PopupPause (webgl_ui_dump.py PopupPause): Pop_up 114 x 94, cells_container
 * centred (VerticalLayoutGroup middle centre, no spacing): cell_header 20
 * ("PAUSE", btn_close at -10, -10, line at the bottom), cell_settings 34
 * (HorizontalLayoutGroup spacing 10: btn_music, btn_sound 20 x 20 with
 * Icon_music/Icon_sound on/off 14 x 12; a line at the cell bottom outside the
 * layout), cell_actions 40 (spacing 5: btn_exit Exit, btn_replay Restart,
 * btn_resume Play, 30 x 26). Every ButtonExt is yellow at runtime. The stage
 * number and the reference #Pause rows (hd graphics, map size) are gone. */
void draw_pause(void)
{
    int ok = !rl_nocoins;
    glitch_mask(0.784f, 1);
    popup_view(popup_fit(114, 94), 0);
    rl_sliced("Pop_up", RX(-57), RY(47), 114, 94, 2, 2, 2, 2, RL_YELLOW);
    rl_text(tr_or("str.pause", "PAUSE"), 0, 37, 1, 0x000000);
    ui_click_zone(47 / RES_SCALE, 37 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "PauseResume", ok);
    rl_sprite("Close", 47, 37, 1, 0x000000);
    rl_line(0, 27, 100);
    rl_icon_button(-30, 0, 20, 20, app_setting("music") ? "Icon_music_on" : "Icon_music_off", 0x000000,
                   "ToogleMusic", ok);
    rl_icon_button(0, 0, 20, 20, app_setting("effects") ? "Icon_sound_on" : "Icon_sound_off", 0x000000,
                   "ToogleEffects", ok);
    /* PSP addition: the frame rate, 60 or 30 (Settings' "60 fps") */
    rl_button(30, 0, 20, 20, RL_YELLOW, app_setting("60 fps") ? "60" : "30", "Toogle60fps", ok);
    rl_line(0, -7, 100);
    rl_icon_button(-35, -40, 30, 26, "Exit", 0xffffff, "LeaveEditor", ok);
    rl_icon_button(0, -40, 30, 26, "Restart", 0xffffff, "GameRestart", ok);
    rl_icon_button(35, -40, 30, 26, "Play", 0x000000, "PauseResume", ok);
}

/* PopupStageInfo (webgl_ui_dump.py), 144 x 164 Pop_up, cells from the top:
 * cell_header 20 ("STAGE n", btn_close at -10, -10, line 128 at the bottom),
 * cell_stars 40 (Star_big_1 unearned / Star_big_2 earned, 20 x 26 at -22/0/22, +3),
 * cell_description 32 (line 128 at its top with a 7 px yellow gap and the
 * AllDotsIndicator dot in the middle; the text at +1), cell_shield 30 (line at
 * its top, Shield_medium 20 x 20 at (-54, -2) with the black count box at its
 * bottom right, "PROTECT YOURSELF / FROM CRASHING / FOR 30 SEC." left at -41,
 * btn_buySields 48 x 20 at (40, -2): a free-by-video button in WebGL, here the
 * yellow Button "@200"), cell_btnPlay 42 (btn_play yellow 80 x 26 at +2). */
void draw_stage_info(void)
{
    char t[128];
    tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
    int sh = pr ? pr->shields : 0, i, st, w, ok;
    SV stat = sl_item(&A.level_stats, A.CurrentLevel);
    popup_anim pa;
    float x;
    int big = popup_get_scale() == 2;
    float bw = big ? 180 : 144, bh = big ? 132 : 164;
    if (popup_anim_at(A.TIMER - si_t0, si_hide >= 0 ? A.TIMER - si_hide : -1, bw, bh, 5, &pa)) {
        si_open = 0;                                   /* StageInfoController.DestroyPopup */
        if (si_play) task_start(t_start_game, 0);
        return;
    }
    if (!si_snd && A.TIMER - si_t0 >= 0.4) { si_snd = 1; play_apk("PopUp"); }
    ok = pa.live && !rl_nocoins && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (!pa.bg) return;
    popup_view(popup_fit(bw, bh), 0);
    popup_bg(pa.w, pa.h, 0);
    if (big) {
        /* compact x2: the same five cells in 180 x 132 logical units, doubled */
        /* cell_header: 66 .. 50 */
        x = pa.dx[0];
        if (lang_current()) tr_int(t, sizeof t, "str.stageValue", (long)A.CurrentLevel);
        else snprintf(t, sizeof t, "STAGE %g", A.CurrentLevel);
        rl_text(t, x, 58, 1, 0x000000);
        ui_click_zone((80 + x) / RES_SCALE, 58 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "StageInfoClose", ok);
        rl_sprite("Close", 80 + x, 58, 1, 0x000000);
        rl_line(x, 50, 164);
        /* cell_stars: 50 .. 20 */
        x = pa.dx[1];
        st = (int)sv_num(sv_letter(stat, 1));
        for (i = 0; i < 3; ++i) rl_sprite(i < st ? "Star_big_2" : "Star_big_1", -22 + 22 * i + x, 33, 1, RL_YELLOW);
        /* cell_description: 20 .. -6 */
        x = pa.dx[2];
        rl_line(x, 17, 164);
        dr_rect(RX(-3.5f + x), RY(17), 7, 1, rl_rgb(RL_YELLOW));
        rl_sprite("AllDotsIndicator", x, 16.5f, 1, 0x000000);
        rl_text2(!strcmp(sv_letter(stat, 2).s, "1") ? tr_or("str.dotsCollected", "DOTS COLLECTED")
                 : stage_prize(A.CurrentLevel) == 2 ? tr_or("str.bonusDescription.2", "COLLECT ALL DOTS AT STAGE\nTO GET FREE SHIELD")
                 : tr_or("str.bonusDescription.1", "COLLECT ALL DOTS AT STAGE\nTO GET FREE COINS"),
                 x, 2, 0x000000);
        /* cell_shield: -9 .. -33 */
        x = pa.dx[3];
        rl_line(x, -9, 164);
        rl_sprite("Shield_medium", -68 + x, -23, 1, RL_YELLOW);
        snprintf(t, sizeof t, "%d", sh);
        w = rl_text_w(t, 1) + 3;
        dr_rect(RX(-58 + x) - w, RY(-24), (float)w, 9, rl_rgb(0x000000));
        rl_text(t, -58 + x - w / 2.0f + 0.5f, -28.5f, 1, RL_YELLOW);
        if (lang_current()) snprintf(t, sizeof t, "%s\n%d %s", tr("str.shield"), tm_eco.shield_secs, tr("str.seconds"));
        else snprintf(t, sizeof t, "PROTECTS\nFROM CRASH\nFOR %d SEC.", tm_eco.shield_secs);
        rl_text_left(t, -56 + x, -23, 8, 0x000000);
        rl_button(58 + x, -33, 48, 20, RL_YELLOW, sh >= tm_eco.shields_max ? tr_or("str.btn.upgrade.max", "MAX") : coins_label("@", tm_eco.shield_cost),
                  "StageInfoBuy", ok && sh < tm_eco.shields_max);
        /* cell_btnPlay: bottom margin 3 */
        rl_button(pa.dx[4], -63, 80, 26, RL_YELLOW, tr_or("str.play", "PLAY"), "StageInfoPlay", ok);
        if (rl_nocoins) draw_nocoins();
        return;
    }
    /* cell_header: 82 .. 62 */
    x = pa.dx[0];
    if (lang_current()) tr_int(t, sizeof t, "str.stageValue", (long)A.CurrentLevel);
    else snprintf(t, sizeof t, "STAGE %g", A.CurrentLevel);
    rl_text(t, x, 72, 1, 0x000000);
    ui_click_zone((62 + x) / RES_SCALE, 72 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "StageInfoClose", ok);
    rl_sprite("Close", 62 + x, 72, 1, 0x000000);
    rl_line(x, 62, 128);
    /* cell_stars: 62 .. 22 */
    x = pa.dx[1];
    st = (int)sv_num(sv_letter(stat, 1));
    /* prefab: all three default to Star_big_1 (black); the earned ones switch to Star_big_2 */
    for (i = 0; i < 3; ++i) rl_sprite(i < st ? "Star_big_2" : "Star_big_1", -22 + 22 * i + x, 45, 1, RL_YELLOW);
    /* cell_description: 22 .. -10 */
    x = pa.dx[2];
    rl_line(x, 22, 128);
    dr_rect(RX(-3.5f + x), RY(22), 7, 1, rl_rgb(RL_YELLOW));
    rl_sprite("AllDotsIndicator", x, 21.5f, 1, 0x000000);
    /* str.bonusDescription.<get_prizeIndex>: 1 coins, 2 shield (WebGL hides
     * the cell once the prize was taken; kept here as "collected") */
    rl_text2(!strcmp(sv_letter(stat, 2).s, "1") ? tr_or("str.dotsCollected", "DOTS COLLECTED")
             : stage_prize(A.CurrentLevel) == 2 ? tr_or("str.bonusDescription.2", "COLLECT ALL DOTS AT STAGE\nTO GET FREE SHIELD")
             : tr_or("str.bonusDescription.1", "COLLECT ALL DOTS AT STAGE\nTO GET FREE COINS"),
             x, 6 + 1, 0x000000);
    /* cell_shield: -10 .. -40 */
    x = pa.dx[3];
    rl_line(x, -10, 128);
    rl_sprite("Shield_medium", -54 + x, -27, 1, RL_YELLOW);
    snprintf(t, sizeof t, "%d", sh);
    w = rl_text_w(t, 1) + 3;
    dr_rect(RX(-44 + x) - w, RY(-37) - 9, (float)w, 9, rl_rgb(0x000000));
    rl_text(t, -44 + x - w / 2.0f + 0.5f, -37 + 4.5f, 1, RL_YELLOW);
    /* other languages: the shield's name and time (the APK's description is too wide here) */
    if (lang_current()) snprintf(t, sizeof t, "%s\n%d %s", tr("str.shield"), tm_eco.shield_secs, tr("str.seconds"));
    else snprintf(t, sizeof t, "PROTECTS\nFROM CRASH\nFOR %d SEC.", tm_eco.shield_secs);
    rl_text_left(t, -42 + x, -27, 8, 0x000000);   /* (WebGL text is narrower than this pixel font: shortened) */
    rl_button(40 + x, -27 - 10, 48, 20, RL_YELLOW, sh >= tm_eco.shields_max ? tr_or("str.btn.upgrade.max", "MAX") : coins_label("@", tm_eco.shield_cost),
              "StageInfoBuy", ok && sh < tm_eco.shields_max);
    /* cell_btnPlay: -40 .. -82 */
    rl_button(pa.dx[4], -59 - 13, 80, 26, RL_YELLOW, tr_or("str.play", "PLAY"), "StageInfoPlay", ok);
    if (rl_nocoins) draw_nocoins();
}
/* PopupStageResults (prefab from webgl_ui_dump.py; state and rules at
 * results_open): Pop_up 114 wide, as high as its active cells (header 20,
 * clear 20, stars 30, dots 30, nextStage 40), centred. Timeline from sr_t0:
 * the stars (StageStarEffect + n_star clip), the DotProgress loop and the bar
 * fill, and when every dot was collected AllDotsCollected, then
 * ShowNodePrize: 0.5 s, the DotsProgress bar to x -6 (easeOut 0.1 s), to +200
 * (linear 0.1 s) and hidden; lbl_prize ("+25 @" / "+1 ^") from -200 to +6
 * (0.1 s) and 0 (0.1 s); then PlayBuySound (the coins were already added).
 * The bar: Progress_bar_back black 80 x 8, Progress_bar yellow 78 x 6, and a
 * black pixel cover over it whose left edge (offsetMin.x) moves from 0 to
 * 63 * collected / total; the 16 x 20 prize icon covers the last 15 units.
 * Not ported: the close button's remote-settings delay (_btnCloseDelay), the
 * prize icon's BlinkGreenYellow Animator (its clip holds one constant
 * colour, the icon's own yellow), the first-run tutorial hand. */
static void results_events(double tt)
{
    int k;
    for (k = 0; k < sr_stars; ++k)
        if (!(sr_ev & 1 << k) && tt >= results_star_time(k)) {
            char n[16];
            sr_ev |= 1 << k;
            sa_fx_t[k] = sr_t0 + results_star_time(k);
            snprintf(n, sizeof n, "%d_star", k + 1);   /* the original's clips */
            play_apk(n);
        }
    if (!sr_dots) return;
    tt -= results_dots_start();
    if (!(sr_ev & 0x08) && tt >= 0) { sr_ev |= 0x08; play_sound("DotProgress"); }
    if (!sr_full) return;
    if (!(sr_ev & 0x10) && tt >= 1) { sr_ev |= 0x10; play_sound("AllDotsCollected"); }
    if (!(sr_ev & 0x20) && tt >= 1.5 + 0.4) { sr_ev |= 0x20; play_sound("Buy"); }
}

void draw_results(void)
{
    popup_anim pa;
    double tt = A.TIMER - sr_t0;
    int big = popup_get_scale() == 2, compact_dots = big && sr_dots;
    float bh = compact_dots ? 132 : (sr_dots ? 140 : 110), top = bh / 2, x, y;
    int cells = sr_dots ? 5 : 4, i, ok;
    if (popup_anim_at(tt, sr_hide >= 0 ? A.TIMER - sr_hide : -1, 114, bh, cells, &pa)) {
        sr_open = 0;                                   /* DestroyPopup */
        stars_effect(NULL, 0);
        if (sr_action) app_action(sr_action);
        return;
    }
    if (!sr_snd && tt >= 0.4) { sr_snd = 1; play_apk("PopUp"); }
    results_events(tt);
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    stars_effect(&se_results, pa.stripes);
    ui_flush();
    if (!pa.bg) return;
    popup_view(popup_fit(114, bh), 0);
    popup_bg(pa.w, pa.h, 0);
    /* cell_header */
    {
        char t[24];
        x = pa.dx[0]; y = top - 10;
        if (lang_current()) tr_int(t, sizeof t, "str.stageValue", (long)A.CurrentLevel);
        else snprintf(t, sizeof t, "STAGE %g", A.CurrentLevel);
        rl_text(t, x, y, 1, 0x000000);
        ui_click_zone((47 + x) / RES_SCALE, y / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "ResultsClose", ok);
        rl_sprite("Close", 47 + x, y, 1, 0x000000);
    }
    /* cell_clear: lbl_clear at +4, img_line 100 at the bottom */
    x = pa.dx[1]; y = top - 30;
    rl_text(tr_or("str.clear", "CLEAR"), x, y + 4, 1, 0x000000);
    rl_line(x, top - 40, 100);
    /* cell_stars: ImageStar1..3 at (-22/0/22, -1); the earned one after its effect */
    x = pa.dx[2]; y = top - 56;
    for (i = 0; i < 3; ++i) {
        int f = sa_fx_frame(i);
        rl_sprite(sa_fx_t[i] >= 0 && f < 0 ? "Star_big_2" : "Star_big_1", -22 + 22 * i + x, y, 1, RL_YELLOW);
        if (f >= 0) {
            char n[16];
            snprintf(n, sizeof n, "Star_get_%d", f + 1);
            rl_sprite(n, -22 + 22 * i + x, y, 1, 0x000000);
        }
    }
    /* cell_dots: header_dots line at +6, DotsProgress 80 x 8 bottom at -13,
     * lbl_prize at -9 */
    if (sr_dots) {
        float c = compact_dots ? top - 84 : top - 85, bx = 0, px = 0, fill;
        int bar = 1, prize = 0;
        double td = tt - results_dots_start(), ts = td - 1.5;
        x = pa.dx[3];
        rl_header(tr_or("str.dotsCollected", "DOTS COLLECTED"), x, c + 6);
        if (sr_full && ts >= 0) {
            if (ts < 0.1) bx = tw(ts, 0, 0.1, 0, -6);
            else if (ts < 0.2) bx = (float)(-6 + 206 * (ts - 0.1) / 0.1);
            else bar = 0;
            if (ts >= 0.2) {
                prize = 1;
                px = ts < 0.3 ? (float)(-200 + 206 * (ts - 0.2) / 0.1) : ts < 0.4 ? (float)(6 - 6 * (ts - 0.3) / 0.1) : 0;
            }
        }
        if (bar) {
            bx += x;
            fill = (float)(63 * sr_frac * (td < 0 ? 0 : td > 1 ? 1 : td));
            rl_sliced("Progress_bar_back", RX(bx - 40), RY(c - 5), 80, 8, 2, 2, 2, 2, 0x000000);
            rl_sliced("Progress_bar", RX(bx - 39), RY(c - 6), 78, 6, 2, 2, 2, 2, RL_YELLOW);
            dr_rect(RX(bx - 39 + fill), RY(c - 6), 78 - fill, 6, rl_rgb(0x000000));
            rl_sprite(sr_prize == 2 ? "Bonus_Shield" : "Bonus_Coin", bx + 32, c - 9, 1, RL_YELLOW);
        }
        if (prize) rl_text(sr_prize == 2 ? "+1 ^" : "+25 @", px + x, c - 9, 1, 0x000000);
    }
    /* cell_nextStage: btn_nextStage 88 x 26 centred */
    rl_button(pa.dx[cells - 1], compact_dots ? -top + 2 : -top + 20 - 13, 88, 26, RL_YELLOW,
              tr_or("str.nextStage", "NEXT STAGE"), "ResultsNext", ok);
}

/* ------------------------------------------------------------ Game */
/* GameController.ShakeGame(4, false) on the player's death (APK 0x985b58,
 * coroutine MoveNext 0xcb7974): the game transform turns towards +-4, -+3,
 * +-2, -+1 degrees (start sign random) at a * 10 degrees a second, each
 * step until within 0.1, then back to 0 at 10 degrees a second. */
static struct { int on, a, sign; double cur, prev; } shake;

static void shake_start(void)
{
    shake.on = 1; shake.a = 4; shake.sign = rand() & 1 ? -1 : 1; shake.cur = 0; shake.prev = A.TIMER;
}

static float shake_angle(void)
{
    double dt = A.TIMER - shake.prev, step;
    shake.prev = A.TIMER;
    if (!shake.on) return 0;
    if (dt > 0.1) dt = 0.1;
    if (shake.a > 0) {
        double target = shake.a * shake.sign;
        if (fabs(target - shake.cur) > 0.1) {
            step = dt * shake.a * 10;
            shake.cur = fabs(target - shake.cur) <= step ? target : shake.cur + (target > shake.cur ? step : -step);
        } else { shake.a -= 1; shake.sign = -shake.sign; }
    } else {
        step = dt * 10;
        if (fabs(shake.cur) <= 0.1 || fabs(shake.cur) <= step) { shake.cur = 0; shake.on = 0; }
        else shake.cur += shake.cur > 0 ? -step : step;
    }
    return (float)shake.cur;
}

void draw_game(void)
{
    if (behind_black()) return;
    if (host.draw_story) {
        int32_t ex, ey;
        story_entry(&ex, &ey);
        arcade_view_set_story(1, A.TIMER, ex, ey, Stage.GameStatus >= 5);
        ui_flush();
        dr_scene_rotation(-(shake_angle() + arcade_view_shake(story_game())));   /* Unity z is anticlockwise */
        host.draw_story(Stage.MapZoom);
        ui_flush();
        dr_scene_rotation(0);
        arcade_view_set_story(0, 0, 0, 0, 0);
    }
    /* (the reference's in-level timers are removed on the maintainer's request)
     * PSP: the mask (bottom edge 56 px) covers a fifth of the landscape screen
     * (a sliver of the portrait one), where a stage's movers come and go
     * (stage 41), so on the stages it keeps its height but is half transparent:
     * what moves under the coin and star row stays in sight */
    hud_mask_top(56, 50);
    /* the same ScreenHud as the arcade: BlockCoins top left, BtnShield
     * bottom left ([] or /\ uses a shield on PSP) */
    hud_coins(Stage.Coins > 0 ? (unsigned)Stage.Coins : 0);
    hud_powerup_bars(story_game());
    hud_shield(story_game(), (unsigned)(story_shields() > 0 ? story_shields() : 0));
    hud_powerup_name(story_game());
    {   /* ScreenHud BlockTop: MaskTop, block_stars (0, -12): Star1..3 Star_small 10 x 10 at x -10, 0, 10,
         * GameHudController.UpdateStars: index < collected yellow, the others GameController.activeColor
         * (the walls' colour here); BtnPause (-5, -12) 14 x 14 pivot right */
        int i;
        for (i = 0; i < 3; ++i)
            rl_sprite("Star_small", (i - 1) * 20.0f, 136 - 24, 2, i < Stage.CollectedStars ? RL_YELLOW : arcade_view_wall_rgb());
        ui_click_zone((240 - 10 - 14) / RES_SCALE, (136 - 24) / RES_SCALE, 40 / RES_SCALE, 40 / RES_SCALE, "GamePause",
                      menu_clickable() && (Stage.GameStatus == 0 || Stage.GameStatus == 1) && A.TIMER > 2);
        rl_sprite("Pause_button", 240 - 10 - 14, 136 - 24, 2, RL_YELLOW);
    }
    /* a win or a death (GameStatus 5 / 6) draws nothing here: the original's
     * PlayerDeathEffect is arcade_view's FX_DEATH and the BlinkGame background
     * blink (blink_rgb; yellow on exit, green on death) the rest */
    if (Stage.GameStatus > 1 && Stage.GameStatus <= 4) hud_countdown((int)Stage.GameStatus - 1);
}

/* ------------------------------------------------------------ the stage's broadcasts */
/* PopupSaveGame BtnExitPressed -> Close: man Sad, Rescue_no, hide after 1 s */
void revive_no(void)
{
    if (!rv_open || rv_type != 0 || rv_end != RV_WAIT || A.TIMER - rv_start < 0.45) return;
    rv_end = RV_SAD; rv_t0 = A.TIMER; play_apk("Rescue_no");
}

/* BtnSaveCoinsPressed -> Save: man Happy, Rescue_yes, hide after 0.6 s */
void revive_coins(void)
{
    if (!rv_open || rv_type != 0 || rv_end != RV_WAIT || A.TIMER - rv_start < 0.45) return;
    if (Stage.Coins < tm_eco.revive_cost) { rl_nocoins = 1; return; }
    if (rv_arcade ? rv_arcade_revive() : story_revive()) {
        Stage.Coins -= tm_eco.revive_cost;          /* the arcade's tm_revive paid its own wallet */
        rv_end = RV_HAPPY; rv_t0 = A.TIMER; rv_revived = 1;
        play_apk("Buy"); play_apk("Rescue_yes");   /* UI.PlayBuySound, then Save */
        if (rv_arcade) --rv_arcade_left;
        else {
            save_progress();
            task_stop_all(t_game_end);
            story_end_sent = 0;
        }
    }
}

#ifdef TOTM_BOOT_TEST
static int ieq(const char *a, const char *b) { return sv_eq(S(a), S(b)); }

int stage_test(const char *b)
{
    if (ieq(b, "TestReviveShow")) { revive_open();
    } else if (ieq(b, "TestReviveShow3")) { revive_open(); rv_type = 3;
    } else if (ieq(b, "TestReviveHide")) { rv_open = 0;
    } else if (ieq(b, "TestShake")) { shake_start();
    } else if (ieq(b, "TestDie")) {      /* a real story death (tm_hurt, no shield) */
        tm_game *g = story_game();
        g->pw_time[PW_SHIELD] = 0;
        tm_hurt(g, g->x, g->y);
    } else if (ieq(b, "TestUndie")) {    /* back to play after TestDie (tests only) */
        tm_game *g = story_game();
        task_stop_all(t_game_end);
        g->alive = 1; g->ev_dead = 0; story_end_sent = 0;
        Stage.GameStatus = 1;
    } else if (ieq(b, "TestWin")) {      /* a stage exit: ev_won as at T_EXIT, then GameWin */
        story_game()->ev_won = 1; story_end_sent = 1; story_save_results();
        app_action("GameWin");
    } else if (ieq(b, "TestStars3")) { story_game()->stars = 3; Stage.CollectedStars = 3; sr_stars = 3;   /* the win popup's three star effects */
    } else if (ieq(b, "TestNodePrize")) {   /* the win popup's dots -> prize slide, 0.2 s in */
        sr_dots = sr_full = 1; sr_frac = 1; sr_ev = 0xff & ~0x20;
        sr_t0 = A.TIMER - (results_dots_start() + 1.5 + 0.2);
    } else return 0;
    return 1;
}
#endif

int revive_arcade(void) { return rv_arcade; }
int revive_waiting(void) { return rv_type == 0 && rv_end == RV_WAIT; }   /* the coins offer answers */

/* resumegame: the 3-2-1, then back to the game */
void stage_resume(void)
{
    resume_status = Stage.GameStatus + 2;
    task_start(t_resume, A.TIMER + 2.5);
}

/* PopupPause close / resume: back to the game through the 3-2-1 */
void pause_resume(void)
{
    if (!pz_open) return;
    pz_open = 0;
    if (pz_arcade) { pz_end = A.TIMER + 2.5; pz_count = 3; resume_tick(3); return; }
    stage_resume();
}

/* the pause button's own condition (the PSP START/O keys call this
 * directly): not during the 3-2-1 resume, the win/die or the start */
void game_pause(void)
{
    if (A.PopUp || A.DisplayProgress >= 0.5 || !(Stage.GameStatus == 0 || Stage.GameStatus == 1) ||
        A.TIMER <= 2)
        return;
    if (pz_open || si_open || rv_open) return;
    pz_open = 1;                   /* WebGL PopupPause instead of the reference #Pause */
    Stage.GameStatus -= 2;               /* -2 / -1: paused (the step and UseShield want 0 / 1) */
    audio_hold_all(1);             /* PauseGame -> PauseAllSounds (app_game_sounds_pause) */
}

/* PopupPause over the arcade run: restart (2) / exit (3) go back to it */
int pause_arcade_close(int result)
{
    if (!pz_arcade) return 0;
    pz_open = 0; pz_result = result;
    return 1;
}

void pause_arcade_reset(void) { pz_arcade = pz_open = pz_result = pz_count = 0; }

void stage_restart(void)           /* GameRestart */
{
    A.PopUp = 0; pz_open = 0;
    audio_hold_all(-1);
    task_start(t_restart, 0);
}

void stage_leave(void)             /* LeaveEditor: back to Home */
{
    A.PopUp = 0; pz_open = 0;
    audio_hold_all(-1);
    task_stop_all(t_resume);
    task_start(t_leave, 0);
}

void stage_end(int win)            /* GameWin / GameDie */
{
    task_stop_all(t_resume);   /* it would restore the play status afterwards */
    /* (Exit / PlayerDie were played by the rules' sound hook at the moment itself) */
    Stage.GameStatus = win ? 5 : 6;
    if (!win) shake_start();       /* ProcessPlayerDeath: ShakeGame(4, false) */
    task_start(t_game_end, win);
}

void stage_next(void) { task_start(t_next_level, 0); }   /* HomeNextLevel */
void ns_reset(void) { ns_stage = 0; }

/* each frame on the Game backdrop: the arrows start and steer the run, the
 * coins and stars follow it, its end is broadcast once */
void stage_step(double dt, const int arrows[4])
{
    if (Stage.GameStatus == 0 && A.PopUp == 0 && (arrows[0] || arrows[1] || arrows[2] || arrows[3]))
        Stage.GameStatus = 1;
    static int prev[4];
    int k, dir = -1;
    tm_game *g = story_game();
    for (k = 0; k < 4; ++k) {
        if (arrows[k] && !prev[k]) dir = k == 0 ? 2 : k == 1 ? 3 : k == 2 ? 0 : 1;
        prev[k] = arrows[k];
    }
    if (Stage.GameStatus >= 0 && Stage.GameStatus <= 1 && A.PopUp == 0 && story_active()) {
        g->view_half = arcade_view_half(Stage.MapZoom);   /* the monkeys hang from the shown top */
        story_step(dt, dir);
        /* a shield used in the stage leaves the shop inventory */
        tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
        if (pr && pr->shields != story_shields()) {
            pr->shields = (uint8_t)story_shields();
            if (host.powerups_save) host.powerups_save();
        }
    }
    if ((int)g->p.coins != story_coins_seen) {
        Stage.Coins += (int)g->p.coins - story_coins_seen;
        story_coins_seen = (int)g->p.coins;
    }
    Stage.CollectedStars = g->stars;
    if (!story_end_sent && (g->ev_won || (g->ev_dead && !g->reviving))) {
        story_end_sent = 1;
        if (g->ev_won) story_save_results();
        app_action(g->ev_won ? "GameWin" : "GameDie");
    }
}
