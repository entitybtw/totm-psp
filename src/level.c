/* Android level grids loaded into the reference's map lists, the way
 * the reference's Editor builds them (Map | Add, Map | Add | Advanced, Import |
 * Base/Additional, WallTrapPics | Full Update, TrapZones | Update, ResetMap,
 * SetupPlayer). Coordinates are relative to the entrance (the player starts
 * at 0,0), y up.
 *
 * Android tile -> reference item (see next.md for what is approximate):
 *   3 5 200 114 wall; 8 pics (spikes); 98 trap; 2 exit; 31 dot; 19 coin;
 *   4 star; 7 ice (setting 3, the reference editor default); 49..55/61..67
 *   teleporter, ID by pair (t-49 / t-61, NumPlay's pairing); 69 68 56 57
 *   trampoline types 1 2 3 4 (checked against NumPlay's tramplin rules);
 *   73 74 85 97 cannon L R U D; 76 77 88 89 bat (axis from the tile);
 *   78 79 90 91 moving block (joined group, up to 5); 102 fish; 13 monkey.
 *   Approximations: rotors 109/110 and timer walls 121 -> wall, teeth
 *   113/115 -> pics. Not mapped: 12 close bricks, 23/24 light balls,
 *   80 snakes, arcade-only tiles (6, 43, 145..148). */
#include "level.h"
#include "engine.h"
#include <stdio.h>
#include <string.h>

static SV S(const char *s) { return sv_s(s); }
static SV N(double n) { return sv_n(n); }

static SV key(int x, int y, const char *tool)
{
    SV k;
    snprintf(k.s, sizeof k.s, "%d:%d:%s", x, y, tool);
    return k;
}

/* Map | Add's common part (append key, index, type, x, y) */
static void base(SList *m, SList *mi, int x, int y, const char *tool)
{
    SV k = key(x, y, tool);
    sl_append(m, k);
    sl_append(mi, k);
    sl_append(mi, N(sl_len(m)));
    sl_append(m, S(tool));
    sl_append(m, N(x));
    sl_append(m, N(y));
}

static void add_fixed(int x, int y, const char *tool)
{
    base(&E.map_fixed, &E.mapi_fixed, x, y, tool);
    if (!strcmp(tool, "wall") || !strcmp(tool, "trap") || !strcmp(tool, "pics"))
        sl_append(&E.map_fixed, S("[sprite]"));
}

static void add_coll(int x, int y, const char *tool)
{
    base(&E.map_coll, &E.mapi_coll, x, y, tool);
    sl_append(&E.map_coll, S("0"));
}

static void add_special(int x, int y, const char *tool, const char *const *fields, int n)
{
    int i;
    base(&E.map_special, &E.mapi_special, x, y, tool);
    for (i = 0; i < n; ++i) sl_append(&E.map_special, S(fields[i]));
}

/* ---- WallTrapPics | CheckAround | Advanced: the 8-letter look code */
static int solid_look(int x, int y)
{
    static const char *const t[4] = {"wall", "pics", "limit", "trap"};
    int i;
    for (i = 0; i < 4; ++i) if (sl_has(&E.mapi_fixed, key(x, y, t[i]))) return 1;
    return 0;
}

static void look_code(int x, int y, char out[16])
{
    int u = solid_look(x, y + 1), d = solid_look(x, y - 1), l = solid_look(x - 1, y);
    int r = solid_look(x + 1, y), ul = solid_look(x - 1, y + 1), ur = solid_look(x + 1, y + 1);
    int dr = solid_look(x + 1, y - 1), dl = solid_look(x - 1, y - 1);
    int sum = u + d + l + r;
    snprintf(out, 16, "%d%d%d%d", u, r, d, l);
    if ((u - 1) + (d - 1) == -2 || (l - 1) + (r - 1) == -2) return;   /* open on an axis */
    if (sum == 2) {
        /* Check+: coté = l u r d l; the first joined pair picks a diagonal of ul ur dr dl */
        int c[5] = {l, u, r, d, l}, diag[4] = {ul, ur, dr, dl}, k = 0, i;
        for (i = 0; i < 4; ++i) if (c[i] && c[i + 1]) k += i + 1;
        if (k >= 1 && k <= 4) { char s[2] = {(char)('0' + diag[k - 1]), 0}; strcat(out, s); }
    } else if (sum == 3) {
        /* Check++: coté = !u !r !d !l (one is open); diag = dr dl ul ur dr */
        int c[4] = {1 - u, 1 - r, 1 - d, 1 - l}, diag[5] = {dr, dl, ul, ur, dr};
        int k = c[0] + 2 * c[1] + 3 * c[2] + 4 * c[3];
        char s[3] = {0, 0, 0};
        if (k >= 1 && k <= 4) { s[0] = (char)('0' + diag[k - 1]); s[1] = (char)('0' + diag[k]); }
        strcat(out, s);
    } else {
        char s[5] = {(char)('0' + ul), (char)('0' + ur), (char)('0' + dr), (char)('0' + dl), 0};
        strcat(out, s);
    }
}

static void walltrappics_update(void)
{
    int i;
    for (i = 1; i < sl_len(&E.mapi_fixed); i += 2) {
        double pos = sl_numat(&E.mapi_fixed, i + 1);
        SV type = sl_item(&E.map_fixed, pos + 1);
        if (sv_contains("walltrappics", type.s)) {
            char code[16];
            look_code((int)sl_numat(&E.map_fixed, pos + 2), (int)sl_numat(&E.map_fixed, pos + 3), code);
            sl_replace(&E.map_fixed, pos + 4, S(code));
        }
    }
}

/* ---- TrapZones | Update (add): a trap zone on each side of every trap,
 * unless the cell holds an exit, teleporter, fish, cannon, limit, pics, trap
 * or wall (Map | Add's trap zone rule). */
static int blocked_for_zone(int x, int y)
{
    static const char *const s[] = {"exit", "teleporter", "fish", "cannon"};
    static const char *const f[] = {"limit", "pics", "trap", "wall"};
    unsigned i;
    for (i = 0; i < 4; ++i) if (sl_has(&E.mapi_special, key(x, y, s[i]))) return 1;
    for (i = 0; i < 4; ++i) if (sl_has(&E.mapi_fixed, key(x, y, f[i]))) return 1;
    return 0;
}

static void trapzones_add(void)
{
    static const char *const z[2] = {"0", "0"};
    int i, n = sl_len(&E.mapi_fixed);
    for (i = 1; i < n; i += 2) {
        const char *k = sl_str(&E.mapi_fixed, i);
        if (sv_contains(k, ":trap") && !sv_contains(k, ":trap zone")) {
            double pos = sl_numat(&E.mapi_fixed, i + 1);
            int x = (int)sl_numat(&E.map_fixed, pos + 2), y = (int)sl_numat(&E.map_fixed, pos + 3);
            static const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            int j;
            for (j = 0; j < 4; ++j)
                if (!blocked_for_zone(x + d[j][0], y + d[j][1]))
                    add_special(x + d[j][0], y + d[j][1], "trap zone", z, 2);
        }
    }
}

/* ---- the converter */
static int tile(const uint8_t *c, int w, int h, int x, int y)
{
    return (x < 0 || y < 0 || x >= w || y >= h) ? 3 : c[y * w + x];
}

int level_load_android(const uint8_t *cells, int w, int h, int android_flag, int level_index,
                       LevelStyle *style)
{
    int x, y, ex = -1, ey = -1;
    static uint8_t used[64 * 160];
    if (w <= 0 || h <= 0 || w * h > (int)sizeof used) return 0;
    for (y = 0; y < h; ++y) for (x = 0; x < w; ++x) if (cells[y * w + x] == 1) { ex = x; ey = y; }
    if (ex < 0) return 0;
    engine_init_lists();
    sl_clear(&E.map_fixed); sl_clear(&E.mapi_fixed);
    sl_clear(&E.map_special); sl_clear(&E.mapi_special);
    sl_clear(&E.map_coll); sl_clear(&E.mapi_coll);
    memset(used, 0, sizeof used);
    for (y = 0; y < h; ++y) {
        for (x = 0; x < w; ++x) {
            int t = cells[y * w + x], sx = x - ex, sy = y - ey;
            char a[16], b[16], c2[16];
            switch (t) {
            case 3: case 5: case 200: case 114: case 109: case 110: case 121:
                add_fixed(sx, sy, "wall"); break;
            case 8: case 113: case 115: add_fixed(sx, sy, "pics"); break;
            case 98: add_fixed(sx, sy, "trap"); break;
            case 31: add_coll(sx, sy, "dot"); break;
            case 19: add_coll(sx, sy, "coin"); break;
            case 4: add_coll(sx, sy, "star"); break;
            case 2: add_special(sx, sy, "exit", 0, 0); break;
            case 7: { static const char *const f[2] = {"3", "0"}; add_special(sx, sy, "ice", f, 2); break; }
            case 69: case 68: case 56: case 57: {
                const char *f[3] = {t == 69 ? "1" : t == 68 ? "2" : t == 56 ? "3" : "4", "0", "0"};
                add_special(sx, sy, "trampoline", f, 3);
                break;
            }
            case 73: case 74: case 85: case 97: {
                const char *f[4] = {t == 74 ? "1" : t == 73 ? "-1" : "0", t == 85 ? "1" : t == 97 ? "-1" : "0", "0", "0"};
                add_special(sx, sy, "cannon", f, 4);
                break;
            }
            case 76: case 77: case 88: case 89: {
                const char *f[6];
                int hz = t == 76 || t == 77;
                snprintf(a, sizeof a, "%d", sx); snprintf(b, sizeof b, "%d", sy);
                f[0] = a; f[1] = b; f[2] = hz ? "1" : "0"; f[3] = hz ? "0" : "1"; f[4] = "0"; f[5] = "0";
                add_special(sx, sy, "bat", f, 6);
                break;
            }
            case 78: case 79: case 90: case 91: {
                /* a joined run of the same platform tile becomes one block group */
                int hz = t == 78 || t == 79, n = 0, run_h = 0, run_v = 0, k, same;
                const char *f[8];
                if (used[y * w + x]) break;
                while (tile(cells, w, h, x + run_h, y) == t && run_h < 5) ++run_h;
                while (tile(cells, w, h, x, y + run_v) == t && run_v < 5) ++run_v;
                same = hz ? (run_h >= run_v) : (run_v >= run_h);
                n = run_h >= run_v ? run_h : run_v;
                for (k = 0; k < n; ++k) used[(run_h >= run_v ? y : y + k) * w + (run_h >= run_v ? x + k : x)] = 1;
                snprintf(a, sizeof a, "%d", sx); snprintf(b, sizeof b, "%d", sy);
                snprintf(c2, sizeof c2, "%d", n);
                f[0] = a; f[1] = b;
                f[2] = (t == 78) ? "1" : (t == 79) ? "-1" : "0";
                f[3] = (t == 90) ? "1" : (t == 91) ? "-1" : "0";
                f[4] = same ? "1" : "0"; f[5] = c2; f[6] = "0"; f[7] = "0";
                add_special(sx, sy, "moving block", f, 8);
                break;
            }
            case 102: { static const char *const f[2] = {"0", "0"}; add_special(sx, sy, "fish", f, 2); break; }
            case 13: {
                const char *f[5];
                snprintf(a, sizeof a, "%d", sx); snprintf(b, sizeof b, "%d", sy);
                f[0] = a; f[1] = b; f[2] = "0"; f[3] = "0"; f[4] = "0";
                add_special(sx, sy, "monkey", f, 5);
                break;
            }
            default:
                if ((t >= 49 && t <= 55) || (t >= 61 && t <= 67)) {
                    const char *f[2];
                    snprintf(a, sizeof a, "#%d", 100 + (t >= 61 ? t - 61 : t - 49));
                    f[0] = a; f[1] = "1";
                    add_special(sx, sy, "teleporter", f, 2);
                }
                break;
            }
        }
    }
    walltrappics_update();
    if (style) {
        style->wall_style = (level_index / 10) % 7;
        style->wall_color = (double)((level_index / 5) % 13) * (200.0 / 13.0);
        style->wall_brightness = 0;
        /* Android: hundredths of an original unit a second; 1 unit = 1/0.12 tiles */
        style->lava = android_flag > 0 ? android_flag / 100.0 / 0.12 : 0;
    }
    return 1;
}

/* ResetMap (Coins? = game) and SetupPlayer */
void level_reset_for_game(double coin_chance)
{
    int i;
    /* collectables: state 0, dots and coins re-rolled (Reset | Advanced) */
    for (i = 1; i < sl_len(&E.mapi_coll); i += 2) {
        double pos = sl_numat(&E.mapi_coll, i + 1);
        SV t = sl_item(&E.map_coll, pos + 1);
        sl_replace(&E.map_coll, pos + 4, S("0"));
        if (sv_contains("dotcoin", t.s)) {
            SV k;
            int coin = engine_random_unit() < coin_chance;
            sl_replace(&E.map_coll, pos + 1, S(coin ? "coin" : "dot"));
            snprintf(k.s, sizeof k.s, "%s:%s:%s", sl_str(&E.map_coll, pos + 2),
                     sl_str(&E.map_coll, pos + 3), coin ? "coin" : "dot");
            sl_replace(&E.map_coll, pos, k);
            sl_replace(&E.mapi_coll, i, k);
        }
    }
    sl_clear(&E.history);
    sl_clear(&E.map_effects);
    sl_clear(&E.mapi_effects);
    trapzones_add();
    E.Px = 0; E.Py = 0; E.Xforce = 0; E.Yforce = -1;
    E.previous_Px = 0; E.previous_Py = 0;
    E.trailX = 0; E.trailY = 0; E.trailSTEP = 1;
    E.MapX = 0; E.MapY = 0;
    E.CollectedStars = 0;
    E.CurrentGameTimeSpent = 0;
    E.GameTIMER = 0;
    E.GameStatus = 0;
    E.TickNb = 0;
    E.temp_collision = S("false");
    E.previous_temp_collision = S("wall");
}

int level_count_collectables(const char *type)
{
    int i, n = 0;
    for (i = 1; i < sl_len(&E.mapi_coll); i += 2) {
        double pos = sl_numat(&E.mapi_coll, i + 1);
        if (sv_contains(type, sl_str(&E.map_coll, pos + 1))) ++n;
    }
    return n;
}
