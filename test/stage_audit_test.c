/* Every Android stage through tm_start, checked against its raw cells: does each entity the original's LevelLoader
 * makes from the cells exist in the port (nothing dropped by a fixed-size array, a pairing rule or a flood cap)?
 *
 *   bats          76 77 88 89     -> one A_BAT each
 *   monkeys       13..15          -> one A_MTRIGGER each
 *   snakes        80+12k (+1, +2) -> one A_STRIGGER per complete, aligned trio
 *   light balls   24+12k / 23+12k -> one ball per complete pair
 *   platforms     78 79 90 91     -> every cell a brick of some platform
 *   rotors        109 110         -> one rotor each, its orthogonal flood of parts not cut short
 *   portals       49..55 / 61..67 -> exactly two cells per id
 *   static things (cannons, fish, tramplins, spikes, ice, close bricks, timer walls, switches, stars, exit)
 *                                 -> the same count in the world (rotor parts taken out)
 * Prints one line per finding; exit 1 when any. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common/pak.h"
#include "arcade/game.h"
#include "arcade/inner.h"

static int findings;
#define FIND(...) (printf(__VA_ARGS__), putchar('\n'), ++findings)

static int is_part(uint8_t t) { return tm_is_rotor_part(t); }

/* the original's orthogonal flood from a rotor, uncapped (cells joined to it that turn with it) */
static int flood(const Grid *g, int x0, int y0, uint8_t *mark)
{
    static int qx[64 * 128], qy[64 * 128];
    int head = 0, tail = 0, n = 0;
    memset(mark, 0, (size_t)(g->w * g->h));
    mark[y0 * g->w + x0] = 1;
    qx[tail] = x0, qy[tail++] = y0;
    while (head < tail) {
        int cx = qx[head], cy = qy[head++];
        static const int d[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        for (int k = 0; k < 4; k++) {
            int nx = cx + d[k][0], ny = cy + d[k][1];
            if (nx < 0 || ny < 0 || nx >= g->w || ny >= g->h || mark[ny * g->w + nx]) continue;
            if (!is_part(g->cells[ny * g->w + nx])) continue;
            mark[ny * g->w + nx] = 1;
            n++;
            qx[tail] = nx, qy[tail++] = ny;
        }
    }
    return n;
}

int main(int argc, char **argv)
{
    static tm_game G;
    static uint8_t mark[64 * 128], in_rotor[64 * 128];
    Pak pak;
    if (argc < 2 || pak_open(&pak, argv[1]) != 0) return 2;
    int max_parts = 0, max_parts_stage = 0;
    for (int s = 0; s < (int)pak.hdr->n_levels; ++s) {
        Grid g = {0};
        if (grid_load(&pak, s, &g) != 0) break;
        int n = g.w * g.h, raw[256] = {0}, st = s + 1;
        for (int i = 0; i < n; ++i) raw[g.cells[i]]++;
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_start(&G, s, 7);

        /* actors */
        int bats = 0, mtrig = 0, strig = 0;
        for (int i = 0; i < TM_ACTORS; ++i) {
            bats += G.a[i].type == A_BAT;
            mtrig += G.a[i].type == A_MTRIGGER;
            strig += G.a[i].type == A_STRIGGER;
        }
        int want_bats = raw[76] + raw[77] + raw[88] + raw[89];
        if (bats != want_bats) FIND("stage %d: bats %d of %d", st, bats, want_bats);
        int want_m = raw[13] + raw[14] + raw[15];
        if (mtrig != want_m) FIND("stage %d: monkey triggers %d of %d", st, mtrig, want_m);

        /* snakes: complete and aligned trios */
        int want_s = 0;
        for (int k = 0; k < 6; ++k) {
            int e = 80 + 12 * k, c[3] = {raw[e], raw[e + 1], raw[e + 2]};
            if (!c[0] && !c[1] && !c[2]) continue;
            if (c[0] != 1 || c[1] != 1 || c[2] != 1) { FIND("stage %d: snake %d cells enter/exit/trigger %d/%d/%d", st, k + 1, c[0], c[1], c[2]); continue; }
            int ex = 0, ey = 0, xx = 0, xy = 0;
            for (int i = 0; i < n; ++i) {
                if (g.cells[i] == e) ex = i % g.w, ey = i / g.w;
                if (g.cells[i] == e + 1) xx = i % g.w, xy = i / g.w;
            }
            if (ex != xx && ey != xy) FIND("stage %d: snake %d enter (%d,%d) and exit (%d,%d) not in line", st, k + 1, ex, ey, xx, xy);
            int len = ex != xx ? abs(xx - ex) - 1 : abs(xy - ey) - 1;
            if (len > TM_SNAKE_LEN) FIND("stage %d: snake %d line %d cells > TM_SNAKE_LEN %d", st, k + 1, len, TM_SNAKE_LEN);
            want_s++;
        }
        if (strig != want_s) FIND("stage %d: snake triggers %d of %d", st, strig, want_s);

        /* light balls */
        int balls = 0, want_b = 0;
        for (int i = 0; i < TM_BALLS; ++i) balls += G.ball[i].active;
        for (int k = 0; k < 6; ++k) {
            int b = raw[24 + 12 * k], t = raw[23 + 12 * k];
            if (b != t || b > 1) FIND("stage %d: light ball %d: %d balls, %d triggers", st, k + 1, b, t);
            want_b += b && t;
        }
        if (balls != want_b) FIND("stage %d: light balls %d of %d", st, balls, want_b);

        /* rotors and their parts */
        int rotors = 0, want_r = raw[109] + raw[110];
        for (int i = 0; i < TM_ROTORS; ++i) rotors += G.rotor[i].active;
        if (rotors != want_r) FIND("stage %d: rotors %d of %d", st, rotors, want_r);
        memset(in_rotor, 0, sizeof in_rotor);
        for (int i = 0; i < n; ++i) {
            if (g.cells[i] != 109 && g.cells[i] != 110) continue;
            int p = flood(&g, i % g.w, i / g.w, mark);
            for (int j = 0; j < n; ++j) in_rotor[j] |= mark[j] && j != i;
            if (p > max_parts) max_parts = p, max_parts_stage = st;
            int got = -1;
            for (int r = 0; r < TM_ROTORS; ++r)
                if (G.rotor[r].active && G.rotor[r].x == i % g.w && G.rotor[r].y == i / g.w) got = G.rotor[r].count;
            if (got >= 0 && got != p) FIND("stage %d: rotor at (%d,%d) holds %d of %d parts", st, i % g.w, i / g.w, got, p);
            for (int j = 0; j < n; ++j)
                if (mark[j] && j != i && (g.cells[j] == 109 || g.cells[j] == 110))
                    FIND("stage %d: rotor at (%d,%d) joined to another rotor", st, i % g.w, i / g.w);
        }

        /* platforms: every platform cell a brick */
        int bricks = 0, want_p = raw[78] + raw[79] + raw[90] + raw[91];
        for (int i = 0; i < TM_PLATFORMS; ++i) if (G.plat[i].active) bricks += G.plat[i].count;
        if (bricks != want_p) FIND("stage %d: platform bricks %d of %d", st, bricks, want_p);

        /* portals: pairs */
        /* a pair is one number across both kinds (PortalH n = 49 + n, PortalV n = 61 + n; player.c partner) */
        for (int k = 0; k < 7; ++k) {
            int c = raw[49 + k] + raw[61 + k];
            if (c && c != 2) FIND("stage %d: portal pair %d has %d cells", st, k + 1, c);
        }

        /* static things: same count in the world, rotor parts aside */
        static const int stat[] = {2, 4, 7, 8, 12, 25, 26, 27, 56, 57, 68, 69, 73, 74, 85, 97, 98, 102, 121,
                                   49, 50, 51, 52, 53, 54, 55, 61, 62, 63, 64, 65, 66, 67};
        for (unsigned k = 0; k < sizeof stat / sizeof *stat; ++k) {
            int t = stat[k], want = 0, got = 0;
            for (int i = 0; i < n; ++i) want += g.cells[i] == t && !in_rotor[i];
            for (int i = 0; i < n; ++i) got += G.tile[i] == t;
            /* rotor parts sit in the world grid too until the rotor turns: count them back */
            int parts = 0;
            for (int i = 0; i < n; ++i) parts += g.cells[i] == t && in_rotor[i];
            if (got != want && got != want + parts) FIND("stage %d: tile %d: %d in world, %d in cells (+%d rotor parts)", st, t, got, want, parts);
        }
        /* things the original does not make from cells but this port would keep as something */
        for (int i = 0; i < n; ++i) {
            int t = G.tile[i];
            if (t == 6 || t == 43 || t == 113 || t == 114 || t == 115 || (t >= 145 && t <= 148))
                FIND("stage %d: arcade-only tile %d at (%d,%d)", st, t, i % g.w, i / g.w);
        }
        grid_free(&g);
    }
    printf("largest rotor flood: %d parts (stage %d), TM_ROTOR_PARTS %d\n", max_parts, max_parts_stage, TM_ROTOR_PARTS);
    printf("%d findings\n", findings);
    return findings ? 1 : 0;
}
