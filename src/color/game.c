/* Tomb of the Mask: Color -- the stage rules (see game.h). Movement, enemies and
 * traps are the TotM engine's (src/arcade/), which runs Color's LevelTileType stages
 * unchanged; this file adds what Color does differently: no exit, every
 * paintable cell must be painted (GameController.CheckIfLevelCompleted), 3..5
 * coins a stage (LevelLoader.ProcessPointsAndCoins), the palette per level. */
#include "color/game.h"
#include "arcade/inner.h"
#include <string.h>

#define MAX_STAGES 1024

static const uint8_t *levels;
static uint32_t stage_at[MAX_STAGES];
static int n_stages;
static uint32_t main_rgb[13];
static tm_mask_info masks[TM_MASKS_MAX];

static tm_game g;
static uint8_t cells[TM_CELLS], counted[TM_CELLS], painted[TM_CELLS];
static int cur_level, cur_stage, n_counted, n_painted;
static int done, won;   /* every cell painted; and CompleteLevel run (the same step) */
static int last_cx, last_cy;
static uint32_t acc_ms;
static int pending_dir = -1;
static int32_t entry_x, entry_y;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t rgba_to_rgb(uint32_t v) { return (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff); }

static int load_levels(const uint8_t *p, unsigned size)
{
    unsigned at = 0;
    n_stages = 0;
    while (at < size) {
        unsigned w, h;
        if (at + 3 > size || n_stages >= MAX_STAGES) return 0;
        w = p[at + 1]; h = p[at + 2];
        if (!w || !h || w * h > TM_CELLS || at + 3 + w * h > size) return 0;
        stage_at[n_stages++] = at;
        at += 3 + w * h;
    }
    if (!n_stages || n_stages % 3) return 0;
    levels = p;
    return 1;
}

/* "CPAL" u32 n, n x (main, sub) RGBA, then yellow, green, freeze */
static int load_palettes(const uint8_t *p, unsigned size)
{
    unsigned n, i;
    if (size < 8 || memcmp(p, "CPAL", 4)) return 0;
    n = rd32(p + 4);
    if (n != 13 || size < 8 + n * 8 + 12) return 0;
    for (i = 0; i < n; ++i) {
        main_rgb[i] = rgba_to_rgb(rd32(p + 8 + i * 8));
        /* wallColor = mainColors[i] (InitWithLevelIndex): a still colour, both ends of the ease */
        tm_wall_rgb[i][0] = tm_wall_rgb[i][1] = main_rgb[i];
    }
    tm_freeze_rgb = rgba_to_rgb(rd32(p + 8 + n * 8 + 8));
    return 1;
}

/* "CMSK" u32 n, per mask 5 x u32 frames, the jump clip (u32 length, bytes, NUL padded to 4) */
static int load_masks(const uint8_t *p, unsigned size)
{
    unsigned n, i, at = 8, k;
    if (size < 8 || memcmp(p, "CMSK", 4)) return 0;
    n = rd32(p + 4);
    if (!n || n > TM_MASKS_MAX) return 0;
    memset(masks, 0, sizeof masks);
    for (i = 0; i < n; ++i) {
        tm_mask_info *m = &masks[i];
        unsigned len;
        if (at + 24 > size) return 0;
        for (k = 0; k < TM_MASK_ANIMS; ++k) {
            uint32_t f = rd32(p + at + 4 * k);
            m->frames[k] = (uint8_t)(f > 255 ? 255 : f);
        }
        len = rd32(p + at + 20);
        at += 24;
        if (len >= size || at + len + 1 > size || p[at + len]) return 0;
        m->name = m->jump_audio = m->name_key = (const char *)p + at;
        m->id = (int16_t)i;
        m->type = (int8_t)(i ? TM_MASK_CHEST : TM_MASK_DEFAULT);
        m->level = -1;
        at += len + (4 - len % 4);
    }
    tm_masks = masks;
    tm_mask_count = (int)n;
    return 1;
}

int color_load(const void *lv, unsigned lv_size, const void *pal, unsigned pal_size, const void *mk, unsigned mk_size)
{
    if (!lv || !pal || !mk) return 0;
    if (!load_levels(lv, lv_size) || !load_palettes(pal, pal_size) || !load_masks(mk, mk_size)) return 0;
    tm_eco.revive_cost = COLOR_REVIVE_COST;
    tm_eco.revives_story = COLOR_REVIVES;
    return 1;
}

int color_level_count(void) { return n_stages / 3; }

static int is_bat(uint8_t t) { return t == T_BAT_R || t == T_BAT_L || t == T_BAT_U || t == T_BAT_D; }

static int paintable(uint8_t t)
{
    /* LevelLoader.AddOthersTiles / AddPortals: stageDotsAll. A bat tile spawns its bat and is
     * rewritten to Dot (31) and read again (AddOthersTiles 0x1cc2ae8 / 0x1cc299c): floor to paint */
    return is_bat(t) || t == T_COIN || t == T_DOT || t == T_TRAMP_DR || t == T_TRAMP_DL || t == T_TRAMP_UR || t == T_TRAMP_UL ||
           t == T_TIMER_WALL || (t >= 49 && t <= 55) || (t >= 61 && t <= 67);
}

static void paint(int x, int y)
{
    int i;
    if (x < 0 || y < 0 || x >= g.w || y >= g.h) return;
    i = y * g.w + x;
    if (counted[i] && !painted[i]) painted[i] = 1, ++n_painted;
}

static void camera_on_player(void);

/* LevelLoader.TileIsOkForEnter (0x1cbe258): an inner cell standing on a wall, its left, upper and
 * right neighbours wall or floor-like (Spikes, Coin, Dot, trampolines), no Fish on a diagonal, and
 * no cannon or bat looking at it along its row or column (up to the first Wall, Spikes or MSpikes).
 * The scan down stops at once: the cell below is a wall. Rows run bottom first (y up). */
static int scan_ok(const uint8_t *c, int i, int step, int n, uint8_t f1, uint8_t f2, uint8_t f3)
{
    for (; n > 0; --n, i += step) {
        uint8_t t = c[i];
        if (t == T_WALL || t == T_SPIKES || t == T_MSPIKES) return 1;
        if (t == f1 || t == f2 || t == f3) return 0;
    }
    return 1;
}

static int enter_ok(const uint8_t *c, int w, int h, int x, int y)
{
    int i = y * w + x, k;
    const int side[3] = {i - 1, i + w, i + 1}, diag[4] = {i - w - 1, i + w - 1, i - w + 1, i + w + 1};
    if (x == 0 || y == 0 || x == w - 1 || y == h - 1 || c[i - w] != T_WALL) return 0;
    for (k = 0; k < 3; ++k) {
        uint8_t t = c[side[k]];
        if (t != T_WALL && t != T_SPIKES && t != T_COIN && t != T_DOT && t != T_TRAMP_DR && t != T_TRAMP_DL &&
            t != T_TRAMP_UR && t != T_TRAMP_UL)
            return 0;
    }
    for (k = 0; k < 4; ++k)
        if (c[diag[k]] == T_FISH) return 0;
    return scan_ok(c, i + 1, 1, w - x - 1, T_CANNON_L, T_BAT_R, T_BAT_L) &&
           scan_ok(c, i - 1, -1, x, T_CANNON_R, T_BAT_R, T_BAT_L) &&
           scan_ok(c, i + w, w, h - y - 1, T_BAT_U, T_BAT_D, T_CANNON_D);
}

/* LevelLoader.AddTiles: the first Enter that is fit stays; every other Enter becomes a Coin. With
 * none fit (or none at all: two stages), the first fit Coin becomes the Enter. */
static void pick_enter(uint8_t *c, int w, int h)
{
    int i, found = 0;
    for (i = 0; i < w * h; ++i)
        if (c[i] == T_ENTER) {
            if (!found && enter_ok(c, w, h, i % w, i / w)) found = 1;
            else c[i] = T_COIN;
        }
    for (i = 0; !found && i < w * h; ++i)
        if (c[i] == T_COIN && enter_ok(c, w, h, i % w, i / w)) c[i] = T_ENTER, found = 1;
}

int color_begin(int level, int stage, uint32_t coins, uint32_t seed)
{
    const uint8_t *r;
    int s = level * 3 + stage, w, h, i, n, pick;
    static int dots[TM_CELLS];
    tm_progress keep;
    if (!levels || level < 0 || stage < 0 || stage > 2 || s >= n_stages) return 0;
    r = levels + stage_at[s];
    w = r[1]; h = r[2];
    /* the records run bottom row first, as the engine (y up): a CannonU's wall is the row before it */
    memcpy(cells, r + 3, (size_t)w * h);
    pick_enter(cells, w, h);
    n_counted = 0;
    for (i = 0; i < w * h; ++i) n_counted += counted[i] = (uint8_t)paintable(cells[i]);
    memset(painted, 0, sizeof painted);
    n_painted = 0; done = won = 0;
    cur_level = level; cur_stage = stage;

    tm_new_progress(&keep);
    keep.coins = coins;
    g.p = keep;
    g.mask = 0;
    tm_set_stage_source(cells, w, h, r[0]);
    tm_start(&g, s, seed | 1);
    /* palette and wall set by the level (InitWithLevelIndex), not the stage */
    g.colors = (uint8_t)(level % 13);
    g.style = (uint8_t)(level % 6);   /* wallTypesCount 6: Wall_1..Wall_5 and Wall_6 (the Secret_* set) */

    /* the bats' cells: the Dot AddOthersTiles leaves under each spawned bat */
    for (i = 0; i < w * h; ++i)
        if (is_bat(cells[i])) tm_set(&g, i % w, i / w, T_DOT);

    /* ProcessPointsAndCoins: every coin and dot is a dot (coin_chance 0 did that), then 3..5 back to coins */
    n = 0;
    for (i = 0; i < w * h && n < (int)(sizeof dots / sizeof dots[0]); ++i)
        if (g.tile[i] == T_DOT) dots[n++] = i;
    pick = tm_range(&g, 3, 6);
    while (pick-- > 0 && n > 0) {
        int k = tm_range(&g, 0, n);
        tm_set(&g, dots[k] % w, dots[k] / w, T_COIN);
        dots[k] = dots[--n];
    }

    /* tm_start leaves face 0 (resting on a floor), which forbids a dash down and draws the
     * mask standing; a Color stage may start the mask against any wall: take the one it touches */
    {
        int cx = tm_cell(g.x), cy = tm_cell(g.y);
        g.face = tm_solid(&g, cx, cy - 1) ? 0 : tm_solid(&g, cx - 1, cy) ? 3 : tm_solid(&g, cx + 1, cy) ? 1
               : tm_solid(&g, cx, cy + 1) ? 2 : 0;
        g.prev_face = g.face;
    }
    entry_x = g.x; entry_y = g.y;
    last_cx = tm_cell(g.x); last_cy = tm_cell(g.y);
    /* the entry is floor like any other: counted, and painted under the player from the start */
    if (last_cx >= 0 && last_cx < w && last_cy >= 0 && last_cy < h && !counted[last_cy * w + last_cx])
        counted[last_cy * w + last_cx] = 1, ++n_counted;
    paint(last_cx, last_cy);
    camera_on_player();
    acc_ms = 0; pending_dir = -1;
    return 1;
}

/* The camera: only pixel-perfect integer map sizes are used: 1, 2 or 3 (12, 24 or 36 px
 * cell); fractional sizes would make art texels uneven. A stage larger than the viewport
 * follows the player, clamped so no stage edge comes in (the stage spans
 * [-TT/2, (w-1)*TT + TT/2] on both axes); a stage that fits is centred. Auto uses x2 when
 * the stage fits whole at x2 and x1 otherwise. tm_step's Lerp after the player is undone:
 * the camera is set here. */
static int view_top = 0, view_bottom = 272;
static int view_cell = 24;
static double view_size = 2;
static int level_scale = COLOR_SCALE_X2;   /* 0 Auto, 1..3: 12, 24, 36 px a cell */

void color_set_scale(int scale)
{
    level_scale = scale >= COLOR_SCALE_AUTO && scale <= COLOR_SCALE_X3 ? scale : COLOR_SCALE_X2;
}

int color_get_scale(void) { return level_scale; }

static int64_t clamp64(int64_t v, int64_t lo, int64_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void camera_on_player(void)
{
    int map = level_scale, view_h = view_bottom - view_top, vc = (view_top + view_bottom) / 2;
    if (map == COLOR_SCALE_AUTO)
        map = (int64_t)g.w * 24 <= 480 && (int64_t)g.h * 24 <= view_h ? COLOR_SCALE_X2 : COLOR_SCALE_X1;
    view_cell = map * 12;
    view_size = map;
    /* the stage spans [-TT/2, (w-1)*TT + TT/2] on both axes */
    if ((int64_t)g.w * view_cell <= 480) {
        g.cam_x = g.cam_target_x = (int32_t)((int64_t)(g.w - 1) * (TT / 2));
    } else {
        int64_t half_w = (int64_t)240 * TT / view_cell;
        g.cam_x = g.cam_target_x = (int32_t)clamp64(g.x, -TT / 2 + half_w,
                                                    (int64_t)(g.w - 1) * TT + TT / 2 - half_w);
    }
    if ((int64_t)g.h * view_cell <= view_h) {
        g.cam_y = (int32_t)((int64_t)(g.h - 1) * (TT / 2) + (int64_t)(vc - 136) * TT / view_cell);
    } else {
        int64_t shift = (int64_t)(vc - 136) * TT / view_cell;
        g.cam_y = (int32_t)clamp64((int64_t)g.y + shift,
                                   -TT / 2 + (int64_t)(view_bottom - 136) * TT / view_cell,
                                   (int64_t)(g.h - 1) * TT + TT / 2 - (int64_t)(136 - view_top) * TT / view_cell);
    }
}

double color_view(int top, int bottom)
{
    view_top = top; view_bottom = bottom;
    camera_on_player();
    return view_size;
}

int32_t color_view_half(void)
{
    int view_h = view_bottom - view_top;
    return (int32_t)((double)view_h / 2.0 / view_cell * TT + 0.5);
}

/* after every tm_step: the player's cell is painted (ProcessCollider's first touch). A step
 * moves under one cell, so only a portal jump skips cells: both portals are painted then. */
static void paint_step(void)
{
    int cx = tm_cell(g.x), cy = tm_cell(g.y);
    int jump = (cx - last_cx) * (cx - last_cx) + (cy - last_cy) * (cy - last_cy) > 2;
    if (jump) {
        paint(last_cx + g.dx, last_cy + g.dy);   /* the portal walked into */
        paint(cx - g.dx, cy - g.dy);             /* its partner, just left */
    }
    paint(cx, cy);
    last_cx = cx; last_cy = cy;
    /* CheckIfLevelCompleted: input stops; the dash that painted the last cell runs on */
    if (g.alive && n_painted >= n_counted) done = 1;
}

/* the cell that completes the level (ProcessCollider -> CheckIfLevelCompleted true): CompleteLevel
 * and AddExitEffects at once, mid-dash too. AddExitEffects puts portalEterEffectPrefab
 * (PortalEnterEffect, Portal_enter_1..7 at 20 fps) where the player is, detaches the trail and
 * switches the player's sprite and collider off: the mask goes out through a portal and stays
 * hidden (arcade_view's player() on ev_won with a paint map). ev_won freezes the player step. */
static void check_won(void)
{
    if (done && !won && g.alive) {
        won = 1;
        g.ev_won = 1;
        g.dx = g.dy = 0;
        tm_fx(&g, FX_PORTAL, g.x, g.y, 0, 0);
    }
}

void color_step(double dt, int dir)
{
    int steps = 0;
    if (!levels) return;
    if (dir >= 0) pending_dir = dir;
    if (dt > 0.1) dt = 0.1;
    acc_ms += (uint32_t)(dt * 60000.0 + 0.5);
    while (acc_ms >= 1000 && steps < 4) {
        acc_ms -= 1000; ++steps;
        tm_step(&g, done ? -1 : pending_dir, false);
        pending_dir = -1;
        /* the arrive animation lasts the fade-in (Update: the FadeTo timer out -> UpdatePlayerState(Idle)) */
        if (g.pstate == ST_ARRIVE && g.tick >= COLOR_ARRIVE_TICKS) tm_set_pstate(&g, ST_IDLE);
        paint_step();
        check_won();
        camera_on_player();
    }
    if (acc_ms >= 1000) acc_ms = 0;
}

int color_revive(void)
{
    if (!tm_revive(&g)) return 0;
    last_cx = tm_cell(g.x); last_cy = tm_cell(g.y);
    camera_on_player();
    return 1;
}
int color_revives_left(void) { return tm_revives_left(&g); }

tm_game *color_game(void) { return &g; }
int color_level(void) { return cur_level; }
int color_stage(void) { return cur_stage; }
int color_won(void) { return won; }
int color_dead(void) { return !g.alive && !won; }
int color_painted(void) { return n_painted; }
int color_paintable(void) { return n_counted; }
const uint8_t *color_paint_map(void) { return painted; }
uint32_t color_paint_rgb(void) { return main_rgb[cur_level % 13]; }
int32_t color_entry_x(void) { return entry_x; }
int32_t color_entry_y(void) { return entry_y; }
