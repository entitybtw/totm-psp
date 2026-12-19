/* The TotM home screen: the shop (masks and powerups), its D-pad focus and
 * the home scroll. */
#include "app_home.h"
#include "app_intro.h"
#include "app_map.h"
#include "app_stage.h"
#include "app.h"
#include "app_backdrop.h"
#include "host.h"
#include "app_audio.h"
#include "app_draw.h"
#include "app_popup.h"
#include "app_roulette.h"
#include "app_save.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include "common/mask.h"
#include "arcade/game.h"
#include "platform/fastmath.h"
#include "platform/sfx.h"
#include "platform/audio.h"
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
 * Assumed (not taken from the package shop controller): labels "BUY @n" /
 * "UPGRADE @n" / "MAX", bar fill = level / the APK's level count, both tab labels shown, the
 * tabs widened to half the screen each, no close button
 * (the Home tabs leave the shop), no StarsEffect. */
static float shop_base(void) { return 136.0f - (fm_floorf(res_sy(-120)) - 3); }   /* panel bottom, canvas y */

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
    rl_sliced(shop_tab == which ? "ShopTabButton_disabled" : "ShopTabButton_normal", fm_floorf(RX(l)), RY(top),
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
        l0 = fm_floorf(cx - (iw + 4 + lw) / 2);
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
        dr_sprite(c->x, c->y, w, c->h, fm_floorf(RX(cx - 31.5f) + 1), fm_floorf(RY(cy + 1)), (float)w / c->res,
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
    dr_rect(fm_floorf(RX(cx + 18)), fm_floorf(RY(cy + 20)), tw + 2, 9, rl_rgb(0x000000));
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
    if (cost > Stage.Coins) { rl_nocoins = 1; return; }
    Stage.Coins -= cost;
    if (which < 0) pr->shields++;
    else pr->upgrades[which]++;
    play_sound("Buy");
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
    dr_rect(0, fm_floorf(RY(base + 131)), 480, 131, rl_rgb(RL_YELLOW));
    {
        float x0 = -240 - fm_floorf((float)A.HomeShopScroll + 0.5f);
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

/* ------------------------------------------------------------ the rest of Home
 * The chest button, PopupMissions, BlockTop (coins, XP bar, missions and
 * settings buttons, the score count), PopupNewLevel, the arcade node and
 * draw_home itself. */
int ms_open;                           /* PopupMissions (draw_missions) */
int nl_open;

#define HD_ROW (136 - 20)               /* header row centre, canvas units */

/* GameSettings.blinkAnimationMaterial (ui_blink_green_yellow, shader
 * HappyMagenta/UI/DefaultBlink): the vertex colour runs
 * lerp(_Color1 #00FFD2, _Color2 #FFF600, |2 fract(t * 2.5) - 1|), a 0.4 s
 * triangle wave; badges and blinking ButtonExts use it */
static uint32_t blink_green_yellow(void)
{
    double f = A.TIMER * 2.5, w;
    w = fabs(2 * (f - floor(f)) - 1);
    return ((uint32_t)(255 * w + 0.5) << 16) | ((uint32_t)(255 - 9 * w + 0.5) << 8) | (uint32_t)(210 * (1 - w) + 0.5);
}

/* BtnPlayRouletteFull (ScreenMain/BlockOffers): the cyan Pop_up plate with
 * the black Chest_small, "OPEN CHEST" and a white badge with "1" while a chest
 * is free. As in the WebGL build it spans the bottom dock (anchors 0..1 of the
 * same block as BtnShop/BtnStory/BtnArcade) and sits right above it, its
 * content centred. Registered before the tab content (so it wins the click)
 * and drawn after it (so it is on top). */
void chest_button_rect(float *l, float *t, float *w)
{
    float dock_top = fm_floorf(res_sy(-150 + 30));                /* top of the tab buttons, pixels */
    *l = fm_floorf(240.0f - RES_HALF_W * RES_SCALE) + 4;
    *w = 480.0f - 2 * *l;
    *t = dock_top - 2 - CHEST_H;
}

static void chest_button_click(void)
{
    float l, t, w;
    chest_button_rect(&l, &t, &w);
    ui_click_zone(0, (136 - (t + CHEST_H / 2.0f)) / RES_SCALE, w / RES_SCALE, CHEST_H / RES_SCALE,
                  "RouletteOpen", menu_clickable());
}

static void draw_chest_button(void)
{
    const char *label = tr_or("str.btn.openChest", "OPEN CHEST");
    int tw = rl_text_w(label, 1), cw = 14 + 4 + tw;
    float l, t, w, cx, cy;
    chest_button_rect(&l, &t, &w);
    if (!strcmp(ui_current_click(), "RouletteOpen")) t += 2;
    cy = 136 - (t + CHEST_H / 2.0f);
    cx = fm_floorf(-cw / 2.0f);                                    /* content left, PSP units from centre */
    ui_flush();
    rl_sliced("Pop_up", l, t, w, (float)CHEST_H, 2, 2, 2, 2, 0x00ffd2);
    rl_sprite("Chest_small", cx + 7, cy, 1, 0x000000);
    rl_text(label, cx + 14 + 4 + tw / 2.0f, cy, 1, 0x000000);
    if (chest_is_free()) {
        rl_sprite("Circle", cx + cw + 12, cy, 1, blink_green_yellow());
        rl_text_ink("1", cx + cw + 12, cy, 1, 0x000000);
    }
    ui_flush();
}

/* PopupMissions (package UI layout; MissionsController, MissionNodeController
 * of the WebGL build): Pop_up 152 x 216, cells from the top:
 * cell_header 21 ("MISSIONS", btn_close at +66), then three node_mission
 * cells 65 high: img_line 140 on the top edge, img_icon 26 x 26 at (-57,
 * -18), lbl_description from x -38 centred 12 down, ImgProgressBg 108 x 9
 * (Progress_bar_back, bottom 31 down, x 16) with img_progressBar 106 x 7
 * and "value/goal", buttons_container 140 x 24 centred 47.5 down with
 * BtnClaimReward ("CLAIM n@") once the mission is done. BtnComplete (skip by
 * Skipit/video) has no PSP counterpart. PopupController's show and hide
 * animation as the other popups (popup_anim_at). Strings: Language.en
 * str.mission.description.*. The icon per type follows the sprite names
 * (Mission_1_Map_1 .. Mission_8_Spin; assumed, not read from the code). */
static double ms_t0, ms_hide = -1;
static int ms_snd;

void missions_open(void)
{
    if (ms_open || !host.powerups || !TM_HAS(TM_FEAT_MISSIONS)) return;
    ms_open = 1; ms_t0 = A.TIMER; ms_hide = -1; ms_snd = 0;
}

void missions_close(void)
{
    if (!ms_open || ms_hide >= 0) return;
    ms_hide = A.TIMER;
    play_apk_pitch("PopUp", 1.4);
}

static int missions_ready_count(const tm_progress *p)
{
    int i, n = 0;
    for (i = 0; i < 3; ++i) n += tm_mission_ready(p, i);
    return n;
}

/* BtnClaimRewardPressed -> ClaimReward: the coins (PlayBuySound), the next
 * mission in the slot (DataManager), saved */
void mission_claim(int slot)
{
    static uint32_t rng = 0x2545f491u;
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    uint32_t before;
    if (!p || slot < 0 || slot > 2 || !ms_open || ms_hide >= 0) return;
    before = p->coins;
    rng ^= (uint32_t)(A.TIMER * 1000);
    if (!tm_claim_mission(p, slot, &rng)) return;
    Stage.Coins += p->coins - before;
    play_apk("Buy");
    if (host.powerups_save) host.powerups_save();
    save_progress();
}

static void mission_text(char *out, size_t n, int type, uint32_t goal)
{
    if (lang_current()) {                  /* str.mission.description.<type>[.1 once/.2 twice/.3 n] */
        char k[40];
        if (type == 1 || type == 7) snprintf(k, sizeof k, "str.mission.description.%d.%d", type, goal <= 2 ? (int)goal : 3);
        else snprintf(k, sizeof k, "str.mission.description.%d", type);
        tr_int(out, (int)n, k, (long)goal);
        return;
    }
    static const char *const fmt[8] = {
        "COMPLETE STAGE %u\nIN STORY MODE", "PLAY ARCADE MODE\n%u TIMES", "COLLECT %u DOTS",
        "COLLECT %u STARS", "COMPLETE STAGE %u\nWITHOUT REVIVE", "COLLECT ALL DOTS\nIN %u STAGES",
        "GAIN SCORE %u IN\nARCADE IN ONE RUN", "OPEN CHEST %u TIMES"};
    if (type == 1 && goal <= 2) { snprintf(out, n, goal == 1 ? "PLAY ARCADE MODE ONCE" : "PLAY ARCADE MODE TWICE"); return; }
    if (type == 7 && goal <= 2) { snprintf(out, n, goal == 1 ? "OPEN CHEST ONCE" : "OPEN CHEST TWICE"); return; }
    snprintf(out, n, fmt[type & 7], (unsigned)goal);
}

void draw_missions(void)
{
    static const char *const icon[8] = {"Mission_1_Map_1", "Mission_2_Arcade_1", "Mission_3_Dots",
        "Mission_4_Stars", "Mission_5_Map_2", "Mission_6_Map_3", "Mission_7_Arcade_2", "Mission_8_Spin"};
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    popup_anim pa;
    char t[128], a[16];
    int i, ok;
    int big = popup_get_scale() == 2;
    float bw = big ? 232 : 152, bh = big ? 132 : 216;
    if (!p || popup_anim_at(A.TIMER - ms_t0, ms_hide >= 0 ? A.TIMER - ms_hide : -1, bw, bh, 4, &pa)) {
        ms_open = 0;                                   /* MissionsController.DestroyPopup */
        return;
    }
    if (!ms_snd && A.TIMER - ms_t0 >= 0.4) { ms_snd = 1; play_apk("PopUp"); }
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (!pa.bg) return;
    popup_view(popup_fit(bw, bh), 0);
    popup_bg(pa.w, pa.h, 0);
    if (big) {
        /* compact x2: three 38-tall rows in 232 x 132 logical units, doubled */
        float hdx = pa.dx[0];
        rl_text(tr_or("str.missions", "MISSIONS"), hdx, 57, 1, 0x000000);
        ui_click_zone((106 + hdx) / RES_SCALE, 58 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "MissionsClose", ok);
        rl_sprite("Close", 106 + hdx, 58, 1, 0x000000);
        for (i = 0; i < 3; ++i) {
            float dx = pa.dx[i + 1], rt = 48 - 38.0f * i, rc = rt - 19, fill;
            uint32_t goal = tm_mission_goal_of(p, i), v = tm_mission_shown(p, i);
            int type = p->mission_type[i] & 7;
            rl_line(dx, rt, 216);
            rl_sprite(icon[type], -95 + dx, rc, 1, 0x000000);
            mission_text(t, sizeof t, type, goal);
            rl_text_box(t, -28 + dx, rc, 100, 0x000000);
            if (tm_mission_ready(p, i)) {
                char act[16], r[16];
                snprintf(r, sizeof r, " %u@", (unsigned)tm_mission_reward[type][p->mission_index[i] % 7]);
                if (lang_current()) tr_str(t, sizeof t, "str.mission.claim", r);
                else snprintf(t, sizeof t, "CLAIM%s", r);
                snprintf(act, sizeof act, "MissionClaim%d", i);
                rl_button(69 + dx, rc - 12, 78, 24, RL_YELLOW, t, act, ok);
            } else {
                float bx = 69 + dx, bty = rc + 4.5f, fx, fw, px, pr;
                int lw;
                fill = goal ? (float)v / (float)goal : 0;
                if (fill > 1) fill = 1;
                snprintf(a, sizeof a, "%u/%u", (unsigned)v, (unsigned)goal);
                rl_sliced("Progress_bar_back", fm_floorf(RX(bx - 39) + 0.5f), fm_floorf(RY(bty) + 0.5f),
                          78, 9, 2, 2, 2, 2, 0x000000);
                lw = rl_text_w(a, 1) + 4;
                px = fm_floorf(RX(bx) - lw / 2.0f);
                fx = fm_floorf(RX(bx - 38) + 0.5f);
                fw = fmaxf(4, fm_floorf(76 * fill + 0.5f));
                pr = px + lw;
                if (fx + fw > pr && fx + fw < pr + 4) fw = pr - fx;
                if (fill > 0)
                    rl_sliced("Progress_bar", fx, fm_floorf(RY(bty - 1) + 0.5f), fw, 7, 2, 2, 2, 2, RL_YELLOW);
                dr_rect(px, fm_floorf(RY(bty) + 0.5f), (float)lw, 9, rl_rgb(0x000000));
                rl_text(a, bx, rc, 1, RL_YELLOW);
            }
        }
        return;
    }
    /* cell_header: 108 .. 87 */
    rl_text(tr_or("str.missions", "MISSIONS"), pa.dx[0], 97.5f, 1, 0x000000);
    ui_click_zone((66 + pa.dx[0]) / RES_SCALE, 97.5f / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "MissionsClose", ok);
    rl_sprite("Close", 66 + pa.dx[0], 97.5f, 1, 0x000000);
    for (i = 0; i < 3; ++i) {
        float x = pa.dx[i + 1], top = 87 - 65.0f * i, fill;
        uint32_t goal = tm_mission_goal_of(p, i), v = tm_mission_shown(p, i);
        int type = p->mission_type[i] & 7;
        const char *nl;
        rl_line(x, top, 140);
        rl_sprite(icon[type], -57 + x, top - 18, 1, 0x000000);
        mission_text(t, sizeof t, type, goal);
        nl = strchr(t, '\n');
        if (nl) {
            char l1[96];
            snprintf(l1, sizeof l1, "%.*s", (int)(nl - t), t);
            rl_text(l1, -38 + x + rl_text_w(l1, 1) / 2.0f, top - 12 + 5.5f, 1, 0x000000);
            rl_text(nl + 1, -38 + x + rl_text_w(nl + 1, 1) / 2.0f, top - 12 - 5.5f, 1, 0x000000);
        } else
            rl_text(t, -38 + x + rl_text_w(t, 1) / 2.0f, top - 12, 1, 0x000000);
        /* ImgProgressBg: x -38 .. 70, top - 31 .. top - 22 */
        rl_sliced("Progress_bar_back", fm_floorf(RX(-38 + x) + 0.5f), fm_floorf(RY(top - 22) + 0.5f), 108, 9, 2, 2, 2, 2, 0x000000);
        fill = goal ? (float)v / (float)goal : 0;
        if (fill > 1) fill = 1;
        snprintf(a, sizeof a, "%u/%u", (unsigned)v, (unsigned)goal);
        /* value_container: a black plate (spaces either side) under the yellow
         * label. A fill ending a pixel or two past the plate would show its
         * end cap as a stroke right of the digits ("6/10" read as "6/101"),
         * so such an end is tucked under the plate. */
        {
            int w = rl_text_w(a, 1) + 4;
            float px = fm_floorf(RX(16 + x) - w / 2.0f), fx = fm_floorf(RX(-37 + x) + 0.5f);
            float fw = fmaxf(4, fm_floorf(106 * fill + 0.5f)), pr = px + w;
            if (fx + fw > pr && fx + fw < pr + 4) fw = pr - fx;
            if (fill > 0)
                rl_sliced("Progress_bar", fx, fm_floorf(RY(top - 23) + 0.5f), fw, 7, 2, 2, 2, 2, RL_YELLOW);
            dr_rect(px, fm_floorf(RY(top - 22) + 0.5f), (float)w, 9, rl_rgb(0x000000));
            rl_text(a, 16 + x, top - 26.5f, 1, RL_YELLOW);
        }
        if (tm_mission_ready(p, i)) {
            char act[16];
            char r[16];
            snprintf(r, sizeof r, " %u@", (unsigned)tm_mission_reward[type][p->mission_index[i] % 7]);
            if (lang_current()) tr_str(t, sizeof t, "str.mission.claim", r);
            else snprintf(t, sizeof t, "CLAIM%s", r);
            snprintf(act, sizeof act, "MissionClaim%d", i);
            /* buttons_container 140 x 24 at (0, -15) from the 65-high cell's centre (rl_button y = bottom edge) */
            rl_button(x, top - 32.5f - 15 - 12, 140, 24, RL_YELLOW, t, act, ok);
        }
    }
}
/* ScreenMain BlockHeader (webgl_ui_dump.py ScreenMain): LevelProgress
 * (Exp_bar_back 70 x 12, "LVL" and the level on the left, Exp_bar 55 x 8
 * filled by DataManager.NextLevelProgressOnLevel(allScore, level)) and
 * BtnMissions below it (Missions_icon 14 x 14, a white Circle badge with the
 * count of done missions: UpdateMissionsCount). Part of the main HUD: drawn
 * on every Home tab but the shop (it has its own header), at 2x under the
 * coin counter (the WebGL canvas is 160 units wide on a phone).
 *
 * GameOverController.<UpdateScore>d__67 after a story
 * stage or an arcade run: Score_count plays looped while the bar counts the
 * new points in (and the arcade SCORE label counts up), over 0.5 s per level
 * crossed plus one (field 56 = 0.5 * (levels + 1): read as such, the exact
 * operand is not certain); then StopAudioSource, New_record with the NEW
 * label scaled 5 -> 1 in 0.2 s when the best was beaten, and
 * GameStateController.ShowNewLevel (PopupNewLevel) on a level up. The
 * SCORE xN / MAX plates are not drawn. */
static uint32_t lv_shown = 0xFFFFFFFFu, lv_from, lv_to;
static double lv_t0 = -1, lv_dur, lv_new_t = -1;
static int lv_after_arcade, nl_level;
/* a level reached by a count that ended off an idle Home (a stage or the
 * arcade starting, another popup up): PopupNewLevel waits for Home */
static int nl_pending;
static double nl_t0, nl_hide = -1;
static int nl_live;                     /* the box takes touches (PopupController) */
static int nl_snd;

/* a run starting: PopupNewLevel waits for Home again, PopupMissions goes */
void home_popups_drop(void)
{
    if (nl_open) { nl_pending = nl_level; nl_open = 0; }
    ms_open = 0;
}

void home_reset(void)    /* ResetGame */
{
    nl_open = nl_pending = 0; lv_t0 = -1; lv_shown = 0xFFFFFFFFu; lv_after_arcade = 0;
}

void home_after_arcade(void) { lv_after_arcade = 1; lv_new_t = -1; }
int app_new_level_pending(void) { return nl_pending; }

static float level_fill(uint32_t xp)
{
    unsigned lv = tm_level(xp);
    if (lv >= 20 || tm_level_xp[lv] <= tm_level_xp[lv - 1]) return 1;
    return (float)(xp - tm_level_xp[lv - 1]) / (float)(tm_level_xp[lv] - tm_level_xp[lv - 1]);
}

/* 0..1 of the running count, or 1 with no count (the arcade score label) */
static double score_count_u(void)
{
    if (lv_t0 < 0) return 1;
    if (A.TIMER < lv_t0) lv_t0 = A.TIMER;   /* A.TIMER restarted (a story stage): count again */
    return fmin(1, (A.TIMER - lv_t0) / lv_dur);
}

/* Home with nothing on top and no screen change running: the only state a
 * popup may open in by itself */
int home_idle(void)
{
    return !strcmp(A.backdrop, "Home") && A.DisplayProgress <= 0.01 && !strcmp(A.Transition, "0") && ar_hide < 0 && !app_popup_open() &&
           !roulette_open && !rl_nocoins && !su_active();
}

static void score_count_step(const tm_progress *p)
{
    const SfxClip *c = sfx_find("Score_count");
    static double loop_t;
    if (lv_shown == 0xFFFFFFFFu || lv_shown > p->xp) lv_shown = p->xp;
    if (nl_pending && !nl_open && home_idle()) {           /* ShowNewLevel */
        nl_open = 1; nl_level = nl_pending; nl_t0 = A.TIMER; nl_hide = -1; nl_snd = 0; nl_live = 0;
        nl_pending = 0;
    }
    if (lv_t0 < 0) {
        if ((lv_shown == p->xp && !lv_after_arcade) || A.DisplayProgress > 0.01 || app_popup_open()) return;
        lv_from = lv_shown; lv_to = p->xp; lv_t0 = A.TIMER;
        lv_dur = 0.5 * (tm_level(lv_to) - tm_level(lv_from) + 1);
        loop_t = -1;
    }
    if (score_count_u() < 1) {
        lv_shown = lv_from + (uint32_t)((lv_to - lv_from) * score_count_u());
        if (c && (loop_t < 0 || A.TIMER - loop_t >= c->samples / 22050.0)) { loop_t = A.TIMER; play_apk("Score_count"); }
        return;
    }
    lv_shown = lv_to; lv_t0 = -1;
    if (c) audio_stop_pcm(c->pcm);
    if (lv_after_arcade && host.arcade_scores) {
        unsigned sc = 0, best = 0; int record = 0;
        host.arcade_scores(&sc, &best, &record);
        if (record) { lv_new_t = A.TIMER; play_apk("New_record"); }
    }
    lv_after_arcade = 0;
    if (tm_level(lv_to) > tm_level(lv_from)) nl_pending = (int)tm_level(lv_to);
}

/* ScreenMain/BlockTop (webgl_ui_dump.py ScreenMain), at 2x: BlockHeader is
 * a 20-unit row at the top with LevelProgress (70 x 12, left 8) on the left
 * and BlockCoins (Coin_icon, the count at size 8, btnAddCoins Plus_button - not drawn on PSP;
 * right -4) on the right; under it BtnMissions (20 x 20 at (4, -20), badge
 * Circle with the ready count) on the left and BtnSettings (20 x 20 at
 * (-4, -20)) on the right, PSP: buttons moved up right under the row (maintainer 2026-12-02). The shop
 * keeps only the coins (it has its own header and close button). The
 * horizontal spacing of BlockCoins' layout group is assumed (2 units). */
#define HD_BTN (136 - 46)               /* BtnMissions / BtnSettings centre, right under the row */
static void draw_coins_block(void)
{
    /* BlockCoins without WebGL's Plus_button (maintainer 2026-12-02: no plus
     * next to the coins); the count stays a link to the shop. */
    const ResSprite *ic = rl_art("Coin_icon");
    float r = 240 - 8, iw = ic && ic->w ? 2.0f * ic->w / ic->res : 0;
    float x;
    char t[16];
    snprintf(t, sizeof t, "%g", Stage.Coins);
    x = r - rl_text_w(t, 2) / 2.0f;
    rl_text(t, x, HD_ROW, 2, RL_YELLOW);
    x -= rl_text_w(t, 2) / 2.0f + 4 + iw / 2;
    rl_sprite("Coin_icon", x, HD_ROW, 2, RL_YELLOW);
    ui_click_zone((x - iw / 2 + r) / 2 / RES_SCALE, HD_ROW / RES_SCALE, (r - x + iw / 2) / RES_SCALE, 40 / RES_SCALE,
                  "GoShopTab", menu_clickable());
}

static void header_button(float bx, const char *icon, const char *action)
{
    int down = !strcmp(ui_current_click(), action);
    ui_click_zone(bx / RES_SCALE, HD_BTN / RES_SCALE, 40 / RES_SCALE, 40 / RES_SCALE, action, menu_clickable());
    rl_sprite(icon, bx, HD_BTN - (down ? 2 : 0), 2, RL_YELLOW);
}

/* LevelProgress: the XP bar (not in an APK without the level table or its art, TM_FEAT_LEVELS) */
static void draw_xp_bar(void)
{
    const ResSprite *c = rl_art("Exp_bar");
    float fill, l = -240 + 16, y = HD_ROW;
    char t[8];
    unsigned lv = tm_level(lv_shown);
    fill = level_fill(lv_shown);
    rl_sprite("Exp_bar_back", l + 70, y, 2, RL_YELLOW);
    rl_text(tr_or("str.lvl", "LVL"), l + 12.5f, y + 6.4f, 1, 0x000000);
    snprintf(t, sizeof t, "%u", lv);
    rl_text_ink(t, l + 12, y - 3, 1, 0x000000);   /* ink-centred in the LVL square (B1) */
    if (c && c->w && fill > 0) {
        float s = 2.0f / c->res, w = fm_floorf(c->w * fill + 0.5f);
        dr_page(c->page);
        dr_sprite(c->x, c->y, w, c->h, fm_floorf(RX(l + 26) + 0.5f), fm_floorf(RY(y + 8) + 0.5f), w * s, c->h * s,
                  rl_rgb(RL_YELLOW));
    }
}

static void draw_level_block(void)
{
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    char t[8];
    int n;
    if (!p) return;
    score_count_step(p);                /* also the arcade score count-up, with or without the bar */
    if (TM_HAS(TM_FEAT_LEVELS)) draw_xp_bar();
    if (!TM_HAS(TM_FEAT_MISSIONS)) return;   /* BtnMissions: not in an APK without missions */
    /* BtnMissions; badge at (-2, -1) from the button's right middle, 18 x 18 */
    header_button(-240 + 28, "Missions_icon", "MissionsOpen");
    if (A.UnlockedLevels > 1) tm_mission_credit_stages(p, (uint32_t)A.UnlockedLevels - 1);
    n = missions_ready_count(p);
    if (n > 0) {
        float bx = -240 + 48 - 4, by = HD_BTN + 8;
        snprintf(t, sizeof t, "%d", n);
        rl_sprite("Circle", bx, by, 2, blink_green_yellow());
        rl_text_ink(t, bx, by, 2, 0x000000);   /* label Text size 8 (as the coins); WebGL offset (0.5, 0) dropped: ink-centred (B1) */
    }
}

static void draw_block_top(void)
{
    draw_coins_block();
    if (!strcmp(A.MenuTab, "shop")) return;
    header_button(240 - 28, "Settings_button", "SettingsPopUp");
    draw_level_block();                 /* slides out with BlockTop (ar_shift) */
}

/* PopupNewLevel (webgl_ui_dump.py PopupNewLevel, NewLevelController with the
 * New_level clip): Pop_up_new_level 114 x 160 at y +20, cells: header 20
 * "YOU HAVE REACHED", cell_level 14 ("LEVEL" over a line 100), cell_icon 50
 * (Eagle 100 x 42, the level in the 16-size font at +5), cell_reward 10
 * "REWARD", cell_description 36 "SCORE MULTIPLIER X{n}", cell_close 30 with
 * btn_close 72 x 26 (label "OK", str.btn.ok). "NEW MASK UNLOCKED" is not
 * shown.
 * Timeline (WebGL NewLevelController.ShowContent, func 55509, and
 * <ShowContentCoroutine>d__7, func 55507): ScreenMask FadeIn(0.6, 0.2), whose
 * callback turns animation_eagle on (160 x 160 at the screen centre, colour
 * (1, 0.965, 0), Animator ImageEagleAnimation, clip NewLevel: new_level_1..14
 * at 20 fps, Image disabled at 0.7 s). The coroutine waits each frame until
 * that Image is off, then StarsEffect.ActivateEmitter (the whole screen,
 * rate 40, prefabs Star_1, Star_2, Star_3 x3, not autoStart), the eagle off
 * and the base PopupController.ShowContent: the box comes in as in every
 * popup, from NL_BODY on, with its popup sound (New_level). */
#define NL_EAGLE 0.2                    /* FadeIn's callback */
#define NL_BODY (NL_EAGLE + 0.7)        /* the clip turns its Image off */
static const SeRect nl_stars = {0, 0, 2 * RES_HALF_W, 360, 40, 5};

void new_level_close(void)
{
    if (!nl_open || nl_hide >= 0 || !nl_live) return;
    nl_hide = A.TIMER;
    play_apk_pitch("PopUp", 1.4);
}

void draw_new_level(void)
{
    popup_anim pa;
    char t[128], score[128];
    int ok, big = popup_get_scale() == 2;
    float bw = 114, bh = big ? 132 : 160;
    double tt = A.TIMER - nl_t0, tb = tt - NL_BODY;
    const char *you = tr_or("str.youHaveReached", "YOU HAVE REACHED");
    const char *lvl = tr_or("str.level", "LEVEL");
    const char *rew = tr_or("str.reward", "REWARD");
    const char *btn = tr_or("str.btn.ok", "OK");
    if (lang_current()) tr_int(score, sizeof score, "str.scoreMultX", nl_level);
    else snprintf(score, sizeof score, "SCORE MULTIPLIER X%d", nl_level);
    if (big) {
        int need = 100, w;                 /* the Eagle is 100 logical units wide */
        w = rl_text_w(you, 1); if (w > need) need = w;
        w = rl_text_w(lvl, 1); if (w > need) need = w;
        w = rl_text_w(rew, 1); if (w > need) need = w;
        w = rl_text_w(score, 1); if (w > need) need = w;
        bw = (float)need + 16.0f;
        if (bw > 220.0f) bw = 220.0f;
    }
    if (popup_anim_at(tb < 0 ? 0 : tb, nl_hide >= 0 ? A.TIMER - nl_hide : -1, bw, bh, 5, &pa)) {
        nl_open = 0;
        stars_effect(NULL, 0);
        return;
    }
    if (nl_hide < 0 && tb < 0) {        /* the first FadeIn; the base one later is already there */
        float m = (float)(tt / 0.2 > 1 ? 1 : tt / 0.2);
        pa.black = 0.6f * m; pa.stripes = m * m;
    }
    /* New_level_5 (2.3 s fanfare, loud from its start) begins with the eagle so its rise plays over the
     * eagle clip and the box lands on its peak; it used to start 0.4 s into the box, after the eagle
     * (maintainer: out of sync). WebGL's exact trigger was not found statically. */
    if (!nl_snd && tt >= NL_EAGLE) { nl_snd = 1; play_apk("New_level_5"); }
    nl_live = pa.live;
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (tb >= 0) stars_effect(&nl_stars, pa.stripes);
    ui_flush();
    popup_view(popup_fit(bw, bh), 0);
    if (nl_hide < 0 && tt >= NL_EAGLE && tb < 0) {
        int f = (int)((tt - NL_EAGLE) * 20);
        snprintf(t, sizeof t, "new_level_%d", (f > 13 ? 13 : f) + 1);
        ti_sprite(t, 0, 0, rl_rgb(RL_YELLOW));
    }
    if (!pa.bg) return;
    popup_bg(pa.w, pa.h, 0);
    if (big) {
        /* compact x2: the same cells in 132 logical units, doubled; the box grows for long translations */
        rl_text(you, pa.dx[0], 56, 1, 0x000000);
        rl_text(lvl, pa.dx[1], 43, 1, 0x000000);
        rl_line(pa.dx[1], 36, 100);
        rl_sprite("Eagle", pa.dx[2], 11, 1, 0x000000);
        snprintf(t, sizeof t, "%d", nl_level);
        rl_text(t, pa.dx[2], 16, 2, RL_YELLOW);
        rl_text(rew, pa.dx[3], -16, 1, 0x000000);
        rl_text2(score, pa.dx[3], -30, 0x000000);
        rl_button(pa.dx[4], -64, 72, 26, RL_YELLOW, btn, "NewLevelClose", ok);
        return;
    }
    rl_text(you, pa.dx[0], 70, 1, 0x000000);
    rl_text(lvl, pa.dx[1], 53, 1, 0x000000);
    rl_line(pa.dx[1], 46, 100);
    rl_sprite("Eagle", pa.dx[2], 21, 1, 0x000000);
    snprintf(t, sizeof t, "%d", nl_level);
    rl_text(t, pa.dx[2], 26, 2, RL_YELLOW);
    rl_text(rew, pa.dx[3], -6, 1, 0x000000);
    rl_text(score, pa.dx[3], -20, 1, 0x000000);
    rl_button(pa.dx[4], -64, 72, 26, RL_YELLOW, btn, "NewLevelClose", ok);
}
/* ScreenMain/ArcadeNode (WebGL ui tree, research/webgl-arcade-tab.md): the
 * description, the Gates image between two burning torches, SCORE | BEST and
 * PLAY ARCADE, centred on the screen. Purple (0.839, 0, 1) but the yellow
 * values and button; texts at font size 8 (1x), the button label at 14. */
#define AR_PURPLE 0xd600ffu
static void draw_arcade_node(void)
{
    unsigned score = 0, best = 0;
    int record = 0;
    float s = 1;
    char b[16], torch[8];
    if (ar_hide >= 0) {                 /* HideContentCoroutine's ArcadeNode scale */
        double t = A.TIMER - ar_hide, u;
        if (t < AR_GROW) { u = t / AR_GROW; s = (float)(1 + 0.1 * u * (2 - u)); }
        else { u = (t - AR_GROW) / AR_SHRINK; s = u >= 1 ? 0 : (float)(1.1 * (1 - u * u)); }
        if (s <= 0) return;
    }
    if (!strcmp(A.Transition, "Arcade")) return;   /* shrunk away; the screen change runs */
    if (host.arcade_scores) host.arcade_scores(&score, &best, &record);
    /* WebGL fits the 160-unit-wide canvas to a phone, where the gates fill
     * 3/8 of the width; the PSP draws the node's texts and art at 2x (crisp,
     * nearest) round the gates at y = 13 so it fits between the header and
     * the chest bar. The button keeps its 1x size (the popups use the chosen size). */
    float z = 2 * s, gy = 13 * s;
    {
        char l[48];
        rl_text(tr_line(l, sizeof l, "str.arcade.description", "CLASSIC ENDLESS MODE", 0), 0, 86 * s, z, AR_PURPLE);
    }
    /* WebGL's "NO ENERGY REQUIRED" line left out: this port has no energy (A2, maintainer) */
    rl_sprite("Gates_1", 0, gy, z, AR_PURPLE);
    /* Torch_1/2: Image Torch_1, pivot at the bottom (+-22, -11), Animator
     * clip Torch = Torch_1..4 at 12 fps, looping */
    snprintf(torch, sizeof torch, "Torch_%d", (int)(A.TIMER * 12) % 4 + 1);
    rl_sprite(torch, -22 * z, gy - 6.5f * z, z, AR_PURPLE);
    rl_sprite(torch, 22 * z, gy - 6.5f * z, z, AR_PURPLE);
    rl_text(tr_or("str.score", "SCORE"), -50 * z, gy + 3 * z, z, AR_PURPLE);
    rl_sprite("score_separator", -50 * z, gy - 2.5f * z, z, 0xffffff);
    snprintf(b, sizeof b, "%u", lv_after_arcade ? (unsigned)(score * score_count_u()) : score);
    rl_text(b, -50 * z, gy - 8 * z, z, RL_YELLOW);
    if (record && !lv_after_arcade) {          /* NEW: scale 5 -> 1 in 0.2 s (OutQuad) after the count */
        /* A.TIMER restarts at 0 with a story stage: a start time ahead of it is an old one, the scale done */
        double u = lv_new_t < 0 || A.TIMER < lv_new_t ? 1 : fmin(1, (A.TIMER - lv_new_t) / 0.2);
        float k = (float)(5 - 4 * u * (2 - u));
        rl_text(tr_or("str.new", "NEW"), 50 * z, gy + 11 * z, z * k, 0xffffff);
    }
    rl_text(tr_or("str.best", "BEST"), 50 * z, gy + 3 * z, z, AR_PURPLE);
    rl_sprite("score_separator", 50 * z, gy - 2.5f * z, z, 0xffffff);
    snprintf(b, sizeof b, "%u", best);
    rl_text(b, 50 * z, gy - 8 * z, z, RL_YELLOW);
    rl_button_k(0, -60 * s, 110 * s, 26 * s, RL_YELLOW, tr_or("str.playArcade", "PLAY ARCADE"), 2 * s, "OpenArcade",
                menu_clickable() && ar_hide < 0);
}

void draw_home(void)
{
    float dx, dy;
    int started;
    if (behind_black()) return;
    ui_set_fx(0, 0, 0);
    ar_shift(110 * ar_slide());
    ui_tab_button(0, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "map", !strcmp(A.MenuTab, "map"),
                  menu_clickable(), "GoMapTab", 0, 0);
    ui_tab_button(-TAB_W, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "shop", !strcmp(A.MenuTab, "shop"),
                  menu_clickable(), "GoShopTab", 0, 0);
    /* the stage editor is cut; its tab is the NumPlay arcade */
    ui_tab_button(TAB_W, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "arcade", !strcmp(A.MenuTab, "arcade"),
                  menu_clickable(), "GoArcadeTab", 0, 0);
    if (strcmp(A.MenuTab, "shop")) chest_button_click();
    ar_shift(0);
    /* no tab title: WebGL BlockHeader is only the level and the coins */
    ui_set_fx(160, -20, 0);
    if (!strcmp(A.MenuTab, "map")) {
        if (ui_scroll_zone(0, 0, 2 * RES_HALF_W, 220, menu_clickable(), "HomeLevelScroll", &dx, &dy, &started)) {
            static double base;
            if (started) base = A.HomeLevelScrollProgress;
            A.HomeLevelScrollProgress = base + dx * RES_SCALE;   /* the old pixel speed, in 2-pixel units */
        }
        /* lbl_storyDescription (str.story.description); lbl_storyHeader "MAP"
         * left out as the arcade node's header is: the MAP tab names it */
        rl_text(tr_or("str.story.description", "STAGE BASED MODE"), 0, 86, SM_K, SM_PURPLE);
        su_update();
        ns_update();
        LevelList();
        if (A.HomeLevelScrollProgress < 0) A.HomeLevelScrollProgress = 0;
        if (A.HomeLevelScrollProgress > sm_max_scroll()) A.HomeLevelScrollProgress = sm_max_scroll();
    } else if (!strcmp(A.MenuTab, "arcade")) {
        draw_arcade_node();
    } else {
        draw_shop();
    }
    ar_shift(110 * ar_slide());
    if (strcmp(A.MenuTab, "shop")) draw_chest_button();
    ar_shift(-70 * ar_slide());
    draw_block_top();
    ar_shift(0);
}
