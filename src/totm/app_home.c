/* The TotM home screen: the shop (masks and powerups), its D-pad focus and
 * the home scroll. */
#include "app_home.h"
#include "app.h"
#include "host.h"
#include "app_audio.h"
#include "app_draw.h"
#include "engine.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include "common/mask.h"
#include "arcade/game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static double frac(double v) { return v - floor(v); }

static int shop_tab;                                 /* the shop: 0 masks, 1 powerups */
static int shop_sel = -1;                            /* D-pad: the selected block, -1 none */
static int shop_fvalid;                              /* shop_f*: its button this frame (reference units) */
static float shop_fx, shop_fy, shop_fw, shop_fh;

/* ------------------------------------------------------------ the shop
 * WebGL ShopNode (research/webgl-shop-tree.txt), one PSP pixel per canvas unit
 * like the roulette: ShopPanel sits 3 units above the bottom dock, 160 high,
 * with the BtnMasks / BtnPowerups tabs (the shown tab uses ShopTabButton_disabled, the taller one joined to the panel)
 * on its top 30 units and the yellow scroll area below, blocks 97 units apart
 * separated by Vertical_line. Masks are the APK's MaskData in its shop order
 * (src/common/mask.h: names, features, unlock rules, art); powerups are the
 * arcade's (shield tm_eco.shield_cost, max shields_max; four upgrades at tm_upgrade_cost,
 * tm_upgrade_count levels). All powerups can be bought from the start (maintainer).
 * Assumed (not recorded from ShopPowerupsController): labels "BUY @n" /
 * "UPGRADE @n" / "MAX", bar fill = level / the APK's level count, both tab labels shown, the
 * tabs widened to half the screen each, no close button
 * (the Home tabs leave the shop), no StarsEffect. */
static float shop_base(void) { return 136.0f - (floorf(res_sy(-120)) - 3); }   /* panel bottom, canvas y */

/* a shop cell's text width: the cells are 97 px between their lines */
#define SHOP_TEXT_W 89

/* t's lines centred on (x, y), step apart (12 for CJK), in a cell's width
 * and max_h pixels. CJK wraps up to ~13% wider than the cell (its glyphs
 * have 2 texels a font pixel, so a slight squeeze loses nothing, while a
 * kana left over on a line reads badly); Latin (1 texel a font pixel) wraps
 * at the cell's width. Too many lines: wrapped wider; each line is then
 * squeezed into the cell. */
static void shop_text_lines(const char *t, float x, float y, float step, float max_h, uint32_t rgb)
{
    char b[8][96];
    int wide, n, i, ww;
    for (ww = SHOP_TEXT_W;; ww += 12) {
        n = rl_wrap(t, ww, b, 8, &wide);
        if (wide && ww == SHOP_TEXT_W) continue;
        if (wide && step < 12) step = 12;
        if ((n - 1) * step + (wide ? 11 : 5) <= max_h || ww >= 2 * SHOP_TEXT_W) break;
    }
    for (i = 0; i < n; ++i) rl_text_fit(b[i], x, y + (n - 1) * step / 2 - i * step, SHOP_TEXT_W, rgb);
}

/* the shop's tabs: two wide halves of the screen (maintainer: big tabs as in
 * WebGL), 4 units from the edges and 4 apart */
#define SHOP_TAB_W 234

static void shop_tab_button(float l, int which, const char *icon, const char *label)
{
    float top = shop_base() + 160, cx = l + SHOP_TAB_W / 2;
    char act[16];
    snprintf(act, sizeof act, "ShopTab%d", which);
    ui_click_zone((RX(cx) - 240) / RES_SCALE, (top - 15) / RES_SCALE, SHOP_TAB_W / RES_SCALE, 30 / RES_SCALE, act,
                  menu_clickable());
    rl_sliced(shop_tab == which ? "ShopTabButton_disabled" : "ShopTabButton_normal", floorf(RX(l)), RY(top),
              SHOP_TAB_W, 30, 4, 8, 4, 4, RL_YELLOW);
    /* the label at 2x (a whole scale keeps the pixel font's strokes even;
     * 1x if a translation is too wide), the icon left of it, the pair
     * centred on whole pixels in the visible tab (the normal tab's top is 4
     * units lower) */
    {
        const ResSprite *ic = rl_art(icon);
        float k = 2, iw = ic && ic->w ? (float)ic->w / ic->res : 0, lw, l0, my;
        if (iw + 4 + rl_text_w(label, k) > SHOP_TAB_W - 16) k = 1;
        lw = (float)rl_text_w(label, k);
        l0 = floorf(cx - (iw + 4 + lw) / 2);
        my = top - (shop_tab == which ? 15 : 17);
        rl_sprite(icon, l0 + iw / 2, my, 1, 0x000000);
        rl_text(label, l0 + iw + 4 + lw / 2, my, k, 0x000000);
    }
}

static double shop_width(void)
{
    return shop_tab ? 499 : 6 + 97.0 * tm_mask_count;
}

static int shop_count(void) { return shop_tab ? 5 : tm_mask_count; }

/* block i's button (centre cx, bottom by, 84 x 23): records it as the D-pad
 * focus when selected; returns whether it is wholly on screen (only those
 * take clicks, so the focus never lands on a hidden button) */
static int shop_btn(int i, float cx, float by)
{
    if (i == shop_sel) {
        shop_fvalid = 1;
        shop_fx = cx / RES_SCALE; shop_fy = (by + 11.5f) / RES_SCALE;
        shop_fw = 84 / RES_SCALE; shop_fh = 23 / RES_SCALE;
    }
    return cx - 42 >= -240 && cx + 42 <= 240;
}

/* the D-pad: select block i, scroll so that it is wholly on screen
 * (blocks are 97 units apart from x 6 on both tabs) */
static void shop_select(int i)
{
    double l;
    int n = shop_count();
    if (i < 0) i = 0;
    if (i > n - 1) i = n - 1;
    shop_sel = i;
    l = 6 + 97.0 * i;
    if (l - 6 < A.HomeShopScrollProgress) A.HomeShopScrollProgress = l - 6;
    if (l + 97 + 6 > A.HomeShopScrollProgress + 480) A.HomeShopScrollProgress = l + 97 + 6 - 480;
}

static void shop_masks(float x0, float cy)
{
    int p, n = tm_mask_count;
    unsigned level = player_level();
    for (p = 0; p < n; ++p) {
        float lx = x0 + 6 + p * 97, cx = lx + 49;
        int st = mask_state(p, level), cur = p == mask_worn(), vis;
        char t[160], act[16];
        rl_vline(lx + 0.5f, cy, 120, 0x000000);
        vis = shop_btn(p, cx, cy - 60);
        if (cx < -300 || cx > 300) continue;
        rl_text_fit(mask_title(p, t, sizeof t), cx, cy + 56.5f, SHOP_TEXT_W, 0x000000);
        mask_icon(p, cur ? (int)floor(frac(A.TIMER * 2) * mask_frames(p, TM_MASK_IDLE)) : 0, cx, cy + 30,
                  st != MASK_OWNED);
        shop_text_lines(mask_bonus(p, t, sizeof t), cx, cy + (st == MASK_OWNED || st == MASK_BUY ? -6 : 3), 9,
                        st == MASK_OWNED || st == MASK_BUY ? 30 : 18, 0x000000);
        snprintf(act, sizeof act, "%s%d", st == MASK_OWNED ? "Mask" : "MaskBuy", p);
        if (st == MASK_OWNED) {
            rl_button(cx, cy - 60, 84, 23, cur ? 0x000000 : RL_YELLOW, cur ? "" : tr_or("str.btn.select", "SELECT"), act, menu_clickable() && vis);
            if (cur) rl_text(tr_or("str.btn.selected", "SELECTED"), cx, cy - 60 + 12.5f, 1, RL_YELLOW);
        } else if (st == MASK_BUY) {
            if (lang_current()) tr_int(t, sizeof t, "str.btn.buy.coins", tm_masks[p].cost);
            else snprintf(t, sizeof t, "BUY @%u", (unsigned)tm_masks[p].cost);
            rl_button(cx, cy - 60, 84, 23, RL_YELLOW, t, act, menu_clickable() && vis);
        } else if (st == MASK_AT_LEVEL) {
            tr_int(t, sizeof t, "str.btn.unlocksAt", tm_masks[p].level);   /* UNLOCKS AT\nLVL {0} */
            shop_text_lines(t, cx, cy - 48, 9, 30, 0x000000);
        } else {
            shop_text_lines(tr_or("str.winNewMask", "WIN\nNEW MASK"), cx, cy - 48, 9, 30, 0x000000);   /* from chests */
        }
    }
    rl_vline(x0 + 6 + n * 97 + 0.5f, cy, 120, 0x000000);
}

static void shop_bar(float cx, float cy, int level)
{
    const ResSprite *c = rl_art("Powerup_upgrade_bar_full");
    rl_sprite("Powerup_upgrade_bar_empty", cx, cy - 3, 1, RL_YELLOW);
    if (c && c->w && level > 0) {
        int w = c->w * level / tm_upgrade_count;
        dr_page(c->page);
        dr_sprite(c->x, c->y, w, c->h, floorf(RX(cx - 31.5f) + 1), floorf(RY(cy + 1)), (float)w / c->res,
                  (float)c->h / c->res, rl_rgb(RL_YELLOW));
    }
}

static void shop_powerups(float x0, float cy)
{
    static const char *const head[4] = {"COIN ADDICT", "FREEZE", "MAGNET", "SCORE BOOSTER"};
    static const char *const icon[4] = {"pw_Coin_addict_big", "pw_Freeze_big", "pw_Magnet_big", "pw_Score_booster"};
    static const char *const desc[4] = {"TURN SURROUNDING\nDOTS INTO COINS", "FREEZE ENEMIES\nAND TRAPS",
                                        "ATTRACT\nNEARBY DOTS", "ADDS +%d TO\nSCORE MULTIPLIER"};
    static const char *const head_key[4] = {"str.powerup.1", "str.powerup.2", "str.powerup.3", "str.powerup.4"};
    static const char *const desc_key[4] = {"str.coinAddict.description", "str.freeze.description",
                                            "str.magnet.description", "str.scoreBooster.description"};
    tm_progress *pr = app_powerups();
    char t[128], act[16];
    float cx = x0 + 6 + 4 + 44, tw;
    int i;
    if (!pr) return;
    /* BlockShield */
    rl_vline(x0 + 6.5f, cy, 120, 0x000000);
    rl_text_fit(tr_or("str.shield", "SHIELD"), cx, cy + 52, SHOP_TEXT_W, 0x000000);
    rl_sprite("pw_Shield_big", cx, cy + 26, 1, RL_YELLOW);
    snprintf(t, sizeof t, "%u", (unsigned)pr->shields);
    tw = (float)rl_text_w(t, 1);
    dr_rect(floorf(RX(cx + 18)), floorf(RY(cy + 20)), tw + 2, 9, rl_rgb(0x000000));
    rl_text(t, cx + 19 + tw / 2, cy + 15.5f, 1, RL_YELLOW);
    if (lang_current()) tr_int(t, sizeof t, "str.shield.description.short", tm_eco.shield_secs);
    else snprintf(t, sizeof t, "PROTECT YOURSELF\nFROM CRASHING\nFOR %d SEC.\nACTIVATES WITH O", tm_eco.shield_secs);
    shop_text_lines(t, cx, cy - 12, 9, 46, 0x000000);
    if (pr->shields >= tm_eco.shields_max) snprintf(t, sizeof t, "%s", tr_or("str.btn.upgrade.max", "MAX"));
    else if (lang_current()) tr_int(t, sizeof t, "str.btn.buy.coins", tm_eco.shield_cost);
    else snprintf(t, sizeof t, "BUY @%d", tm_eco.shield_cost);
    rl_button(cx, cy - 59, 84, 23, RL_YELLOW, t, "ShopBuyShield",
              shop_btn(0, cx, cy - 59) && menu_clickable() && pr->shields < tm_eco.shields_max);
    /* BlockCoinAddict .. BlockScoreBooster */
    for (i = 0; i < 4; ++i) {
        float lx = x0 + 103 + 97 * i;
        int lv = pr->upgrades[i];
        cx = lx + 49;
        rl_vline(lx + 0.5f, cy, 120, 0x000000);
        rl_text_fit(tr_or(head_key[i], head[i]), cx, cy + 52, SHOP_TEXT_W, 0x000000);
        rl_sprite(icon[i], cx, cy + 25, 1, RL_YELLOW);
        if (i == 3) {                                            /* lblBonusValue: get_powerupScoreAdd */
            snprintf(t, sizeof t, "+%d", tm_eco.score_add);
            rl_text(t, cx, cy + 25, 1, RL_YELLOW);
        }
        shop_bar(cx, cy, lv);
        if (lang_current()) tr_int(t, sizeof t, desc_key[i], tm_eco.score_add);
        else snprintf(t, sizeof t, desc[i], tm_eco.score_add);
        shop_text_lines(t, cx, cy - 23, 9, 30, 0x000000);
        if (lv >= tm_upgrade_count) snprintf(t, sizeof t, "%s", tr_or("str.btn.upgrade.max", "MAX"));
        else if (lang_current()) tr_int(t, sizeof t, "str.btn.upgrade.coins", (long)tm_upgrade_cost[lv]);
        else snprintf(t, sizeof t, "UPGRADE @%u", (unsigned)tm_upgrade_cost[lv]);
        snprintf(act, sizeof act, "ShopUpgrade%d", i);
        rl_button(cx, cy - 60, 84, 23, RL_YELLOW, t, act, shop_btn(1 + i, cx, cy - 60) && menu_clickable() && lv < tm_upgrade_count);
    }
    rl_vline(x0 + 491.5f, cy, 120, 0x000000);
}

void shop_buy(int which)       /* -1 the shield, 0..3 an upgrade */
{
    tm_progress *pr = app_powerups();
    double cost;
    if (!pr) return;
    if (which < 0) { if (pr->shields >= tm_eco.shields_max) return; cost = tm_eco.shield_cost; }
    else { if (pr->upgrades[which] >= tm_upgrade_count) return; cost = tm_upgrade_cost[pr->upgrades[which]]; }
    if (cost > E.Coins) { rl_nocoins = 1; return; }
    E.Coins -= cost;
    if (which < 0) pr->shields++;
    else pr->upgrades[which]++;
    engine_sound("Buy");
    app_powerups_save();
    save_progress();
}

void draw_shop(void)
{
    float base = shop_base(), cy = base + 66, dx, dy;
    double maxs = shop_width() + 6 - 480;
    int started;
    if (ui_scroll_zone(0, (base + 69) / RES_SCALE, 2 * RES_HALF_W, 126 / RES_SCALE,
                       menu_clickable(), "HomeShopDrag", &dx, &dy, &started)) {
        static double b0;
        if (started) b0 = A.HomeShopScrollProgress;
        A.HomeShopScrollProgress = b0 - dx * RES_SCALE;
    }
    if (A.HomeShopScrollProgress > maxs) A.HomeShopScrollProgress = maxs;
    if (A.HomeShopScrollProgress < 0) A.HomeShopScrollProgress = 0;
    if (!menu_clickable()) shop_sel = -1;
    shop_fvalid = 0;
    /* ShopNode lbl_header "SHOP" (16.5 units high; drawn at 2x, a whole
     * scale, so the pixel font stays even) 170
     * units above the panel's bottom, BtnShopClose (20 x 20, the yellow Close
     * 14 x 14) 4 units from the right with its top 180 above it */
    rl_text(tr_or("str.shop", "SHOP"), 0, base + 170, 2, RL_YELLOW);
    ui_click_zone((240 - 4 - 10) / RES_SCALE, (base + 170) / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "GoMapTab",
                  menu_clickable());
    rl_sprite("Close", 240 - 4 - 10, base + 170, 1, RL_YELLOW);
    shop_tab_button(-240 + 4, 0, "Tab_Masks_icon", tr_or("str.masks", "MASKS"));
    shop_tab_button(240 - 4 - SHOP_TAB_W, 1, "Tab_Powerups_icon", tr_or("str.powerups", "POWERUPS"));
    ui_flush();
    dr_rect(0, floorf(RY(base + 131)), 480, 131, rl_rgb(RL_YELLOW));
    {
        float x0 = -240 - floorf((float)A.HomeShopScroll + 0.5f);
        if (shop_tab) shop_powerups(x0, cy);
        else shop_masks(x0, cy);
    }
    ui_flush();
    if (rl_nocoins) draw_nocoins();
}

/* the shop on tab 0 masks / 1 powerups, scrolled to `scroll` (reference units), nothing selected */
void shop_show(int tab, double scroll)
{
    shop_tab = tab;
    shop_sel = -1;
    A.HomeShopScroll = A.HomeShopScrollProgress = scroll;
}

void app_home_scroll(int dir)
{
    if (!strcmp(A.backdrop, "Home") && A.DisplayProgress < 0.5 && !strcmp(A.MenuTab, "map"))
        A.HomeLevelScrollProgress += dir * 54;               /* a column */
    if (!strcmp(A.backdrop, "Home") && A.DisplayProgress < 0.5 && !strcmp(A.MenuTab, "shop")) {
        if (shop_sel >= 0) shop_select(shop_sel + dir);
        else A.HomeShopScrollProgress += dir * 97;
    }
}

static int shop_shown(void)
{
    return !strcmp(A.backdrop, "Home") && !strcmp(A.MenuTab, "shop") && menu_clickable();
}

/* the D-pad in the shop. LEFT / RIGHT step from block to block (the list
 * scrolls to keep the selected one on screen); UP / DOWN from the tabs or
 * the dock enter the blocks at the one under the cursor, and from a block
 * leave to the ordinary focus. Returns whether the press was used. */
int app_shop_nav(int dx, int dy, float cur_x, float cur_y)
{
    float base, y = cur_y * RES_SCALE;
    if (!shop_shown()) { shop_sel = -1; return 0; }
    base = shop_base();
    if (shop_sel >= 0) {
        if (dx) { shop_select(shop_sel + dx); return 1; }
        shop_sel = -1;
        return 0;
    }
    if ((dx && y < base + 131 && y > base) || (dy < 0 && y >= base + 131) || (dy > 0 && y <= base)) {
        int i = (int)floor((cur_x * RES_SCALE + 240 + A.HomeShopScrollProgress - 6) / 97);
        int first = (int)ceil(A.HomeShopScrollProgress / 97), last = (int)floor((A.HomeShopScrollProgress + 480 - 103) / 97);
        if (i < first) i = first;
        if (i > last) i = last;
        shop_select(i);
        return 1;
    }
    return 0;
}

int app_focus_hint(float *x, float *y, float *w, float *h)
{
    if (shop_sel < 0 || !shop_fvalid || !shop_shown()) return 0;
    *x = shop_fx; *y = shop_fy; *w = shop_fw; *h = shop_fh;
    return 1;
}

void app_focus_release(void) { shop_sel = -1; }
