/* Every arcade section, plain and mirrored, is climbable: the arcade starts as usual, the first
 * ordinary section of zone 0 is the one under test (tm_section_hook), every later ordinary pick is
 * the first easy section, and NumPlay's arcade bot must get above the tested section's top before
 * the lava or the time limit gets it. Bonus-run, bonus-pipes and tutorial sections only appear in
 * their own modes and are not forced here.
 *   make test-sections            all of them, a summary and the failures
 *   build/sections-bot <bin> T I  one section (type T, index I), both ways, verbose */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arcade/inner.h"
#include "arcade/data.h"
static int32_t f_start = -1, f_end = -1;
/* the fallback search's goal: above the tested section */
#define BOT_PHASES 16                    /* waits of up to 5 s at one place (NumPlay: 6, 2 s) */
#define BOT_GOAL(g) (f_end >= 0 && (g)->y >= f_end * TT)
#include "arcade_bot.h"

enum { SEC_EASY = 1, SEC_BONUS_RUN = 11, SEC_TUTORIAL = 13, SEC_BONUS_PIPES = 14, SECONDS = 90 };

static tm_game B;
static int f_type, f_index;
static bool f_inv;

static bool pick(tm_game *g, int *type, int *index, bool *inverted)
{
    if (g->bonus_active || g->in_zone == 0 || g->in_zone >= g->zone_len) return false;
    if (g->zone == 0 && g->in_zone == 1) {
        *type = f_type, *index = f_index, *inverted = f_inv;
        if (g == &B) f_start = g->build_y;
    } else {
        *type = SEC_EASY, *index = 0, *inverted = false;
        if (g == &B && f_start >= 0 && f_end < 0) f_end = g->build_y;
    }
    return true;
}

/* 0: climbed past it, 1: died, 2: out of time. route: when the arcade bot (which waits at most two
 * thirds of a second in a row) has climbed onto the section, NumPlay's stage search takes over with the
 * section's top as its goal: some sections want a longer wait for a bat's turn (bats 20: 7.6 s) */
static int run(int type, int index, bool inv, uint32_t seed, bool route)
{
    static int moves[256];
    int t = 0;
    f_type = type, f_index = index, f_inv = inv, f_start = f_end = -1;
    tm_new_progress(&B.p);
    tm_start(&B, -1, seed);
    while (B.alive && t < 60 * SECONDS) {
        if (f_end >= 0 && B.y >= f_end * TT) return 0;
        if (tm_standing(&B)) {
            if (route && f_end >= 0 && B.y >= f_start * TT) {
                int n = bot_route(&B, 4000, moves, 256);   /* 4000 nodes: ~70 MB */
                if (n < 0) return 1;
                bot_play(&B, moves, n);
                return B.alive && B.y >= f_end * TT ? 0 : 1;
            }
            int m = bot_arcade_move(&B, 150);
            if (m == 4) {
                for (int i = 0; i < BOT_WAIT && B.alive; i++) tm_step(&B, -1, false), t++;
                continue;
            }
            tm_step(&B, m < 0 ? 2 : m, false), t++;
        } else tm_step(&B, -1, false), t++;
    }
    return B.alive ? 2 : 1;
}

int main(int argc, char **argv)
{
    static uint8_t blob[65536];
    FILE *f = fopen(argc > 1 ? argv[1] : "build/TombOfTheMask/sections.bin", "rb");
    size_t n;
    int bad = 0, tried = 0;
    if (!f) { fprintf(stderr, "sections.bin missing (python -m totm_builder extract --sections <tom.apk>)\n"); return 1; }
    n = fread(blob, 1, sizeof blob, f);
    fclose(f);
    assert(tm_load_sections(blob, (uint32_t)n));
    tm_section_hook = pick;

    for (int type = 0; type < 15; type++) {
        if (type == SEC_BONUS_RUN || type == SEC_BONUS_PIPES || type == SEC_TUTORIAL) continue;
        if (argc > 3 && type != atoi(argv[2])) continue;
        for (int i = 0; i < tm_section_count[type]; i++) {
            if (argc > 3 && i != atoi(argv[3])) continue;
            for (int inv = 0; inv < 2; inv++) {
                int r = run(type, i, inv, 7, false);
                if (r) r = run(type, i, inv, 7, true);
                tried++;
                if (r || argc > 3)
                    printf("type %2d index %3d %s: %s (y %d, section %d..%d)\n", type, i, inv ? "mirrored" : "plain   ",
                           r == 0 ? "ok" : r == 1 ? "died" : "out of time", (int)(B.y / TT), (int)f_start, (int)f_end);
                bad += r != 0;
            }
        }
    }
    printf("sections bot: %d of %d climbed\n", tried - bad, tried);
    return bad != 0;
}
