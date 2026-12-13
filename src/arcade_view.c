/* The NumPlay arcade (src/arcade/, GPL-3.0) drawn the way the reference
 * project draws its stages: the reference's own sprites (walls by neighbour code,
 * dots, coins, stars, exit, teleporters, trampolines, cannons, arrows, bats,
 * fish, monkeys, moving blocks, the player's mask), its colour effects, its
 * lava and its effects, at the reference map scale (a cell is 12 * zoom stage
 * units). Arcade-only things with no reference sprite (bonus door, powerups)
 * use the Android art. */
#include "arcade_view.h"
#include "res.h"
#include "ui.h"
#include "draw.h"
#include "gfx.h"
#include "mask.h"
#include <math.h>
#include "fastmath.h"
#include <stdio.h>
#include <string.h>

/* a cell is 12 * map size PSP pixels: the reference map art is 4 texels per
 * original pixel, so 12 px is pixel-exact with nearest sampling */
static double ZOOM = 1.0 / RES_SCALE;
#define CELL (12.0 * ZOOM)
static double cam_px_x, cam_px_y;      /* the camera snapped to whole pixels */
static int arcade_mode_view;

static const tm_game *G;
static const Pak *P;
static double T;                       /* seconds (the arcade's steps / 60) */
static double elements;
static uint32_t wall_now;              /* the walls' colour this frame (GameController.get_wallColor) */
static int timer_art;                  /* the package has the TimerWall prefab's Timer_wall_0..10 */
static int style;

static double frac(double v) { return v - floor(v); }
/* world units to stage x / y. Kept in double: the cells' and actors' pixels land on .5 ties, and
 * the double path's rounding decides them (a float version moved the map by a pixel). Called a
 * few dozen times a frame; the per-sprite paths below use the frame's float constants. */
static float sx(double wx) { return (float)((wx / (double)TT * CELL * RES_SCALE - cam_px_x) / RES_SCALE); }
static float sy(double wy) { return (float)((wy / (double)TT * CELL * RES_SCALE - cam_px_y) / RES_SCALE); }
static float art_k;                         /* screen px per art pixel (12 a cell) */
static int on_screen(float x, float y) { return x > -RES_HALF_W - 30 && x < RES_HALF_W + 30 && y > -200 && y < 200; }

/* story stages: the reference's Display Map | Run start (TIMER since ResetMap) */
static int story_on, story_hide_player;
static double story_timer, map_ghost;
/* float copies for the per-cell path: the PSP has no double FPU, and the
 * soft-float double math per cell was most of a frame's CPU time */
static float map_ghost_f, cell_f;
static int32_t entry_x, entry_y;

/* Color: seconds since the stage was won (< 0: not won) and the paint colour */

void arcade_view_set_story(int on, double timer, int32_t ex, int32_t ey, int hide_player)
{
    story_on = on; story_timer = timer; entry_x = ex; entry_y = ey; story_hide_player = hide_player;
}

/* a sprite's ghost under the map's fade-in ghost */
static float map_ghosted(float g) { return map_ghost_f + (100 - map_ghost_f) * g / 100; }
static void set_fx(float c, float b, float g) { ui_set_fx(c, b, map_ghosted(g)); }

static void fx_elements(void) { set_fx(33, 0, (float)elements); }

/* ---- walls: the solid neighbours of the arcade tiles */
static int lane_of(int x)
{
    x &= TM_W - 1;
    if (x < TM_LANE) return 0;
    if (x >= TM_LANE + TM_GAP && x < 2 * TM_LANE + TM_GAP) return 1;
    return -1;
}

/* a rotor in its quarter turn: its parts are out of the grid (tm_rotate empties
 * their cells for the 7 steps), so the look codes see them at their old cells */
static const tm_rotor *turn_ro;

static int solid_look(int x, int y)
{
    uint8_t t = tm_tile(G, x, y);
    if (turn_ro) {
        int i;
        for (i = 0; i < turn_ro->count; ++i)
            if (turn_ro->x + turn_ro->px[i] == x && turn_ro->y + turn_ro->py[i] == y) { t = turn_ro->tile[i]; break; }
    }
    if (arcade_mode_view && lane_of(x) < 0) return t != T_EMPTY || !(tm_look(G, x, y) & 128);
    /* not T_BRICK: the walls' neighbours are set once by the level loader, so a wall made later
     * (a close brick left, the zone's bricks) stays a block of its own next to the old walls */
    return t == T_WALL || t == T_INNER || t == T_SPIKES || t == T_MSPIKES || t == T_BONUS_WALL ||
           (t == T_TIMER_WALL && !timer_art) || t == T_SW_ON || t == T_SWITCHER;
}

/* the solid neighbours of (x, y) as bits u r d l ul ur dr dl (quad_block's input) */
static unsigned look_bits(int x, int y)
{
    return (unsigned)solid_look(x, y + 1) | solid_look(x + 1, y) << 1 | solid_look(x, y - 1) << 2 |
           solid_look(x - 1, y) << 3 | solid_look(x - 1, y + 1) << 4 | solid_look(x + 1, y + 1) << 5 |
           solid_look(x + 1, y - 1) << 6 | solid_look(x - 1, y - 1) << 7;
}

/* ---- Android art for arcade-only things */
static uint32_t wall_rgb(void) { return wall_now; }

uint32_t arcade_view_wall_rgb(void) { return wall_rgb(); }

/* a WebGL sprite (Android sprites of the reference pak) centred on (x, y) stage
 * units, at the map's 12 art pixels a cell */
static void webgl_sprite_at(int index, float x, float y, uint32_t rgb, float alpha)
{
    const ResSprite *c = res_sprite_at(index);
    float k = art_k, s;
    if (!c || !c->w) return;
    s = k / c->res;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, floorf(res_sx(x) - c->w * s / 2 + 0.5f), floorf(res_sy(y) - c->h * s / 2 + 0.5f),
              c->w * s, c->h * s, res_pen_rgba(rgb, map_ghosted((1 - alpha) * 100)));   /* fades in with the map */
}
static void webgl_sprite(const char *name, float x, float y, uint32_t rgb, float alpha)
{
    webgl_sprite_at(res_sprite(name), x, y, rgb, alpha);
}

/* the same, mirrored across (flip) and turned by angle radians about its centre */
static void webgl_sprite_xf(const char *name, float x, float y, uint32_t rgb, int flip, float angle)
{
    const ResSprite *c = res_sprite_at(res_sprite(name));
    float k = art_k, s, w, h, cx, cy;
    if (!c || !c->w) return;
    s = k / c->res; w = c->w * s; h = c->h * s;
    cx = floorf(res_sx(x) + 0.5f); cy = floorf(res_sy(y) + 0.5f);
    dr_page(c->page);
    dr_sprite_rot(c->x, c->y, c->w, c->h, flip ? cx + w / 2 : cx - w / 2, cy - h / 2, flip ? -w : w, h,
                  cx, cy, angle, res_pen_rgba(rgb, map_ghosted(0)));
}

/* turned to (dx, dy) like CannonController/BulletController.
 * UpdateDirection: across, localScale x = dx; up or down, localScale x = dy
 * and 90 degrees (anticlockwise). The art faces right. */
static void webgl_sprite_dir(const char *name, float x, float y, uint32_t rgb, int dx, int dy)
{
    webgl_sprite_xf(name, x, y, rgb, (dx ? dx : dy) < 0, dx ? 0.0f : (float)(-M_PI / 2));
}

/* ---- WebGL gameplay feedback (GameController / PlayerController / effect prefabs) */
#define YELLOW_RGB 0xfff600u            /* GameSettings._yellowColor (1, 0.9647, 0) */
#define GREEN_RGB 0x00ffd2u             /* GameSettings._greenColor (0, 1, 0.8235) */
#define U2S (CELL * 100.0 / 12.0)       /* stage units in a Unity unit (a cell is 0.12) */

static double clamp1(double p) { return p < 0 ? 0 : p > 1 ? 1 : p; }
/* Easing.easeInOut (ASSUMPTION: the quadratic in-out) */
static double ease_in_out(double p) { p = clamp1(p); return p < 0.5 ? 2 * p * p : 1 - 2 * (1 - p) * (1 - p); }

static uint32_t mix_rgb(uint32_t a, uint32_t b, double k)
{
    uint32_t o = 0;
    int sh;
    k = clamp1(k);
    for (sh = 0; sh < 24; sh += 8) {
        double x = (a >> sh & 255) + ((double)(b >> sh & 255) - (a >> sh & 255)) * k;
        o |= (uint32_t)(x + 0.5) << sh;
    }
    return o;
}

/* GameController.UpdateDotColor / UpdateLavaColor: over durations (0.2, 0.2)
 * the colour eases from `base` to the active colour (the walls', the freeze
 * grey while frozen), then back. The dots' base is yellow; the lava's
 * GameSettings._greenColor. PlayerController.Update paints the player and its
 * ShieldEffect with the dot colour while a shield runs. */
static uint32_t pulse_rgb(uint32_t base)
{
    double ph = fmod(T, 0.4);
    return ph < 0.2 ? mix_rgb(base, wall_rgb(), ease_in_out(ph / 0.2))
                    : mix_rgb(wall_rgb(), base, ease_in_out((ph - 0.2) / 0.2));
}

/* the pulsing colours depend on the frame only: computed once per frame (frame_colors) */
static uint32_t dot_now, lava_now, enemy_now;
static uint32_t dot_rgb(void) { return dot_now; }
static uint32_t lava_rgb(void) { return lava_now; }

/* GameController.UpdateEnemyColor: like UpdateLavaColor, but over durations
 * float[3] (the WebGL ctor's InitializeArray; the 1.15.1 APK's
 * GameController..ctor array is {0.2, 0.2, 0.2} - ASSUMPTION: the same
 * values). Index 0 eases to GameSettings._greenColor, 1 and 2 to the walls'
 * colour, so: green to walls 0.2 s, walls 0.2 s, walls to green 0.2 s. */
static uint32_t enemy_color(void)
{
    double ph = fmod(T, 0.6);
    if (ph < 0.2) return mix_rgb(GREEN_RGB, wall_rgb(), ease_in_out(ph / 0.2));
    if (ph < 0.4) return wall_rgb();
    return mix_rgb(wall_rgb(), GREEN_RGB, ease_in_out((ph - 0.4) / 0.2));
}

/* GameController.UpdateWallColor: the wall colour eases (easeInOut, durations
 * 0.5 and 0.5 from the ctor) to the active pair's other colour, back and
 * forth; ChangeActiveColorSet makes both colours GameSettings._freezeColor
 * while a freeze runs. ASSUMPTION: a zone starts on `first` and the ease
 * restarts with the run clock, not on each pair change. */
static uint32_t enemy_rgb(void) { return enemy_now; }
static void frame_colors(void)
{
    dot_now = pulse_rgb(YELLOW_RGB);
    lava_now = pulse_rgb(GREEN_RGB);
    enemy_now = enemy_color();
}

static uint32_t wall_color(const tm_game *g)
{
    const uint32_t *pr = tm_wall_rgb[g->colors % 13];
    double ph = fmod(g->tick / 60.0, 1.0);
    if (g->pw_time[PW_FREEZE] > 0) return tm_freeze_rgb;
    return ph < 0.5 ? mix_rgb(pr[0], pr[1], ease_in_out(ph / 0.5))
                    : mix_rgb(pr[1], pr[0], ease_in_out((ph - 0.5) / 0.5));
}

static uint32_t hash32(uint32_t h)
{
    h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
    return h;
}
static double rnd(uint32_t seed, int k) { return (hash32(seed * 2654435761u + (uint32_t)k) & 0xffff) / 65535.0; }

/* the effect prefabs' ParticleSystems, replayed from the effect's age (a
 * fixed seed per effect, so a frame can be drawn any number of times).
 * Both emit 10 particles in 0.1 s (rate 100, duration 0.1), live 1 s.
 *  ice (IceDestroyEffect: star, ice, bonus door, bat): from the cell's box
 *    (0.12), any direction at 0.4 u/s, gravity 0.3, 1-2 px, yellow to white;
 *  dust (PlayerLandingEffect, coloured with GameController.activeColor): from
 *    a 0.2 x 0.05 box on the wall, 0.12-0.14 u/s off it, +-0.05 along it,
 *    force -0.1 back, 1 px, fading out. */
enum { PS_ICE, PS_DUST };
/* float throughout: the PSP has no double FPU (soft-float sin/cos/sqrt per
 * particle made every ice block break stutter) */
static float rndf(uint32_t seed, int k) { return (float)(hash32(seed * 2654435761u + (uint32_t)k) & 0xffff) * (1.0f / 65535.0f); }
/* ice colour over a particle's life: rgb0 to rgb1 (rgb0 0: the prefab's yellow to white) */
static void particles(const tm_actor *f, int kind, uint32_t seed, uint32_t rgb0, uint32_t rgb1)
{
    float t = f->timer / 60.0f, art = art_k;   /* screen px in an art pixel */
    float X = sx(f->x), Y = sy(f->y), u2s = (float)U2S;
    uint32_t wall = kind == PS_ICE ? 0 : wall_rgb();
    int k;
    for (k = 0; k < 10; ++k) {
        float a = t - k * 0.01f, px, py, size, alpha = 1, z, th, r, w;
        uint32_t c;
        int s;
        if (a < 0 || a >= 1) continue;
        if (kind == PS_ICE) {
            z = 2 * rndf(seed, k * 8 + 2) - 1; th = 6.2831853f * rndf(seed, k * 8 + 3); r = sqrtf(1 - z * z) * 0.4f;
            px = (rndf(seed, k * 8) - 0.5f) * 0.12f + r * cosf(th) * a;
            py = (rndf(seed, k * 8 + 1) - 0.5f) * 0.12f + r * sinf(th) * a - 0.5f * 0.3f * 9.81f * a * a;
            size = 0.01f + 0.01f * rndf(seed, k * 8 + 4);
            c = rgb0 ? mix_rgb(rgb0, rgb1, a) : mix_rgb(YELLOW_RGB, 0xffffff, a);
        } else {
            float nx = (float)-f->dx, ny = (float)-f->dy, lx, ly, vx, vy;   /* the wall's normal: off it */
            lx = (rndf(seed, k * 8) - 0.5f) * 0.2f; ly = (rndf(seed, k * 8 + 1) - 0.5f) * 0.05f;
            vx = -0.05f + 0.1f * rndf(seed, k * 8 + 2); vy = 0.12f + 0.02f * rndf(seed, k * 8 + 3);
            lx += vx * a; ly += vy * a - 0.5f * 0.1f * a * a;
            ly -= 0.06f;                                                  /* from the wall, half a cell */
            px = lx * ny + ly * nx; py = -lx * nx + ly * ny;
            size = 0.01f; alpha = 1 - a;
            c = wall;
        }
        s = (int)(size * 100 + 0.5f);
        if (s < 1) s = 1;
        w = s * art;
        dr_rect(floorf(res_sx(X + px * u2s) - w / 2 + 0.5f), floorf(res_sy(Y + py * u2s) - w / 2 + 0.5f),
                w, w, res_pen_rgba(c, (1 - alpha) * 100));
    }
}

/* GameController.ShakeGame as the angle the game layer is turned by now:
 *  the jolt (ShakeGameWithRotation(a, false): stars, ice, powerups, a shield
 *    taking a thing 1, coins 0.3): +a degrees for WaitForSeconds(0.03 a) (a
 *    frame at least), -a as long, then 0;
 *  the swing (death, 4): app.c shake_angle's steps, here only for the arcade
 *    run (a story stage stops ticking when dead; app.c turns it). */
float arcade_view_shake(const tm_game *g)
{
    double a = g->shake_amp / 10.0, cur = 0;
    int sign = (g->shake_tick & 1) ? 1 : -1, d;
    uint32_t e;
    if (!g || !g->shake_amp || g->tick < g->shake_tick) return 0;
    e = g->tick - g->shake_tick;
    if (!g->shake_rot) {
        d = (int)(0.03 * a * 60 + 0.5);
        if (d < 1) d = 1;
        return (float)(e < (uint32_t)d ? a * sign : e < (uint32_t)(2 * d) ? -a * sign : 0);
    }
    if (g->mode != MODE_ARCADE || e > 600) return 0;
    {
        int left = (int)a, s = sign;
        const double dt = 1 / 60.0;
        for (; e; --e) {
            if (left > 0) {
                double target = left * s, step = dt * left * 10;
                if (fabs(target - cur) > 0.1) cur = fabs(target - cur) <= step ? target : cur + (target > cur ? step : -step);
                else { --left; s = -s; }
            } else if (fabs(cur) <= 0.1 || fabs(cur) <= dt * 10) return 0;
            else cur += cur > 0 ? -dt * 10 : dt * 10;
        }
    }
    return (float)cur;
}

/* The arcade's start gates (WebGL GameLayer/Gates, GatesController): Gates_1..
 * 14 played once (WebGL: GameController.CloseGates 2.7 s into the run, 20 fps;
 * PSP: the story entry's 2.0..2.5 s window, TM_GATES_CLOSE; NumPlay's gate_frame) and left on the last frame, two torches looping
 * Torch_1..4 at 10 fps, all in the walls' colour (set_color) at opacity
 * 0.2745 (Awake). The prefab's root is the player's start (cell (6, 0)):
 * the arch 6 art pixels above it, the torches +-22 px and 5.5 px above, so
 * they stand on the start floor in the empty start room. A story stage
 * has the same prefab at its entry cell: the gates close over 2.0..2.5 s
 * after LevelEntry (the reference's entry1 window). Both fade in with the
 * map. */
static void gates(void)
{
    float px = cell_f / 12, X, Y;
    uint32_t rgb = wall_rgb();
    int frame;
    char c[12];
    if (arcade_mode_view) {
        X = sx(6 * TT); Y = sy(0); frame = G->gate_frame;
    } else {
        double t = (story_timer - 2.0) / 0.5;
        X = sx(entry_x); Y = sy(entry_y);
        frame = t <= 0 ? 0 : t >= 1 ? 13 : (int)(t * 14);
    }
    if (!on_screen(X, Y)) return;
    snprintf(c, sizeof c, "Gates_%d", frame + 1);
    webgl_sprite(c, X, Y + 6 * px, rgb, 0.2745f);
    snprintf(c, sizeof c, "Torch_%d", (int)(G->tick / 6) % 4 + 1);
    webgl_sprite(c, X - 22 * px, Y + 5.5f * px, rgb, 0.2745f);
    webgl_sprite(c, X + 22 * px, Y + 5.5f * px, rgb, 0.2745f);
}

/* Trampoline (TrampolineController, a DotController): Tramplin_1 tinted like
 * the dots. set_direction stores the localScale (x, y); the art's face points
 * up-right, so UR is (1, 1), UL (-1, 1), DR (1, -1), DL (-1, -1) (a y mirror
 * is an x mirror turned 180 degrees). ActivateTrampoline (from
 * PlayerController.ChangeDirectionWithTrampoline) shows sprites[1] for
 * durations[1] = 0.06 s, then OnUpdate sprites[2] for 0.2 s, then sprites[0]
 * (ctor: durations {0, 0.06, 0.2}). The view finds the bounce by its FX_JUMP,
 * which player.c spawns at the trampoline's cell (timer in 60 Hz steps). */
static void trampoline(uint8_t t, int x, int y, float X, float Y)
{
    int i, age = 99, fx = t == T_TRAMP_UR || t == T_TRAMP_DR, fy = t == T_TRAMP_UR || t == T_TRAMP_UL;
    for (i = 0; i < TM_FX; ++i) {
        const tm_actor *f = &G->fx[i];
        if (f->type == FX_JUMP && f->x == x * TT && f->y == y * TT && f->timer < age) age = f->timer;
    }
    webgl_sprite_xf(age < 4 ? "Tramplin_2" : age < 16 ? "Tramplin_3" : "Tramplin_1", X, Y, dot_rgb(),
                    fx != fy, fy ? 0.0f : (float)M_PI);
}

/* PowerupController (a CoinController): CoinController.UpdateSprite shows
 * sprites[GameController.coinFrameIndex % 4], a counter StartGame raises by
 * InvokeRepeating at 10 Hz; DotController.UpdateColor tints it with the dot
 * colour. Every 0.85 s (ctor) AddEffect parents a PowerupEffect at it: a
 * SpriteEffect P_effect_1..4 at 20 fps in the same colour. ASSUMPTION: both
 * run on the run clock (the counter really starts 1 s after StartGame, the
 * 0.85 s countdown at the object's OnReset). */
static void powerup(int t, float X, float Y)
{
    static const char *const base[] = { "Coin_addict", "Freeze", "Magnet", "Scores" };
    char n[24];
    uint32_t rgb = dot_rgb();
    double ph = fmod(T, 0.85);
    snprintf(n, sizeof n, "%s_%d", base[t - T_ADDICT], 1 + (int)(T * 10) % 4);
    webgl_sprite(n, X, Y, rgb, 1);
    if (ph < 0.2) {
        snprintf(n, sizeof n, "P_effect_%d", 1 + (int)(ph * 20));
        webgl_sprite(n, X, Y, rgb, 1);
    }
}

/* WallController.UpdateSprites, the autotile of the walls and the Spikes /
 * MSpikes prefabs: four 6x6 quadrant sprites at (+-0.03, +-0.03). A quadrant
 * looks at its vertical neighbour v, its horizontal one h and the diagonal
 * between: all three solid = hidden; else corner (neither), the top/bottom
 * edge (h only), the side edge (v only) or the inner corner (both). Each part
 * is a sprite list and UpdateSprites takes Random.Range(0, count) of it; here
 * a hash of the cell and quadrant picks it, so a wall keeps its look.
 * Neighbours: solid_look, the walls' test (WebGL LevelLoader.IsTileWall is
 * 3/5/8/98/114 only; the bricks, timer walls and switches it leaves out are
 * drawn as walls here too). Not drawn: the prefab's bg child (wall_bg, a 14x14
 * black square on the layer under the walls; cell_tile draws its own).
 * The sets: the wall styles 1..5 ("<n>_Corner_u_l_<k>", "<n>_Wall_u_<k>",
 * "<n>_Inner_u_l"), the bonus wall (tile 114: "Secret_Corner_u_l",
 * "Secret_u", "Secret_Inner_u_l"; its down-right inner slot holds
 * Secret_Inner_u_r in the original), Spikes and MSpikes. */
enum { QS_WALL1, QS_SECRET = 5, QS_SPIKES, QS_MSPIKES, QS_SETS };
enum { QP_CORNER, QP_EDGE_V, QP_EDGE_H, QP_INNER };
#define QS_VARIANTS 4
static int16_t quad_part[QS_SETS][4][4][QS_VARIANTS];
static uint8_t quad_count[QS_SETS][4][4];
static int quad_ok;

static void quad_name(char *c, size_t n, int set, int i, int j, int part, int k)
{
    static const char ud[2] = {'u', 'd'}, lr[2] = {'l', 'r'};
    char e = part == QP_EDGE_V ? ud[i] : lr[j];
    if (set < QS_SECRET) {
        int st = set - QS_WALL1 + 1;
        if (part == QP_CORNER) snprintf(c, n, "%d_Corner_%c_%c_%d", st, ud[i], lr[j], k);
        else if (part == QP_INNER) snprintf(c, n, "%d_Inner_%c_%c", st, ud[i], lr[j]);
        else snprintf(c, n, "%d_Wall_%c_%d", st, e, k);
    } else if (set == QS_SECRET) {
        if (part == QP_CORNER) snprintf(c, n, "Secret_Corner_%c_%c", ud[i], lr[j]);
        else if (part == QP_INNER) snprintf(c, n, "Secret_Inner_%c_%c", ud[i & ~j], lr[j]);
        else snprintf(c, n, "Secret_%c", e);
    } else {
        const char *pre = set == QS_MSPIKES ? "M_" : "";
        if (part == QP_CORNER) snprintf(c, n, "Corner_%sspikes_%c_%c", pre, ud[i], lr[j]);
        else if (part == QP_INNER) snprintf(c, n, "1_Inner_%c_%c", ud[i], lr[j]);
        else snprintf(c, n, "%sSpikes_%c", pre, e);
    }
}

/* the sets' sprites, looked up once (the variants an APK has, up to 4) */
static void quad_init(void)
{
    int s, q, p, k;
    for (s = 0; s < QS_SETS; ++s)
        for (q = 0; q < 4; ++q)
            for (p = 0; p < 4; ++p) {
                int many = s < QS_SECRET && p != QP_INNER, n = 0;
                for (k = 1; k <= (many ? QS_VARIANTS : 1); ++k) {
                    char c[32];
                    int idx;
                    quad_name(c, sizeof c, s, q >> 1, q & 1, p, k);
                    if ((idx = res_sprite(c)) < 0) break;
                    quad_part[s][q][p][n++] = (int16_t)idx;
                }
                quad_count[s][q][p] = (uint8_t)n;
            }
    timer_art = res_sprite("Timer_wall_0") >= 0;
    quad_ok = 1;
}

/* b: the solid neighbours as look_bits gives them */
static void quad_block(int set, unsigned b, int x, int y, float X, float Y, uint32_t rgb)
{
    /* per quadrant (top-left, top-right, bottom-left, bottom-right): the bits
     * of v, h and the diagonal */
    static const uint8_t vb[4] = {1, 1, 4, 4}, hb[4] = {8, 2, 8, 2}, db[4] = {16, 32, 128, 64};
    float off = cell_f / 4;
    int q;
    if (!quad_ok) quad_init();
    for (q = 0; q < 4; ++q) {
        int v = (b & vb[q]) != 0, h = (b & hb[q]) != 0, p, n;
        unsigned r;
        if (v && h && (b & db[q])) continue;
        p = !v && !h ? QP_CORNER : !v ? QP_EDGE_V : !h ? QP_EDGE_H : QP_INNER;
        if (!(n = quad_count[set][q][p])) continue;
        r = ((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)q * 83492791u) >> 4;
        webgl_sprite_at(quad_part[set][q][p][r % (unsigned)n], X + ((q & 1) ? off : -off),
                        Y + ((q & 2) ? -off : off), rgb, 1);
    }
}

/* Color (src/color/): the painted floor, a flag per stage cell (y * w + x), filled under the tiles */
static const uint8_t *paint;
static uint32_t paint_rgb;
void arcade_view_set_paint(const uint8_t *painted, uint32_t rgb) { paint = painted; paint_rgb = rgb; }

/* The prefabs' SpriteRenderer sorting layers (TagManager, TotM 1.2.28 and Color 1.10.57 alike):
 * wall < coin < player < bullet < effect. Walls, spikes, cannons and platforms lie under the
 * pickups (Dot, Coin, Star, Exit, Ice, Portal, powerups, BonusDoor, RotorIcon); the player
 * above those; Fish, Tramplin, Teeth, Bat, Bullet, SpikesM and SnakePart above the player; the
 * Monkey, Rock, LightBall and every *Effect on top. The view draws the layers in that order;
 * inside one, cells go row by row as before. */
enum { L_WALL, L_COIN, L_BULLET, L_EFFECT };
static int tile_layer(uint8_t t)
{
    switch (t) {
    case T_DOT: case T_COIN: case T_STAR: case T_EXIT: case T_ICE: case T_ZONE_EXIT: case T_CLOSE: case T_DOOR:
    case T_ADDICT: case T_FREEZE: case T_MAGNET: case T_BOOST: case T_ROTOR_CW: case T_ROTOR_CCW:
        return L_COIN;
    case T_FISH: case T_TEETH_R: case T_TEETH_L:
    case T_TRAMP_DR: case T_TRAMP_DL: case T_TRAMP_UR: case T_TRAMP_UL:
        return L_BULLET;
    default:
        return (t >= 49 && t <= 55) || (t >= 61 && t <= 67) ? L_COIN : L_WALL;   /* portals */
    }
}

/* tile t of cell (x, y) drawn at (X, Y), turned to reference direction dir */
static void rotor_icon(int x, int y, float X, float Y);
static void cell_tile(int x, int y, uint8_t t, float X, float Y, float dir)
{
    char c[48];
    int i;
    if (!on_screen(X, Y)) return;
    if (t == T_EMPTY && (!arcade_mode_view || lane_of(x) >= 0)) return;
    ui_direction(dir);
    switch (t) {
    /* TimerWall prefab (TimerWallController, the 1.15.1 APK and Color 1.10.57 alike): passable, it
     * loops sprites = Timer_wall_1..10 at 0.08 s a frame from OnReset or from the moment it went
     * passable; solid (activeTime 2 s), spriteIdle = Timer_wall_0. UpdateColor every 0.1 s:
     * get_wallColor while solid, else get_dotColor. Not a wall to the autotile (LevelLoader.IsTileWall
     * is 3/5/8/98/114), no wall_bg child. A package without the art draws it as a wall. */
    case T_TIMER_WALL:
        if (timer_art) {
            const tm_timer_wall *w = 0;
            uint32_t since = 0;
            for (i = 0; i < TM_TIMER_WALLS; ++i)
                if (G->tw[i].x == x && G->tw[i].y == y && (G->tw[i].left > 0 || G->tw[i].idle_tick)) w = &G->tw[i];
            if (w && w->left > 0) { webgl_sprite("Timer_wall_0", X, Y, wall_rgb(), 1); break; }
            if (w) since = w->idle_tick;
            snprintf(c, sizeof c, "Timer_wall_%u", (unsigned)(1 + (G->tick - since) * 5 / 24 % 10));   /* 60 steps/s */
            webgl_sprite(c, X, Y, dot_rgb(), 1);
            break;
        }
        /* fall through */
    case T_EMPTY: case T_WALL: case T_INNER: case T_BONUS_WALL: case T_BRICK:
        if (t == T_EMPTY || solid_look(x, y) || t == T_BRICK) {
            set_fx(0, -100, 0);
            ui_square(X, Y, 50 * cell_f);                             /* the prefab's wall_bg */
            /* wall type 5 (style 6) is wallBonusPrefab, the Secret_* set, in TotM and Color alike */
            quad_block(t == T_BONUS_WALL || style == 6 ? QS_SECRET : QS_WALL1 + style - 1,
                       t == T_BRICK ? 0 : look_bits(x, y), x, y, X, Y, wall_rgb());
        }
        break;
    /* Wall_Switch_On / _Off prefabs (WallSwitchController): wall_switch_0..5 in the walls'
     * colour (GameController.get_wallColor, refreshed every 0.1 s); off past frame 5 = hidden */
    case T_SW_ON: case T_SW_OFF:
        i = t == T_SW_ON ? G->sw_frame_on : G->sw_frame_off;
        if (i < 6) {
            char c[24];
            snprintf(c, sizeof c, "wall_switch_%d", i);
            webgl_sprite(c, X, Y, wall_rgb(), 1);
        }
        break;
    /* Wall_Switcher prefab (WallSwitcherController): wall_switcher_0..3 in GameSettings field 212,
     * the colour DotController.UpdateColor also reads (_yellowColor) */
    case T_SWITCHER: {
        char c[24];
        snprintf(c, sizeof c, "wall_switcher_%d", G->sw_frame);
        webgl_sprite(c, X, Y, YELLOW_RGB, 1);
        break;
    }
    /* Teeth prefab (TeethController): Teeth_1..6 looped at 20 fps (UpdateSprite);
     * LevelLoader.AddOthersTiles gives tile 113 the scale (1, 1), 115 (-1, 1).
     * ASSUMED: the enemy colour, as the MSpikes */
    case T_TEETH_R: case T_TEETH_L: {
        char c[12];
        snprintf(c, sizeof c, "Teeth_%d", 1 + (int)(T * 20) % 6);
        webgl_sprite_xf(c, X, Y, G->pw_time[PW_FREEZE] > 0 ? tm_freeze_rgb : enemy_rgb(), t == T_TEETH_L, 0);
        break;
    }
    /* Spikes prefab (SpikesController.SpritesColor: GameSettings._greenColor);
     * MSpikes prefab (MSpikesController.SpritesColor: the enemy colour, the
     * freeze colour while a freeze runs) */
    case T_SPIKES:
        quad_block(QS_SPIKES, look_bits(x, y), x, y, X, Y, GREEN_RGB);
        break;
    case T_MSPIKES:
        quad_block(QS_MSPIKES, look_bits(x, y), x, y, X, Y, G->pw_time[PW_FREEZE] > 0 ? tm_freeze_rgb : enemy_rgb());
        break;
    /* WebGL prefabs, all DotControllers tinted by UpdateColor (dot_rgb):
     * Dot = Dot_game; Coin = Coin_1..4 by the shared coinFrameIndex (10 fps);
     * Star = Star_anim_1..4, StarController: a frame per 0.1 s, then 3 s on
     * the first (frame 0 for 3.1 s, 1..3 for 0.1 s each, a 3.4 s cycle);
     * Exit = ExitController, Exit_1..3 looping at 0.1 s; Ice and ZoneExit =
     * IceController, sprite Ice. ASSUMPTION: run clock T for every phase
     * (the per-object OnReset countdowns are not replayed). */
    case T_DOT:
        webgl_sprite("Dot_game", X, Y, dot_rgb(), 1);
        break;
    case T_COIN:
        snprintf(c, sizeof c, "Coin_%d", 1 + (int)(T * 10) % 4);
        webgl_sprite(c, X, Y, dot_rgb(), 1);
        break;
    case T_STAR: {
        double ph = fmod(T, 3.4);
        int f = ph < 3.1 ? 0 : 1 + (int)((ph - 3.1) * 10);
        snprintf(c, sizeof c, "Star_anim_%d", 1 + (f > 3 ? 3 : f));
        webgl_sprite(c, X, Y, dot_rgb(), 1);
        break;
    }
    case T_EXIT:
        snprintf(c, sizeof c, "Exit_%d", 1 + (int)(T * 10) % 3);
        webgl_sprite(c, X, Y, dot_rgb(), 1);
        break;
    /* CloseBrick prefab (1.15.1 APK): the Ice sprite, the same sorting layer and tint, an empty
     * frame until left, when it becomes a T_BRICK */
    case T_ICE: case T_ZONE_EXIT: case T_CLOSE:
        webgl_sprite("Ice", X, Y, dot_rgb(), 1);
        break;
    case T_ROTOR_CW: case T_ROTOR_CCW:
        rotor_icon(x, y, X, Y);
        break;
    case T_FISH:
        /* Fish = FishController: fish_hedgehog_1..4 looping at 10 fps in the wall colour (still while frozen);
         * the attack's attack_0, _2, _3, _4, _5 in GameSettings._greenColor (game.c fishes_step). Its child
         * "bg" (a square in the background colour) is not drawn: the empty cell behind shows that colour. */
        if (G->fish_anim) {
            static const char *const atk[] = {"0", "2", "3", "4", "5"};
            snprintf(c, sizeof c, "fish_hedgehog_attack_%s", atk[G->fish_frame]);
        } else {
            snprintf(c, sizeof c, "fish_hedgehog_%d", 1 + G->fish_frame);
        }
        webgl_sprite(c, X, Y, G->fish_green ? GREEN_RGB : wall_rgb(), 1);
        break;
    case T_DOOR:    /* BonusDoor: an IceController, Secret_room_1 in the dot colour */
        webgl_sprite("Secret_room_1", X, Y, dot_rgb(), 1);
        break;
    case T_ADDICT: case T_FREEZE: case T_MAGNET: case T_BOOST:
        powerup(t, X, Y);
        break;
    default:
        if ((t >= 49 && t <= 55) || (t >= 61 && t <= 67)) {
            /* Portal = PortalController (a CoinController): UpdateSprite shows
             * sprites[coinFrameIndex % 10] = Portal_2..11 (10 fps), tinted by
             * DotController.UpdateColor; OnReset zeroes its rotation. */
            snprintf(c, sizeof c, "Portal_%d", 2 + (int)(T * 10) % 10);
            webgl_sprite(c, X, Y, dot_rgb(), 1);
        } else if (t == T_TRAMP_DR || t == T_TRAMP_DL || t == T_TRAMP_UR || t == T_TRAMP_UL) {
            trampoline(t, x, y, X, Y);
        } else if (t == T_CANNON_L || t == T_CANNON_R || t == T_CANNON_U || t == T_CANNON_D) {
            int dx = t == T_CANNON_R ? 1 : t == T_CANNON_L ? -1 : 0, dy = t == T_CANNON_U ? 1 : t == T_CANNON_D ? -1 : 0;
            /* CannonController: Cannon_1 in the wall colour; DoShot shows
             * Cannon_2 in GameSettings._greenColor for 0.2 s (cannon_flash) */
            int st = G->cannon_flash > 0;
            webgl_sprite_dir(st ? "Cannon_2" : "Cannon_1", X, Y, st ? GREEN_RGB : wall_rgb(), dx, dy);
        }
        break;
    }
    ui_direction(90);
}

/* RotorController: its child RotorIcon (Rotor_1) in the wall colour,
 * GameSettings._yellowColor from DoRotation until the turn ends (SpritesColor).
 * UpdateWithDirection mirrors the rotor (localScale x = direction) for
 * T_ROTOR_CCW; the turn sets its localEulerAngles z to -90 * direction *
 * progress, and at the end the icon keeps the quarter turn (localEulerAngles z
 * += -90 * direction) while the rotor goes back to 0. Rotor_1 is the same
 * turned by 180 degrees, so only the parity of the turns made shows. */
static void rotor_icon(int x, int y, float X, float Y)
{
    const tm_rotor *ro = 0;
    double a;
    int r;
    for (r = 0; r < TM_ROTORS; ++r)
        if (G->rotor[r].active && G->rotor[r].x == x && G->rotor[r].y == y) { ro = &G->rotor[r]; break; }
    if (!ro) {
        webgl_sprite_xf("Rotor_1", X, Y, wall_rgb(), tm_tile(G, x, y) == T_ROTOR_CCW, 0.0f);
        return;
    }
    a = 90.0 * (ro->turns & 1) + (ro->turning ? (ro->ccw ? -90.0 : 90.0) * ro->timer / 7.0 : 0.0);
    webgl_sprite_xf("Rotor_1", X, Y, ro->turning ? YELLOW_RGB : wall_rgb(), ro->ccw, (float)(a * M_PI / 180));
}

/* Color 1.10.57: the Wall_1..6, Spikes and MSpikes prefabs have a child "border" (WallBorder,
 * 14 x 14, rounded corners) and Cannon one with CannonBorder (14 x 12, turned with the cannon),
 * SpriteRenderer colour black, sorting order -1: over the Brush paint (-2), under every tile
 * sprite (0). It cuts a pixel of paint round those cells. */
static void paint_border(uint8_t t, float X, float Y)
{
    switch (t) {
    case T_WALL: case T_INNER: case T_BONUS_WALL: case T_SPIKES: case T_MSPIKES:
        webgl_sprite("WallBorder", X, Y, 0x000000, 1);
        break;
    case T_CANNON_L: case T_CANNON_R: case T_CANNON_U: case T_CANNON_D:
        webgl_sprite_dir("CannonBorder", X, Y, 0x000000, t == T_CANNON_R ? 1 : t == T_CANNON_L ? -1 : 0,
                         t == T_CANNON_U ? 1 : t == T_CANNON_D ? -1 : 0);
        break;
    }
}

/* the visible cells; screen positions step by CELL from the first one. Color's painted floor
 * goes down first, all of it, then the borders: a tile's sprite may reach over its neighbours
 * (the hedgehog's spikes), and a fill drawn after it would cut it off */
static void cells(int x0, int y0, int x1, int y1, int layer)
{
    float X0 = sx(x0 * TT), Y0 = sy(y0 * TT), X, Y;
    int x, y;
    uint8_t t;
    if (paint && layer == L_WALL) {
        for (y = y0, Y = Y0; y <= y1; ++y, Y += cell_f)
            for (x = x0, X = X0; x <= x1; ++x, X += cell_f)
                if (x >= 0 && y >= 0 && x < G->w && y < G->h && paint[y * G->w + x] && on_screen(X, Y))
                    dr_rect(floorf(res_sx(X - cell_f / 2) + 0.5f), floorf(res_sy(Y + cell_f / 2) + 0.5f),
                            cell_f * RES_SCALE, cell_f * RES_SCALE, res_pen_rgba(paint_rgb, map_ghost_f));
        for (y = y0, Y = Y0; y <= y1; ++y, Y += cell_f)
            for (x = x0, X = X0; x <= x1; ++x, X += cell_f)
                if (on_screen(X, Y)) paint_border(tm_tile(G, x, y), X, Y);
    }
    for (y = y0, Y = Y0; y <= y1; ++y, Y += cell_f)
        for (x = x0, X = X0; x <= x1; ++x, X += cell_f)
            if (tile_layer(t = tm_tile(G, x, y)) == layer) cell_tile(x, y, t, X, Y, 90);
}

/* RotorController: a quarter turn in 7 steps (0.12 s) every 2.1 s. NumPlay
 * keeps the parts out of the grid while turning; they are drawn here turned
 * round the rotor's cell by timer / 7 of 90 degrees (clockwise unless ccw),
 * each sprite turned with them. Without this the whole rotor blinked out. */
static void turning_rotors(int layer)
{
    int r, i;
    for (r = 0; r < TM_ROTORS; ++r) {
        const tm_rotor *ro = &G->rotor[r];
        double a, ca, sa;
        float cx, cy;
        if (!ro->active || !ro->turning) continue;
        a = (ro->ccw ? -90.0 : 90.0) * ro->timer / 7.0;
        ca = cos(a * 3.14159265 / 180); sa = sin(a * 3.14159265 / 180);
        cx = sx(ro->x * TT); cy = sy(ro->y * TT);
        turn_ro = ro;
        for (i = 0; i < ro->count; ++i) {
            double ox = ro->px[i], oy = ro->py[i];
            if (tile_layer(ro->tile[i]) != layer) continue;
            cell_tile(ro->x + ro->px[i], ro->y + ro->py[i], ro->tile[i],
                      cx + (float)((ox * ca + oy * sa) * CELL), cy + (float)((-ox * sa + oy * ca) * CELL),
                      (float)(90 + a));
        }
        turn_ro = 0;
    }
}

/* ---- things */
static int dir_of(int dx, int dy) { return dx > 0 ? 0 : dx < 0 ? 180 : dy > 0 ? -90 : 90; }

/* PlayerController.Resurrect (APK 0xec8fe0): spriteRenderer off, a
 * PlayerSaveEffect from the pool at the player (SpriteRenderer tinted
 * (1, 0.965, 0), a sprite animation Hero_death_10 .. Hero_death_1), and
 * Invoke(..., 0.2 s) brings the sprite back. ASSUMED: the animation's 50 in
 * the component is frames a second (10 frames = the 0.2 s), over 12 ticks. */
#define SAVE_FX_TICKS 12u
static const tm_game *save_fx_game;
static uint32_t save_fx_tick;

void arcade_view_save_effect(const tm_game *g) { save_fx_game = g; save_fx_tick = g->tick; }

int arcade_view_save_effect_on(void) { return save_fx_game != 0; }

static int save_fx_t(void)   /* ticks into the effect, or -1 */
{
    uint32_t t;
    if (!save_fx_game || save_fx_game != G || G->tick < save_fx_tick) return -1;
    t = G->tick - save_fx_tick;
    if (t >= SAVE_FX_TICKS) { save_fx_game = 0; return -1; }
    return (int)t;
}

static void player(void)
{
    float X = sx(G->x), Y = sy(G->y);
    int moving = !tm_standing(G);
    uint32_t tint = 0, main = G->mask && G->mask->custom_color ? G->mask->main_rgb : YELLOW_RGB;
    char c[40];
    if (!G->alive) return;
    if (story_on && !arcade_mode_view && story_hide_player) return;   /* GameStatus >= 5 */
    if (save_fx_t() >= 0) return;                                      /* Resurrect: hidden 0.2 s */
    if (paint && G->ev_won) return;            /* Color's AddExitEffects: the sprite switched off */
    if (moving && G->trail > 0 && !G->running) {
        float len = (float)(G->trail / (double)TT * CELL);
        if (len > 60) len = 60;
        ui_pen_color(0xfaff00); ui_pen_size((float)(2 * ZOOM));
        if (G->dx) ui_line(X - G->dx * len, Y, X, Y); else ui_line(X, Y - G->dy * len, X, Y);
    }
    ui_set_fx(0, 0, 0);
    /* the WebGL player's colour: the dot colour while a shield runs, a
     * BlinkWithColor(activeColor) when the shield key finds none (the mask's
     * MaskData.get_mainColor -> active colour in 0.1 s, back in 0.2 s) */
    if (G->pw_time[PW_SHIELD] > 0) tint = dot_rgb();
    else if (G->blink > 0) {
        int e = TM_NO_SHIELD_BLINK - G->blink;
        tint = mix_rgb(main, wall_rgb(), e < 6 ? ease_in_out(e / 6.0) : 1 - ease_in_out((e - 6) / 12.0));
    }
    /* the worn APK mask (MaskData sprite lists): the list of the player's state (arrive, idle, jump, the
     * zone change's long jump, run; tm_mask_anim/tm_mask_frame), turned to the flight while it moves, to
     * the wall it rests on otherwise. White art is tinted the mask's colour; a shield / blink tint colours
     * the whole silhouette. */
    /* PlayerController.ResetState(Arrive) on StartGame: opacity 0, FadeTo(1, 2 s), whose Update eases
     * it in as (1 - t)^2 with t running 1 -> 0 */
    float fade = G->tick >= 120 ? 1.0f : (G->tick / 120.0f) * (G->tick / 120.0f);
    /* Color (a paint map): FadeTo(1, 1 s), and the mask shows through in the stage's paint until
     * it is whole: translucent paint at first, its own colour at the end */
    if (paint) {
        float k = G->tick >= 60 ? 1.0f : G->tick / 60.0f;
        fade = k * k;
        if (!tint && fade < 1) main = mix_rgb(paint_rgb, main, fade);
    }
    if (tint) { ui_flush(); dr_silhouette(1); }
    mask_stamp(mask_worn(), tm_mask_anim(G), tm_mask_frame(G), X, Y,
               (float)(100 * ZOOM),
               moving ? (float)dir_of(G->dx, G->dy) : G->face == 0 ? 90 : G->face == 1 ? 0 : G->face == 2 ? -90 : 180,
               tint ? tint : main, fade);
    if (tint) dr_silhouette(0);
    /* PlayerController.SetShieldActive: the ShieldEffect prefab on the player,
     * Shield_fx_1..2 looped at 10 fps, in the dot colour */
    if (G->pw_time[PW_SHIELD] > 0) {
        snprintf(c, sizeof c, "Shield_fx_%d", 1 + (int)(T * 10) % 2);
        webgl_sprite(c, X, Y, tint, 1);
    }
}

/* the actors of one sorting layer: a pulled pickup is coin, the Rock and Monkey effect, the rest
 * (Bat, Bullet, SpikesM) bullet */
static int actor_layer(int type)
{
    return type == A_PULL ? L_COIN : type == A_ROCK || type == A_MONKEY ? L_EFFECT : L_BULLET;
}

static void actors(int layer)
{
    int i;
    for (i = 0; i < TM_ACTORS; ++i) {
        const tm_actor *a = &G->a[i];
        float X, Y;
        char c[40];
        if (!a->type || actor_layer(a->type) != layer) continue;
        X = sx(a->x); Y = sy(a->y);
        if (!on_screen(X, Y)) continue;
        set_fx(100, 0, a->frozen ? 50 : 0);
        switch (a->type) {
        case A_BAT:
            /* Bat prefab (BatController): Bat_1..5 at 10 fps, _greenColor or the freeze colour,
             * UpdateScale: localScale x = moveDirection x, or its y when it flies up or down */
            snprintf(c, sizeof c, "Bat_%d", 1 + a->frame % 5);
            webgl_sprite_xf(c, X, Y, a->frozen ? tm_freeze_rgb : GREEN_RGB, (a->dx ? a->dx : a->dy) < 0, 0);
            break;
        case A_BULLET:
            /* Bullet prefab: Cannon_bolid, GameSettings._greenColor */
            if (a->timer) webgl_sprite_dir("Cannon_bolid", X, Y, GREEN_RGB, a->dx, a->dy);
            break;
        case A_ROCK: webgl_sprite("Rock", X, Y, GREEN_RGB, 1); break;   /* Rock prefab: Rock, _greenColor */
        case A_SPIKESM: {
            /* SpikesM prefab (SpikesMController): M_Spikes_attack_1..3 by the
             * frame (frame 0 again for the last 0.03 s), _greenColor or _freezeColor
             * while a freeze runs; UpdateScale turns it to the trigger's
             * direction like a cannon (the art's base on the left, the spikes
             * pointing right). The actor sits on the zone cell, (dx, dy) the
             * MSpikesTriggerController direction from the block (world y up). */
            char n[24];
            snprintf(n, sizeof n, "M_Spikes_attack_%d", a->frame + 1);
            webgl_sprite_dir(n, X, Y, a->frozen ? tm_freeze_rgb : GREEN_RGB, a->dx, a->dy);
            break;
        }
        case A_PULL:        /* a dot or coin the magnet pulls: drawn as on its cell */
            if (a->aux == T_COIN) snprintf(c, sizeof c, "Coin_%d", 1 + (int)(T * 10) % 4);
            webgl_sprite(a->aux == T_COIN ? c : "Dot_game", X, Y, dot_rgb(), 1);
            break;
        case A_MONKEY:
            /* MonkeyController: Monkey_idle_1..8 holding the rock, Monkey_no_rock_1..8
             * once thrown (until it hangs again), 10 fps, _greenColor */
            snprintf(c, sizeof c, (a->state == 4 || a->state == 2) ? "Monkey_no_rock_%d" : "Monkey_idle_%d", 1 + a->frame % 8);
            webgl_sprite(c, X, Y, GREEN_RGB, 1);
            break;
        default: break;
        }
    }
}

/* SnakeController (WebGL): the parts are windows on the 300 x 48 Snake strip
 * (head on the right of x 12..287, three 12-px frame rows from the bottom; the
 * top row is empty), sliding with the head: part p shows Rect(300 - 100 (q -
 * cell (p - 1)), 12 frame, 12, 12) while cell p < q < cell (p + 1) + 23 cells,
 * green (GameSettings._greenColor), the freeze colour while frozen. The
 * SnakeExitEffect (Snake_exit_1..6, 20 fps, looped, 24 x 24 with pivot (0,
 * 0.5), the walls' colour, hidden while frozen) of the first part shows from
 * the head reaching it until the tail leaves it, the mirrored one of the last
 * part likewise. ASSUMPTIONS: the port's part i is the original's p = i (the
 * port's cell i + 1 from the wall, kept from the hit test); the exit effects
 * sit against the wall faces at each end of the line (the original parents
 * them to the end parts, the right one at a static x offset not traced); a
 * crop moves in whole art pixels; a vertical line (story levels) turns the
 * parts and the exit effects like CannonController.UpdateDirection. */
static void snake_exit(int32_t since, int32_t ux, int32_t uy, int dx, int dy)
{
    char n[16];
    snprintf(n, sizeof n, "Snake_exit_%d", 1 + (int)(since / 950 / 3) % 6);   /* 950 units a step */
    webgl_sprite_dir(n, sx(ux) + dx * cell_f, sy(uy) + dy * cell_f,
                     wall_rgb(), dx, dy);                                    /* 2 cells from the face */
}

static void snake(const tm_snake *sn)
{
    const ResSprite *c = res_sprite_at(res_sprite("Snake"));
    const tm_snake_line *l;
    const int32_t L = 23 * TT;
    float w = (float)(CELL * RES_SCALE);
    uint32_t rgba;
    int i, last, flip;
    float angle;
    if (!sn->active || !c || !c->w) return;
    l = &sn->l[sn->line];
    if (!l->n) return;
    rgba = res_pen_rgba(sn->frozen ? tm_freeze_rgb : GREEN_RGB, map_ghosted(0));
    /* turned to the line like webgl_sprite_dir: the art's head faces right */
    flip = (l->dx ? l->dx : l->dy) < 0;
    angle = l->dx ? 0.0f : (float)(-M_PI / 2);
    dr_page(c->page);
    for (i = 0; i < l->n; ++i) {
        float cx, cy;
        int u;
        if (!l->open[i] || sn->q <= i * TT || sn->q >= (i + 1) * TT + L) continue;
        u = (int)floorf(300 - 12.0f * ((float)sn->q / TT - i + 1) + 0.5f);
        if (u < 0 || u > 288) continue;
        cx = floorf(res_sx(sx((l->x + l->dx * (i + 1)) * TT)) + 0.5f);
        cy = floorf(res_sy(sy((l->y + l->dy * (i + 1)) * TT)) + 0.5f);
        dr_sprite_rot(c->x + u * c->res, c->y + (36 - 12 * sn->frame) * c->res, 12 * c->res, 12 * c->res,
                      flip ? cx + w / 2 : cx - w / 2, cy - w / 2, flip ? -w : w, w, cx, cy, angle, rgba);
    }
    if (sn->frozen || sn->delay > 0) return;
    last = (l->n - 1) * TT;
    if (sn->q < L)
        snake_exit(sn->q, l->x * TT + TT / 2 * l->dx, l->y * TT + TT / 2 * l->dy, l->dx, l->dy);
    if (sn->q >= last && sn->q - L < last)
        snake_exit(sn->q - last, l->x * TT + (l->n * TT + TT / 2) * l->dx, l->y * TT + (l->n * TT + TT / 2) * l->dy,
                   -l->dx, -l->dy);
}

static void platforms(void)   /* PlatformBrick: the wall layer */
{
    int p, i;
    /* PlatformController: every brick shows sprites[frame] (Platform_1..3,
     * stepped at 10 fps, +1 moving right/up, -1 otherwise; things.c keeps
     * the frame) tinted GameController.wallColor, refreshed every 0.1 s */
    for (p = 0; p < TM_PLATFORMS; ++p) {
        const tm_platform *pl = &G->plat[p];
        char n[16];
        if (!pl->active) continue;
        snprintf(n, sizeof n, "Platform_%d", 1 + pl->frame % 3);
        for (i = 0; i < pl->count; ++i)
            webgl_sprite(n, sx(pl->x + pl->bx[i] * TT), sy(pl->y + pl->by[i] * TT), wall_rgb(), 1);
    }
}

static void light_balls(void)   /* LightBall: the effect layer */
{
    int i;
    /* LightBallController: at rest the `lightning` sprite tinted
     * GameController.wallColor (offset 272); 0.3 s after its trigger it
     * loops lightning_1..3 at 10 fps tinted lavaColor (offset 392) */
    for (i = 0; i < TM_BALLS; ++i) {
        const tm_ball *b = &G->ball[i];
        char n[16];
        if (!b->active) continue;
        /* ResetPosition keeps _spritesActive: its frame holds through the new 0.3 s delay */
        if (b->awake && b->lit) snprintf(n, sizeof n, "lightning_%d", 1 + b->frame);
        else snprintf(n, sizeof n, "lightning");
        webgl_sprite(n, sx(b->x), sy(b->y), b->awake ? lava_rgb() : wall_rgb(), 1);
    }
}

static void effects(void)
{
    int i;
    for (i = 0; i < TM_FX; ++i) {
        const tm_actor *f = &G->fx[i];
        float X, Y;
        int t;
        uint32_t rgb;
        char n[24];
        if (!f->type) continue;
        X = sx(f->x); Y = sy(f->y); t = f->timer;
        set_fx(33, 0, 0);
        switch (f->type) {
        case FX_DOT:        /* DotPickEffect: Dot_pick_1..3 at 20 fps, yellow */
            if (t < 9) { snprintf(n, sizeof n, "Dot_pick_%d", 1 + t / 3); webgl_sprite(n, X, Y, YELLOW_RGB, 1); }
            break;
        case FX_COIN:       /* CoinPickEffect: Coin_pick_1..4 at 20 fps, yellow */
            if (t < 12) { snprintf(n, sizeof n, "Coin_pick_%d", 1 + t / 3); webgl_sprite(n, X, Y, YELLOW_RGB, 1); }
            break;
        case FX_POWER:      /* PowerupPickEffect: Power_pick_1..5 at 20 fps, yellow */
            if (t < 15) { snprintf(n, sizeof n, "Power_pick_%d", 1 + t / 3); webgl_sprite(n, X, Y, YELLOW_RGB, 1); }
            break;
        case FX_ICE:        /* IceDestroyEffect: Ice_dest_1..4 at 20 fps, yellow, and its particles
                             * (dx 1: SpikesMController.OnRemove paints the particles _freezeColor) */
        case FX_ROCK:       /* the same recoloured by RockController.OnRemove (sprite and particles) */
        case FX_BAT:        /* and by BatController.OnRemove: particles green to activeColor */
            rgb = f->type == FX_ICE ? YELLOW_RGB : f->dx ? tm_freeze_rgb : GREEN_RGB;
            if (t < 12) { snprintf(n, sizeof n, "Ice_dest_%d", 1 + t / 3); webgl_sprite(n, X, Y, rgb, 1); }
            if (f->type == FX_ICE)
                particles(f, PS_ICE, (uint32_t)(f->x * 31 + f->y * 17 + i), f->dx ? tm_freeze_rgb : 0, tm_freeze_rgb);
            else
                particles(f, PS_ICE, (uint32_t)(f->x * 31 + f->y * 17 + i), rgb, f->type == FX_BAT && !f->dx ? wall_rgb() : rgb);
            break;
        case FX_BRICK:      /* dx 1, a close brick left: PowerupEffect, P_effect_1..4 at 20 fps in
                             * activeColor (the walls' colour, as the landing dust) */
            if (f->dx && t < 12) { snprintf(n, sizeof n, "P_effect_%d", 1 + t / 3); webgl_sprite(n, X, Y, wall_rgb(), 1); }
            break;
        case FX_PORTAL:     /* PortalEnterEffect: Portal_enter_1..7 at 20 fps, yellow */
            if (t < 21) { snprintf(n, sizeof n, "Portal_enter_%d", 1 + t / 3); webgl_sprite(n, X, Y, YELLOW_RGB, 1); }
            break;
        case FX_CANNON:     /* CannonAttackEffect: Cannon_attack_1..4 at 20 fps, green */
            if (t < 12) { snprintf(n, sizeof n, "Cannon_attack_%d", 1 + t / 3); webgl_sprite_dir(n, X, Y, GREEN_RGB, f->dx, f->dy); }
            break;
        case FX_SHOT:       /* BulletBangEffect: Cannon_bang_1..4 at 20 fps, green, turned like the bullet */
            if (t < 12) { snprintf(n, sizeof n, "Cannon_bang_%d", 1 + t / 3); webgl_sprite_dir(n, X, Y, GREEN_RGB, f->dx, f->dy); }
            break;
        case FX_LANDING:    /* PlayerLandingEffect: Landing_1..6 at 30 fps. The art's dust lies on its
                             * bottom edge, half a cell under the centre: turned so it lies on the wall
                             * the player stopped at (f->dx, f->dy, y up). ASSUMED: the walls' colour
                             * and this turn (PlayerController.AddJumpEffect not traced) */
            if (t < 12) {
                float a = f->dy < 0 ? 0.0f : f->dy > 0 ? (float)M_PI : f->dx > 0 ? (float)(-M_PI / 2) : (float)(M_PI / 2);
                snprintf(n, sizeof n, "Landing_%d", 1 + t / 2);
                webgl_sprite_xf(n, X, Y, wall_rgb(), 0, a);
            }
            if (f->dx || f->dy) particles(f, PS_DUST, (uint32_t)(f->x * 31 + f->y * 17 + i), 0, 0);
            break;
        case FX_BANG:       /* teeth and bullets gone. ASSUMED: IceDestroyEffect's Ice_dest_1..4 at
                             * 20 fps, green (the APK has no effect of its own for them) */
            if (t < 12) { snprintf(n, sizeof n, "Ice_dest_%d", 1 + t / 3); webgl_sprite(n, X, Y, GREEN_RGB, 1); }
            break;
        case FX_DEATH:      /* PlayerDeathEffect: Hero_death_1..10 at 10 fps, yellow (1, 0.965, 0) */
            if (t < 60) { snprintf(n, sizeof n, "Hero_death_%d", 1 + t / 6); webgl_sprite(n, X, Y, YELLOW_RGB, 1); }
            break;
        default: break;
        }
    }
    {
        int t = save_fx_t();
        if (t >= 0) {
            char n[16];
            snprintf(n, sizeof n, "Hero_death_%d", 10 - t * 10 / (int)SAVE_FX_TICKS);
            webgl_sprite(n, sx(G->x), sy(G->y), YELLOW_RGB, 1);
        }
    }
}

/* Display | Lava: a cyan pen band up to the lava's top, pulsing. The arcade's
 * wave blinks like the original's (GameController.UpdateLavaColor, 0x981460:
 * green <-> the active colour every 0.2 s, easeInOut) */
static void lava(void)
{
    float top;
    if (!G->lava_max) return;
    top = sy(tm_lava_shown(G));
    if (top < -180) return;
    ui_pen_size((top + 180) * 2);
    ui_pen_color(arcade_mode_view ? lava_rgb() : 0x00ffff);
    ui_line(-720, -180, 720, -180);
    ui_pen_transparency((float)((sin(T * 720 * 3.14159265 / 180) + 1) * 50));
    ui_line(-720, -180, 720, -180);
    ui_pen_transparency(0);
}

/* the HUD, anchored like the original's ScreenHud: coins top-left, score
 * top-centre, powerups at the bottom */
/* the run's HUD is app.c app_arcade_hud (WebGL ScreenHud) */

/* GameController.ProcessPlayerDeath -> BlinkGame(GameSettings._greenColor,
 * shortBlinc false) (APK MoveNext 0xcb73a8): the camera background is set
 * to the colour, then each frame Color.Lerp(bg, original, deltaTime * 5)
 * until r + g + b <= 0.1; three times (one for shortBlinc), then the
 * original (black). _greenColor = (0, 1, 0.8235) (data.unity3d
 * GameSettings). Here per 60 Hz tick: c *= 11/12.
 * A stage exit (PlayerController.ReachTheExit -> GameController.
 * ProcessStageCompleted, WebGL func 29486) makes the same
 * BlinkGameWithColor(..., 1) call with _yellowColor = (1, 0.9647, 0). */
static const tm_game *blink_g;
static uint32_t blink_t0;
static int blink_dead;

static uint32_t blink_rgb(void)
{
    /* Color (paint set) never calls BlinkGameWithColor: its stage exit does not
     * blink (libil2cpp 1.10.57: BlinkGame's only callers are ProcessPlayerDeath
     * and the unused BlinkGameWithColor) */
    int dead = (!G->alive && G->ev_dead) || (G->ev_won && !paint), n;
    const double r0 = G->ev_won ? 1 : 0, g0 = G->ev_won ? 0.9647 : 1, b0 = G->ev_won ? 0 : 0.8235;
    double r = r0, g = g0, b = b0;
    /* a story stage stops ticking once dead (GameStatus 6), so it blinks on
     * the app's timer (60ths of a second) instead of the game's ticks */
    uint32_t now = story_on && !arcade_mode_view ? (uint32_t)(story_timer * 60) : G->tick, t;
    if (blink_g != G || !dead) { blink_g = G; blink_dead = dead; if (dead) blink_t0 = now; }
    else if (!blink_dead) { blink_dead = 1; blink_t0 = now; }
    if (!dead && G->pw_blink > 0) {      /* a powerup on / off: one short yellow blink */
        for (t = TM_PW_BLINK - G->pw_blink, r = 1, g = 0.9647, b = 0; t; --t) { r *= 11.0 / 12; g *= 11.0 / 12; }
        if (r + g + b <= 0.1) return 0x000000;
        return ((uint32_t)(r * 255 + 0.5) << 16) | ((uint32_t)(g * 255 + 0.5) << 8);
    }
    if (!dead || now < blink_t0) return 0x000000;
    t = now - blink_t0;
    for (n = 0; n < 3; ++n) {           /* one blink: down from the colour to a sum <= 0.1 */
        while (t && r + g + b > 0.1) { r *= 11.0 / 12; g *= 11.0 / 12; b *= 11.0 / 12; --t; }
        if (!t && r + g + b > 0.1) break;
        if (n == 2) return 0x000000;
        r = r0; g = g0; b = b0;
    }
    return ((uint32_t)(r * 255 + 0.5) << 16) | ((uint32_t)(g * 255 + 0.5) << 8) | (uint32_t)(b * 255 + 0.5);
}

void arcade_view_draw_zoom(const tm_game *g, const Pak *pak, double map_size)
{
    int x0, x1, y0, y1;
    double cx, cy, half_w, half_h;
    G = g; P = pak;
    arcade_mode_view = g->mode == MODE_ARCADE;
    ZOOM = (map_size < 1 ? 1 : map_size) / RES_SCALE;
    cam_px_x = floor(g->cam_x / (double)TT * CELL * RES_SCALE + 0.5);
    cam_px_y = floor(g->cam_y / (double)TT * CELL * RES_SCALE + 0.5);
    {   /* GameController.ShakeGameWithDirection on a landing: the game layer
         * pushed 0.01 (an art pixel) the way the player went, then eased back
         * by FixedUpdate's Lerp(deltaTime * 10) */
        const tm_actor *land = 0;
        int i;
        for (i = 0; i < TM_FX; ++i)
            if (g->fx[i].type == FX_LANDING && (!land || g->fx[i].timer < land->timer)) land = &g->fx[i];
        if (land && land->timer < 30) {
            double k = CELL * RES_SCALE / 12.0 * pow(1 - 10 / 60.0, land->timer);
            cam_px_x = floor(cam_px_x - land->dx * k + 0.5);
            cam_px_y = floor(cam_px_y - land->dy * k + 0.5);
        }
    }
    half_w = (RES_HALF_W + 30) / CELL; half_h = 200 / CELL;
    T = g->tick / 60.0;
    style = 1 + (g->style % 6);
    wall_now = wall_color(g);
    frame_colors();
    if (!quad_ok) quad_init();   /* timer_art too, before solid_look reads it */
    elements = 50 * (sin((720 * T + 180) * 3.14159265 / 180) + 1);
    cx = g->cam_x / (double)TT; cy = g->cam_y / (double)TT;
    x0 = (int)floor(cx - half_w); x1 = (int)ceil(cx + half_w);
    y0 = (int)floor(cy - half_h); y1 = (int)ceil(cy + half_h);
    ui_invalidate_texture();
    ui_frame_begin();
    ui_rect(0, 0, 2 * RES_HALF_W + 4, 364, 1, blink_rgb(), 0, 0, 0, "");   /* black, BlinkGame on death / exit / powerups */
    map_ghost = 0;
    if (story_on || arcade_mode_view) {   /* the arcade run reuses the stage's fade-in */
        double t = arcade_mode_view ? ((double)G->tick - TM_START_SOUND) / 60.0 : story_timer;   /* 0 at LevelEntry */
        map_ghost = t < 1 ? (1 - t) * 200 : 0;
        if (map_ghost > 100) map_ghost = 100;
    }
    map_ghost_f = (float)map_ghost;
    cell_f = (float)CELL;
    art_k = (float)(CELL * RES_SCALE / 12.0);
    {   /* the sorting layers, bottom up (tile_layer) */
        int s;
        cells(x0, y0, x1, y1, L_WALL);
        turning_rotors(L_WALL);
        platforms();
        cells(x0, y0, x1, y1, L_COIN);
        turning_rotors(L_COIN);
        actors(L_COIN);
        if (arcade_mode_view || story_on) gates();
        player();
        cells(x0, y0, x1, y1, L_BULLET);
        turning_rotors(L_BULLET);
        for (s = 0; s < TM_SNAKES; ++s) snake(&G->snake[s]);
        actors(L_BULLET);
        light_balls();
    }
    /* the reference deletes Map | Effects on GameWin / GameDie; its Game UI stamps
     * the win / die sprites instead (app.c draw_game) */
    if (!(story_on && !arcade_mode_view && story_hide_player)) effects();
    lava();
    actors(L_EFFECT);
    ui_flush();
}

/* the arcade uses the same map size setting (x1..x3) as the story stages */
static double arcade_map_size = 2;           /* the fixed map size (app_map_size) */
void arcade_view_set_map_size(double map_size) { arcade_map_size = map_size; }
int32_t arcade_view_half(double map_size)
{
    double cell = 12.0 * (map_size < 1 ? 1 : map_size) / RES_SCALE;   /* CELL at that map size */
    return (int32_t)(180.0 / cell * TT + 0.5);                          /* reference: 360 units tall */
}
void arcade_view_draw(const tm_game *g, const Pak *pak) { arcade_view_draw_zoom(g, pak, arcade_map_size); }
