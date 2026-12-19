/* The TotM UI drawing helpers (canvas units, sprites, 9-sliced images, the
 * pixel font, buttons), shared by the screens and popups of app*.c. Canvas
 * units: 1 px each, y up, 0 at the screen centre. */
#include "app_draw.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <string.h>

uint32_t rl_rgb(uint32_t rgb) { return res_pen_rgba(rgb, 0); }
float RX(float x) { return 240.0f + x; }      /* canvas units (y up, centre 0) -> pixels */
float RY(float y) { return 136.0f - y; }

const ResSprite *rl_art(const char *name) { return res_sprite_at(res_sprite(name)); }

/* a sprite centred on (x, y) units, k pixels per texel row of art */
void rl_sprite(const char *name, float x, float y, float k, uint32_t rgb)
{
    const ResSprite *c = rl_art(name);
    float s;
    if (!c || !c->w) return;
    s = k / c->res;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, fm_floorf(RX(x) - c->w * s / 2 + 0.5f), fm_floorf(RY(y) - c->h * s / 2 + 0.5f),
              c->w * s, c->h * s, rl_rgb(rgb));
}

/* Unity's sliced Image: corners kept, edges and middle stretched; x, y the
 * box's left and top in pixels */
void rl_sliced(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                      uint32_t rgb)
{
    rl_sliced_k(name, l, t, w, h, bl, bt, br, bb, 1, rgb);
}

/* a 1-px vertical line h pixels tall centred on (x, y) units: Vertical_line
 * (1 x 120), stretched to h */

/* the same with the borders drawn kx by ky pixels per texel (a scaled transform) */
void rl_sliced_xy(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                         float kx, float ky, uint32_t tint)
{
    const ResSprite *c = rl_art(name);
    int col, row;
    if (!c || !c->w) return;
    /* borders wider than the art shrink to fit it, in proportion */
    if (bl + br > c->w) { bl = c->w * bl / (bl + br); br = c->w - bl; }
    if (bt + bb > c->h) { bt = c->h * bt / (bt + bb); bb = c->h - bt; }
    dr_page(c->page);
    for (row = 0; row < 3; ++row)
        for (col = 0; col < 3; ++col) {
            int su = col == 0 ? 0 : col == 1 ? bl : c->w - br, sw = col == 0 ? bl : col == 1 ? c->w - bl - br : br;
            int sv = row == 0 ? 0 : row == 1 ? bt : c->h - bb, sh = row == 0 ? bt : row == 1 ? c->h - bt - bb : bb;
            /* no middle texels (Pop_up is 4 x 4 with 2-texel borders): stretch the
             * last border texel, as Unity does */
            if (col == 1 && sw <= 0) { su = bl - 1; sw = 1; }
            if (row == 1 && sh <= 0) { sv = bt - 1; sh = 1; }
            float dx = col == 0 ? l : col == 1 ? l + bl * kx : l + w - br * kx, dw = col == 1 ? w - (bl + br) * kx : sw * kx;
            float dy = row == 0 ? t : row == 1 ? t + bt * ky : t + h - bb * ky, dh = row == 1 ? h - (bt + bb) * ky : sh * ky;
            if (sw > 0 && sh > 0 && dw > 0 && dh > 0) dr_sprite(c->x + su, c->y + sv, sw, sh, dx, dy, dw, dh, tint);
        }
}

/* the same with the borders drawn k pixels per texel */
void rl_sliced_k(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                        float k, uint32_t rgb)
{
    rl_sliced_xy(name, l, t, w, h, bl, bt, br, bb, k, k, rl_rgb(rgb));
}

void rl_vline(float x, float y, float h, uint32_t rgb)
{
    rl_sliced("Vertical_line", fm_floorf(RX(x)), fm_floorf(RY(y) - h / 2 + 0.5f), 1, h, 0, 0, 0, 0, rgb);
}

/* the hm_pxl_01 font (the original's): k pixels per font pixel */
/* a character's glyph: the res.pak sprite hm_<code> (builder/totm_builder/totm/lang_art.py) */
static const ResSprite *rl_glyph(unsigned ch) { return res_sprite_at(res_glyph(ch)); }

int rl_text_w(const char *t, float k)
{
    int w = 0;
    unsigned ch;
    while ((ch = lang_next_char(&t)) != 0) w += lang_glyph_adv(ch == '\n' ? ' ' : ch);
    return (int)((w ? w - 1 : 0) * k);
}

/* centred on x; y = the middle of the caps line (5 font pixels high) */
void rl_text(const char *t, float x, float y, float k, uint32_t rgb)
{
    rl_text_c(t, x, y, k, rl_rgb(rgb));
}

/* t drawn with the pen starting at pixel column px, kx by ky pixels per font
 * pixel, cut of its gaps between characters (each a font pixel of blank,
 * spread evenly over the gaps) dropped */
static void rl_text_cut(const char *t, float px, float y, float kx, float ky, int cut, int gaps, uint32_t tint)
{
    float base = fm_floorf(RY(y) + 2.5f * ky + 0.5f);
    unsigned ch;
    int j = 0;
    while ((ch = lang_next_char(&t)) != 0) {
        const ResSprite *c = rl_glyph(ch);
        if (c && c->w) {
            dr_page(c->page);
            dr_sprite(c->x, c->y, c->w, c->h, px + c->left * kx, base + c->top * ky, c->w * kx, c->h * ky, tint);
        }
        px += (lang_glyph_adv(ch == '\n' ? ' ' : ch) - (j < gaps && (j + 1) * cut / gaps > j * cut / gaps)) * kx;
        ++j;
    }
}

void rl_text_xy(const char *t, float px, float y, float kx, float ky, uint32_t tint)
{
    rl_text_cut(t, px, y, kx, ky, 0, 1, tint);
}

/* t drawn with the pen starting at pixel column px */
static void rl_text_from(const char *t, float px, float y, float k, uint32_t tint)
{
    rl_text_xy(t, px, y, k, k, tint);
}

/* the same with a final vertex colour (alpha included) */
void rl_text_c(const char *t, float x, float y, float k, uint32_t tint)
{
    rl_text_from(t, fm_floorf(RX(x) - rl_text_w(t, k) / 2.0f + 0.5f), y, k, tint);
}

/* a CJK glyph (drawn ~11 px high, a line may break on either side of it) */
static int rl_wide_char(unsigned ch) { return ch >= 0x2e80; }

/* centred on x at 1 px a font pixel and fitted to maxw pixels (translated
 * names and labels the original's wider cells hold): first the blank pixel
 * between characters is dropped where needed, nothing of a glyph lost; still
 * too wide, the text is squeezed across. CJK (2 texels a font pixel, glyphs
 * touching once their gap is gone) is only squeezed. */
void rl_text_fit(const char *t, float x, float y, int maxw, uint32_t rgb)
{
    const char *p = t;
    int w = rl_text_w(t, 1), gaps = -1, cjk = 0, cut = 0;
    unsigned ch;
    float kx = 1;
    while ((ch = lang_next_char(&p)) != 0) {
        ++gaps;
        cjk |= rl_wide_char(ch);
    }
    if (gaps < 1) gaps = 1;
    if (w > maxw && cjk) kx = (float)maxw / (float)w;
    else if (w > maxw && w - maxw <= gaps) cut = w - maxw;
    else if (w > maxw) {
        cut = gaps;
        kx = (float)maxw / (float)(w - gaps);
    }
    rl_text_cut(t, fm_floorf(RX(x) - (w - cut) * kx / 2.0f + 0.5f), y, kx, 1, cut, gaps, rl_rgb(rgb));
}

/* CJK punctuation and small kana that must not start a line */
static int rl_no_line_start(unsigned ch)
{
    static const unsigned no[] = {0x3001, 0x3002, 0x300d, 0x30fc, 0xff09, 0xff0c, 0xff0e, 0xff01, 0xff1f,
                                  0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087,
                                  0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5, 0x30e7};
    unsigned i;
    if (ch < 0x80) return strchr(".,!?:;)%", (int)ch) != 0;
    for (i = 0; i < sizeof no / sizeof *no; ++i)
        if (no[i] == ch) return 1;
    return 0;
}

/* t's '\n' lines, each further broken to maxw pixels at spaces or beside a
 * CJK glyph (a word wider than maxw breaks where it overflows); returns the
 * line count, *wide set if any line holds a CJK glyph */
int rl_wrap(const char *t, int maxw, char (*out)[96], int max, int *wide)
{
    int n = 0;
    *wide = 0;
    while (*t && n < max) {
        const char *s, *p, *end = 0, *next = 0, *q;
        unsigned ch, prev = 0;
        int w = 0;
        while (*t == ' ') ++t;
        s = p = t;
        for (;; p = q, prev = ch) {
            q = p;
            ch = lang_next_char(&q);
            if (!ch || ch == '\n') { end = p; next = q; break; }
            if (p > s && (ch == ' ' || ((rl_wide_char(ch) || rl_wide_char(prev)) && !rl_no_line_start(ch)))) {
                end = p;
                next = ch == ' ' ? q : p;
            }
            if (rl_wide_char(ch)) *wide = 1;
            w += lang_glyph_adv(ch);
            if (w - 1 > maxw && p > s) {
                if (!end) end = next = p;
                break;
            }
        }
        while (end > s && end[-1] == ' ') --end;
        snprintf(out[n++], sizeof out[0], "%.*s", (int)(end - s), s);
        t = next;
    }
    return n;
}

/* centred on x by the glyphs' ink, not their advances (badge counts: a "1"
 * is narrower than its advance and would sit off the circle's middle) */
void rl_text_ink(const char *t, float x, float y, float k, uint32_t rgb)
{
    int pen = 0, lo = 1 << 30, hi = -(1 << 30);
    const char *s = t;
    unsigned ch;
    while ((ch = lang_next_char(&s)) != 0) {
        const ResSprite *c = rl_glyph(ch);
        if (c && c->w) {
            if (pen + c->left < lo) lo = pen + c->left;
            if (pen + c->left + c->w > hi) hi = pen + c->left + c->w;
        }
        pen += lang_glyph_adv(ch == '\n' ? ' ' : ch);
    }
    if (lo > hi) return;
    rl_text_from(t, fm_floorf(RX(x) - (lo + hi) * k / 2.0f + 0.5f), y, k, rl_rgb(rgb));
}

/* two lines split at '\n', centred on (x, y); the font's line height is 11 */
/* lines 11 apart, centred on y as a block (translations may have three) */
void rl_text2(const char *t, float x, float y, uint32_t rgb)
{
    char a[128];
    const char *p;
    int n = 1, i;
    for (p = t; *p; ++p) n += *p == '\n';
    for (i = 0; i < n; ++i) {
        const char *nl = strchr(t, '\n');
        int len = nl ? (int)(nl - t) : (int)strlen(t);
        snprintf(a, sizeof a, "%.*s", len, t);
        rl_text(a, x, y + (n - 1) * 5.5f - i * 11.0f, 1, rgb);
        t += len + (nl ? 1 : 0);
    }
}

/* wrapped lines (up to 6) centred on x and vertically on y; each line fitted to maxw.
 * For long translations in narrow boxes (the chest countdown). */
void rl_text_box(const char *t, float x, float y, int maxw, uint32_t rgb)
{
    char lines[6][96];
    int n, wide, i;
    n = rl_wrap(t, maxw, lines, 6, &wide);
    for (i = 0; i < n; ++i)
        rl_text_fit(lines[i], x, y + (n - 1) * 5.5f - i * 11.0f, maxw, rgb);
}

/* a header line with its label on a yellow plate (line_header + label_container) */
void rl_header(const char *label, float ox, float y)
{
    int w = rl_text_w(label, 1) + 8;
    rl_sprite("Line_for_settings", ox, y + 0.5f, 1, 0x000000);
    dr_rect(fm_floorf(RX(ox) - w / 2.0f), RY(y) - 6, (float)w, 12, rl_rgb(RL_YELLOW));
    rl_text(label, ox, y + 0.5f, 1, 0x000000);
}

/* a button: bottom-centre (x, y) units, w x h; the label 1 unit above centre */
void rl_button_k(float x, float y, float w, float h, uint32_t rgb, const char *label, float k,
                        const char *action, int clickable)
{
    int down = !strcmp(ui_current_click(), action);
    float l = fm_floorf(RX(x - w / 2) + 0.5f), t = fm_floorf(RY(y + h) + 0.5f) + (down ? 2 : 0);
    ui_click_zone((x) / RES_SCALE, (y + h / 2) / RES_SCALE, w / RES_SCALE, h / RES_SCALE, action, clickable);
    rl_sliced("Button", l, t, w, h - (down ? 2 : 0), 10, 10, 10, 10, rgb);
    /* a translated label wider than the button drops to whole-pixel scales
     * that fit (k 2 -> 1); one still too wide is squeezed across */
    while (k > 1 && rl_text_w(label, k) > w - 8) k -= 1;
    if (k == 1) rl_text_fit(label, x, y + h / 2 + 1 - (down ? 2 : 0), (int)w - 8, 0x000000);
    else rl_text(label, x, y + h / 2 + 1 - (down ? 2 : 0), k, 0x000000);
}

void rl_button(float x, float y, float w, float h, uint32_t rgb, const char *label, const char *action,
                      int clickable)
{
    rl_button_k(x, y, w, h, rgb, label, 1, action, clickable);
}

/* Line_for_settings (100 x 1, sliced 42/42) w units wide, centred on x, at y */
void rl_line(float x, float y, float w)
{
    rl_sliced("Line_for_settings", fm_floorf(RX(x - w / 2) + 0.5f), fm_floorf(RY(y) + 0.5f), w, 1, 42, 0, 42, 0, 0x000000);
}

/* left-aligned text lines from (x, y) = the middle of the block, step apart */
void rl_text_left(const char *t, float x, float y, float step, uint32_t rgb)
{
    char b[6][96];
    int n = 0, i;
    while (*t && n < 6) {
        const char *nl = strchr(t, '\n');
        int len = nl ? (int)(nl - t) : (int)strlen(t);
        snprintf(b[n++], sizeof b[0], "%.*s", len, t);
        t += len + (nl ? 1 : 0);
    }
    for (i = 0; i < n; ++i)
        rl_text(b[i], x + rl_text_w(b[i], 1) / 2.0f, y + (n - 1) * step / 2 - i * step, 1, rgb);
}

/* a ButtonExt with an icon only: bottom-centre (x, y), w x h, the icon
 * (sprite, tint) 1 unit above the middle */
void rl_icon_button(float x, float y, float w, float h, const char *icon, uint32_t tint, const char *action,
                           int clickable)
{
    int down = !strcmp(ui_current_click(), action);
    rl_button(x, y, w, h, RL_YELLOW, "", action, clickable);
    rl_sprite(icon, x, y + h / 2 + 1 - (down ? 2 : 0), 1, tint);
}
