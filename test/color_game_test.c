/* Color stage rules (src/color/game.c) on the host.
 *
 *   color-game-test [COLOR.DAT]
 *
 * 1. A hand-made 7x3 stage: a corridor of dots from the entrance; one move
 *    right paints every cell and wins; nothing is won before that.
 * 2. With the user's COLOR.DAT (made by `make color-data`, never committed):
 *    every stage of every level loads, has paintable cells and 3..5 coins
 *    (fewer only if it has fewer dots; trigger cells' coins aside), and plays 20 s of random moves under
 *    ASan/UBSan without a memory error. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "color/game.h"
#include "color/hud.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); ++fails; } } while (0)

static uint8_t *read_file(const char *path, unsigned *size)
{
    FILE *f = fopen(path, "rb");
    uint8_t *b;
    long n;
    if (!f) return 0;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    b = malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = 0; }
    fclose(f);
    *size = (unsigned)n;
    return b;
}

/* a TOTMDAT1 entry: char name[24], u32 offset, u32 size */
static const uint8_t *entry(const uint8_t *blob, unsigned size, const char *name, unsigned *len)
{
    uint32_t n, i;
    if (size < 12 || memcmp(blob, "TOTMDAT1", 8)) return 0;
    memcpy(&n, blob + 8, 4);
    for (i = 0; i < n && 12 + (i + 1) * 32 <= size; ++i) {
        const uint8_t *e = blob + 12 + i * 32;
        uint32_t off, sz;
        if (strncmp((const char *)e, name, 24)) continue;
        memcpy(&off, e + 24, 4); memcpy(&sz, e + 28, 4);
        if (off > size || sz > size - off) return 0;
        *len = sz;
        return blob + off;
    }
    return 0;
}

static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static void synthetic(void)
{
    /* three stages of the same corridor (one level), rows top first:
     *   W W W W W W W
     *   W E . . . . W
     *   W W W W W W W */
    static uint8_t lv[3 * (3 + 21)], pal[8 + 13 * 8 + 12], mk[8 + 24 + 4];
    static const uint8_t rows[21] = {3, 3, 3, 3, 3, 3, 3,  3, 1, 31, 31, 31, 31, 3,  3, 3, 3, 3, 3, 3, 3};
    int s, t;
    for (s = 0; s < 3; ++s) {
        uint8_t *r = lv + s * 24;
        r[0] = 0; r[1] = 7; r[2] = 3;
        memcpy(r + 3, rows, 21);
    }
    memcpy(pal, "CPAL", 4); le32(pal + 4, 13);
    for (s = 0; s < 13; ++s) le32(pal + 8 + s * 8, 0xff0000ffu), le32(pal + 12 + s * 8, 0xff00ff00u);
    memcpy(mk, "CMSK", 4); le32(mk + 4, 1);
    for (s = 0; s < 5; ++s) le32(mk + 8 + s * 4, 1);
    le32(mk + 28, 1); mk[32] = 'X';
    CHECK(color_load(lv, sizeof lv, pal, sizeof pal, mk, sizeof mk), "synthetic data rejected");
    CHECK(color_level_count() == 1, "levels %d", color_level_count());
    CHECK(color_begin(0, 0, 100, 7), "begin");
    CHECK(color_paintable() == 5, "paintable %d", color_paintable());   /* the entry cell counts too */
    CHECK(color_paint_rgb() == 0xff0000, "paint rgb %06x", color_paint_rgb());
    CHECK(color_view(HUD_BOTTOM, 272) == 2.0, "color_view is not the 24 px cell: %.2f", color_view(HUD_BOTTOM, 272));
    CHECK(color_view_half() == (int32_t)((272 - HUD_BOTTOM) / 2.0 / 24 * TT + 0.5), "view half %d", (int)color_view_half());
    {
        /* a 3-row stage fits whole, centred in the viewport under the HUD */
        const tm_game *g = color_game();
        int cell = 24, yc = (HUD_BOTTOM + 272) / 2;
        int world_center = (g->h - 1) * TT / 2;
        int sy = 136 - (world_center - g->cam_y) * cell / TT;
        CHECK(sy == yc || sy == yc - 1, "centred stage maps to row %d, not %d", sy, yc);
    }
    /* x1 (12 px a cell) and Auto (this 7 x 3 stage fits at x2, so Auto stays on x2) */
    color_set_scale(COLOR_SCALE_X1);
    CHECK(color_get_scale() == COLOR_SCALE_X1, "x1 scale %d", color_get_scale());
    CHECK(color_view(HUD_BOTTOM, 272) == 1.0, "synthetic x1 view %.3f", color_view(HUD_BOTTOM, 272));
    CHECK(color_view_half() == (int32_t)((272 - HUD_BOTTOM) / 2.0 / 12 * TT + 0.5), "x1 view half %d", (int)color_view_half());
    color_set_scale(COLOR_SCALE_AUTO);
    CHECK(color_get_scale() == COLOR_SCALE_AUTO, "auto scale %d", color_get_scale());
    CHECK(color_view(HUD_BOTTOM, 272) == 2.0, "7x3 auto view %.3f, want x2", color_view(HUD_BOTTOM, 272));
    color_set_scale(COLOR_SCALE_X2);
    CHECK(color_view(HUD_BOTTOM, 272) == 2.0, "x2 view %.3f", color_view(HUD_BOTTOM, 272));
    CHECK(color_game()->pstate == ST_ARRIVE, "not arriving at the start");
    for (t = 0; t < 120; ++t) color_step(1 / 60.0, -1);
    CHECK(color_game()->pstate == ST_IDLE, "still arriving after 2 s: %d", color_game()->pstate);
    CHECK(!color_won(), "won without moving");
    color_step(1 / 60.0, 1);
    for (t = 0; t < 120 && !color_won(); ++t) color_step(1 / 60.0, -1);
    CHECK(color_won(), "not won after the run right: %d / %d painted", color_painted(), color_paintable());
    CHECK(!color_dead(), "dead");
    /* AddExitEffects: the player stops where the last cell was painted and stays there */
    {
        int32_t wx = color_game()->x, wy = color_game()->y;
        CHECK(!color_game()->dx && !color_game()->dy, "won: still moving");
        for (t = 0; t < 60; ++t) color_step(1 / 60.0, -1);
        CHECK(color_won() && color_game()->x == wx && color_game()->y == wy, "won: the player moved on");
    }
    {
        uint8_t bad[3] = {0, 7, 3};
        CHECK(!color_load(bad, sizeof bad, pal, sizeof pal, mk, sizeof mk), "truncated levels accepted");
    }
    {
        /* a 7 x 12 stage at the default x2 (24 px cell): taller than the 212 px viewport,
         * so the camera follows the player and clamps at the stage edges; x is centred */
        static uint8_t tall[3 * (3 + 7 * 12)];
        static uint8_t tpal[8 + 13 * 8 + 12], tmk[8 + 24 + 4];
        const tm_game *g;
        int s2, y, x;
        for (s2 = 0; s2 < 3; ++s2) {
            uint8_t *r = tall + s2 * (3 + 7 * 12);
            r[0] = 0; r[1] = 7; r[2] = 12;
            for (y = 0; y < 12; ++y)
                for (x = 0; x < 7; ++x)
                    r[3 + y * 7 + x] = (x == 0 || x == 6 || y == 0 || y == 11) ? 3 : 31;
            r[3 + 1 * 7 + 1] = 1;   /* the start stands on the bottom wall */
        }
        memcpy(tpal, pal, sizeof tpal);
        memcpy(tmk, mk, sizeof tmk);
        CHECK(color_load(tall, sizeof tall, tpal, sizeof tpal, tmk, sizeof tmk), "tall data rejected");
        CHECK(color_begin(0, 0, 0, 7), "tall begin");
        g = color_game();
        CHECK(color_get_scale() == 2, "default scale %d, want 2", color_get_scale());
        CHECK(color_view(HUD_BOTTOM, 272) == 2.0, "tall view %.3f, want 2.0", color_view(HUD_BOTTOM, 272));
        {
            int64_t min_y = -TT / 2 + (int64_t)(272 - 136) * TT / 24;
            int64_t max_y = (int64_t)(g->h - 1) * TT + TT / 2 - (int64_t)(136 - HUD_BOTTOM) * TT / 24;
            CHECK(g->w * 24 <= 480, "tall width does not fit");
            CHECK(g->cam_x == (int32_t)((g->w - 1) * (TT / 2)), "x camera not centred: %d", (int)g->cam_x);
            color_game()->y = 0; color_view(HUD_BOTTOM, 272);
            CHECK(g->cam_y == min_y, "x2 low clamp %d, want %d", (int)g->cam_y, (int)min_y);
            color_game()->y = 5 * TT; color_view(HUD_BOTTOM, 272);
            CHECK(g->cam_y == 5 * TT + (int64_t)30 * TT / 24, "x2 follow %d", (int)g->cam_y);
            color_game()->y = 11 * TT; color_view(HUD_BOTTOM, 272);
            CHECK(g->cam_y == max_y, "x2 high clamp %d, want %d", (int)g->cam_y, (int)max_y);
        }
        /* x1 fits the 7 x 12 stage whole; Auto falls back to x1 because x2 is taller than the viewport */
        color_set_scale(COLOR_SCALE_X1);
        CHECK(color_get_scale() == COLOR_SCALE_X1, "tall x1 scale %d", color_get_scale());
        CHECK(color_view(HUD_BOTTOM, 272) == 1.0, "tall x1 view %.3f", color_view(HUD_BOTTOM, 272));
        CHECK(color_view_half() == (int32_t)((272 - HUD_BOTTOM) / 2.0 / 12 * TT + 0.5), "tall x1 view half %d",
              (int)color_view_half());
        CHECK(g->cam_x == (int32_t)((g->w - 1) * (TT / 2)), "tall x1 x centred %d", (int)g->cam_x);
        CHECK(g->cam_y == (int32_t)((int64_t)(g->h - 1) * (TT / 2) + (int64_t)((HUD_BOTTOM + 272) / 2 - 136) * TT / 12),
              "tall x1 y centred %d", (int)g->cam_y);
        color_set_scale(COLOR_SCALE_AUTO);
        CHECK(color_get_scale() == COLOR_SCALE_AUTO, "tall auto scale %d", color_get_scale());
        CHECK(color_view(HUD_BOTTOM, 272) == 1.0, "tall auto view %.3f, want x1", color_view(HUD_BOTTOM, 272));
        CHECK(g->cam_x == (int32_t)((g->w - 1) * (TT / 2)), "tall auto x centred %d", (int)g->cam_x);
        /* x3 (36 px a cell) on a 20 x 12 stage: follows on both axes and clamps at the edges */
        {
            static uint8_t wd[3 * (3 + 20 * 12)], wp[8 + 13 * 8 + 12], wm[8 + 24 + 4];
            const tm_game *wgp;
            int s3, y3, x3;
            for (s3 = 0; s3 < 3; ++s3) {
                uint8_t *r = wd + s3 * (3 + 20 * 12);
                r[0] = 0; r[1] = 20; r[2] = 12;
                for (y3 = 0; y3 < 12; ++y3)
                    for (x3 = 0; x3 < 20; ++x3)
                        r[3 + y3 * 20 + x3] = (x3 == 0 || x3 == 19 || y3 == 0 || y3 == 11) ? 3 : 31;
                r[3 + 1 * 20 + 1] = 1;
            }
            memcpy(wp, pal, sizeof wp); memcpy(wm, mk, sizeof wm);
            CHECK(color_load(wd, sizeof wd, wp, sizeof wp, wm, sizeof wm), "wide data rejected");
            CHECK(color_begin(0, 0, 0, 7), "wide begin");
            wgp = color_game();
            color_set_scale(3);
            CHECK(color_get_scale() == 3, "scale %d", color_get_scale());
            CHECK(color_view(HUD_BOTTOM, 272) == 3.0, "wide fixed x3 %.3f", color_view(HUD_BOTTOM, 272));
            CHECK(color_view_half() == (int32_t)((272 - HUD_BOTTOM) / 2.0 / 36 * TT + 0.5), "x3 view half %d",
                  (int)color_view_half());
            {
                int64_t hw = (int64_t)240 * TT / 36, min_x = -TT / 2 + hw, max_x = (int64_t)19 * TT + TT / 2 - hw;
                int64_t min_y = -TT / 2 + (int64_t)136 * TT / 36;
                int64_t max_y = (int64_t)11 * TT + TT / 2 - (int64_t)76 * TT / 36;
                color_game()->x = 10 * TT; color_game()->y = 5 * TT;
                color_view(HUD_BOTTOM, 272);
                CHECK(wgp->cam_x == 10 * TT, "wide x follow %d", (int)wgp->cam_x);
                CHECK(wgp->cam_y == (int64_t)5 * TT + (int64_t)30 * TT / 36, "wide y follow %d", (int)wgp->cam_y);
                CHECK(136 - (int64_t)(wgp->y - wgp->cam_y) * 36 / TT >= (HUD_BOTTOM + 272) / 2 - 1,
                      "wide follower not centred in the viewport");
                color_game()->x = 0; color_game()->y = 0; color_view(HUD_BOTTOM, 272);
                CHECK(wgp->cam_x == min_x && wgp->cam_y == min_y, "wide low clamp %d,%d want %d,%d",
                      (int)wgp->cam_x, (int)wgp->cam_y, (int)min_x, (int)min_y);
                color_game()->x = 19 * TT; color_game()->y = 11 * TT; color_view(HUD_BOTTOM, 272);
                CHECK(wgp->cam_x == max_x && wgp->cam_y == max_y, "wide high clamp %d,%d want %d,%d",
                      (int)wgp->cam_x, (int)wgp->cam_y, (int)max_x, (int)max_y);
            }
        }
        /* x1 and Auto on the 20 x 12 stage: x1 fits it whole; Auto also falls back to x1 */
        {
            const tm_game *wg = color_game();
            color_set_scale(COLOR_SCALE_X1);
            CHECK(color_view(HUD_BOTTOM, 272) == 1.0, "wide x1 view %.3f", color_view(HUD_BOTTOM, 272));
            CHECK(wg->cam_x == (int32_t)((wg->w - 1) * (TT / 2)), "wide x1 x centred %d", (int)wg->cam_x);
            CHECK(wg->cam_y == (int32_t)((int64_t)(wg->h - 1) * (TT / 2) +
                                         (int64_t)((HUD_BOTTOM + 272) / 2 - 136) * TT / 12),
                  "wide x1 y centred %d", (int)wg->cam_y);
        }
        color_set_scale(COLOR_SCALE_AUTO);
        CHECK(color_view(HUD_BOTTOM, 272) == 1.0, "wide auto view %.3f, want x1", color_view(HUD_BOTTOM, 272));
        color_set_scale(COLOR_SCALE_X2);
        CHECK(color_get_scale() == COLOR_SCALE_X2, "scale reset");
        color_set_scale(4);
        CHECK(color_get_scale() == COLOR_SCALE_X2, "invalid scale must fall back to x2");
        color_set_scale(-1);
        CHECK(color_get_scale() == COLOR_SCALE_X2, "negative scale must fall back to x2");
        color_set_scale(COLOR_SCALE_AUTO);
        CHECK(color_get_scale() == COLOR_SCALE_AUTO, "auto scale %d", color_get_scale());
    }
}

static void real(const char *path)
{
    unsigned size, ls, ps, ms;
    uint8_t *blob = read_file(path, &size);
    const uint8_t *lv, *pal, *mk;
    const uint8_t *rec;
    int level, stage, t, stages = 0, wins = 0, bats = 0, moved = 0, auto_x2 = 0, auto_x1 = 0;
    if (!blob) { printf("skip: no %s (make color-data APK=<color xapk>)\n", path); return; }
    lv = entry(blob, size, "levels", &ls);
    pal = entry(blob, size, "palettes", &ps);
    mk = entry(blob, size, "masks", &ms);
    CHECK(lv && pal && mk, "entries missing");
    if (!lv || !pal || !mk) return;
    CHECK(color_load(lv, ls, pal, ps, mk, ms), "COLOR.DAT rejected");
    color_set_scale(2);
    srand(1);
    rec = lv;
    for (level = 0; level < color_level_count(); ++level)
        for (stage = 0; stage < 3; ++stage) {
            const tm_game *g;
            int i, coins = 0, dots = 0;
            CHECK(color_begin(level, stage, 0, (uint32_t)(level * 3 + stage + 1)), "%d.%d: begin", level + 1, stage + 1);
            g = color_game();
            {
                double ms = color_view(HUD_BOTTOM, 272);
                int cell = (int)(ms * 12 + 0.5);
                CHECK(ms == 2.0, "%d.%d: map size %.3f, want the default x2 (2)", level + 1, stage + 1, ms);
                CHECK(g->w * cell <= 480,
                      "%d.%d: %dx%d stage at %d px is wider than the screen", level + 1, stage + 1, g->w, g->h, cell);
                /* fixed x1 fits every stage whole; Auto picks x2 only when the
                 * stage fits the 480 x 212 viewport at x2, otherwise x1 */
                color_set_scale(COLOR_SCALE_X1);
                ms = color_view(HUD_BOTTOM, 272);
                CHECK(ms == 1.0, "%d.%d: x1 map size %.3f", level + 1, stage + 1, ms);
                CHECK(g->w * 12 <= 480 && g->h * 12 <= 212,
                      "%d.%d: %dx%d does not fit at x1", level + 1, stage + 1, g->w, g->h);
                color_set_scale(COLOR_SCALE_AUTO);
                ms = color_view(HUD_BOTTOM, 272);
                {
                    double want = g->w * 24 <= 480 && g->h * 24 <= 212 ? 2.0 : 1.0;
                    int cell2 = (int)(ms * 12 + 0.5);
                    CHECK(ms == want, "%d.%d: auto map size %.3f, want %.0f", level + 1, stage + 1, ms, want);
                    CHECK(g->w * cell2 <= 480 && g->h * cell2 <= 212,
                          "%d.%d: %dx%d does not fit whole at auto x%.0f", level + 1, stage + 1, g->w, g->h, ms);
                    if (ms == 2.0) ++auto_x2; else ++auto_x1;
                }
                color_set_scale(COLOR_SCALE_X2);
                color_view(HUD_BOTTOM, 272);
            }
            /* AddTiles / TileIsOkForEnter: the start stands on a wall; 21 stages (two with no Enter)
             * start off the authored Enter, on the first fit Coin */
            {
                int cx = tm_cell(g->x), cy = tm_cell(g->y);
                CHECK(cy > 0 && rec[3 + (cy - 1) * rec[1] + cx] == T_WALL, "%d.%d: start (%d,%d) not on a wall",
                      level + 1, stage + 1, cx, cy);
                moved += rec[3 + cy * rec[1] + cx] != T_ENTER;
            }
            for (i = 0; i < g->w * g->h; ++i) coins += g->tile[i] == T_COIN, dots += g->tile[i] == T_DOT;
            /* a monkey or snake trigger's cell holds a coin too (the TotM rules' stage_triggers) */
            for (i = 0; i < rec[1] * rec[2]; ++i) {
                uint8_t c = rec[3 + i];
                /* AddOthersTiles: a bat's cell turns to a Dot, floor to paint */
                if (c == T_BAT_R || c == T_BAT_L || c == T_BAT_U || c == T_BAT_D)
                    CHECK(g->tile[i] == T_DOT || g->tile[i] == T_COIN, "%d.%d: bat cell %d is tile %d",
                          level + 1, stage + 1, i, g->tile[i]);
                if (c == T_BAT_R || c == T_BAT_L || c == T_BAT_U || c == T_BAT_D) ++bats;
                coins -= (c >= T_MONKEYS && c <= T_MONKEYS + 2) || (c >= T_SNAKE_ENTER && c < T_SNAKE_ENTER + 72 && (c - T_SNAKE_ENTER) % 12 == 2);
            }
            rec += 3 + rec[1] * rec[2];
            CHECK(color_paintable() > 0, "%d.%d: nothing to paint", level + 1, stage + 1);
            {
                /* the first press works: every direction without a wall next to the start moves the mask */
                static const int d[4][2] = {{-1, 0}, {1, 0}, {0, 1}, {0, -1}};
                int k, cx = tm_cell(g->x), cy = tm_cell(g->y);
                for (k = 0; k < 4; ++k) {
                    if (tm_solid(g, cx + d[k][0], cy + d[k][1])) continue;
                    color_begin(level, stage, 0, (uint32_t)(level * 3 + stage + 1));
                    for (t = 0; t < 30; ++t) color_step(1 / 60.0, -1);   /* the arrival */
                    color_step(1 / 60.0, k);
                    for (t = 0; t < 10; ++t) color_step(1 / 60.0, -1);
                    CHECK(tm_cell(g->x) != cx || tm_cell(g->y) != cy || color_dead(),
                          "%d.%d: the first press %d does not move", level + 1, stage + 1, k);
                }
                color_begin(level, stage, 0, (uint32_t)(level * 3 + stage + 1));
            }
            CHECK((coins >= 3 && coins <= 5) || (coins < 3 && !dots), "%d.%d: %d coins", level + 1, stage + 1, coins);
            for (t = 0; t < 1200 && !color_won() && !color_dead(); ++t)
                color_step(1 / 60.0, t % 20 ? -1 : rand() % 4);
            ++stages; wins += color_won();
        }
    CHECK(bats > 0, "no bat cells in the levels");
    CHECK(auto_x2 > 0 && auto_x1 > 0, "auto picked x2 %d times, x1 %d times", auto_x2, auto_x1);
    printf("%d levels, %d stages loaded and played; %d won by random moves; %d bat cells; %d starts off the Enter; auto x2/x1: %d/%d\n",
           color_level_count(), stages, wins, bats, moved, auto_x2, auto_x1);
    CHECK(moved == 21, "starts off the authored Enter: %d, not 21", moved);
    free(blob);
}

int main(int argc, char **argv)
{
    synthetic();
    real(argc > 1 ? argv[1] : "build/color/COLOR.DAT");
    printf(fails ? "color-game-test: %d FAILED\n" : "color-game-test: ok\n", fails);
    return fails != 0;
}
