/* Tomb of the Mask: Color -- the HUD and the screens over the stage (see hud.h).
 *
 * Laid out as the package's canvases are: CanvasScaler reference 160 x 284, matched
 * to the height, so on the 480 x 272 screen a canvas unit is U = 272/284 px and the
 * canvas is ~501 units wide. An element's anchor and position go through U (snapped
 * to whole pixels); sizes and the offsets inside a block are a texel a pixel, as the
 * UI art is a texel a unit. The font is baked a texel a unit at size 8 (color/extract.py
 * _font), so size 8 is gfx_text scale 1 and size 16 scale 2. */
#include "color/hud.h"
#include "color/game.h"
#include "platform/gfx.h"
#include "common/draw.h"
#include "common/lang.h"
#include "common/res.h"
#include "common/resdata.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <string.h>

#define U (272.0f / 284)     /* screen pixels per canvas unit (CanvasScaler 160 x 284, match height) */
#define YELLOW 0xf7ff00u     /* the labels' colour in GameCanvas / ReviveCanvas */
#define PURPLE 0xd600fau     /* BlinkController's second colour on TAP TO NEXT / SWIPE TO PLAY */

enum { UI_LEVEL, UI_COMPLETED, UI_AMAZING, UI_TAP_TO_NEXT, UI_REVIVE, UI_YOU_HAVE, UI_SETTINGS, UI_LOGO, UI_N };
/* the package's lblSwipeToPlay and btnTapToNext are touch prompts; the PSP plays with the D-pad and
 * goes on with X: the engine draws its own prompts */
#define PSP_PLAY "DPAD TO PLAY"   /* the font has no hyphen */
#define PSP_NEXT "PRESS X TO NEXT"
static const char *labels[UI_N];
#define CONGRATS_MAX 32
static const char *congrats[CONGRATS_MAX];   /* LevelCompletedBlockController.textsCongrats */
static int congrats_n;
static int glyph_cap = 5;    /* an upper-case letter's height in the baked font ('A') */
static const uint8_t *font_atlas;
static const GfxGlyph *font_glyphs;
static uint32_t font_n, font_w, font_h, font_ascent, font_cap, font_line;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

/* a string of the "ui" entry at *p: u32 length, bytes, NUL padded to 4; 0 if bad */
static const char *ui_str(const uint8_t *u, unsigned size, uint32_t *p)
{
    uint32_t len;
    const char *s;
    if (*p + 4 > size) return 0;
    len = rd32(u + *p); *p += 4;
    if (len > size - *p || len + (4 - len % 4) > size - *p || u[*p + len]) return 0;
    s = (const char *)u + *p;
    *p += len + (4 - len % 4);
    return s;
}

int hud_load(const void *font, unsigned font_size, const void *ui, unsigned ui_size)
{
    const uint8_t *f = font, *u = ui;
    uint32_t n, w, h, ascent, cap, line, og, oa, p;
    int i;
    /* "CFNT" n w h ascent cap line glyphs-offset atlas-offset (color/extract.py _font) */
    if (!f || font_size < 36 || memcmp(f, "CFNT", 4)) return 0;
    n = rd32(f + 4); w = rd32(f + 8); h = rd32(f + 12);
    ascent = rd32(f + 16); cap = rd32(f + 20); line = rd32(f + 24);
    og = rd32(f + 28); oa = rd32(f + 32);
    if (!n || n > 4096 || w > 512 || h > 512 || og > font_size || n * 16u > font_size - og
        || oa > font_size || w * h * 4u > font_size - oa || (oa & 15))
        return 0;
    /* "CUI3", UI_N labels, u32 n and n congratulations (color/extract.py _ui) */
    if (!u || ui_size < 4 || memcmp(u, "CUI3", 4)) return 0;
    for (p = 4, i = 0; i < UI_N; ++i)
        if (!(labels[i] = ui_str(u, ui_size, &p))) return 0;
    if (p + 4 > ui_size) return 0;
    congrats_n = (int)rd32(u + p); p += 4;
    if (congrats_n < 1 || congrats_n > CONGRATS_MAX) return 0;
    for (i = 0; i < congrats_n; ++i)
        if (!(congrats[i] = ui_str(u, ui_size, &p))) return 0;
    font_atlas = f + oa; font_glyphs = (const GfxGlyph *)(f + og);
    for (i = 0; i < (int)n; ++i)
        if (font_glyphs[i].cp == 'A' && font_glyphs[i].oy) glyph_cap = font_glyphs[i].oy;
    font_n = n; font_w = w; font_h = h; font_ascent = ascent; font_cap = cap; font_line = line;
    return 1;
}

int hud_congrats_count(void) { return congrats_n; }

void hud_init(void)
{
    gfx_load_font(font_atlas, (int)font_w, (int)font_h);
    gfx_font_set(font_glyphs, (int)font_n, (int)font_ascent, (int)font_cap, (int)font_line);
}

static uint32_t abgr(uint32_t rgb, float a)
{
    int al = (int)(a * 255 + 0.5f);
    if (al < 0) al = 0;
    if (al > 255) al = 255;
    return GFX_RGBA((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, al);
}

static float clamp01(double v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : (float)v; }
/* HM.Easing.easeIn (type 1, power 2) and linear, over [t0, t0 + d] */
static float ease_in(double t, double t0, double d) { float k = clamp01((t - t0) / d); return k * k; }
static float lin(double t, double t0, double d) { return clamp01((t - t0) / d); }
static float snap(float v) { return fm_floorf(v + 0.5f); }

/* The CanvasScaler matches height (160 x 284 reference), so the canvas spans the whole
 * screen: 272 px tall, 480 px wide (about 501 units). Anchors are fractions of the full
 * screen, as in the WebGL build in a landscape window; centre-anchored art lands at 240. */

/* an anchor (0..1, y up) plus a position in canvas units, as screen pixels */
static float ay(float anchor, float pos) { return snap(272 - anchor * 272 - pos * U); }

/* a UI sprite, its pivot on (x, y), a texel a pixel, scaled sx, sy round the pivot
 * (Animator2D scale); the trimmed art keeps its place in the full rect */
static void sprite(const char *name, float x, float y, float sx, float sy, uint32_t rgb, float a)
{
    const ResSprite *c = res_sprite_at(res_sprite(name));
    float r;
    if (!c || !c->w || a <= 0 || sx <= 0 || sy <= 0) return;
    r = c->res ? (float)c->res : 1.0f;
    {
        /* the columns that land on the screen only: the revive popup's man opens 100 times wide */
        float l = snap(x + c->left * sx / r), tw = sx / r;
        int i0 = l < 0 ? (int)fm_floorf(-l / tw) : 0, i1 = (int)fm_ceilf((480 - l) / tw);
        if (i1 > c->w) i1 = c->w;
        if (i1 <= i0) return;
        dr_page(c->page);
        dr_sprite(c->x + i0, c->y, i1 - i0, c->h, l + i0 * tw, snap(y + c->top * sy / r), (i1 - i0) * tw,
                  c->h * sy / r, abgr(rgb, a));
    }
}

/* a sliced sprite one texel tall, `w` texels wide, its top row at y: its ends (`edge`
 * texels) kept, the middle stretched; sx scales it round its centre (Animator2D scale x) */
static void sliced_line(const char *name, float x, float y, float w, int edge, float sx, uint32_t rgb, float a)
{
    const ResSprite *c = res_sprite_at(res_sprite(name));
    float e = edge * sx, l, mid;
    uint32_t col = abgr(rgb, a);
    if (!c || c->w <= 2 * edge || sx <= 0 || a <= 0) return;
    w *= sx;
    l = snap(x - w / 2);
    mid = w - 2 * e;
    dr_page(c->page);
    dr_sprite(c->x, c->y, edge, c->h, l, y, e, c->h, col);
    dr_sprite(c->x + edge, c->y, c->w - 2 * edge, c->h, l + e, y, mid, c->h, col);
    dr_sprite(c->x + c->w - edge, c->y, edge, c->h, l + e + mid, y, e, c->h, col);
}

static int text_scale(int size) { return size >= 16 ? size / 8 : 1; }
static int text_width(const char *s, int size) { return s ? gfx_text_width(s, text_scale(size)) : 0; }

/* the popup being drawn is scaled about (240, popup_cy), which goes to the
 * screen centre (as dr_scene_zoom); hit zones and the font follow it */
static float popup_k = 1, popup_cy = 136;
static int popup_scale_mode = 1;   /* 1 = original release x1, 2 = compact x2 */

void hud_set_popup_scale(int scale) { popup_scale_mode = scale == 2 ? 2 : 1; }
int hud_popup_scale(void) { return popup_scale_mode; }

/* integer popup zoom: x1 is the original layout, x2 the compact 2x layout */
static float popup_fit_px(float w, float h)
{
    (void)w; (void)h;
    return popup_scale_mode == 2 ? 2.0f : 1.0f;
}

static void popup_zoom_set(float k, float cy)
{
    popup_k = k; popup_cy = cy;
    dr_scene_zoom(k, 240, cy);
}

static void popup_zoom_reset(void)
{
    popup_k = 1; popup_cy = 136;
    dr_scene_zoom(1, 240, 136);
}

/* a size-8 (or 16, 24) label, its left edge at x, its capitals centred on y (Unity's
 * middle alignment centres the ascent-descent box, 64 + 24, which centres the caps) */
static void text_left(const char *s, float x, float y, int size, uint32_t rgb, float a)
{
    int sc = text_scale(size);
    if (!s || a <= 0) return;
    dr_flush();
    gfx_text_zoom(snap(x), snap(y - glyph_cap * sc / 2.0f) - (gfx_font_ascent() - glyph_cap) * sc,
                  s, abgr(rgb, a), sc, popup_k, 240, popup_cy);
    dr_invalidate();
}

/* the same, centred on x */
static void text(const char *s, float x, float y, int size, uint32_t rgb, float a)
{
    text_left(s, x - text_width(s, size) / 2.0f, y, size, rgb, a);
}

/* Button (9-sliced, pixel corners): a w x h box with its corners cut */
static void button(float x, float y, float w, float h, uint32_t rgb)
{
    float l = snap(x - w / 2), t = snap(y - h / 2);
    uint32_t col = abgr(rgb, 1);
    dr_rect(l + 1, t, w - 2, h, col);
    dr_rect(l, t + 1, w, h - 2, col);
}

/* a HorizontalLayoutGroup of an icon and a size-8 number (spacing 2), centred on x */
static void coin_row(const char *num, float x, float y, uint32_t rgb)
{
    const ResSprite *c = res_sprite_at(res_sprite("icon_coin"));
    float iw = c && c->w ? (float)c->w / (c->res ? c->res : 1) : 0, l = snap(x - (iw + 2 + text_width(num, 8)) / 2);
    sprite("icon_coin", l + iw / 2, y, 1, 1, rgb, 1);
    text_left(num, l + iw + 2, y, 8, rgb, 1);
}

/* BlinkController.Update on TAP TO NEXT / SWIPE TO PLAY (_colors yellow, purple;
 * _frequency 1): the colour runs linearly from one to the other over a period, then back */
static uint32_t blink(double t)
{
    double ph = fmod(t, 2.0);
    float k = (float)(ph < 1 ? ph : 2 - ph);
    uint32_t out = 0;
    int sh;
    for (sh = 0; sh < 24; sh += 8) {
        float a = (YELLOW >> sh) & 255, b = (PURPLE >> sh) & 255;
        out |= (uint32_t)(a + (b - a) * k + 0.5f) << sh;
    }
    return out;
}

/* SplashScreen: Background black; content (a CanvasGroup) holds LogoPG (its top 430 units
 * over the centre) and LogoHM (its top 20 under it) on the 1370 x 2436 canvas, drawn by the
 * builder at their PSP size in full colour (assets.splash_images) */
void hud_draw_splash(double t)
{
    const float k = 272.0f / 2436;
    float a = t < HUD_SPLASH_HOLD ? 1.0f : 1.0f - clamp01((t - HUD_SPLASH_HOLD) / HUD_SPLASH_FADE);
    int i;
    dr_rect(0, 0, 480, 272, 0xff000000u);
    if (a > 0)
        for (i = 0; i < res_image_count; ++i) {
            const ResImage *im = &res_images[i];
            float top = strcmp(im->name, "LogoPG") ? 136 + 20 * k : 136 - 430 * k;
            dr_image(im->name, fm_floorf(240 - im->w / 2.0f + 0.5f), fm_floorf(top + 0.5f), abgr(0xffffff, a));
        }
    /* Loading (Animator2d: Preloader_1..18 at 12 fps, then Preloader_1 for 6 frames, looping; 46 units
     * at scale 8.58, centred) while the game scene loads, once the logos are gone */
    if (t >= HUD_SPLASH_HOLD + HUD_SPLASH_FADE) {
        char b[16];
        int f = (int)((t - HUD_SPLASH_HOLD - HUD_SPLASH_FADE) * 12) % 24;
        snprintf(b, sizeof b, "Preloader_%d", f < 18 ? f + 1 : 1);
        sprite(b, 240, 136, 1, 1, 0xffffff, 1);
    }
}

/* OverlayMaskController: a black Image tiled with ScreenMask (2-unit rows, every other one
 * opaque), swapped with ScreenMaskInvert every 0.1 s; a unit is about a pixel at 272 rows.
 * As the TotM port's glitch_mask (src/totm/app_popup.c): that whole-screen flip blinks on the PSP LCD,
 * so the rows scroll a pixel every 3 frames at 60 Hz instead, the same 4 px / 0.2 s cycle */
static void stripes(float alpha, double clock)
{
    int y = (int)(clock * 20) & 3;
    uint32_t c = abgr(0x000000, alpha);
    if (alpha <= 0) return;
    dr_rect(0, 0, 480, (float)(y > 2 ? y - 2 : 0), c);
    for (; y < 272; y += 4) dr_rect(0, (float)y, 480, y + 2 > 272 ? 272.0f - y : 2, c);
}

/* screenOverlay: its Image black at the faded opacity, the mask rows over it while active */
void hud_draw_overlay(float alpha, double clock)
{
    if (alpha <= 0) return;
    stripes(1, clock);
    dr_rect(0, 0, 480, 272, abgr(0x000000, alpha));
}

/* StarsEffectController (starsColor yellow, prefabs Star_1, Star_2, Star_3 x 3; a star on an
 * even-unit grid place; ctor rate 50 a second on the 160 x 284 canvas, so 50 x 501 / 160 on
 * the screen's ~501 units). SpriteEffect: Star_1 4 frames, Star_2 5 frames at 10 fps, Star_3
 * one frame at 0.5 fps (2 s). A star's kind, place and birth follow from its number, so the
 * effect keeps no state. */
static uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}

static void stars(double t)
{
    static const char *const s1[4] = {"Star_1_1", "Star_1_2", "Star_1_3", "Star_1_4"};
    static const char *const s2[5] = {"Star_2_1", "Star_2_2", "Star_2_3", "Star_2_4", "Star_2_5"};
    const double rate = 50.0 * (480.0 / U) / 160.0;
    long last = (long)(t * rate), n;
    for (n = last - (long)(2.0 * rate) - 1; n <= last; ++n) {
        uint32_t h;
        double age;
        int kind, f;
        float x, y;
        if (n < 0) continue;
        h = hash32((uint32_t)n * 2654435761u + 0x5eedu);
        age = t - n / rate;
        kind = (int)(h % 5u);
        x = snap((float)((h >> 3) % 251u) * 2 * U);   /* the whole screen */
        y = ay(1, -(float)((h >> 11) % 142u) * 2);
        if (kind == 0) {
            if ((f = (int)(age * 10)) < 4) sprite(s1[f], x, y, 1, 1, YELLOW, 1);
        } else if (kind == 1) {
            if ((f = (int)(age * 10)) < 5) sprite(s2[f], x, y, 1, 1, YELLOW, 1);
        } else if (age < 2.0)
            sprite("Star_3_1", x, y, 1, 1, YELLOW, 1);
    }
}

/* GameCanvas's levelCompletedBlock and gameLogoBlock: 30 units tall, stretched across the
 * top, their centre 57 units down; the children hang off that centre a texel a pixel */
#define BLOCK_Y ay(1, -57)

/* gameLogoBlock (GameLogoController): imgLogo plays Logo_reveal_1..13 at 20 fps
 * (SpriteAnimationController), then ShowSeparatorAndSubName: imgLine from its width to the
 * left and lblLogo "COLOR" from its width to the right, each MoveToX -+10 (0.2 s, ease in)
 * then 0 (0.1 s); HideAnimated fades all three to 0 over 0.2 s */
#define LOGO_DONE (13 / 20.0)
static void logo_block(double t, double hide_t)
{
    static const char *const fr[13] = {"Logo_reveal_1", "Logo_reveal_2", "Logo_reveal_3", "Logo_reveal_4",
                                       "Logo_reveal_5", "Logo_reveal_6", "Logo_reveal_7", "Logo_reveal_8",
                                       "Logo_reveal_9", "Logo_reveal_10", "Logo_reveal_11", "Logo_reveal_12",
                                       "Logo_reveal_13"};
    const float y = BLOCK_Y;
    float a = hide_t < 0 ? 1.0f : 1.0f - lin(hide_t, 0, 0.2);
    int f = (int)(t * 20);
    if (a <= 0) return;
    /* imgLogo: 170 x 70, pivot bottom centre 20 under the block's centre */
    sprite(fr[f < 12 ? f : 12], 240, y + 20 - 35, 1, 1, 0xffffff, a);
    if (t >= LOGO_DONE) {
        double s = t - LOGO_DONE;
        float dx1 = -108 + (10 + 108) * ease_in(s, 0, 0.2) - 10 * ease_in(s, 0.2, 0.1);
        float dx2 = 48 - (10 + 48) * ease_in(s, 0, 0.2) + 10 * ease_in(s, 0.2, 0.1);
        sliced_line("Line_for_settings", 240 + dx1, y - 1, 108, 42, 1, 0xffffff, a);   /* 108 x 1, bottom on it */
        text(labels[UI_LOGO], 240 + dx2, y + 11, 16, 0xffffff, a);                     /* 48 x 22, top on it */
    }
}

/* levelCompletedBlock (AnimateWithSuccess): a random congratulation; imgLine scale x 0, then
 * 1 over 0.2 s (ease in) after 0.2 s; lblCompleted (44 x 11, bottom 2 over the centre) from
 * its width to the left, lblCongrats (70 x 22, top 2 over it) from its width to the right,
 * each after 0.2 s MoveToX -+10 (0.2 s, ease in) then 0 (0.1 s) */
static void completed_block(double t, int which)
{
    const float y = HUD_BOTTOM + 20;   /* under the level label and stage dots */
    const char *c;
    char key[24];
    float dx1 = -44 + (10 + 44) * ease_in(t, 0.2, 0.2) - 10 * ease_in(t, 0.4, 0.1);
    float dx2 = 70 - (10 + 70) * ease_in(t, 0.2, 0.2) + 10 * ease_in(t, 0.4, 0.1);
    if (which >= 0 && which < congrats_n) {
        snprintf(key, sizeof key, "color.congrats.%d", which);
        c = tr_or(key, congrats[which]);
    } else {
        c = tr_or("color.label.amazing", labels[UI_AMAZING]);
    }
    text(tr_or("color.label.completed", labels[UI_COMPLETED]), 240 + dx1, y - 2 - 5.5f, 8, 0xffffff, 1);
    sliced_line("Line_for_settings", 240, y - 1, 108, 42, ease_in(t, 0.2, 0.2), 0xffffff, 1);
    text(c, 240 + dx2, y - 2 + 11, 16, 0xffffff, 1);
}

/* uiMask: Mask_top (128 x 128, black, tiled) across the top: it covers the HUD strip
 * above the stage viewport (the stage itself starts at HUD_BOTTOM, never under it) */
static void top_mask(void)
{
    const ResSprite *c = res_sprite_at(res_sprite("Mask_top"));
    const float bottom = HUD_BOTTOM;
    if (!c || !c->w) return;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, 0, bottom - c->h, 480, c->h, abgr(0x000000, 1));
}

/* the frame's clock for the popups' mask rows (hud_draw runs first every frame) */
static double hud_clock;

static HudHit hits[HUD_HITS_MAX];
static int n_hits;
int hud_hits(const HudHit **list) { *list = hits; return n_hits; }
static void add_hit(float cx, float cy, float w, float h, int id)
{
    cx = 240 + (cx - 240) * popup_k;
    cy = 136 + (cy - popup_cy) * popup_k;
    w *= popup_k; h *= popup_k;
    if (n_hits < HUD_HITS_MAX) hits[n_hits].x = cx, hits[n_hits].y = cy, hits[n_hits].w = w, hits[n_hits].h = h,
                           hits[n_hits++].id = id;
}

void hud_draw(const HudState *s)
{
    char b[32];
    int i;
    hud_clock = s->clock;
    n_hits = 0;
    top_mask();
    if (s->won_t >= 0) {
        /* AnimateLevelComplete: the stars at once; game_overlay's mask rows FadeTo 1 over 0.4 s
         * after 1 s. Both lie under the canvas's content (sibling order) */
        stripes(lin(s->won_t, 1.0, 0.4), s->clock);
        stars(s->won_t);
    }
    /* lblLevel and stageIndicators (top centre): hidden under the game logo; ActivateStage
     * drops them from 100 units up (MoveBy, 0.2 s). Twice the canvas size on the PSP's screen */
    if (s->logo_t < 0 || s->start_t >= 0) {
        float dy = s->logo_t < 0 ? 0 : -snap(100 * U * (1 - lin(s->start_t, 0, 0.2)));
        snprintf(b, sizeof b, "%s %d", tr_or("color.label.level", labels[UI_LEVEL] ? labels[UI_LEVEL] : ""),
                 s->level + 1);
        text(b, 240, HUD_LABEL_Y + dy, 16, YELLOW, 1);
        /* three 12-unit dots, spacing 3 (HorizontalLayoutGroup, centred): Notif_on up to
         * `lit` (set_index), in wallColor0; the last one lit pops (AnimateLastIndicator:
         * ScaleTo 1.2 over 0.01 s, then 1 over 0.2 s) */
        for (i = 0; i < 3; ++i) {
            float sc = 1;
            if (i == s->lit - 1 && s->lit_t >= 0)
                sc = s->lit_t < 0.01 ? 1 + 0.2f * lin(s->lit_t, 0, 0.01) : 1.2f - 0.2f * lin(s->lit_t, 0.01, 0.2);
            sprite(i < s->lit ? "Notif_on" : "Notif_off", 240 + (i - 1) * 30, HUD_DOTS_Y + dy, 2 * sc, 2 * sc, s->rgb, 1);
        }
    }
    if (s->logo_t >= 0) {
        logo_block(s->logo_t, s->start_t);
        /* lblSwipeToPlay: bottom, 44 up, blinking; FadeTo 0 over 0.1 s on the first move */
        text(tr_or("color.prompt.play", PSP_PLAY), 240, ay(0, 44), 8, blink(s->clock),
             s->start_t < 0 ? 1 : 1 - lin(s->start_t, 0, 0.1));
    }
    /* btnSettings and btnShop are touch buttons: START opens the settings, the shop sells ads: dropped */
    if (s->won_t >= 0) {
        /* then ActivateBtnTapToNext: TAP TO NEXT (btnTapToNext, 44 up) FadeTo 1 over 0.1 s, blinking */
        completed_block(s->won_t, s->congrats);
        if (s->won_t >= HUD_TAP_AT)
            text(tr_or("color.prompt.next", PSP_NEXT), 240, ay(0, 44), 8, blink(s->won_t - HUD_TAP_AT),
                 lin(s->won_t, HUD_TAP_AT, 0.1));
    }
}

/* a 9-sliced sprite (`e` texels kept at each edge, a texel a pixel) filling w x h at (l, t) */
static void sliced(const char *name, float l, float t, float w, float h, int e, uint32_t rgb, float a)
{
    const ResSprite *c = res_sprite_at(res_sprite(name));
    int i, j, sw[3], sh[3], su[3], sv[3];
    float dw[3], dh[3], x, y;
    uint32_t col = abgr(rgb, a);
    if (!c || c->w <= 2 * e || c->h <= 2 * e || a <= 0) return;
    sw[0] = sw[2] = sh[0] = sh[2] = e;
    sw[1] = c->w - 2 * e; sh[1] = c->h - 2 * e;
    su[0] = c->x; su[1] = c->x + e; su[2] = c->x + c->w - e;
    sv[0] = c->y; sv[1] = c->y + e; sv[2] = c->y + c->h - e;
    dw[0] = dw[2] = dh[0] = dh[2] = (float)e;
    dw[1] = w - 2 * e; dh[1] = h - 2 * e;
    dr_page(c->page);
    for (j = 0, y = t; j < 3; y += dh[j++])
        for (i = 0, x = l; i < 3; x += dw[i++])
            dr_sprite(su[i], sv[j], sw[i], sh[j], x, y, dw[i], dh[j], col);
}

/* The port's popups take the TotM port's in-game popup (src/totm/app_stage.c draw_pause, PopupPause of
 * the WebGL build): a small Pop_up box a unit a pixel, a 20-tall header (the title, Close 10 in
 * from the top right corner, a line under it), cells split by Line_for_settings, 20-tall
 * Button / Button_tap buttons, size-8 text. Its DisplayProgress `dp` (0..1) opens them: the
 * mask rows and the black fade in up to 0.5, then the box grows from a wide thin bar
 * (W / k by H x k, k = 2 dp - 1) and its content fades in. Drawn with Color's own art. */
typedef struct { float l, t, w, a, y; } Popup;   /* y: the next row's top, pixels down from the box's top */

/* the compact settings rows: load / save / reset (each as wide as its label needs, at least
 * the original 34 px, 4 apart) and credits + language sharing the last row */
static const char *const prog_keys[3] = {"color.btn.load", "color.btn.save", "color.btn.reset"};
static const char *const prog[3] = {"LOAD", "SAVE", "RESET"};

static float settings_row1(float *bw)
{
    float total = 0;
    int i;
    for (i = 0; i < 3; ++i) {
        float w = text_width(tr_or(prog_keys[i], prog[i]), 8) + 6;
        if (w < 34) w = 34;
        bw[i] = w;
        total += w + (i ? 4 : 0);
    }
    return total;
}

static void settings_row3(float *cw, float *lw)
{
    *cw = text_width(tr_or("color.btn.credits", "CREDITS"), 8) + 6;
    if (*cw < 54) *cw = 54;
    *lw = text_width(lang_name(lang_current()), 8) + 6;
    if (*lw < 54) *lw = 54;
}

/* "MAP 1" / "MAP 2" / "MAP 3" / "MAP AUTO" and "POPUP 1" / "POPUP 2";
 * older COLOR.DAT without a key falls back to English */
static const char *scale_label(char *buf, size_t n, const char *key, const char *english, const char *v)
{
    return tr_str_or(buf, (int)n, key, english, v);
}

/* the map and popup scale buttons of the settings: labels, widths and the row total */
static float settings_scale_row(const HudSettings *s, float *mw, float *pw, char *m, char *q)
{
    char map_num[8];
    const char *mv = map_num;
    if (s->map_scale == COLOR_SCALE_AUTO)
        mv = tr_or("color.scale.auto", "AUTO");
    else
        snprintf(map_num, sizeof map_num, "%d", s->map_scale);
    const char *ml = scale_label(m, 32, "color.label.map", "MAP {0}", mv);
    const char *pl = scale_label(q, 32, "color.label.popup", "POPUP {0}",
                                 popup_scale_mode == 1 ? "1" : "2");
    *mw = text_width(ml, 8) + 6;
    if (*mw < 44) *mw = 44;
    *pw = text_width(pl, 8) + 6;
    if (*pw < 44) *pw = 44;
    return *mw + 4 + *pw;
}

/* the boxes, pixels: settings as PopupPause with four compact rows (load / save / reset,
 * music / sound / fps, map scale / popup size, credits / language; 124 x 129 in English,
 * wider only when a translated label needs it); the text popups keep the original 190
 * width unless their longest translated line needs more. At x2 the whole layout is
 * integer-doubled (up to 404 x 258, fitting the 480 x 272 screen) */
static void popup_size(int which, const HudSettings *s, float *w, float *h)
{
    float need = 0, t;
    if (which == HUD_POP_SETTINGS) {
        char m[32], q[32];
        float bw[3], cw, lw, mw, pw, r1 = settings_row1(bw), r2 = settings_scale_row(s, &mw, &pw, m, q);
        settings_row3(&cw, &lw);
        *w = 124;
        if (r1 + 14 > *w) *w = r1 + 14;
        if (r2 + 14 > *w) *w = r2 + 14;
        if (cw + 2 + lw + 14 > *w) *w = cw + 2 + lw + 14;
        t = text_width(tr_or("color.label.settings", labels[UI_SETTINGS]), 8) + 36;
        if (t > *w) *w = t;
        *h = 129;
        return;
    }
    *w = 190;
    if (which == HUD_POP_CREDITS) {
        char made_by[128];
        const char *rows[] = {tr_or("color.credits.title", "CREDITS"),
                              tr_or("color.credits.original", "ORIGINAL GAME & SOUNDS"),
                              tr_or("color.credits.company", "PLAYGENDARY LIMITED"),
                              tr_or("color.credits.psp", "PSP VERSION"),
                              tr_str(made_by, sizeof made_by, "color.credits.madeBy", "ENTITYBTW"),
                              tr_or("color.credits.full", "FULL CREDITS IN README.MD")};
        int i;
        for (i = 0; i < (int)(sizeof rows / sizeof *rows); ++i) {
            t = text_width(rows[i], 8);
            if (t > need) need = t;
        }
    } else if (which == HUD_POP_LOAD) {
        const char *rows[] = {tr_or("color.load.title", "LOAD GAME PROGRESS?"),
                              tr_or("color.load.line1", "PROGRESS MADE SINCE THE LAST SAVE"),
                              tr_or("color.load.line2", "WILL BE LOST.")};
        int i;
        for (i = 0; i < (int)(sizeof rows / sizeof *rows); ++i) {
            t = text_width(rows[i], 8);
            if (t > need) need = t;
        }
    } else {
        const char *rows[] = {tr_or("color.save.title", "SAVE YOUR GAME PROGRESS"),
                              tr_or("color.save.saved", "YOUR GAME PROGRESS HAS BEEN SAVED!")};
        int i;
        for (i = 0; i < (int)(sizeof rows / sizeof *rows); ++i) {
            t = text_width(rows[i], 8);
            if (t > need) need = t;
        }
    }
    if (need + 14 > *w) *w = need + 14;
    *h = which == HUD_POP_CREDITS ? 108 : which == HUD_POP_LOAD ? 84 : 46;
}

/* the mask and the growing box (PopUp_Dimensions: X / dp by Y x dp); returns 0 while the box
 * is not up yet. The box and content draw at the chosen popup zoom: x1 exact or compact x2. */
static int popup(int which, float dp, const HudSettings *s, Popup *p)
{
    float f = dp * 2 > 1 ? 1 : dp * 2, k = dp * 2 - 1, pw, ph, w, bh, z;
    if (dp <= 0) return 0;
    dr_rect(0, 0, 480, 272, abgr(0x000000, 0.784f * f));
    stripes(f, hud_clock);
    if (k <= 0) return 0;
    popup_size(which, s, &pw, &ph);
    z = popup_fit_px(pw, ph);
    popup_zoom_set(z, 136);
    w = pw / k > 480 ? 480 : snap(pw / k);
    bh = snap(ph * k) < 2 ? 2 : snap(ph * k);
    button(240, 136, w, bh, YELLOW);   /* Pop_up: 4 x 4, its corner texels cut */
    p->w = pw;
    p->l = snap(240 - pw / 2);
    p->t = snap(136 - ph / 2);
    p->a = k;
    p->y = 0;
    dr_clip((int)fm_floorf(240 - w * z / 2), (int)fm_floorf(136 - bh * z / 2),
            (int)fm_ceilf(240 + w * z / 2), (int)fm_ceilf(136 + bh * z / 2));
    return 1;
}

/* a Line_for_settings across the box less 7 a side, `y` pixels under the top */
static void popup_rule(const Popup *p, float y)
{
    sliced_line("Line_for_settings", 240, p->t + y, p->w - 14, 42, 1, 0x000000, p->a);
}

/* cell_header (20): the title in its middle, Close 10 in from the corner, the line at its bottom */
static void popup_title(Popup *p, const char *title, int close)
{
    text(title, 240, p->t + 10, 8, 0x000000, p->a);
    if (close) {
        sprite("Close", p->l + p->w - 10, p->t + 10, 1, 1, 0x000000, p->a);
        add_hit(p->l + p->w - 10, p->t + 10, 20, 20, HUD_HIT_CLOSE);   /* TotM's 20 x 20 zone */
    }
    popup_rule(p, 20);
    p->y = 26;
}

/* a line between cells: 8 tall */
static void popup_line(Popup *p)
{
    popup_rule(p, p->y + 1);
    p->y += 8;
}

/* a text row: 12 tall */
static void popup_text(Popup *p, const char *t)
{
    text(t, 240, p->t + p->y + 6, 8, 0x000000, p->a);
    p->y += 12;
}

/* a w x h button centred on (x, y): Button, Button_tap while held (the TotM port's rl_button);
 * registered as `id`; returns the face's centre */
static void tap_button(float x, float y, float w, float h, int id, int pressed, float a, float *cx, float *cy)
{
    float l = snap(x - w / 2), t = snap(y - h / 2);
    sliced(id == pressed ? "Button_tap" : "Button", l, t, w, h, 10, YELLOW, a);
    add_hit(l + w / 2, t + h / 2, w, h, id);
    *cx = snap(x);
    *cy = t + h / 2 - 1 + (id == pressed ? 2 : 0);   /* the art's 3-texel shadow under the face */
}

/* a 20-tall button w wide centred dx from the middle, its top at the row */
static void popup_button(const Popup *p, float dx, float w, int id, int pressed, float *cx, float *cy)
{
    tap_button(240 + dx, p->t + p->y + 10, w, 20, id, pressed, p->a, cx, cy);
}

static void popup_text_button(const Popup *p, float dx, float w, int id, int pressed, const char *label)
{
    float cx, cy;
    popup_button(p, dx, w, id, pressed, &cx, &cy);
    text(label, cx, cy, 8, 0x000000, p->a);
}

static void popup_icon_button(const Popup *p, float dx, int id, int pressed, const char *icon)
{
    float cx, cy;
    popup_button(p, dx, 20, id, pressed, &cx, &cy);
    sprite(icon, cx, cy, 1, 1, 0x000000, p->a);
}

void hud_draw_popup(int which, float dp, int pressed, const HudSettings *s)
{
    Popup p;
    int i;
    popup_zoom_reset();
    if (!popup(which, dp, s, &p)) return;
    switch (which) {
    case HUD_POP_SETTINGS: {
        /* PopupPause's cells: load / save / reset, music / sound / the frame rate
         * (20 x 20, 10 apart, "60" or "30" as the TotM port's pause), map scale,
         * credits + language; four compact rows */
        char m[32], q[32];
        float bw[3], r1 = settings_row1(bw), x = -r1 / 2, cw, lw, r3, mw, pw, r2;
        popup_title(&p, tr_or("color.label.settings", labels[UI_SETTINGS]), 1);
        for (i = 0; i < 3; ++i) {
            popup_text_button(&p, x + bw[i] / 2, bw[i], HUD_SET_LOAD + i, pressed, tr_or(prog_keys[i], prog[i]));
            x += bw[i] + 4;
        }
        p.y += 25;
        popup_icon_button(&p, -30, HUD_SET_MUSIC, pressed, s->music ? "Icon_music_on" : "Icon_music_off");
        popup_icon_button(&p, 0, HUD_SET_SOUND, pressed, s->sound ? "Icon_sound_on" : "Icon_sound_off");
        popup_text_button(&p, 30, 20, HUD_SET_FPS, pressed, s->fps60 ? "60" : "30");
        p.y += 25;
        r2 = settings_scale_row(s, &mw, &pw, m, q);
        popup_text_button(&p, -r2 / 2 + mw / 2, mw, HUD_SET_MAP, pressed, m);
        popup_text_button(&p, -r2 / 2 + mw + 4 + pw / 2, pw, HUD_SET_POPUP, pressed, q);
        p.y += 25;
        settings_row3(&cw, &lw);
        r3 = cw + 2 + lw;
        popup_text_button(&p, -r3 / 2 + cw / 2, cw, HUD_SET_CREDITS, pressed, tr_or("color.btn.credits", "CREDITS"));
        popup_text_button(&p, -r3 / 2 + cw + 2 + lw / 2, lw, HUD_SET_LANG, pressed, lang_name(lang_current()));
        break;
    }
    case HUD_POP_CREDITS: {
        /* pp_credits: the port's own lines, nothing from the package's text */
        char made_by[128];
        popup_title(&p, tr_or("color.credits.title", "CREDITS"), 1);
        popup_text(&p, tr_or("color.credits.original", "ORIGINAL GAME & SOUNDS"));
        popup_text(&p, tr_or("color.credits.company", "PLAYGENDARY LIMITED"));
        popup_line(&p);
        popup_text(&p, tr_or("color.credits.psp", "PSP VERSION"));
        popup_text(&p, tr_str(made_by, sizeof made_by, "color.credits.madeBy", "ENTITYBTW"));
        popup_line(&p);
        popup_text(&p, tr_or("color.credits.full", "FULL CREDITS IN README.MD"));
        break;
    }
    case HUD_POP_SAVED:   /* pp_saved */
        popup_title(&p, tr_or("color.save.title", "SAVE YOUR GAME PROGRESS"), 1);
        popup_text(&p, tr_or("color.save.saved", "YOUR GAME PROGRESS HAS BEEN SAVED!"));
        break;
    case HUD_POP_LOAD:    /* pp_load: cancel / load */
        popup_title(&p, tr_or("color.load.title", "LOAD GAME PROGRESS?"), 1);
        popup_text(&p, tr_or("color.load.line1", "PROGRESS MADE SINCE THE LAST SAVE"));
        popup_text(&p, tr_or("color.load.line2", "WILL BE LOST."));
        p.y += 6;
        popup_text_button(&p, -30, 54, HUD_HIT_CANCEL, pressed, tr_or("color.load.cancel", "CANCEL"));
        popup_text_button(&p, 30, 54, HUD_HIT_OK, pressed, tr_or("color.load.load", "LOAD"));
        break;
    }
    dr_clip(0, 0, 480, 272);
    popup_zoom_reset();
}

/* timeBar: Radial_bar (12 x 12, Sliced, border 5) round the content (half sizes hw, hh), a
 * rounded outline 2 texels thick inside the edge, masking a yellow Radial360 fill (origin top,
 * counter-clockwise) of `left`. A pixel is drawn when the sliced sprite is opaque there and its
 * centre lies within the filled sweep; runs of drawn pixels go out as one rect. */
static const unsigned char radial_bar_corner[5] = {0x18, 0x1c, 0x0e, 0x07, 0x03};  /* bit x = col x */

static int radial_bar_cell(int x, int w)   /* sliced index: 0..4 in a border, 5 in the middle */
{
    return x < 5 ? x : x >= w - 5 ? w - 1 - x : 5;
}

/* a monotone stand-in for atan2(Y, X) in [0, 4) (the "diamond angle") */
static float diamond(float X, float Y)
{
    if (Y >= 0) return X >= 0 ? Y / (X + Y) : 1 - X / (Y - X);
    return X < 0 ? 2 - Y / (-X - Y) : 3 + X / (X - Y);
}

static void time_frame(float left, float hw, float hh)
{
    const float x0 = fm_floorf(240 - hw), y0 = fm_floorf(136 - hh);
    const int w = (int)(hw * 2), h = (int)(hh * 2);
    const float a = left * 6.2831853f, lim = left >= 1 ? 4 : diamond(cosf(a), sinf(a));
    int y, pass;
    if (left <= 0) return;
    /* pass 0: the rows of the top and bottom borders, horizontal runs; pass 1: the side
     * columns between them, vertical runs */
    for (pass = 0; pass < 2; pass++)
        for (y = 0; y < (pass ? 4 : h); y++) {
            int col = pass ? (y < 2 ? y : w - 4 + y) : 0, n = pass ? h - 10 : w, run = -1, i;
            if (!pass && radial_bar_cell(y, h) == 5) continue;
            for (i = 0; i <= n; i++) {
                int px = pass ? col : i, py = pass ? 5 + i : y, on = 0;
                if (i < n) {
                    int sx = radial_bar_cell(px, w), sy = radial_bar_cell(py, h);
                    on = sx == 5 ? sy < 2 : sy == 5 ? sx < 2 : (radial_bar_corner[sy] >> sx) & 1;
                    /* atan2(-dx, -dy): 0 up, growing toward the left (y grows down) */
                    if (on) on = diamond(hh - py - 0.5f, hw - px - 0.5f) < lim;
                }
                if (on && run < 0) run = i;
                if (!on && run >= 0) {
                    if (pass) dr_rect(x0 + col, y0 + 5 + run, 1, i - run, abgr(YELLOW, 1));
                    else dr_rect(x0 + run, y0 + y, i - run, 1, abgr(YELLOW, 1));
                    run = -1;
                }
            }
        }
}

/* PopupReviveController (1.10.57, color-format.md "The revive popup's animation"): the
 * elements' slide, screen pixels toward the side each comes from (v), at t since the popup
 * opened, or end_t since the choice. AnimateTransformFrom: from v x the canvas width (_rect,
 * 480 px), MoveBy -v (width + 5) over 0.2 s easing out, then MoveTo the place over 0.1 s.
 * AnimateTransformTo: MoveBy -5 v over 0.1 s, then v x the width over 0.3 s easing in. */
static float rv_slide(double t, int end, double end_t)
{
    const float o = 5 * U;
    float u;
    if (end) {
        u = lin(end_t, 0.1, 0.3);
        return snap(end_t < 0.1 ? -o * (float)(end_t / 0.1) : -o + 480 * u * u);
    }
    u = 1 - lin(t, 0, 0.2);
    return snap(t < 0.2 ? 480 - (480 + o) * (1 - u * u) : -o * (1 - lin(t, 0.2, 0.1)));
}

/* The revive popup (ReviveCanvas, PopupReviveController), yellow over the overlay's mask rows
 * (its Image is clear), which appear and go with the popup. Opening: the elements slide in
 * (rv_slide), coinsBlock and btnClose from the left, lblRevive and the coin button from the
 * right; the man (image) opens from a line 100 wide and 0.1 tall, ScaleTo 0.9 x 0.1 over
 * 0.2 s easing out, then to 1 x 1 over 0.1 s, then plays Revive_pop at 12 fps; the time bar
 * shows and runs from HUD_RV_OPEN. On a choice the time bar goes, the elements slide out and
 * the man plays Revive_1..8 or Give_up_1..12 at 12 fps; after the last frame the popup is
 * destroyed at once. Content (VerticalLayoutGroup, middle centre): the man 50 tall, the header
 * 30 (lblRevive), the coin button 34 (70 x 22, the cost); btnClose (or O) gives up. */
void hud_draw_revive(double t, int end, double end_t, float left, uint32_t coins, int cost, int can_buy, int pressed)
{
    const float top = 136 - 124 / 2;   /* the content column, 124 tall round the centre */
    float slide = rv_slide(t, end, end_t), sx = 1, sy = 1, cx, cy;
    int waiting = t >= HUD_RV_OPEN && !end;
    char b[24];
    if (end && end_t >= (end == 1 ? HUD_RV_HAPPY : HUD_RV_SAD)) return;
    popup_zoom_reset();
    stripes(1, hud_clock);
    if (popup_scale_mode == 2) {
        /* compact x2: the same column in logical 240 x 136 units, every art and
         * font pixel doubled, with the gaps tightened so it fits 480 x 272 */
        float sl = slide * 0.5f;
        popup_zoom_set(2, 136);
        if (waiting) time_frame(left, 76, 46);    /* timeBar: 152 x 92 logical, 304 x 184 px */
        /* btnClose: 38 units up becomes logical y 189 (28 px doubled at 242) */
        sprite("Close", 240 - sl, 189, 1, 1, YELLOW, 1);
        if (waiting) add_hit(240, 189, 30, 30, HUD_HIT_CLOSE);   /* 60 x 60 px on screen */
        /* coinsBlock above the bar */
        text(tr_or("color.label.youHave", labels[UI_YOU_HAVE]), 240 - sl, 74, 8, YELLOW, 1);
        snprintf(b, sizeof b, "%u", (unsigned)coins);
        coin_row(b, 240 - sl, 83, YELLOW);
        /* the man, then the header and coin button */
        if (end == 1) snprintf(b, sizeof b, "Revive_%d", 1 + (int)(end_t * 12 > 7 ? 7 : end_t * 12));
        else if (end == 2) snprintf(b, sizeof b, "Give_up_%d", 1 + (int)(end_t * 12 > 11 ? 11 : end_t * 12));
        else snprintf(b, sizeof b, "Revive_pop_%d", t < HUD_RV_OPEN ? 1 : 1 + (int)((t - HUD_RV_OPEN) * 12) % 5);
        if (!end && t < 0.2) {
            float u = 1 - lin(t, 0, 0.2);
            sx = 100 + (0.9f - 100) * (1 - u * u); sy = 0.1f;
        } else if (!end && t < HUD_RV_OPEN) {
            float u = lin(t, 0.2, 0.1);
            sx = 0.9f + 0.1f * u; sy = 0.1f + 0.9f * u;
        }
        sprite(b, 240, 115, sx, sy, YELLOW, 1);
        text(tr_or("color.label.revive", labels[UI_REVIVE]), 240 + sl, 145, 16, YELLOW, 1);
        snprintf(b, sizeof b, "%d", cost);
        if (can_buy && waiting) {
            tap_button(240 + sl, 165, 70, 22, HUD_HIT_REVIVE, pressed, 1, &cx, &cy);
            coin_row(b, cx, cy, 0x000000);
        } else {
            button(240 + sl, 165, 70, 22, can_buy ? YELLOW : 0x7b7f00u);
            coin_row(b, 240 + sl, 165, 0x000000);
        }
        popup_zoom_reset();
        return;
    }
    /* x1: the original release layout, full height on the 480 x 272 screen */
    if (waiting) time_frame(left, snap(132 * U / 2), snap(146 * U / 2));   /* timeBar: 132 x 146 units */
    /* btnClose: bottom centre, 38 units up, 32 x 32 units; Close 14 x 14 in #f7ff00 */
    sprite("Close", 240 - slide, ay(0, 38), 1, 1, YELLOW, 1);
    if (waiting) add_hit(240, ay(0, 38), snap(32 * U), snap(32 * U), HUD_HIT_CLOSE);
    /* coinsBlock: YOU HAVE, the coin icon and the wallet */
    text(tr_or("color.label.youHave", labels[UI_YOU_HAVE]), 240 - slide, ay(0.5f, 94), 8, YELLOW, 1);
    snprintf(b, sizeof b, "%u", (unsigned)coins);
    coin_row(b, 240 - slide, ay(0.5f, 84), YELLOW);
    /* cell_icon: image, col #f7ff00 (the art's black stays black) */
    if (end == 1) snprintf(b, sizeof b, "Revive_%d", 1 + (int)(end_t * 12 > 7 ? 7 : end_t * 12));
    else if (end == 2) snprintf(b, sizeof b, "Give_up_%d", 1 + (int)(end_t * 12 > 11 ? 11 : end_t * 12));
    else snprintf(b, sizeof b, "Revive_pop_%d", t < HUD_RV_OPEN ? 1 : 1 + (int)((t - HUD_RV_OPEN) * 12) % 5);
    if (!end && t < 0.2) {
        float u = 1 - lin(t, 0, 0.2);
        sx = 100 + (0.9f - 100) * (1 - u * u); sy = 0.1f;
    } else if (!end && t < HUD_RV_OPEN) {
        float u = lin(t, 0.2, 0.1);
        sx = 0.9f + 0.1f * u; sy = 0.1f + 0.9f * u;
    }
    sprite(b, 240, top + 5 + 25, sx, sy, YELLOW, 1);
    /* cell_header (from the right): lblRevive, #f7ff00 */
    text(tr_or("color.label.revive", labels[UI_REVIVE]), 240 + slide, top + 5 + 50 + 15, 16, YELLOW, 1);
    /* cell_coins (from the right): btnDontinueCoins, a yellow Button, its label black; dimmed
     * and not a button when the wallet is short */
    snprintf(b, sizeof b, "%d", cost);
    if (can_buy && waiting) {
        tap_button(240 + slide, top + 5 + 80 + 17, 70, 22, HUD_HIT_REVIVE, pressed, 1, &cx, &cy);
        coin_row(b, cx, cy, 0x000000);
    } else {
        button(240 + slide, top + 5 + 80 + 17, 70, 22, can_buy ? YELLOW : 0x7b7f00u);
        coin_row(b, 240 + slide, top + 5 + 80 + 17, 0x000000);
    }
    popup_zoom_reset();
}
/* the TotM port's draw_cursor: a 2-pixel cyan (0, 255, 255, 200) frame 2 out round the focused
 * button, else a white 12-pixel cross with a black middle */
void hud_draw_cursor(float x, float y, int focus)
{
    int i;
    for (i = 0; i < n_hits; ++i)
        if (hits[i].id == focus) {
            float l = snap(hits[i].x - hits[i].w / 2), t = snap(hits[i].y - hits[i].h / 2), w = hits[i].w, h = hits[i].h;
            uint32_t c = abgr(0x00ffff, 200 / 255.0f);
            dr_rect(l - 2, t - 2, w + 4, 2, c); dr_rect(l - 2, t + h, w + 4, 2, c);
            dr_rect(l - 2, t, 2, h, c); dr_rect(l + w, t, 2, h, c);
            return;
        }
    if (focus >= 0) return;   /* focused, but its popup is not up (opening or closing) */
    x = fm_floorf(x); y = fm_floorf(y);
    dr_rect(x - 1, y - 6, 2, 12, abgr(0xffffff, 1));
    dr_rect(x - 6, y - 1, 12, 2, abgr(0xffffff, 1));
    dr_rect(x - 1, y - 1, 2, 2, abgr(0x000000, 1));
}
