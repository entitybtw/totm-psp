/* Game UI sprite procedures of the reference project, rewritten in C:
 * _set pos, UI | Line, UI | Dot, UI | Rectangle, Print, _get width,
 * Print WW (get line width, _print ww), UI | DrawButton, Draw Button Content,
 * ActionButton, ToogleButton, TabButton, IconButton, TextButton,
 * TextTabButton, Click Zone, Scroll Zone, UI | Slider; and the Stage's click
 * loop (CurrentClick, Scroll_temp, the >5 px drag that turns a press into a
 * scroll). */
#include "ui.h"
#include "lang.h"
#include "draw.h"
#include <math.h>
#include "fastmath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ResFx fx;
static float size_pct = 100;
static uint32_t pen_rgb = 0x0000ff;
static float pen_alpha_t, pen_sz = 1;
float ui_last_width;

static float mouse_x, mouse_y, scroll_tx, scroll_ty;
static int mouse_down, mouse_was_down;
static char current_click[64];

static UiClickable clickables[96];
static int n_clickables;

/* ------------------------------------------------------------ state */
static uint32_t tint_override;
/* a new effect ends a ui_set_tint */
void ui_set_fx(float c, float b, float g) { fx.color = c; fx.brightness = b; fx.ghost = g; tint_override = 0; }
ResFx ui_fx(void) { return fx; }
void ui_set_size(float p) { size_pct = p; }
void ui_pen_color(uint32_t rgb) { pen_rgb = rgb; pen_alpha_t = 0; }
void ui_pen_transparency(float t) { pen_alpha_t = t; }
void ui_pen_size(float s) { pen_sz = s; }

static int digits3(const char *s, int at)
{
    int v = 0, i;
    for (i = 0; i < 3; ++i) {
        char ch = s[at + i];
        if (!ch) break;
        v = v * 10 + (ch >= '0' && ch <= '9' ? ch - '0' : 0);
    }
    return v;
}

/* "CCCBBBGGG": Color = -100 + CCC, Brightness = -200 + BBB, Ghost = -100 + GGG */
void ui_set_fx_code(const char *code)
{
    if (!code || strlen(code) < 9) { ui_set_fx(0, 0, 0); return; }
    ui_set_fx(-100.0f + digits3(code, 0), -200.0f + digits3(code, 3), -100.0f + digits3(code, 6));
}

const char *ui_current_click(void) { return current_click; }
void ui_set_current_click(const char *s) { snprintf(current_click, sizeof current_click, "%s", s); }
int ui_mouse_down(void) { return mouse_down; }
float ui_mouse_x(void) { return mouse_x; }
float ui_mouse_y(void) { return mouse_y; }
int ui_clickables(const UiClickable **list) { *list = clickables; return n_clickables; }
void ui_frame_begin(void) { n_clickables = 0; }

/* ------------------------------------------------------------ pen */
/* A pen line: reference strokes with round caps of the pen's diameter; the
 * caps are drawn square here (the UI's lines are mostly 2 px). */
void ui_line(float x1, float y1, float x2, float y2)
{
    float ax = res_sx(x1), ay = res_sy(y1), bx = res_sx(x2), by = res_sy(y2);
    float r = pen_sz * RES_SCALE * 0.5f, dx = bx - ax, dy = by - ay, len;
    uint32_t c = res_pen_rgba(pen_rgb, pen_alpha_t);
    if (r < 0.5f) r = 0.5f;
    len = sqrtf(dx * dx + dy * dy);
    if ((c >> 24) == 0) return;
    if (len < 0.01f) { dr_rect(ax - r, ay - r, 2 * r, 2 * r, c); return; }
    if (fabsf(dx) < 0.01f || fabsf(dy) < 0.01f) {
        float l = (ax < bx ? ax : bx) - r, t = (ay < by ? ay : by) - r;
        dr_rect(l, t, fabsf(dx) + 2 * r, fabsf(dy) + 2 * r, c);
        return;
    }
    dx /= len; dy /= len;
    {
        float nx = -dy * r, ny = dx * r, ex = dx * r, ey = dy * r;
        float xs[4] = {ax - ex + nx, bx + ex + nx, ax - ex - nx, bx + ex - nx};
        float ys[4] = {ay - ey + ny, by + ey + ny, ay - ey - ny, by + ey - ny};
        dr_quad(xs, ys, c);
    }
}

void ui_dot(float x, float y, int pixel, float size)
{
    if (pixel) {
        ui_square(x, y, size);
        return;
    }
    {
        float keep = pen_sz;
        pen_sz = size;
        ui_line(x, y, x, y);
        pen_sz = keep;
    }
}

/* ------------------------------------------------------------ stamps */
void ui_flush(void) { dr_flush(); }

void ui_set_tint(uint32_t abgr) { tint_override = abgr; }

static void stamp_index(int i, float x, float y, float size, ResFx f, float direction);

void ui_stamp_index(int i, float x, float y, float size, float direction)
{
    stamp_index(i, x, y, size, fx, direction);
}

void ui_stamp_of(const char *sprite, float x, float y, float size, ResFx f,
                 float direction)
{
    stamp_index(res_sprite(sprite), x, y, size, f, direction);
}

static void stamp_index(int i, float x, float y, float size, ResFx f, float direction)
{
    const ResSprite *c = res_sprite_at(i);
    float k, l, t, w, h;
    uint32_t tint;
    if (!c || !c->w || f.ghost >= 100) return;
    k = size / 100.0f * RES_SCALE;
    w = c->w / (float)c->res * k; h = c->h / (float)c->res * k;
    l = res_sx(x) + c->left * k; t = res_sy(y) + c->top * k;
    if (l > 480 || t > 272 || l + w < 0 || t + h < 0) {
        if (direction == 90.0f) return;              /* off screen */
    }
    tint = tint_override ? tint_override : res_fx_tint(f, c->flags & RES_FLAG_TINT);
    dr_page(c->page);
    if (direction == 90.0f) {
        dr_sprite(c->x, c->y, c->w, c->h, l, t, w, h, tint);
    } else {
        /* rotate about the rotation centre: reference direction 90 = upright */
        dr_sprite_rot(c->x, c->y, c->w, c->h, l, t, w, h, res_sx(x), res_sy(y),
                      (direction - 90.0f) * 3.14159265f / 180.0f, tint);
    }
}

/* A sprite at a whole number of screen pixels per art pixel, snapped to the
 * pixel grid (icons: the reference art is 4 texels a pixel at resolution 2, so
 * 1.51 px per art pixel at the PSP scale gave uneven columns; it is drawn at
 * 2 px, like Print's font). px_per_texel: screen pixels per texture texel. */
void ui_stamp_px(const char *sprite, float x, float y, float px_per_texel)
{
    const ResSprite *c = res_sprite_at(res_sprite(sprite));
    float l, t;
    if (!c || !c->w || fx.ghost >= 100) return;
    l = floorf(res_sx(x) + c->left * c->res * px_per_texel + 0.5f);
    t = floorf(res_sy(y) + c->top * c->res * px_per_texel + 0.5f);
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, l, t, c->w * px_per_texel, c->h * px_per_texel,
              res_fx_tint(fx, c->flags & RES_FLAG_TINT));
}

/* the reference's "pixel" sprite drawn by the engine: a 2 x 2 stage-unit
 * square at size 100, centred, in the current effects' (tintable) colour */
void ui_square(float x, float y, float size)
{
    float k = size / 100.0f * RES_SCALE;
    if (fx.ghost >= 100) return;
    dr_rect(res_sx(x) - k, res_sy(y) - k, 2 * k, 2 * k, tint_override ? tint_override : res_fx_tint(fx, 1));
}

/* ------------------------------------------------------------ rectangle */
void ui_rect(float x, float y, float w, float h, int fill, uint32_t fill_rgb, int outline,
             uint32_t outline_rgb, int pixel_corner, const char *pixel_code)
{
    if (fill) {
        float l = res_sx(x - w / 2), t = res_sy(y + h / 2);
        ui_pen_color(fill_rgb);
        dr_rect(l, t, w * RES_SCALE, h * RES_SCALE, res_pen_rgba(fill_rgb, 0));
        ui_pen_size(2);
        if (!outline) {
            ui_line(x - w / 2, y + h / 2, x + w / 2, y + h / 2);
            ui_line(x - w / 2, y - h / 2, x + w / 2, y - h / 2);
            ui_line(x + w / 2, y + h / 2, x + w / 2, y - h / 2);
            ui_line(x - w / 2, y + h / 2, x - w / 2, y - h / 2);
        }
    }
    if (outline) {
        ui_pen_size(2);
        ui_pen_color(outline_rgb);
        ui_line(x - w / 2, y + h / 2, x + w / 2, y + h / 2);
        ui_line(x - w / 2, y - h / 2, x + w / 2, y - h / 2);
        ui_line(x + w / 2, y + h / 2, x + w / 2, y - h / 2);
        ui_line(x - w / 2, y + h / 2, x - w / 2, y - h / 2);
    }
    if (pixel_corner) {
        ui_set_fx_code(pixel_code);
        ui_dot(x - w / 2, y + h / 2, 1, 100);
        ui_dot(x + w / 2, y + h / 2, 1, 100);
        ui_dot(x + w / 2, y - h / 2, 1, 100);
        ui_dot(x - w / 2, y - h / 2, 1, 10);
    }
}

/* ------------------------------------------------------------ text */
/* Text is drawn in the original game's hm_pxl_01 font: the "Android"
 * sprites hm_<code> (ASCII: builder/totm_builder/roulette_art.py, the rest:
 * lang_art.py). csp(): a character's spacing (advance - 1). */
static int font_px(float size);
/* CJK glyphs are kept at twice the Latin scale (builder/totm_builder/lang_art.py) to be
 * readable at 1 px a font pixel; in text drawn 2+ px a font pixel they go
 * back to half, so a line keeps its height */
static float cjk_k(unsigned ch, float size) { return ch >= 0x1100 && font_px(size) >= 2 ? 0.5f : 1.0f; }
static float csp(unsigned ch, float size)
{
    return lang_glyph_adv(ch) * cjk_k(ch, size) - 1;
}

/* Pixel-perfect text: a font pixel (one stage unit at size 100%) is drawn as a
 * whole number of screen pixels, P = size rounded (Print size 2 -> 2 px, 3 -> 3
 * px) instead of size * 0.755 px with uneven columns; widths and wrapping use
 * the same metric, so layouts stay centred. eff(): stage units per font pixel. */
static int font_px(float size)
{
    int p = (int)(size + 0.49f);
    return p < 1 ? 1 : p;
}
static float eff(float size) { return font_px(size) / RES_SCALE; }

/* Buttons set the room their label has: a label that would overflow at its
 * size is printed a whole pixel step smaller (still pixel-perfect). */
static float fit_w;
static float fit_size(const char *text, float size)
{
    if (fit_w > 0)
        while (font_px(size) > 1 && ui_text_width(text, size) > fit_w) size -= 1;
    return size;
}

float ui_text_width(const char *text, float size)
{
    float w = 0, e = eff(size);
    const char *p = text;
    unsigned ch;
    while ((ch = lang_next_char(&p)) != 0) w += e * (1 + csp(ch, size));
    w -= e;
    ui_last_width = w;
    return w;
}

static float num_or(const char *s, float dflt) { return (!s || !*s) ? dflt : (float)atof(s); }

/* _print line: letters stamped at size*100%, advancing size + size*spacing;
 * letters starting left of Xleft or ending right of Xright are skipped.
 * ystart is the letters' bottom; drawn on whole pixels (see font_px). */
static void print_line(float xstart, float ystart, float xleft, float xright, float size,
                       const char *text)
{
    int P = font_px(size), fp = 0;
    float e = eff(size), x = xstart;
    float x_px = floorf(res_sx(xstart) + 0.5f);
    float top_px = floorf(res_sy(ystart + 2.5f * size) - 2.5f * P + 0.5f), base_px = top_px + 5 * P;
    const char *p = text;
    unsigned ch;
    while ((ch = lang_next_char(&p)) != 0) {
        float adv = csp(ch, size);
        if (!(x < xleft) && !(x + e * adv > xright)) {
            const ResSprite *c;
            c = res_sprite_at(res_glyph(ch));
            if (c && c->w && fx.ghost < 100) {
                float g = cjk_k(ch, size), k = P * g / c->res;
                dr_page(c->page);
                dr_sprite(c->x, c->y, c->w, c->h, x_px + fp + floorf(c->left * P * g), base_px + floorf(c->top * P * g),
                          c->w * k, c->h * k, res_fx_tint(fx, c->flags & RES_FLAG_TINT));
            }
        }
        x += e * (1 + adv);
        fp += (int)((1 + adv) * P + 0.5f);
    }
}

void ui_print(const char *xleft_s, const char *xright_s, float size, char align, const char *text,
              const char *xstart_s, float ystart)
{
    float xl = num_or(xleft_s, 0), xr = num_or(xright_s, 0), xs, left, right;
    int el = !xleft_s || !*xleft_s, er = !xright_s || !*xright_s;
    if (!(size > 0)) size += 2;
    size = fit_size(text, size);
    /* reference passes '' for missing bounds: -240 and 240 (the stage edges);
     * here the edges of the 16:9 screen */
    if (xl < xr || (el && er)) {
        left = xl + (el ? -RES_HALF_W : 0); right = xr + (er ? RES_HALF_W : 0);
    } else {
        left = xr + (er ? -RES_HALF_W : 0); right = xl + (el ? RES_HALF_W : 0);
    }
    if (!xstart_s || !*xstart_s)
        xs = (align == 'l' || !align) ? xl : align == 'r' ? xr : (xl + xr) / 2;
    else
        xs = (float)atof(xstart_s);
    ui_text_width(text, size);
    if (align == 'c') xs -= ui_last_width / 2;
    else if (align == 'r') xs -= ui_last_width;
    print_line(xs, ystart - 2.5f * size, left, right, size, text);
}

/* get line width: word wrap into _ww lines as (text, width) pairs */
#define WW_MAX 24
static char ww_text[WW_MAX][96];
static float ww_width[WW_MAX];
static int ww_n;

static void ww_set_last(const char *t, float w)
{
    snprintf(ww_text[ww_n - 1], sizeof ww_text[0], "%s", t);
    ww_width[ww_n - 1] = w;
}

static void ww_append(const char *t, float w)
{
    if (ww_n >= WW_MAX) return;
    ++ww_n;
    ww_set_last(t, w);
}

static void ww_push_word(const char *word, float w)
{
    if (ww_text[ww_n - 1][0]) ww_append(word, w);
    else ww_set_last(word, w);
}

static float line_width(const char *text, float size, float limit)
{
    char word[96] = "";
    float width = 0, cw, vsize = size;
    size_t i, wl = 0, nb;
    ww_n = 1; ww_text[0][0] = 0; ww_width[0] = 0;
    size = eff(size);                  /* widths in the pixel-perfect metric */
    for (i = 0; text[i]; i += nb) {
        const char *at = text + i, *next = at;
        unsigned ch = lang_next_char(&next);
        nb = (size_t)(next - at);
        cw = size * csp(ch, size);
        if (ch != ' ') {
            if (!(cw > limit)) {
                if (!(cw + width + size > limit)) {
                    if (wl + nb < sizeof word) { memcpy(word + wl, at, nb); wl += nb; word[wl] = 0; }
                    width += cw + size;
                } else {
                    ww_push_word(word, width - size);
                    memcpy(word, at, nb); word[nb] = 0; wl = nb;
                    width = cw + size;
                }
            } else {
                char one[8] = "";
                memcpy(one, at, nb < sizeof one ? nb : sizeof one - 1);
                if (width > 0) ww_push_word(word, width - size);
                ww_push_word(one, cw);
                word[0] = 0; wl = 0; width = 0;
            }
        } else {
            if (!(cw > limit)) {
                if (!(cw + width + size + ww_width[ww_n - 1] > limit)) {
                    if (ww_text[ww_n - 1][0]) {
                        char tmp[96];
                        snprintf(tmp, sizeof tmp, "%s %s", ww_text[ww_n - 1], word);
                        ww_set_last(tmp, ww_width[ww_n - 1] + cw + width + size);
                    } else {
                        ww_set_last(word, width);
                    }
                } else {
                    ww_width[ww_n - 1] -= size;
                    ww_append(word, width - size);
                }
                word[0] = 0; wl = 0; width = 0;
            } else {
                ww_append("", 0);
            }
        }
    }
    cw = size * csp(' ', size);
    if (!(cw + width + ww_width[ww_n - 1] > limit)) {
        if (ww_text[ww_n - 1][0]) {
            char tmp[96];
            snprintf(tmp, sizeof tmp, "%s %s", ww_text[ww_n - 1], word);
            ww_set_last(tmp, ww_width[ww_n - 1] + cw + width);
        } else {
            ww_set_last(word, width);
        }
    } else {
        ww_width[ww_n - 1] -= size;
        ww_append(word, width - size);
    }
    while (ww_n > 0 && !ww_text[ww_n - 1][0]) --ww_n;
    return 8 * vsize * ww_n - 3 * vsize;    /* $_height */
}

int ui_print_ww(const char *ystart_s, const char *xmin_s, const char *xmax_s, const char *ymax_s,
                const char *ymin_s, char xalign, char yalign, float size, const char *text)
{
    float xmin = num_or(xmin_s, 0) + ((!xmin_s || !*xmin_s) ? -RES_HALF_W : 0);
    float xmax = num_or(xmax_s, 0) + ((!xmax_s || !*xmax_s) ? RES_HALF_W : 0);
    float ymax = num_or(ymax_s, 0) + ((!ymax_s || !*ymax_s) ? 180 : 0);
    float ymin = num_or(ymin_s, 0) + ((!ymin_s || !*ymin_s) ? -180 : 0);
    float height, y, t;
    int i, have_ystart = ystart_s && *ystart_s;
    /* the original's swaps assign twice, so both bounds end up equal */
    if (xmin > xmax) xmin = xmax;
    if (ymax < ymin) ymin = ymax;
    if (xalign != 'l' && xalign != 'c' && xalign != 'r') xalign = 'l';
    if (yalign != 't' && yalign != 'c' && yalign != 'b') yalign = 't';
    if (!(size > 0)) size += 2;
    height = line_width(text, size, xmax - xmin);
    t = ymax + ((ymin - ymax) / (1 + (yalign == 'c'))) * (yalign != 't');
    y = (height * (yalign != 't')) / (1 + (yalign == 'c')) - size * 5 +
        (have_ystart ? (float)atof(ystart_s) : t);
    for (i = 0; i < ww_n; ++i) {
        float ly = y - 8 * size * i;
        if (!(ly + 5 * size > ymax) && !(ly < ymin)) {
            float xs = (xalign == 'l' ? xmin : xalign == 'r' ? xmax : (xmin + xmax) / 2) -
                       (ww_width[i] / (1 + (xalign == 'c'))) * (xalign != 'l');
            print_line(xs, ly, -RES_HALF_W, RES_HALF_W, size, ww_text[i]);
        }
    }
    ui_last_width = ww_n ? ww_width[ww_n - 1] : 0;
    return ww_n;
}

/* ------------------------------------------------------------ buttons */
static int inside(float x, float y, float w, float h)
{
    return mouse_x < x + w / 2 && mouse_x > x - w / 2 && mouse_y < y + h / 2 && mouse_y > y - h / 2;
}

static void reg(float x, float y, float w, float h, const char *action, int clickable)
{
    if (!clickable || n_clickables >= (int)(sizeof clickables / sizeof clickables[0])) return;
    clickables[n_clickables].x = x; clickables[n_clickables].y = y;
    clickables[n_clickables].w = w; clickables[n_clickables].h = h;
    snprintf(clickables[n_clickables].action, sizeof clickables[0].action, "%s", action);
    ++n_clickables;
}

/* (Action == CurrentClick) OR (mouse down AND clickable AND CurrentClick == '' AND inside) */
/* the click zones of a zoomed popup (dr_scene_zoom), in stage units */
static float zone_k = 1, zone_cx, zone_cy;

void ui_zone_zoom(float k, float cx, float cy) { zone_k = k; zone_cx = cx; zone_cy = cy; }

static int pressed(float x, float y, float w, float h, int clickable, const char *action)
{
    x = (x - zone_cx) * zone_k; y = (y - zone_cy) * zone_k; w *= zone_k; h *= zone_k;
    reg(x, y, w, h, action, clickable);
    return !strcmp(action, current_click) ||
           (mouse_down && clickable && !current_click[0] && inside(x, y, w, h));
}

void ui_draw_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                    uint32_t outline_rgb, int clicked)
{
    if (clicked) {
        ui_rect(x, y - 3, w, h - 6, fill, fill_rgb, 1, outline_rgb, 0, "");
        return;
    }
    if (fill) {
        ui_rect(x, y - 3, w - 2, h - 6, fill, fill_rgb, 0, 0, 0, "");
        ui_rect(x, y, w - 12, h - 2, fill, fill_rgb, 0, 0, 0, "");
        ui_line(x - w / 2 + 4, y + h / 2 - 4, x + w / 2 - 4, y + h / 2 - 4);
    }
    ui_pen_size(2);
    ui_pen_color(outline_rgb);
    ui_line(x - w / 2 + 6, y + h / 2, x + w / 2 - 6, y + h / 2);
    ui_line(x - w / 2, y - h / 2, x + w / 2, y - h / 2);
    ui_line(x - w / 2, y - h / 2, x - w / 2, y + h / 2 - 6);
    ui_line(x + w / 2, y - h / 2, x + w / 2, y + h / 2 - 6);
    ui_dot(x - w / 2 + 2, y + h / 2 - 4, 0, 2);
    ui_dot(x - w / 2 + 4, y + h / 2 - 2, 0, 2);
    ui_dot(x + w / 2 - 2, y + h / 2 - 4, 0, 2);
    ui_dot(x + w / 2 - 4, y + h / 2 - 2, 0, 2);
    ui_line(x - w / 2 + 4, y - h / 2 + 2, x + w / 2 - 4, y - h / 2 + 2);
    ui_line(x - w / 2 + 6, y - h / 2 + 4, x + w / 2 - 6, y - h / 2 + 4);
}

/* the reference's button pictures -> the package's icons (1 texel = 1 art
 * pixel); an unknown name draws nothing */
static const char *icon_sprite(const char *name)
{
    static const char *const map[][2] = {
        {"arcade", "Arcade_icon"}, {"map", "Story_icon"}, {"shop", "Shop"}, {"close", "Close"},
        {"Musictrue", "Icon_music_on"}, {"Musicfalse", "Icon_music_off"},
        {"Effectstrue", "Icon_sound_on"}, {"Effectsfalse", "Icon_sound_off"},
        {"leave", "Exit"}, {"restart", "Restart"}, {"play", "Play"}, {"play stage", "Play"}};
    size_t i;
    for (i = 0; i < sizeof map / sizeof *map; ++i) if (!strcmp(map[i][0], name)) return map[i][1];
    return 0;
}

/* scale 1 = 2 screen px per art pixel; 0.5 = 1 px (the WebGL bar size). */
static void stamp_icon_scaled(const char *name, float x, float y, float scale)
{
    const char *s = icon_sprite(name);
    float keep = size_pct;
    if (!s) return;
    size_pct = 100;
    ui_stamp_px(s, x, y, 2.0f * scale);
    size_pct = keep;
}

static void stamp_icon(const char *name, float x, float y)
{
    stamp_icon_scaled(name, x, y, 1.0f);
}

static int is(const char *a, const char *b)
{
    /* reference compares strings case-insensitively */
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x += 32;
        if (y >= 'A' && y <= 'Z') y += 32;
        if (x != y) return 0;
    }
    return !*a && !*b;
}

void ui_button_content(float x, float y, const char *type, const char *text, const char *picture,
                       int big)
{
    ui_set_fx(0, -100, 0);
    if (is(type, "text")) {
        ui_print("-280", "280", 2 + (big ? 1 : 0), 'c', text, 0, y);
        /* Xstart given explicitly: */
    } else if (is(type, "picture")) {
        stamp_icon(picture, x, y);
    } else if (is(type, "vertical")) {
        char xs[16];
        snprintf(xs, sizeof xs, "%g", x);
        ui_print("-280", "280", 2, 'c', text, xs, y - 20);
        stamp_icon(picture, x, y + 15);
    } else {
        char xs[16];
        float w = ui_text_width(text, fit_size(text, 2));
        snprintf(xs, sizeof xs, "%g", x + (w + 40) / 2 - w / 2);
        ui_print("-280", "280", 2, 'c', text, xs, y);
        stamp_icon(picture, x - (w + 40) / 2 + 14, y);
    }
}

/* Text content needs the button's x as Xstart. */
static void content_at(float x, float y, const char *type, const char *text, const char *picture,
                       int big)
{
    if (is(type, "text")) {
        char xs[16];
        ui_set_fx(0, -100, 0);
        snprintf(xs, sizeof xs, "%g", x);
        ui_print("-280", "280", 2 + (big ? 1 : 0), 'c', text, xs, y);
    } else {
        ui_button_content(x, y, type, text, picture, big);
    }
}

void ui_action_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                      uint32_t outline_rgb, const char *type, const char *content, int clickable,
                      const char *action, int big)
{
    fit_w = w - (is(type, "text") ? 10 : 40);
    if (pressed(x, y, w, h, clickable, action)) {
        if (!current_click[0]) ui_set_current_click(action);
        ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, 1);
        content_at(x, y - 3, type, content, content, big);
    } else {
        ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, 0);
        content_at(x, y + 2, type, content, content, big);
    }
    fit_w = 0;
}

void ui_toggle_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                      uint32_t outline_rgb, const char *type, const char *content, const char *label,
                      int status, int clickable, const char *action)
{
    char text[96], pic[64];
    int p = pressed(x, y, w, h, clickable, action);
    /* "label: state": the package font has no bar glyph ("|" is a blank spacer) */
    snprintf(text, sizeof text, "%s: %s", label, status ? tr_or("port.on", "ON") : tr_or("port.off", "OFF"));
    snprintf(pic, sizeof pic, "%s%s", content, status ? "true" : "false");
    if (p && !current_click[0]) ui_set_current_click(action);
    ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, p);
    fit_w = w - (is(type, "text") ? 10 : 40);
    content_at(x, p ? y - 3 : y + 2, type, text, pic, 0);
    fit_w = 0;
}

void ui_tab_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                   uint32_t outline_rgb, const char *type, const char *content, int status,
                   int clickable, const char *action, int reversed, int editor_button)
{
    int st;
    reg(x, y, w, h, action, clickable && !status);
    st = !strcmp(action, current_click) || status ||
         (mouse_down && clickable && !current_click[0] && inside(x, y, w, h));
    if (st && !current_click[0] && !status) ui_set_current_click(action);
    fit_w = w - (is(type, "text") ? 10 : 40);
    if (is(type, "webgl")) {
        /* PSP addition: the WebGL home bar (BtnShop/BtnStory/BtnArcade, 32
         * units tall) puts the icon above the label: label centre 9 and icon
         * centre 21 from the bottom, i.e. -7 / +5 from the button centre;
         * icons at 1 px per art pixel = WebGL's 14x13. */
        int down = (st + (reversed ? 1 : 0)) == 1;
        float cy = y + (down ? -3 : 2), k = h / 32.0f;
        char xs[16];
        ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, down);
        ui_set_fx(0, -100, down ? 50.0f * (!clickable && editor_button) : 0);
        fit_w = w - 10;
        snprintf(xs, sizeof xs, "%g", x);
        {
            char key[32];
            snprintf(key, sizeof key, "str.%s", content);       /* str.shop / str.map / str.arcade */
            ui_print("", "", 2, 'c', tr_or(key, content), xs, cy - 7 * k);
        }
        stamp_icon_scaled(content, x, cy + 5 * k, 0.5f);
        fit_w = 0;
        return;
    }
    if ((st + (reversed ? 1 : 0)) == 1) {
        ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, 1);
        ui_set_fx(0, -100, 50.0f * (!clickable && editor_button));
        if (is(type, "text")) {
            char xs[16];
            snprintf(xs, sizeof xs, "%g", x);
            ui_print("", "", 2, 'c', content, xs, y - 3);
        } else if (is(type, "picture")) {
            stamp_icon(content, x, y - 3);
        } else {
            char xs[16];
            float tw = ui_text_width(content, fit_size(content, 2));
            snprintf(xs, sizeof xs, "%g", x + (tw + 40) / 2 - tw / 2);
            ui_print("", "", 2, 'c', content, xs, y - 3);
            stamp_icon(content, x - (tw + 40) / 2 + 14, y - 3);
        }
    } else {
        ui_draw_button(x, y, w, h, fill, fill_rgb, outline_rgb, 0);
        ui_set_fx(0, -100, 0);
        content_at(x, y + 2, type, content, content, 0);
    }
    fit_w = 0;
}

void ui_icon_button(float x, float y, float w, float h, const char *icon_code, int clickable,
                    const char *action, const char *icon, float press_dy)
{
    ui_set_fx_code(icon_code);
    if (pressed(x, y, w, h, clickable, action)) {
        if (!current_click[0]) ui_set_current_click(action);
        stamp_icon(icon, x, y - press_dy);
    } else {
        stamp_icon(icon, x, y);
    }
}

void ui_text_button(float x, float y, float w, float h, const char *text, const char *action,
                    int clickable, const char *code)
{
    char xs[16];
    ui_set_fx_code(code);
    snprintf(xs, sizeof xs, "%g", x);
    if (pressed(x, y, w, h, clickable, action)) {
        ui_set_current_click(action);
        ui_print("", "", 2, 'c', text, xs, y - 2);
    } else {
        ui_print("", "", 2, 'c', text, xs, y);
    }
}

void ui_text_tab_button(float x, float y, float w, float h, const char *text, const char *action,
                        int status, int clickable, const char *code)
{
    char xs[16];
    int st;
    ui_set_fx_code(code);
    snprintf(xs, sizeof xs, "%g", x);
    reg(x, y, w, h, action, clickable && !status);
    st = !strcmp(action, current_click) || status ||
         (mouse_down && clickable && !current_click[0] && inside(x, y, w, h));
    if (st) {
        if (!current_click[0] && !status) ui_set_current_click(action);
        ui_print("", "", 2, 'c', text, xs, (mouse_down && !status) ? y - 2 : y);
    } else {
        fx.ghost = 50 + (-100.0f + digits3(code, 6)) / 2;
        ui_print("", "", 2, 'c', text, xs, y);
    }
}

void ui_click_zone(float x, float y, float w, float h, const char *action, int clickable)
{
    if (pressed(x, y, w, h, clickable, action))
        if (!strstr(current_click, "scroll") && !current_click[0]) ui_set_current_click(action);
}

int ui_scroll_zone(float x, float y, float w, float h, int clickable, const char *id,
                   float *dx, float *dy, int *started)
{
    *started = 0;
    if (!mouse_down) return 0;
    if (clickable && !strcmp(current_click, "Scroll") && inside(x, y, w, h)) {
        ui_set_current_click(id);
        *started = 1;
    }
    if (!strcmp(current_click, id)) {
        *dx = scroll_tx - mouse_x;
        *dy = scroll_ty - mouse_y;
        return 1;
    }
    return 0;
}

int ui_slider(float y, float xs, float xe, float min, float max, float *value, int clickable,
              const char *action)
{
    float prop = (*value - min) / (max - min), kx;
    int changed = 0;
    if (prop < 0) prop = 0;
    if (prop > 1) prop = 1;
    kx = xs + (xe - xs) * prop;
    ui_pen_color(0x000000);
    ui_pen_size(2);
    ui_line(xs, y, xe, y);
    reg(kx, y, 20, 20, action, clickable);
    if (mouse_down && clickable && (!strcmp(current_click, action) ||
                                    (!current_click[0] && fabsf(mouse_y - y) < 10 &&
                                     mouse_x > xs - 10 && mouse_x < xe + 10))) {
        float p = (mouse_x - xs) / (xe - xs);
        char sl[48];
        snprintf(sl, sizeof sl, "%s", action);
        if (!strstr(sl, "Slider")) snprintf(sl, sizeof sl, "Slider%s", action);
        ui_set_current_click(action);
        if (p < 0) p = 0;
        if (p > 1) p = 1;
        *value = min + p * (max - min);
        kx = xs + (xe - xs) * p;
        changed = 1;
    }
    ui_rect(kx, y, 12, 16, 1, 0x000000, 0, 0, 0, "");
    return changed;
}

/* ------------------------------------------------------------ the click loop */
void ui_input(float mx, float my, int down, UiActionFn fire)
{
    mouse_x = mx; mouse_y = my;
    if (down && !mouse_was_down) {
        current_click[0] = 0;
        scroll_tx = mx; scroll_ty = my;
    }
    if (down) {
        if ((!current_click[0] || !strstr(current_click, "Scroll")) &&
            (fabsf(scroll_tx - mx) > 5 || fabsf(scroll_ty - my) > 5) &&
            !strstr(current_click, "Slider"))
            ui_set_current_click("Scroll");
    } else if (mouse_was_down) {
        if (current_click[0] && !strstr(current_click, "Scroll")) {
            char a[64];
            snprintf(a, sizeof a, "%s", current_click);
            current_click[0] = 0;
            if (fire) fire(a);
        }
        current_click[0] = 0;
    }
    mouse_down = down;
    mouse_was_down = down;
}

/* ------------------------------------------------------------ current sprite state
 * switching to a name that does not exist leaves the sprite as it
 * was (reference also accepts a number as a sprite index; the map code never
 * relies on that). */
static int cur_sprite = -1;
static float cur_dir = 90;

int ui_sprite_index(int i)
{
    if (i >= 0) cur_sprite = i;
    return i >= 0;
}

void ui_direction(float d) { cur_dir = d; }

void ui_stamp_cur(float x, float y)
{
    stamp_index(cur_sprite, x, y, size_pct, fx, cur_dir);
}

float ui_size(void) { return size_pct; }

/* another texture was bound by someone else (e.g. the Android atlas) */
void ui_invalidate_texture(void) { dr_invalidate(); }
