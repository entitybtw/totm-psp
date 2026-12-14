/* The TotM in-game HUD (app_hud.c), shared by the story stages (draw_game)
 * and the arcade run (app_arcade_hud, host.h). */
#include "app_hud.h"
#include "app_draw.h"
#include "host.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>

/* The arcade run's HUD: WebGL ScreenHud (webgl_ui_dump.py ScreenHud,
 * GameHudController), drawn at 2x like the menus. Everything is
 * GameSettings._yellowColor (Update/ActivatePowerup set_color(get_yellowColor))
 * on black backings; the zone colour pair only reaches the gates and the
 * stage stars, not these labels.
 *  BlockTop/BlockHeader (4, -12) left: BlockCoins Coin_icon + label size 8
 *    on a black label_bg;
 *  block_score (0, -12): label size 16 on black, multiply_contaner (0, -11)
 *    "X" + GameController multiplier, size 8 on black;
 *  BtnPause (-5, -12) 14 x 14 pivot right: Pause_button (START here);
 *  NodeBars (16, 12) width - 42, height 12, bottom: PowerupBarL / R, each
 *    Progress_bar_back sliced (2), Bar inset 12 left / 1 right / 1 top+bottom
 *    filled to the time left (BarMask yellow), Icon (6, 0) 12 x 12;
 *  BtnShield (21, 21) 30 x 30 bottom-left: pw_Shield_big 15 above the
 *    button's bottom, the shield count size 8 on black at its bottom-right.
 *  PowerupNameBg / PowerupLine: hud_powerup_name.
 * TimerBg (the resume countdown): hud_countdown. Not drawn: the tutorial
 * hands. */
/* the resume countdown (GameHudController.ShowTimer, TimerBg): story and arcade */
void hud_countdown(int n)
{
    char t[4];
    ui_pen_color(0xfaff00); ui_pen_size(40);
    ui_line(-RES_HALF_W, 100, RES_HALF_W, 100);
    ui_set_fx(0, -100, 0);
    snprintf(t, sizeof t, "%d", n);
    ui_print("", "", 4, 'c', t, "", 100);
}

static void hud_label(const char *t, float x, float y, float k, int align)
{
    float w = rl_text_w(t, k), l = align < 0 ? x : align > 0 ? x - w : x - w / 2;
    dr_rect(fm_floorf(RX(l) - k + 0.5f), fm_floorf(RY(y + 5.5f * k / 2 + k) + 0.5f), w + 2 * k, 7 * k + 2 * k, rl_rgb(0));
    rl_text(t, l + w / 2, y, k, RL_YELLOW);
}

/* BlockTop/BlockHeader BlockCoins, top left: Coin_icon and the count */
void hud_coins(unsigned coins)
{
    const ResSprite *ci = rl_art("Coin_icon");
    char t[16];
    snprintf(t, sizeof t, "%u", coins);
    rl_sprite("Coin_icon", -240 + 8 + 14, 136 - 24, 2, RL_YELLOW);
    hud_label(t, -240 + 8 + (ci && ci->w ? 2.0f * ci->w / ci->res : 28) + 4, 136 - 24, 2, -1);
}

/* BtnShield bottom left: pw_Shield_big and the shields left. GameHudController.
 * Update keeps it yellow (the dot colour only during shieldCooldown, which
 * ProcessDblTap / ActivatePowerup only ever set to 0); ActivateShieldCooldown
 * (WebGL 17669) only calls a no-argument virtual (slot 25) of imgBtnShield
 * (field 72), taken as a Graphic redraw with nothing to show here. The
 * running shield and the "none left" blink show on the player (arcade_view.c
 * player). ShopPowerupsController's HighlightBtnShield is the shop tutorial
 * (tutorialStage), not this button. */
void hud_shield(const tm_game *g, unsigned shields)
{
    float sx = -240 + 42, sy = -136 + 42;
    char t[16];
    (void)g;
    rl_sprite("pw_Shield_big", sx, sy, 2, RL_YELLOW);
    snprintf(t, sizeof t, "%u", shields);
    hud_label(t, sx + 30, sy - 30 + 8, 2, 1);
}

static void hud_powerup_bar(float l, float r, const char *icon, double fill)
{
    float y = -136 + 24, top = RY(y + 12), w = r - l, bl = l + 24, bw = w - 26;
    rl_sliced_k("Progress_bar_back", RX(l), top, w, 24, 2, 2, 2, 2, 2, 0xffffff);
    if (fill > 0) {
        float fw = fm_floorf(bw * (float)(fill > 1 ? 1 : fill) + 0.5f);
        if (fw >= 8) rl_sliced_k("Progress_bar", RX(bl), top + 2, fw, 20, 2, 2, 2, 2, 2, RL_YELLOW);
    }
    rl_sprite(icon, l + 12, y, 2, RL_YELLOW);
}

/* ScreenHud BlockTop/MaskTop, shared by the arcade and the stages: Mask_top (2 x 100, solid black over a
 * 10-row dither at the bottom) tiled across the width (Image type 2), black, its bottom edge 28 units under
 * the top, so the score row sits on black that breaks up into the map */
void hud_mask_top(float bottom, float transparency)
{
    const ResSprite *c = rl_art("Mask_top");
    float w, h, x;
    if (!c || !c->w) return;
    w = 2.0f * c->w / c->res, h = 2.0f * c->h / c->res * bottom / 56;
    dr_page(c->page);
    for (x = 0; x < 480; x += w) dr_sprite(c->x, c->y, c->w, c->h, x, bottom - h, w, h, res_pen_rgba(0, transparency));
}

/* ScreenHud PowerupNameBg (0, 48): Powerup_text_back sliced (6, 7, 6, 7),
 * HorizontalLayoutGroup padding 8 left / 7 right, ContentSizeFitter round
 * lbl_powerupName (hm_pxl_01 size 12, yellow, "str.powerup.<n>"), and
 * PowerupLine (0, 48) 220 x 2 yellow. GameHudController.ActivatePowerup
 * starts ProcessPowerupName (WebGL func 55127) at scale (8, 0.2) with the
 * line on; after 0.1 s the line goes off and the banner scales (linear,
 * 0.06 s each) to (0.9, 1.2), to 1, holds to 1.16 s, back to (0.9, 1.2), to
 * (8, 0.2); then the line is on for 0.1 s and both go off. The line is field
 * 120 of the controller, taken as PowerupLine (the only matching node).
 * Assumed: the banner is 16 units high (the sprite's own height).
 * PSP layout: (0, 48) from the centre of a tall portrait screen would sit on
 * the score row of the 272-pixel screen, so the banner's centre is 60 pixels
 * above the centre, just under the multiplier's box. */
void hud_powerup_name(const tm_game *g)
{
    static const char *const names[PW_COUNT] = {"SHIELD", "COIN ADDICT", "FREEZE", "MAGNET", "SCORE BOOSTER"};
    static const float key_t[] = {0.1f, 0.16f, 0.22f, 1.16f, 1.22f, 1.28f};
    static const float key_x[] = {8, 0.9f, 1, 1, 0.9f, 8}, key_y[] = {0.2f, 1.2f, 1, 1, 1.2f, 0.2f};
    const char *name;
    float t, sx = 8, sy = 0.2f, w, h, cy = 60;
    int i, line;
    if (!g || !g->pw_name || g->pw_name > PW_COUNT) return;
    name = names[g->pw_name - 1];
    if (lang_current()) {
        char k[24];
        snprintf(k, sizeof k, "str.powerup.%d", g->pw_name - 1);
        name = tr(k);
    }
    t = g->pw_name_t / 60.0f;
    line = t < key_t[0] || t >= key_t[5];
    for (i = 1; i < 6; ++i)
        if (t >= key_t[i - 1] && t < key_t[i]) {
            float a = (t - key_t[i - 1]) / (key_t[i] - key_t[i - 1]);
            a = a > 1 ? 1 : a;
            sx = key_x[i - 1] + (key_x[i] - key_x[i - 1]) * a;
            sy = key_y[i - 1] + (key_y[i] - key_y[i - 1]) * a;
        }
    w = (rl_text_w(name, 3) + 2.0f * (8 + 7)) * sx;
    h = 2.0f * 16 * sy;
    rl_sliced_xy("Powerup_text_back", fm_floorf(RX(-w / 2) + 0.5f), fm_floorf(RY(cy) - h / 2 + 0.5f), w, h, 6, 7, 6, 7,
                 2 * sx, 2 * sy, rl_rgb(0xffffff));
    rl_text_xy(name, fm_floorf(RX(sx * (2.0f * (8 - 7) / 2) - rl_text_w(name, 3) * sx / 2) + 0.5f), cy, 3 * sx, 3 * sy,
               rl_rgb(RL_YELLOW));
    if (line) dr_rect(RX(-220), RY(cy) - 2, 440, 4, rl_rgb(RL_YELLOW));
}

/* NodeBars: the two slots of tm_game pw_bar, left then right (both modes share ScreenHud; a stage only
 * gets them from the shield or a level's powerup tile). Assumed: the bar icons are the powerup spots'
 * sprites; the WebGL icon array (GameHudController field 96) is not recorded. */
void hud_powerup_bars(const tm_game *g)
{
    /* GameHudController's icon array (ScreenHud prefab, serialized @328): 12 x 12 sprites; coin addict's
     * entry is empty (it never takes a slot) */
    static const char *const icons[PW_COUNT] = {"Shield", NULL, "Freeze", "Magnet", "Scores"};
    float l = -240 + 74, r = 240 - 10, mid = (l + r) / 2;
    int i;
    for (i = 0; i < 2; ++i) {
        int k = g->pw_bar[i];
        if (k >= PW_COUNT || !icons[k] || g->pw_time[k] <= 0) continue;
        hud_powerup_bar(i ? mid + 2 : l, i ? r : mid - 2, icons[k],
                        (double)g->pw_time[k] / (g->pw_full[k] ? g->pw_full[k] : 1));
    }
}

void app_arcade_hud(const tm_game *g)
{
    float top = 136 - 24;
    char t[24];
    hud_mask_top(56, 0);
    hud_coins((unsigned)g->p.coins);
    /* score and multiplier */
    snprintf(t, sizeof t, "%u", (unsigned)g->score);
    hud_label(t, 0, top, 4, 0);
    snprintf(t, sizeof t, "X%u", (unsigned)(g->mult ? g->mult : 1));
    hud_label(t, 0, top - 22, 2, 0);
    rl_sprite("Pause_button", 240 - 10 - 14, top, 2, RL_YELLOW);
    hud_powerup_bars(g);
    hud_shield(g, (unsigned)g->p.shields);
    hud_powerup_name(g);
}
