/* The TotM story map (app_map.c): ScrollLevels and its new-stage animation. */
#include "app_map.h"
#include "app.h"
#include "app_audio.h"
#include "app_draw.h"
#include "app_home.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <string.h>

/* the map's new-stage animation (AnimateLastStage, see LevelList) */
static int su_stage;          /* the stage to unlock on the map, 0 none */
static double su_t0 = -1;     /* A.TIMER at the start, -1 not started */
static double su_from;        /* the content scroll at the MoveTo */
static int su_sounded;

/* a win unlocked stage: animate it when the map shows next */
void su_queue(int stage) { su_stage = stage; su_t0 = -1; }
void su_reset(void) { su_stage = 0; su_t0 = -1; }
int su_pending(void) { return su_stage; }

/* ScrollLevelsController.AnimateLastStage (WebGL reference <AnimateLastStage>d__25,
 * research notes), played when the map opens after a win unlocked a
 * stage: the won stage's stars set one by one (0.06 s each, 0..stars), the
 * border ScaleTo 0.5 (0.2 s easeIn), the content MoveTo the new stage (0.3 s
 * easeOut), then ShowUnlockAnimation + the Stage_unlock clip, 0.3 s later
 * set_disabled(false), 0.1 s later the border on the new stage ScaleTo 1
 * (0.2 s easeIn), done 0.3 s later. ShowUnlockAnimation instantiates an effect
 * prefab: the lock gives way to StageUnlockEffect (SpriteEffect, 8 frames
 * stage_unlock_1..8 at 30 fps, removed after the last one). */

static double su_stars(void) { return sv_num(sv_letter(sl_item(&A.level_stats, su_stage - 1), 1)); }
static double su_time(void) { return su_t0 < 0 ? 0 : A.TIMER - su_t0; }
static double su_t_border(void) { return 0.06 * (su_stars() + 1); }   /* T1: ScaleTo 0.5 */
#define SU_T_MOVE (su_t_border() + 0.2)
#define SU_T_UNLOCK (SU_T_MOVE + 0.3)
#define SU_T_ENABLE (SU_T_UNLOCK + 0.3)
#define SU_T_GROW (SU_T_ENABLE + 0.1)
#define SU_T_END (SU_T_GROW + 0.3)

static double su_ease_in(double p) { p = p < 0 ? 0 : p > 1 ? 1 : p; return p * p; }
static double su_ease_out(double p) { p = p < 0 ? 0 : p > 1 ? 1 : p; return 1 - (1 - p) * (1 - p); }

static void su_finish(void)
{
    if (su_stage && su_t0 >= 0) A.CurrentLevel = su_stage;
    su_stage = 0; su_t0 = -1;
}

/* called each Home map frame: start once the transition is over, end it */
void su_update(void)
{
    double t, to;
    if (!su_stage) return;
    if (su_t0 < 0) {
        if (!home_idle()) return;
        su_t0 = A.TIMER; su_sounded = 0;
    }
    t = su_time();
    to = sm_scroll_for(su_stage - 1);
    if (t < SU_T_MOVE) su_from = A.HomeLevelScroll;
    else A.HomeLevelScroll = A.HomeLevelScrollProgress = su_from + (to - su_from) * su_ease_out((t - SU_T_MOVE) / 0.3);
    if (t >= SU_T_UNLOCK && !su_sounded) { su_sounded = 1; play_apk("Stage_unlock"); }
    if (t >= SU_T_END) su_finish();
}

int su_active(void) { return su_stage && su_t0 >= 0; }

/* ------------------------------------------------------------ the story map
 * WebGL ScrollLevels (research/webgl-story-map-tree.txt; reference
 * ScrollLevelsController.Initialize / ContentOffsetWithStagePosition,
 * ButtonArcadeLevelController.set_disabled / set_starsCount /
 * ShowUnlockAnimation / OnPointerDown). Stage i (0-based) sits at content x
 * 21 + 54 * (i / 2) units, in the top row when i % 4 is 0 or 3, else the
 * bottom one; a line joins it to stage i - 1 (left for even i, up for
 * i % 4 == 1, down for i % 4 == 3), yellow when stage i is open, else
 * purple, and a purple line leads from the last stage to NodeComingSoon
 * (61 units further). The border (ImgActive) marks the last open stage and
 * the content scrolls so it is centred (clamped to the content). A button
 * open: Button sprite, yellow, its number, three Star_small (yellow per star
 * won, else purple), the AllDotsIndicator while the stage's prize is not
 * taken (StageSpinGained false); pressed: Button_tap, label 2 units down.
 * Locked: Button_tap, purple, a black Lock_icon.
 * PSP: drawn at 2x like the arcade node; the rows are 70 px apart instead of
 * 104 and NodeComingSoon fills the band (140 px instead of 154) so the map fits
 * between the header text and the chest bar. ImgActive's Animator2d is not
 * recorded (drawn still). */
#define SM_VIEW (480.0f / SM_K)       /* the viewport, units */
#define SM_Y 14.0f                    /* the rows' middle, pixels (y up) */
#define SM_ROW 35.0f                  /* half the rows' distance, pixels */
#define SM_TOP 77.0f                  /* the band NodeComingSoon fills, pixels */
#define SM_BOTTOM (-63.0f)

static float sm_x(int i) { return 21.0f + 54.0f * (i / 2); }
static float sm_y(int i) { int r = i % 2; return SM_Y + (i % 4 >= 2 ? r : !r) * 2 * SM_ROW - SM_ROW; }
float sm_max_scroll(void) { float m = sm_x(A.level_count - 1) + 61 - SM_VIEW / 2; return m > 0 ? m : 0; }
double sm_scroll_for(int i)
{
    double s = sm_x(i) - SM_VIEW / 2;
    return s < 0 ? 0 : s > sm_max_scroll() ? sm_max_scroll() : s;
}
static float sm_px(float x) { return SM_K * (float)(x - A.HomeLevelScroll) - 240.0f; }   /* units -> pixels */

/* a w x h pixel rectangle centred on (x, y) pixels */
static void sm_rect(float x, float y, float w, float h, uint32_t rgb)
{
    dr_rect(fm_floorf(RX(x - w / 2) + 0.5f), fm_floorf(RY(y + h / 2) + 0.5f), w, h, rl_rgb(rgb));
}

/* Coming_soon_frame_vert/horiz cut to len texels, drawn SM_K per texel from
 * the pixel (l, t) */
static void sm_frame(const char *name, float l, float t, int len)
{
    const ResSprite *c = rl_art(name);
    int vert = c && c->h > c->w;
    if (!c || !c->w) return;
    dr_page(c->page);
    dr_sprite(c->x, c->y, vert ? c->w : len, vert ? len : c->h, RX(l), RY(t),
              (vert ? c->w : len) * SM_K, (vert ? len : c->h) * SM_K, rl_rgb(SM_PURPLE));
}

static void sm_coming_soon(float cx)
{
    float l = cx - 31 * SM_K, r = cx + 31 * SM_K, h = SM_TOP - SM_BOTTOM, cy = (SM_TOP + SM_BOTTOM) / 2;
    int vlen = (int)(h / SM_K) - 2;                  /* 75 of WebGL's 77 */
    if (r < -240 || l > 240) return;
    sm_rect(cx, cy, r - l, h, 0x000000);
    sm_frame("Coming_soon_frame_vert", l + SM_K, cy + vlen * SM_K / 2, vlen);
    sm_frame("Coming_soon_frame_vert", r - 2 * SM_K, cy + vlen * SM_K / 2, vlen);
    sm_frame("Coming_soon_frame_horiz", cx - 30 * SM_K, SM_TOP - SM_K, 60);
    sm_frame("Coming_soon_frame_horiz", cx - 30 * SM_K, SM_BOTTOM + 2 * SM_K, 60);
    /* str.comingSoon.header (size 8) 12 units over the middle, .text (size 12)
     * 16 under it; the offsets squeezed with the node */
    {
        char l[48];
        rl_text(tr_line(l, sizeof l, "str.comingSoon.header", "NEW\nADVENTURES", 0), cx, cy + 22 + 11, SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.header", "NEW\nADVENTURES", 1), cx, cy + 22 - 11, SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.text", "ARE\nCOMING", 0), cx, cy - 29 + 16.5f, 1.5f * SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.text", "ARE\nCOMING", 1), cx, cy - 29 - 16.5f, 1.5f * SM_K, SM_PURPLE);
    }
}

void LevelList(void)
{
    int i, n = A.level_count, open = (int)fmin(A.UnlockedLevels, n);
    double t = su_time();
    int unlocking = su_stage && su_stage <= A.UnlockedLevels && t < SU_T_ENABLE;   /* su_stage still disabled */
    int border_at = (su_stage && t < SU_T_GROW ? su_stage - 1 : open) - 1;
    double border_k = !su_stage ? 1 : t < su_t_border() ? 1 : t < SU_T_GROW
        ? 1 - 0.5 * su_ease_in((t - su_t_border()) / 0.2) : 0.5 + 0.5 * su_ease_in((t - SU_T_GROW) / 0.2);
    /* only the columns on screen (soft-float doubles cost on the PSP) */
    int i0 = 2 * (int)floor((A.HomeLevelScroll - 21 - 54) / 54), i1 = 2 * (int)ceil((A.HomeLevelScroll + SM_VIEW - 21 + 54) / 54) + 1;
    if (i0 < 0) i0 = 0;
    if (i1 > n - 1) i1 = n - 1;
    /* Lines */
    for (i = i0 > 0 ? i0 : 1; i <= i1; ++i) {
        float x = sm_px(sm_x(i)), y = sm_y(i);
        uint32_t c = i < A.UnlockedLevels ? RL_YELLOW : SM_PURPLE;
        if (i % 2 == 0) sm_rect(x - 25 * SM_K, y, 50 * SM_K, 2 * SM_K, c);
        else sm_rect(x, SM_Y, 2 * SM_K, 2 * SM_ROW, c);
    }
    if (i1 == n - 1) sm_rect(sm_px(sm_x(n - 1)) + 29 * SM_K, sm_y(n - 1), 50 * SM_K, 2 * SM_K, SM_PURPLE);
    /* ImgActive */
    if (border_at >= i0 && border_at <= i1 && border_k > 0) {
        char act[24];
        snprintf(act, sizeof act, "HomeLevel%d", border_at + 1);
        rl_sprite(strcmp(ui_current_click(), act) ? "Map_selected" : "Map_selected_tap", sm_px(sm_x(border_at)),
                  sm_y(border_at), (float)(SM_K * border_k), 0xffffff);
    }
    sm_coming_soon(sm_px(sm_x(n - 1) + 61));
    /* the buttons */
    for (i = i0; i <= i1; ++i) {
        float x = sm_px(sm_x(i)), y = sm_y(i), l = fm_floorf(RX(x - 16 * SM_K) + 0.5f), top = fm_floorf(RY(y + 13 * SM_K) + 0.5f);
        int p = i + 1, j, stars;
        char act[24], num[8];
        if (x < -240 - 20 * SM_K || x > 240 + 20 * SM_K) continue;
        snprintf(act, sizeof act, "HomeLevel%d", p);
        if (p > A.UnlockedLevels || (unlocking && p == su_stage)) {
            double e = p == su_stage && unlocking && t >= SU_T_UNLOCK ? t - SU_T_UNLOCK : -1;
            /* ShowUnlockAnimation: yellow, the number back, the lock -> StageUnlockEffect */
            rl_sliced_k("Button_tap", l, top, 32 * SM_K, 26 * SM_K, 10, 10, 10, 10, SM_K, e >= 0 ? RL_YELLOW : SM_PURPLE);
            if (e < 0) { rl_sprite("Lock_icon", x, y + SM_K, SM_K, 0x000000); continue; }
            snprintf(num, sizeof num, "%d", p);
            rl_text(num, x, y - 2 * SM_K, 2 * SM_K, 0x000000);
            if ((int)(e * 30) < 8) {
                char fx[24];
                snprintf(fx, sizeof fx, "stage_unlock_%d", (int)(e * 30) + 1);
                rl_sprite(fx, x, y + SM_K, SM_K, RL_YELLOW);
            }
            continue;
        }
        {
            int down = !strcmp(ui_current_click(), act);
            ui_click_zone(x / RES_SCALE, y / RES_SCALE, 32 * SM_K / RES_SCALE, 26 * SM_K / RES_SCALE, act, menu_clickable());
            rl_sliced_k(down ? "Button_tap" : "Button", l, top, 32 * SM_K, 26 * SM_K, 10, 10, 10, 10, SM_K, RL_YELLOW);
            snprintf(num, sizeof num, "%d", p);
            rl_text(num, x, y - (down ? 2 * SM_K : 0), 2 * SM_K, 0x000000);
        }
        if (strcmp(sv_letter(sl_item(&A.level_stats, p), 2).s, "1")) {     /* the prize not taken yet */
            rl_sprite("AllDotsIndicator", x + 11.5f * SM_K, y + 8.5f * SM_K, SM_K, 0x000000);
            sm_rect(x + 11.5f * SM_K, y + 8.5f * SM_K, 3 * SM_K, 3 * SM_K, RL_YELLOW);
        }
        stars = su_stage && p == su_stage - 1   /* set_starsCount(0..stars), 0.06 s apart */
            ? (int)fmin(su_stars(), floor(t / 0.06)) : (int)sv_num(sv_letter(sl_item(&A.level_stats, p), 1));
        for (j = 0; j < 3; ++j)
            rl_sprite("Star_small", x + (j - 1) * 10 * SM_K, y - 16 * SM_K, SM_K, j < stars ? RL_YELLOW : SM_PURPLE);
    }
}
