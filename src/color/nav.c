/* Tomb of the Mask: Color -- the pad's pointer over the popups (see nav.h).
 * The D-pad jumps to the nearest button in its direction and frames it in
 * cyan; the analog stick moves a free cross; X presses what is under it
 * (Button_tap while held) and acts on the release over it; O / triangle hide
 * the pointer until the D-pad or the stick moves it (X keeps it and its focus).
 * A popup opens with it hidden in the screen's centre. */
#include "color/nav.h"
#include "color/hud.h"
#include "common/ui.h"
#include <math.h>

static float cur_x = 240, cur_y = 136;
static int cur_hidden = 1, cur_focus = -1, cur_pressed = -1;

void nav_reset(void)
{
    cur_x = 240; cur_y = 136;
    cur_hidden = 1; cur_focus = -1; cur_pressed = -1;
}

static int hit_at(float x, float y)
{
    const HudHit *h;
    int n = hud_hits(&h), i;
    for (i = n - 1; i >= 0; --i)
        if (fabsf(x - h[i].x) <= h[i].w / 2 && fabsf(y - h[i].y) <= h[i].h / 2) return h[i].id;
    return -1;
}

/* the nearest button ahead (dy > 0 down the screen) */
static void nav_focus(int dx, int dy)
{
    const HudHit *h;
    int n = hud_hits(&h), best = ui_focus_nearest(h, n, sizeof *h, cur_x, cur_y, dx, dy, 3);   /* TotM's 4 stage units */
    if (best < 0) return;
    cur_x = h[best].x; cur_y = h[best].y;
    cur_focus = h[best].id; cur_hidden = 0;
}

int nav_input(const SceCtrlData *pad, unsigned down, unsigned held, double dt)
{
    int ax = (int)pad->Lx - 128, ay = (int)pad->Ly - 128, id = -1;
    if (ax * ax + ay * ay > 40 * 40) {   /* stick_cursor: 300 stage units a second */
        cur_x += ax / 128.0f * 300 * (272.0f / 360) * (float)dt;
        cur_y += ay / 128.0f * 300 * (272.0f / 360) * (float)dt;
        cur_focus = -1; cur_hidden = 0;
    }
    cur_x = cur_x < 0 ? 0 : cur_x > 480 ? 480 : cur_x;
    cur_y = cur_y < 0 ? 0 : cur_y > 272 ? 272 : cur_y;
    if (down & PSP_CTRL_UP) nav_focus(0, -1);
    if (down & PSP_CTRL_DOWN) nav_focus(0, 1);
    if (down & PSP_CTRL_LEFT) nav_focus(-1, 0);
    if (down & PSP_CTRL_RIGHT) nav_focus(1, 0);
    if (down & PSP_CTRL_CROSS) cur_pressed = hit_at(cur_x, cur_y);
    else if (!(held & PSP_CTRL_CROSS)) {
        if (cur_pressed >= 0 && hit_at(cur_x, cur_y) == cur_pressed) id = cur_pressed;
        cur_pressed = -1;
    }
    /* X keeps the pointer and its cyan focus: a settings toggle can be pressed again in place */
    if (down & (PSP_CTRL_CIRCLE | PSP_CTRL_TRIANGLE)) cur_hidden = 1, cur_focus = -1;
    return id;
}

int nav_pressed(void) { return cur_pressed >= 0 && hit_at(cur_x, cur_y) == cur_pressed ? cur_pressed : -1; }

void nav_draw_cursor(int active)
{
    if (active && !cur_hidden) hud_draw_cursor(cur_x, cur_y, cur_focus);
}
