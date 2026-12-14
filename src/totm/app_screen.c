/* The TotM screen layer (app_screen.c): the screen open/close window, the
 * DisplayProgress fade with its glitch mask, and the StarsEffect emitter. */
#include "app_screen.h"
#include "app.h"
#include "app_popup.h"
#include "host.h"
#include "common/draw.h"
#include "common/ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* reference skips a screen while its layer is opaque (DP > 0.5); with the
 * WebGL glitch mask only a screen change is opaque, popups show the screen. */
/* PSP: a screen change to Home (after the title, leaving a stage, back from
 * the arcade) opens and closes the screen the way PopupController shows and
 * hides img_background (popup_anim_at), the screen being the box: shown, a
 * 2 px line across grows to (w - 6, h + 6) in 0.1 s then settles to the
 * screen in 0.06 s; hidden, the same backwards, then black. Black outside.
 * (maintainer 2026-12-03: no glitch mask on these, "like a popup opens") */
static double scr_t0 = -1, scr_clock;   /* scr_clock: app_frame's and the arcade run's time */
static int scr_closing;

void screen_open(void) { scr_t0 = scr_clock; scr_closing = 0; A.DisplayProgress = 0; }
void screen_close(void) { scr_t0 = scr_clock; scr_closing = 1; }
int screen_closed(void) { return scr_closing && scr_t0 >= 0 && scr_clock - scr_t0 >= 0.2; }
void app_screen_close(void) { screen_close(); }
int app_screen_closed(void) { return screen_closed(); }
void screen_tick(double dt) { scr_clock += dt; }

void screen_window(void)
{
    double t;
    float w, h, x0, y0, k = popup_k, cy = popup_cy;
    if (scr_t0 < 0) return;
    t = scr_clock - scr_t0;
    if (scr_closing) {
        if (t < 0.06) { w = tw(t, 0, 0.06, 480, 474); h = tw(t, 0, 0.06, 272, 278); }
        else if (t < 0.16) { w = tw(t, 0.06, 0.1, 474, 490); h = tw(t, 0.06, 0.1, 278, 2); }
        else w = h = 0;
    } else {
        if (t >= 0.16) { scr_t0 = -1; return; }
        if (t < 0.1) { w = tw(t, 0, 0.1, 490, 474); h = tw(t, 0, 0.1, 2, 278); }
        else { w = tw(t, 0.1, 0.06, 474, 480); h = tw(t, 0.1, 0.06, 278, 272); }
    }
    if (w > 480) w = 480;
    if (h > 272) h = 272;
    x0 = floorf((480 - w) / 2 + 0.5f); y0 = floorf((272 - h) / 2 + 0.5f);
    w = 480 - 2 * x0; h = 272 - 2 * y0;
    ui_flush();
    popup_view(1, 0);
    if (h <= 0 || w <= 0) dr_rect(0, 0, 480, 272, 0xff000000u);
    else {
        if (y0 > 0) { dr_rect(0, 0, 480, y0, 0xff000000u); dr_rect(0, y0 + h, 480, 272 - y0 - h, 0xff000000u); }
        if (x0 > 0) { dr_rect(0, y0, x0, h, 0xff000000u); dr_rect(x0 + w, y0, 480 - x0 - w, h, 0xff000000u); }
    }
    popup_view(k, cy);
}

/* PopupStageResults/StarsEffect (StarsEffectController of the WebGL build,
 * funcs 55288..55290, 8278, 17691..17693; serialized: autoStart, duration
 * inf, colour (255, 246, 0), rate 30, prefabs Star_1, Star_2, Star_3 x4).
 * ActivateEmitter adds 20 stars at once, Update one every 1/rate s, each at a
 * random spot of the full-screen rect, behind the popup box. A star is a
 * SpriteEffect that shows its frames once and destroys itself: Star_1 4
 * frames at 10 fps, Star_2 5 at 10 fps, Star_3 one frame at 0.5 fps (2 s).
 * Art at the same scale as Star_get (1 texel = 1 canvas unit). */
#define SE_MAX 112
static struct { float x, y; double t0; unsigned char kind; } se_star[SE_MAX];
static int se_n, se_on;
static double se_next;
static uint32_t se_rng = 0x51a7e5u;

static uint32_t se_rand(void)
{
    se_rng ^= se_rng << 13; se_rng ^= se_rng >> 17; se_rng ^= se_rng << 5;
    return se_rng;
}

static void se_add(const SeRect *r)
{
    int qx = (int)lroundf(r->w / 4), qy = (int)lroundf(r->h / 4);
    if (se_n >= SE_MAX) return;
    se_star[se_n].x = r->cx + 2.0f * (float)((int)(se_rand() % (unsigned)(2 * qx + 1)) - qx);
    se_star[se_n].y = r->cy + 2.0f * (float)((int)(se_rand() % (unsigned)(2 * qy + 1)) - qy);
    se_star[se_n].kind = (unsigned char)(1 + (int)(se_rand() % (unsigned)r->prefabs));   /* the prefab array */
    if (se_star[se_n].kind > 3) se_star[se_n].kind = 3;
    se_star[se_n].t0 = A.TIMER;
    ++se_n;
}

/* the frame a star shows now, -1 once its SpriteEffect is done */
static int se_frame(int i)
{
    static const float fps[4] = {0, 10, 10, 0.5f};
    static const int frames[4] = {0, 4, 5, 1};
    int kd = se_star[i].kind, f = (int)((A.TIMER - se_star[i].t0) * fps[kd]);
    return f >= frames[kd] ? -1 : f < 0 ? 0 : f;
}

/* ActivateEmitter (20 at once), then one every 1 / rate s; drops the done */
static void se_run(const SeRect *r)
{
    int i, j;
    if (!se_on) {
        se_on = 1; se_n = 0;
        for (i = 0; i < 20; ++i) se_add(r);
        se_next = A.TIMER + 1.0 / r->rate;
    }
    while (A.TIMER >= se_next) { se_add(r); se_next += 1.0 / r->rate; }
    for (i = j = 0; i < se_n; ++i)
        if (se_frame(i) >= 0) se_star[j++] = se_star[i];
    se_n = j;
}

int stars_step(const SeRect *r) { se_run(r); return se_n; }

const char *stars_star(int i, float *x, float *y)
{
    static char n[16];
    snprintf(n, sizeof n, "Star_%d_%d", se_star[i].kind, se_frame(i) + 1);
    *x = se_star[i].x; *y = se_star[i].y;
    return n;
}

void stars_effect(const SeRect *r, float alpha)
{
    float k = popup_k, cy = popup_cy;
    int i;
    if (!r) { se_on = 0; se_n = 0; return; }
    se_run(r);
    ui_flush();
    popup_view(1, 0);                               /* the rect is the whole screen */
    for (i = 0; i < se_n; ++i) {
        char n[16];
        snprintf(n, sizeof n, "Star_%d_%d", se_star[i].kind, se_frame(i) + 1);
        /* colour (255, 246, 0): hue 57.9 deg = reference colour 32.2 */
        ui_stamp_of(n, se_star[i].x, se_star[i].y, 100,
                    (ResFx){32.2f, 0, (1 - alpha) * 100}, 90);
    }
    popup_view(k, cy);
}

int behind_black(void)
{
    return A.DisplayProgress > 0.499 && strcmp(A.Transition, "0") != 0;
}

/* Popup and Loading Layer */
void Popup_and_Loading_Layer(void)
{
    if (A.DisplayProgress > 0.0001) {
        /* reference: black at transparency (0.5 - DP) * 200, opaque from DP 0.5,
         * which hid the screen behind a popup. Popups now keep it visible
         * under the WebGL glitch mask; screen changes still end on black
         * (the backdrop swaps there) and glitch on the way. */
        float f = (float)(A.DisplayProgress * 2);
        int screen_change = strcmp(A.Transition, "0") != 0;
        if (f > 1) f = 1;
        if (scr_t0 >= 0) ;                              /* screen_window draws it */
        else if (screen_change && A.DisplayProgress > 0.499) glitch_mask(1, 0);
        else glitch_mask(0.784f * f, f);
    }
    if (A.DisplayProgress > 0.5) {
        if (!strcmp(A.Transition, "0") && sl_len(&A.popup) != 0) {
            PopUp_Dimensions(sl_numat(&A.popup, 1), sl_numat(&A.popup, 2), 2 * (A.DisplayProgress - 0.5));
        } else {
            sl_clear(&A.popup);
        }
    }
}

/* ChangeDisplayProgress & Animations (per 1/60 s) */
void ChangeDisplayProgress(double dt)
{
    int i, n = (int)ceil(dt * 60 - 1e-6);
    if (n < 1) n = 1;
    for (i = 0; i < n; ++i) {
        if (A.PopUp == 1 || strcmp(A.Transition, "0")) {
            if (A.DisplayProgress > 0.499) A.DisplayProgress += (1 - A.DisplayProgress) / 4;
            else A.DisplayProgress += (0.5 - A.DisplayProgress) / 4;
        } else {
            if (A.DisplayProgress < 0.501) A.DisplayProgress += (0 - A.DisplayProgress) / 4;
            else A.DisplayProgress += (0.5 - A.DisplayProgress) / 4;
        }
        A.HomeShopScroll += (A.HomeShopScrollProgress - A.HomeShopScroll) / 12;
        A.HomeLevelScroll += (A.HomeLevelScrollProgress - A.HomeLevelScroll) / 12;
        A.CSLScroll += (A.CSLScrollProgress - A.CSLScroll) / 12;
    }
}

/* moves what follows by dy screen pixels (down) until ar_shift(0) */
void ar_shift(float dy)
{
    ui_flush();
    dr_scene_zoom(1, 240, 136 - dy);
}

int dp_below(double v) { return A.DisplayProgress < v; }
int dp_above(double v) { return A.DisplayProgress > v; }
