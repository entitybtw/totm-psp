/* The TotM title screen (app_intro.c): the splash and the WebGL ScreenLogo. */
#include "app_intro.h"
#include "app.h"
#include "app_backdrop.h"
#include "host.h"
#include "app_audio.h"
#include "app_draw.h"
#include "app_save.h"
#include "app_screen.h"
#include "engine.h"
#include "level.h"
#include "common/res.h"
#include "common/draw.h"
#include "common/lang.h"
#include "common/ui.h"
#include "platform/sfx.h"
#include <math.h>
#include "platform/fastmath.h"
#include <stdio.h>
#include <string.h>

static double rnd(double lo, double hi) { return lo + (hi - lo) * engine_random_unit(); }
#define rndi engine_random_int

/* ------------------------------------------------------------ Title (StartGame) */
/* The WebGL ScreenLogo, LogoScreenController (research/webgl-title.md).
 * Canvas units are pixels (RX, RY), y up, 0 at the screen centre. */
#define TI_RGB 0xd600ffu        /* the prefabs' colour (0.839, 0, 1) */
#define TI_W 490.0f             /* Start: the canvas width + 10 */
#define TI_CLOUDS 7
static struct { float x, y, speed; int kind, z; } ti_cloud[TI_CLOUDS];
static int ti_z, ti_logo_snd, ti_music;
static double ti_t0, ti_label, ti_tap;
static const SeRect ti_stars = {0, 80, 480, 112, 10, 6};   /* StarsEffect: rect, rate, prefabs */

static void ti_cloud_new(int i, float x)
{
    ti_cloud[i].x = x;
    ti_cloud[i].kind = rndi(1, 3);
    ti_cloud[i].speed = (float)rnd(8, 12);
    ti_cloud[i].z = --ti_z;                      /* SetAsFirstSibling: behind the rest */
}

/* SplashScreen (SplashScreenController, once per boot): on black, LogoPG
 * (red plate, white text) and LogoHM fade in over 0.3 s (scene 0), stay
 * until 1 s from the start (FadeOutAndStartGame) and fade out over 0.3 s;
 * then the logo screen starts. Canvas 1370 x 2436 matched to the height. */
#define SP_IN 0.3
#define SP_OUT 1.0
static double ti_splash = -1;
static int ti_splash_done;

static void intro_start(void);

static int draw_splash(void)
{
    double t = A.TIMER - ti_splash, a;
    const float k = 272.0f / 2436;
    uint32_t al;
    if (ti_splash < 0) return 0;
    if (t >= SP_OUT + 0.3) { ti_splash = -1; ti_splash_done = 1; intro_start(); return 0; }
    a = t < SP_IN ? t / SP_IN : t < SP_OUT ? 1 : 1 - (t - SP_OUT) / 0.3;
    al = (uint32_t)(fmax(0, fmin(1, a)) * 255 + 0.5) << 24;
    ui_flush();
    dr_rect(0, 0, 480, 272, 0xff000000u);
    /* LogoPG: top at 430 units, LogoHM: top at -20; both pivoted at the top
     * centre: the WebGL sprites themselves, scaled to the canvas (1018 x 162 ->
     * 114 x 18, 822 x 460 -> 92 x 51) in full colour (res_images, dr_image) */
    dr_image("LogoPG", fm_floorf(RX(-57) + 0.5f), fm_floorf(RY(430 * k) + 0.5f), al | 0xffffffu);
    dr_image("LogoHM", fm_floorf(RX(-46) + 0.5f), fm_floorf(RY(-20 * k) + 0.5f), al | 0xffffffu);
    return 1;
}

void intro_reset(void)
{
    stars_effect(NULL, 0);
    if (!ti_splash_done) { ti_splash = A.TIMER; ti_t0 = A.TIMER + 1e9; ti_label = ti_tap = -1; return; }
    intro_start();
}

static void intro_start(void)
{
    int i;
    ti_t0 = A.TIMER; ti_label = ti_tap = -1;
    ti_logo_snd = ti_music = 0;
    stars_effect(NULL, 0);                       /* the emitter's ActivateEmitter */
    for (i = 0; i < TI_CLOUDS; ++i) {
        ti_cloud[i].y = -60.0f + 15.0f * i;
        ti_cloud_new(i, (float)rnd(-TI_W, TI_W * 0.5f));
    }
}

/* an Image at 1:1 whose pivot is (x, y), on whole pixels */
void ti_sprite(const char *name, float x, float y, uint32_t rgba)
{
    const ResSprite *c = rl_art(name);
    if (!c || !c->w) return;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, fm_floorf(RX(x) + c->left + 0.5f), fm_floorf(RY(y) + c->top + 0.5f),
              c->w, c->h, rgba);
}

/* MainTower / MainWater / MainBoat: n frames at 6 fps, looped */
static int ti_frame(double t, int n) { return (int)fmod(t * 6, n) + 1; }

/* TapToPlay (1.3 s loop, 20 fps clip): r, g, b as cubic segments
 * a dt^3 + b dt^2 + c dt + d from each key */
static float ti_curve(const float key[6], const float co[6][3][4], int ch, float t)
{
    int i = 0;
    float dt;
    while (i < 5 && t >= key[i + 1]) ++i;
    dt = t - key[i];
    return ((co[i][ch][0] * dt + co[i][ch][1]) * dt + co[i][ch][2]) * dt + co[i][ch][3];
}

static uint32_t ti_label_rgba(double e)
{
    static const float key[6] = {0, 0.35f, 0.6f, 0.7f, 0.95f, 1.3f};
    static const float co[6][3][4] = {
        {{2.625f, -0.919f, 0, 0.839f}, {15.75f, -5.513f, 0, 0}, {-16.327f, 5.714f, 0, 1}},
        {{-10.29f, 3.859f, 0.322f, 0.839f}, {-61.741f, 23.153f, 1.929f, 0}, {64, -24, -2, 1}},
        {{0, -3.216f, 0.322f, 1}, {0, -19.294f, 1.929f, 0.965f}, {0, 20, -2, 0}},
        {{10.29f, -3.859f, -0.322f, 1}, {61.741f, -23.153f, -1.929f, 0.965f}, {-64, 24, 2, 0}},
        {{-2.625f, 1.838f, -0.322f, 0.839f}, {-15.75f, 11.025f, -1.929f, 0}, {16.327f, -11.429f, 2, 1}},
        {{0, 0, 0, 0.839f}, {0, 0, 0, 0}, {0, 0, 0, 1}}};
    float r = 0.839f, g = 0, b = 1, a = 1;
    if (e < 0.7) a = (float)((-5.831 * e + 6.122) * e * e);     /* TapToPlayAppear: alpha */
    else if (e >= 1.0) {                                         /* exit time 1.001: TapToPlay */
        float t = (float)fmod(e - 1.0, 1.3);
        r = ti_curve(key, co, 0, t); g = ti_curve(key, co, 1, t); b = ti_curve(key, co, 2, t);
    }
#define TI_C(v) ((uint32_t)(fminf(fmaxf(v, 0), 1) * 255 + 0.5f))
    return TI_C(a) << 24 | TI_C(b) << 16 | TI_C(g) << 8 | TI_C(r);
#undef TI_C
}

/* the background's scale after the tap: DOScale 0.96 in 0.2 s OutQuad, then
 * 120 in 0.5 s InOutQuad, then StartGame */
static float ti_zoom(double e)
{
    double u;
    if (e < 0.2) { u = e / 0.2; return (float)(1 - 0.04 * (1 - (1 - u) * (1 - u))); }
    u = fmin((e - 0.2) / 0.5, 1);
    u = u < 0.5 ? 2 * u * u : 1 - (2 - 2 * u) * (2 - 2 * u) / 2;
    return (float)(0.96 + 119.04 * u);
}

void draw_intro(double dt)
{
    double t = A.TIMER - ti_t0;
    int i, j, order[TI_CLOUDS];
    char n[24];
    if (draw_splash()) return;
    t = A.TIMER - ti_t0;
    /* StartGameRoutine: 0.1 s, the Logo and its sound; 2.0 s more, the mask
     * fades out (2 s) with music_logo fading in; the label once it is gone */
    if (!ti_logo_snd && t >= 0.1) { ti_logo_snd = 1; play_apk("Logo"); }
    if (!ti_music && t >= 2.1) { ti_music = 1; music(3); }
    if (ti_label < 0 && t >= 4.1) ti_label = A.TIMER;
    if (host.music_gain) {
        if (ti_tap >= 0) host.music_gain((int)(256 * fmax(0, 1 - (A.TIMER - ti_tap) / 0.7)));
        else if (ti_music) host.music_gain((int)(256 * fmin(1, (t - 2.1) / 2)));
    }
    ui_flush();
    dr_rect(0, 0, 480, 272, 0xff000000u);                     /* ScreenLogo's own black Image */
    if (ti_tap >= 0) dr_scene_zoom(ti_zoom(A.TIMER - ti_tap), 240, 136);
    /* StarsEffect: the newest star is the first sibling, drawn first */
    for (i = stars_step(&ti_stars) - 1; i >= 0; --i) {
        float x, y;
        const char *star = stars_star(i, &x, &y);
        ti_sprite(star, x, y, res_pen_rgba(TI_RGB, 0));
    }
    /* CloudsContainer (centre (0, 80)): pivot at the cloud's right bottom */
    for (i = 0; i < TI_CLOUDS; ++i) {
        ti_cloud[i].x += (float)dt * ti_cloud[i].speed;
        if (ti_cloud[i].x > TI_W * 0.5f + 55) ti_cloud_new(i, (float)rnd(-TI_W, -TI_W * 0.5f));
        for (j = i; j > 0 && ti_cloud[order[j - 1]].z > ti_cloud[i].z; --j) order[j] = order[j - 1];
        order[j] = i;
    }
    for (i = 0; i < TI_CLOUDS; ++i) {
        const ResSprite *c;
        snprintf(n, sizeof n, "Cloud_%d", ti_cloud[order[i]].kind);
        c = rl_art(n);
        if (!c || !c->w) continue;
        dr_page(c->page);
        dr_sprite(c->x, c->y, c->w, c->h, RX(ti_cloud[order[i]].x) - c->w, RY(80 + ti_cloud[order[i]].y) - c->h,
                  c->w, c->h, res_pen_rgba(TI_RGB, 0));
    }
    /* Tower (bottom centre (0, -14), 108 x 35) and its sliced TowerTop
     * (62 x 232.1 from 17 above the tower's middle; borders bottom 28, top 1) */
    snprintf(n, sizeof n, "Tower_%d", ti_frame(t, 8));
    ti_sprite(n, 0, 3.5f, res_pen_rgba(TI_RGB, 0));
    rl_sliced_k("Tower_top", RX(-31), RY(20.5f + 232.1f), 62, 232.1f, 0, 1, 0, 28, 1, TI_RGB);
    /* Water: the 496 x 52 intro_water art in a 526 x 41 rect (bottom centre
     * (0, -55)), stretched as the Image does */
    {
        const ResSprite *c;
        snprintf(n, sizeof n, "intro_water_0%d", ti_frame(t, 4));
        c = rl_art(n);
        if (c && c->w) {
            float sx = 526.0f / 496, sy = 41.0f / 52;
            dr_page(c->page);
            dr_sprite(c->x, c->y, c->w, c->h, RX(0) + c->left * sx, RY(-34.5f) + c->top * sy,
                      c->w * sx, c->h * sy, res_pen_rgba(TI_RGB, 0));
        }
    }
    snprintf(n, sizeof n, "Ship_%d", ti_frame(t, 16));                /* Boat: left bottom (41, -17) */
    ti_sprite(n, 53.5f, -7, res_pen_rgba(TI_RGB, 0));
    ti_sprite("Shelzy", 0, -116, res_pen_rgba(0xd400ffu, 0));        /* white Image, magenta art */
    if (ti_label >= 0 && ti_tap < 0)                                  /* BtnTapToPlay/label, size 8 */
        rl_text_c(tr_or("port.pressXToPlay", "PRESS X TO PLAY"), 0.5f, -76.5f, 1, ti_label_rgba(A.TIMER - ti_label));
    /* the AnimatedMask (opaque, then FadeOut(2, 1): black linear over 2 s,
     * the stripes InQuad over the last 1 s); the Logo stays above it */
    if (t < 4.1) {
        double u = t < 2.1 ? 0 : t - 2.1, v = u < 1 ? 0 : u - 1;
        glitch_mask((float)(1 - u / 2), (float)(1 - v * v));
    }
    /* Logo (centre (0, 60), yellow): MainLogo, Logo_reveal_1..13 at 15 fps */
    if (t >= 0.1) {
        snprintf(n, sizeof n, "Logo_reveal_%d", (int)fmin(13, floor((t - 0.1) * 15) + 1));
        ti_sprite(n, 0, 60, rl_rgb(RL_YELLOW));
    }
    dr_scene_zoom(1, 240, 136);
    if (ti_tap >= 0 && A.TIMER - ti_tap >= 0.7) {                     /* the callback: StartGame */
        stars_effect(NULL, 0);
        music(0);
        if (!A.Welcome) app_switch_backdrop("Home");
        else { A.Welcome = 0; save_progress(); app_switch_backdrop("Welcome"); }
        screen_open();
    }
}

/* BtnTapToPlayPressed: only while the label is shown; hides it */
void intro_click(void)
{
    if (ti_label < 0 || ti_tap >= 0) return;
    ti_tap = A.TIMER;
    play_apk("Fade_zoom_1");                                         /* GameStateController.PlayFadeSound */
}

int app_title_ready(void) { return strcmp(A.backdrop, "StartGame") || ti_label >= 0; }

int app_reveal_active(void)
{
    double t = A.TIMER - ti_t0;
    return !strcmp(A.backdrop, "StartGame") && t >= 2.1 && t < 4.1;
}
