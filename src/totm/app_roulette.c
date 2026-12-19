/* The TotM chest popup (app_roulette.c): the chest, the wheel, the prize,
 * the free-chest cooldown and PopupNoCoins. */
#include "app_roulette.h"
#include "app.h"
#include "app_audio.h"
#include "app_draw.h"
#include "app_popup.h"
#include "app_save.h"
#include "app_screen.h"
#include "host.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include "common/mask.h"
#include "arcade/game.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* the roulette's state (its code is further down) */
int roulette_open;
static tm_wheel wheel;
static tm_progress wheel_p;
static uint32_t wheel_rng = 0x5eed1234u;
/* DataManager's freeSpins / freeSpinTimestamp (WebGL): at most one free chest;
 * when it is used the clock starts, and 14400 s of real time later
 * (spinCooldown) it is free again. chest_wait is the time left, for the text. */
static double chest_wait;
int chest_free = 1;
long long chest_stamp;         /* time() when the cooldown started */
int rl_nocoins;                /* PopupNoCoins over the chest panel */

/* ------------------------------------------------------------ the roulette
 * The original game's chest popup (PopupRoulette prefab of the Android APK,
 * research/roulette.md): drawn at one PSP pixel per canvas unit, as the
 * original's 284-unit-high canvas is about the PSP's 272 rows. Three panels
 * take turns in the middle, as on the phone: the chest (CHEST, the chest, the
 * free-chest text, OPEN, CANCEL), the wheel, the prize (YOU WON, CLAIM). The
 * spin is NumPlay's port of SpinWheel/FixedUpdate (arcade/progress.c). */

enum { RL_CHEST, RL_WHEEL, RL_REWARD };
static int rl_panel, rl_leaving, rl_close_after;
/* the chest panel opens and closes like the other popups (popup_anim_at, maintainer 2026-12-03) */
static double rl_pop_t0 = -1, rl_pop_hide = -1;
/* slide 0..1 into place; hold: after the stop; arrow: the pointer's swing (degrees);
 * unlock: the reward's Unlock sound countdown */
static double rl_slide = 1, rl_hold, rl_arrow, rl_unlock;
/* the stopped sector's BlinkGreenYellow start; the reward's StarsEffect start */
static double rl_blink_t0 = -1, rl_stars_t0 = -1;
static int rl_prize_kind, rl_prize_amount;          /* 0 coins, 1 mask, 3 shield */
static int rl_prize_mask;                           /* the mask won (tm_masks index) */


/* mask i's idle frame `frame` as a shop / prize icon centred on canvas (x, y): about 28 px high at a whole
 * number of pixels an art pixel, yellow (GameSettings._yellowColor, the mask's own colour if it has one), dim
 * when not owned */
void mask_icon(int i, int frame, float x, float y, int dim)
{
    const ResSprite *m = res_sprite_at(mask_sprite(i, TM_MASK_IDLE, frame));
    uint32_t rgb = i >= 0 && i < tm_mask_count && tm_masks[i].custom_color ? tm_masks[i].main_rgb : RL_YELLOW;
    float k;
    if (!m || !m->w) return;
    k = fm_floorf(28.0f / ((float)m->h / m->res) + 0.5f) / m->res;
    if (k <= 0) k = 1.0f / m->res;
    dr_page(m->page);
    dr_sprite(m->x, m->y, m->w, m->h, fm_floorf(RX(x) - m->w * k / 2), fm_floorf(RY(y) - m->h * k / 2),
              m->w * k, m->h * k, res_pen_rgba(rgb, dim ? 50 : 0));
}

/* get_freeSpins: freeSpins <= 0 and a whole cooldown since the stamp ->
 * freeSpins = min(1, ...), the stamp moves on by whole cooldowns */
static void chest_update(void)
{
    long long now = (long long)time(NULL), el;
    int changed = 0;
    if (now < chest_stamp) { chest_stamp = now; changed = 1; }   /* the clock was turned back */
    el = now - chest_stamp;
    if (!chest_free && el >= TM_CHEST_WAIT) {
        chest_free = 1;
        chest_stamp += el / TM_CHEST_WAIT * TM_CHEST_WAIT;
        el = now - chest_stamp;
        changed = 1;
    }
    chest_wait = chest_free ? 0 : (double)(TM_CHEST_WAIT - el);
    if (changed) save_progress();          /* keep the cooldown/clock correction in the save */
}

int chest_is_free(void) { chest_update(); return chest_free; }

static void rl_go(int panel)
{
    rl_panel = panel; rl_slide = 0; rl_leaving = 0;
    if (panel != RL_CHEST) rl_pop_t0 = rl_pop_hide = -1;
    /* SetContentType: every sector's Animator gets disabled = true (BlinkReset)
     * and StarsEffect.StopEmitter; ShowContentReward's Sequence calls
     * ActivateEmitter right after its DOSizeDelta (0.06 s), 0.34 s after
     * HideContent. ASSUMED: that callback is <ShowContentReward>b__96_1 (the
     * one that calls ActivateEmitter; lambda order from the metadata tokens). */
    rl_blink_t0 = -1;
    rl_stars_t0 = panel == RL_REWARD ? A.TIMER + 0.34 + 0.06 : -1;
    stars_effect(NULL, 0);
}

void roulette_open_popup(void)
{
    roulette_open = 1; A.PopUp = 2;
    memset(&wheel, 0, sizeof wheel);
    rl_close_after = 0; rl_hold = 0; rl_arrow = 0; rl_unlock = 0; rl_nocoins = 0;
    rl_go(RL_CHEST);
    rl_slide = 1; rl_pop_t0 = A.TIMER; rl_pop_hide = -1;
    play_sound("PopUpShow");
}

void roulette_close(void)
{
    if (rl_nocoins) { rl_nocoins = 0; play_sound("PopUpHide"); return; }
    if (rl_panel == RL_REWARD) { roulette_claim(); return; }   /* the prize is never lost */
    if (wheel.spinning || rl_panel == RL_WHEEL || rl_leaving) return;
    if (rl_panel == RL_CHEST) { if (rl_pop_hide < 0) rl_pop_hide = A.TIMER; }
    else { rl_leaving = 1; rl_slide = 0; rl_close_after = 1; }
    play_sound("PopUpHide");
}

/* BtnOpenPressed: a free chest, or 200 coins; then the wheel comes in and spins */
void roulette_spin(void)
{
    if (wheel.spinning || rl_panel != RL_CHEST || rl_leaving) return;
    memset(&wheel_p, 0, sizeof wheel_p);
    wheel_p.coins = (uint32_t)Stage.Coins;
    wheel_p.masks = 0xFFFF;                  /* the box is resolved here (rl_box) */
    wheel_p.chest_free = chest_is_free();
    wheel_p.chest_wait = wheel_p.chest_free ? 0 : 1;
    wheel_p.wheel_plays = (uint16_t)A.wheel_plays;
    if (!tm_wheel_start(&wheel_p, &wheel, &wheel_rng)) {
        /* BtnOpenPressed, Coins: ChangeCoinsCountBy(-200) failed -> ShowCoinsShop
         * = GameStateController's notEnoughCoinsPopupPrefab (PopupNoCoins) */
        rl_nocoins = 1;
        play_sound("PopUpShow");
        return;
    }
    /* set_freeSpins(0) from 1 stamps the time */
    if (chest_is_free()) { chest_free = 0; chest_stamp = (long long)time(NULL); chest_wait = TM_CHEST_WAIT; }
    Stage.Coins = wheel_p.coins;
    A.wheel_plays = wheel_p.wheel_plays;
    if (host.powerups) {                     /* tm_wheel_start's mission 7 on the real progress */
        tm_mission_add((tm_progress *)host.powerups(), 7, 1);
        if (host.powerups_save) host.powerups_save();
    }
    rl_prize_kind = -1;
    save_progress();
    rl_go(RL_WHEEL);
    play_apk("Wheel_start");                 /* RouletteController: Wheel_start */
}

/* ProcessPrize for the box, with the APK's weights (tm_eco, research/economy-notes.md):
 * a mask (weight: the chest masks still locked, mask.h), coins base x min..max, a shield.
 * Energy and skipit (online features) have no PSP counterpart and are left out. */
static void rl_box(void)
{
    int locked = mask_chest_count(), r = rand() % (locked + tm_eco.roulette_w_coins + tm_eco.roulette_w_shield);
    if (r < locked) {
        rl_prize_mask = mask_chest_pick(r);
        mask_give(rl_prize_mask);
        mask_wear(rl_prize_mask);
        rl_prize_kind = 1; rl_prize_amount = 1;
    } else if (r < locked + tm_eco.roulette_w_coins) {
        rl_prize_kind = 0; rl_prize_amount = tm_eco.roulette_coin_base * app_random_int(tm_eco.roulette_coin_min, tm_eco.roulette_coin_max);
    } else {
        rl_prize_kind = 3; rl_prize_amount = 1;
    }
}

void roulette_step(double dt)
{
    int n = (int)(dt * 60 + 0.5), i;
    if (n < 1) n = 1;
    if (rl_slide < 1) {
        rl_slide += dt / 0.3;
        if (rl_slide >= 1) {
            rl_slide = 1;
            if (rl_leaving && rl_close_after) {
                roulette_open = 0; A.PopUp = 0; rl_leaving = 0; rl_close_after = 0;
                memset(&wheel, 0, sizeof wheel);
                rl_stars_t0 = -1;
                stars_effect(NULL, 0);
                return;
            }
        }
    }
    /* RouletteController.FixedUpdate (WebGL reference): within 8 degrees past
     * a peg the arrow rides it (5 x the overlap), else it falls back at 600
     * degrees/s; when a forward-turning wheel lets the arrow go, the Wheel pip
     * plays at pitch Random.Range(1, 1.04). A peg left by the roll-back is silent. */
    for (i = 0; i < n && rl_panel == RL_WHEEL && rl_slide >= 1; ++i) {
        int peg = wheel.peg;
        int32_t g;
        if (wheel.spinning) tm_wheel_step(&wheel_p, &wheel, &wheel_rng);
        g = -wheel.angle;
        while (g > 45 * 1024) g -= 45 * 1024;
        if (wheel.spinning && g >= 0 && g <= 8 * 1024) rl_arrow = g * 5 / 1024.0;
        else {
            rl_arrow = rl_arrow > 10 ? rl_arrow - 10 : 0;
            if (peg && !wheel.peg && !wheel.done) play_apk_pitch("Wheel", 1 + (rand() % 1001) / 25000.0);
        }
        if (wheel.done && rl_prize_kind < 0) {
            /* AnimateSector: Wheel_stop, ProcessPrize, HideContent(reward, 1.0) */
            if (wheel.sector == 3) rl_box();
            else if (wheel.kind == 3) { rl_prize_kind = 3; rl_prize_amount = 1; }
            else { rl_prize_kind = 0; rl_prize_amount = wheel.amount; }
            play_apk("Wheel_stop");
            rl_blink_t0 = A.TIMER;               /* AnimateSector: SetBool(disabled, false) */
            rl_hold = 1.0;
        }
    }
    if (rl_panel == RL_WHEEL && !wheel.spinning && rl_prize_kind >= 0 && rl_hold > 0) {
        rl_hold -= dt;
        if (rl_hold <= 0) {
            rl_go(RL_REWARD);
            /* HideContent: +0.34 s ShowContentReward, whose Sequence reaches
             * AnimateReward (Unlock, every prize) after DOSizeDelta 0.06 s,
             * 0.19 s and DOScale 0.1 s. ASSUMED: its first AppendInterval
             * (a variable) is 0. */
            rl_unlock = 0.34 + 0.06 + 0.19 + 0.1;
        }
    }
    if (rl_unlock > 0 && (rl_unlock -= dt) <= 0 && rl_panel == RL_REWARD) play_apk("Unlock");
}

/* ClaimPrize: the prize is given when claimed */
void roulette_claim(void)
{
    if (rl_panel != RL_REWARD || rl_leaving) return;
    if (rl_prize_kind == 0) Stage.Coins += rl_prize_amount;
    else if (rl_prize_kind == 3 && host.add_shield) host.add_shield();
    play_sound("Buy");
    save_progress();
    rl_leaving = 1; rl_slide = 0; rl_close_after = 1;
}

void roulette_drop(void)
{
    if (roulette_open && rl_panel == RL_REWARD) roulette_claim();
    roulette_open = 0; rl_leaving = 0; rl_close_after = 0; rl_pop_t0 = rl_pop_hide = -1;
}

/* the panels come in from the left and leave to the right... as on the phone,
 * where they sit a screen apart: ease out over 0.3 s */
static float rl_offset(int panel)
{
    double e = 1 - (1 - rl_slide) * (1 - rl_slide) * (1 - rl_slide);
    if (panel != rl_panel) return 9999;
    return rl_leaving ? (float)(-300 * e) : (float)(300 * (1 - e));
}

/* PopupNoCoins (WebGL prefab): AnimatedMask; a yellow Pop_up 114 x 130 with a
 * vertical stack of cells, from the top: cell_header 20 ("OOPS!" str.oops,
 * the black Line_for_settings 1 unit under it), cell_1 40 (StarsEffect and the
 * yellow shop_FistfulOfCoins_0 30 x 30 at y -2; its Animator2d frames are not
 * in the bundle, the first frame is drawn), cell_2 30 ("NOT ENOUGH\nCOINS"
 * port.notEnoughCoins: no APK has the key), cell_3 40 (Button (ButtonExt _imgBgColor yellow) 72 x 26, "OK" str.btn.ok). */
void draw_nocoins(void)
{
    float k = popup_k, cy = popup_cy;
    glitch_mask(0.784f, 1);
    popup_view(popup_fit(114, 130), 0);
    rl_sliced("Pop_up", RX(-57), RY(65), 114, 130, 2, 2, 2, 2, RL_YELLOW);
    rl_text(tr_or("str.oops", "OOPS!"), 0, 55.5f, 1, 0x000000);
    rl_sprite("Line_for_settings", 0, 44.5f, 1, 0x000000);
    rl_sprite("shop_FistfulOfCoins_0", 0, 23, 1, RL_YELLOW);
    rl_text2(tr_or("port.notEnoughCoins", "NOT ENOUGH\nCOINS"), 0, -10, 0x000000);
    rl_button(0, -45 - 13, 72, 26, RL_YELLOW, tr_or("str.btn.ok", "OK"), "RouletteNoCoinsOk", 1);
    popup_view(k, cy);
}

/* the BlinkGreenYellow Animator clip (sector images): Image colour from
 * (1, 0.965, 0) to (0, 0.965, 0.824) and back, cubic ease in-out
 * (2s^3 - 3s^2 + 1), 1/6 s each way, looping; t from the clip's start */
static uint32_t blink_sector_rgb(double t)
{
    double p = fmod(t * 6, 2), s = p < 1 ? p : 2 - p, w = 3 * s * s - 2 * s * s * s;
    return ((uint32_t)(255 * (1 - w) + 0.5) << 16) | (0xf6u << 8) | (uint32_t)(210 * w + 0.5);
}

/* contentWheel's Wheel (W2): drawn live instead of as a turned bitmap. A
 * 136-pixel wheel with a 5-pixel font cannot be turned as a picture and stay
 * readable (nearest sampling breaks the strokes, bilinear blurs them), so
 * the eight Fortune_piece sectors are geometry (a yellow disc with a black
 * rim and spokes every 45 degrees, rasterised crisp at any angle) and the
 * SectorContent labels and Middle ride the turn upright at pixel positions.
 * Deviation from the original: there the labels and Middle turn with it. */
static void rl_wheel(float ox)
{
    const ResSprite *m = rl_art("Middle");
    int big = popup_get_scale() == 2, i;
    float wy = big ? -4.0f : 0.0f;                 /* compact x2: wheel centre and radius */
    float wr = big ? 56.0f : 68.0f;
    float cx = fm_floorf(RX(ox) + 0.5f), cy = RY(wy), wz = (float)(wheel.angle / 1024.0);
    char b[16];
    static float rim_c[65], rim_s[65];                  /* the unit circle in 64 steps, made once */
    if (!m || !m->w) return;
    if (!rim_s[16])
        for (i = 0; i <= 64; ++i) { rim_c[i] = cosf(i * 6.2831853f / 64); rim_s[i] = sinf(i * 6.2831853f / 64); }
    dr_page(m->page);                                   /* any page: its white block draws the pen shapes */
    for (i = 0; i < 2; ++i) {                           /* the black rim, then the yellow inside it */
        float r = i ? wr - 1 : wr;
        uint32_t col = rl_rgb(i ? RL_YELLOW : 0x000000);
        int k;
        for (k = 0; k < 64; ++k) {
            float xs[4] = {cx, cx, cx + r * rim_c[k], cx + r * rim_c[k + 1]};
            float ys[4] = {cy, cy, cy + r * rim_s[k], cy + r * rim_s[k + 1]};
            dr_quad(xs, ys, col);
        }
    }
    if (rl_blink_t0 >= 0) {                             /* Sector_<stopped>: BlinkGreenYellow */
        uint32_t col = rl_rgb(blink_sector_rgb(A.TIMER - rl_blink_t0));
        int k;
        for (k = 0; k < 8; ++k) {
            float a0 = (45.0f * wheel.sector + 5.625f * k + wz) * 3.14159265f / 180.0f;
            float a1 = a0 + 5.625f * 3.14159265f / 180.0f;
            float xs[4] = {cx, cx, cx - (wr - 1) * sinf(a0), cx - (wr - 1) * sinf(a1)};
            float ys[4] = {cy, cy, cy - (wr - 1) * cosf(a0), cy - (wr - 1) * cosf(a1)};
            dr_quad(xs, ys, col);
        }
    }
    for (i = 0; i < 8; ++i) {                           /* the sectors' edges: 1 pixel wide */
        float a = (45.0f * i + wz) * 3.14159265f / 180.0f, dx = -sinf(a), dy = -cosf(a);
        float nx = -dy * 0.55f, ny = dx * 0.55f, el = wr - 0.5f;
        float xs[4] = {cx + nx, cx - nx, cx + nx + dx * el, cx - nx + dx * el};
        float ys[4] = {cy + ny, cy - ny, cy + ny + dy * el, cy - ny + dy * el};
        dr_quad(xs, ys, rl_rgb(0x000000));
    }
    for (i = 0; i < 8; ++i) {                           /* SectorContent_i at 22.5 + 45 i degrees */
        int kind = tm_wheel_content[i][0], v = tm_wheel_content[i][1];
        float a = (22.5f + 45.0f * i + wz) * 3.14159265f / 180.0f;
        /* the box hangs from radius 60; upright text sits in a little so "@250" clears the rim */
        float r = big ? (kind == 1 ? 41.0f : 42.0f) : (kind == 1 ? 51.0f : 52.0f);
        float ux = fm_floorf(cx - r * sinf(a) + 0.5f) - 240.0f, uy = wy + fm_floorf(r * cosf(a) + 0.5f);
        if (kind == 1) { rl_sprite("Wheel_prize", ux, uy, 1, RL_YELLOW); continue; }
        if (kind == 3) snprintf(b, sizeof b, "^|%d", v);
        else snprintf(b, sizeof b, "@%d", tm_eco.roulette_coin_base * v);
        rl_text(b, ux, uy, 1, 0x000000);
    }
    rl_sprite("Middle", ox, wy, 1, RL_YELLOW);          /* Center */
}
static const SeRect rl_stars = {0, 0, 2 * RES_HALF_W, 360, 20, 6};

void draw_roulette(void)
{
    char b[160];
    int clickable = rl_slide >= 1 && !rl_leaving && !rl_nocoins;
    float ox;
    popup_anim pa = {0};
    int big = popup_get_scale() == 2;
    float chest_w = big ? 160 : 114, chest_h = big ? 132 : 178;
    int chest_pop = rl_panel == RL_CHEST && rl_pop_t0 >= 0;
    ui_flush();
    if (chest_pop) {
        if (popup_anim_at(A.TIMER - rl_pop_t0, rl_pop_hide >= 0 ? A.TIMER - rl_pop_hide : -1, chest_w, chest_h, 4, &pa)) {
            roulette_open = 0; A.PopUp = 0; rl_pop_t0 = rl_pop_hide = -1;
            memset(&wheel, 0, sizeof wheel);
            return;
        }
        clickable = clickable && pa.live;
    } else pa.stripes = 1, pa.bg = 1;
    /* ScreenMask: RouletteController never drives its ScreenMaskController, so
     * it keeps the prefab state - black layer alpha 0, MaskAnimation stripes
     * alpha 1 (the moving glitch lines over the home screen); faded in and out
     * with the popup animation */
    glitch_mask(0, pa.stripes);
    /* PopupRoulette/StarsEffect (full screen, autoStart off, rate 20, prefabs
     * Star_1, Star_2, Star_3 x4), between the ScreenMask and the content */
    if (rl_stars_t0 >= 0 && A.TIMER >= rl_stars_t0) stars_effect(&rl_stars, 1);
    /* the chest / wheel / reward panels keep their release centres; x2 uses
     * compact pixel-exact layouts that fit the screen */
    if (rl_panel == RL_CHEST) popup_view(popup_fit(chest_w, chest_h), 0);
    else if (rl_panel == RL_REWARD) popup_view(popup_fit(114, 174), 0);
    else popup_view(popup_fit(136, 172), 0);
    if ((ox = rl_offset(RL_CHEST)) < 999 && pa.bg) {              /* contentChest */
        float d0 = ox, d1 = ox, d2 = ox, d3 = ox;
        if (chest_pop) {
            if (big) popup_bg(pa.w, pa.h, 0); else popup_bg(pa.w, pa.h, -2);
            d0 = pa.dx[0]; d1 = pa.dx[1]; d2 = pa.dx[2]; d3 = pa.dx[3];
        } else if (big)
            rl_sliced("Pop_up", RX(ox - chest_w / 2), RY(chest_h / 2), chest_w, chest_h, 2, 2, 2, 2, RL_YELLOW);
        else
            rl_sliced("Pop_up", RX(ox - 57), RY(-2 + 89), 114, 178, 2, 2, 2, 2, RL_YELLOW);
        rl_header(tr_or("str.chest", "CHEST"), d0, big ? 57 : 70);
        rl_sprite("Chest_big", d1, big ? 23 : 32, 1, RL_YELLOW);
        if (chest_is_free()) {
            rl_text_box(lang_current() ? tr_int(b, sizeof b, "str.chest.youHave.1", 1) : "YOU HAVE\n1 FREE CHEST",
                        d2, big ? -20 : -10, big ? 140 : 102, 0x000000);
        } else {
            int s = (int)chest_wait;
            char hms[16];
            if (s < 0) s = 0;
            snprintf(hms, sizeof hms, "%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
            if (lang_current()) tr_str(b, sizeof b, "str.chest.next", hms);
            else snprintf(b, sizeof b, "NEXT FREE CHEST IN\n%s", hms);
            rl_text_box(b, d2, big ? -20 : -10, big ? 140 : 102, 0x000000);
        }
        if (chest_is_free()) snprintf(b, sizeof b, "%s", tr_or("str.btn.open", "OPEN"));
        else if (lang_current()) tr_int(b, sizeof b, "str.btn.openCoins", TM_CHEST_COST);
        else snprintf(b, sizeof b, "OPEN @%d", TM_CHEST_COST);
        if (big) {
            /* compact x2: the two buttons share a row under the text */
            rl_button(d3 - 43, -59.5f, 60, 23, RL_YELLOW, tr_or("str.btn.cancel", "CANCEL"), "RouletteClose", clickable);
            rl_button(d3 + 33, -61, 80, 26, RL_YELLOW, b, "RouletteSpin", clickable);
        } else {
            rl_button(d3, -54, 92, 26, RL_YELLOW, b, "RouletteSpin", clickable);
            rl_button(d3, -83, 60, 23, RL_YELLOW, tr_or("str.btn.cancel", "CANCEL"), "RouletteClose", clickable);
        }
    }
    if ((ox = rl_offset(RL_WHEEL)) < 999) {                       /* contentWheel */
        rl_wheel(ox);
        {   /* ArrowContaner: it rides the pegs (roulette_step) */
            const ResSprite *a = rl_art("Arrow");
            if (a && a->w) {
                dr_page(a->page);
                if (big)     /* compact x2: scaled arrow above the 56-radius wheel */
                    dr_sprite_rot(a->x, a->y, a->w, a->h, RX(ox) - 3.5f, 72.0f, 7, 16, RX(ox), 74.0f,
                                  -(float)rl_arrow * 3.14159265f / 180.0f, rl_rgb(RL_YELLOW));
                else
                    dr_sprite_rot(a->x, a->y, a->w, a->h, RX(ox) - 3.5f, RY(72) - 8, 7, 16, RX(ox), RY(78),
                                  -(float)rl_arrow * 3.14159265f / 180.0f, rl_rgb(RL_YELLOW));
            }
        }
    }
    if ((ox = rl_offset(RL_REWARD)) < 999) {                      /* contentReward */
        float top = big ? 62.0f : 87.0f, h = big ? 92.0f : 104.0f;
        float hdr = big ? 45.0f : 70.0f, prize_y = big ? 23.0f : 36.0f;
        rl_sliced("Pop_up_new_level", RX(ox - 57), RY(top), 114, h, 0, 2, 0, 30, RL_YELLOW);   /* Unity border (L, B, R, T) = (0, 30, 0, 2) */
        rl_header(tr_or("str.youWon", "YOU WON"), ox, hdr);
        if (rl_prize_kind == 0) { snprintf(b, sizeof b, "@%d", rl_prize_amount); rl_text(b, ox, prize_y, 2, 0x000000); }
        else if (rl_prize_kind == 3) rl_text("^|1", ox, prize_y, 2, 0x000000);
        else if (rl_prize_kind == 1) {
            mask_icon(rl_prize_mask, 0, ox, prize_y, 0);
        }
        rl_button(ox, big ? -62.0f : -83.0f, 60, 23, RL_YELLOW, tr_or("str.btn.claim", "CLAIM"), "RouletteClaim", clickable);
    }
    if (rl_nocoins) draw_nocoins();
}