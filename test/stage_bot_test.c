/* The NumPlay stage rules on the Android stages: NumPlay's own route-search
 * bot (test/arcade_bot.h) must clear every stage it clears in NumPlay's own
 * test (all of 0..199 except its known misses), and every Android stage loads
 * and survives 20 s without a crash. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/pak.h"
#include "arcade/inner.h"
#include "arcade_bot.h"

static tm_game B;
static const int16_t bot_misses[] = {41, 50, 87, 88, 93, 99, 106, 126, 137, 140, 142, 143, 144, 147, 167, 168, 181, 188};

int main(int argc, char **argv)
{
    Pak pak;
    int s, cleared = 0, unexpected = 0, n;
    if (pak_open(&pak, argc > 1 ? argv[1] : "build/TombOfTheMask/game.pak") != 0) return 1;
    n = (int)pak.hdr->n_levels;
    for (s = 0; s < n; ++s) {
        Grid g = {0};
        int known = 0;
        size_t k;
        if (grid_load(&pak, s, &g) != 0) { printf("stage %d: no grid\n", s); return 1; }
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_new_progress(&B.p);
        if (s < 200) {
            int won = bot_play_stage(&B, s, 1000 + (uint32_t)s, 20000);
            for (k = 0; k < sizeof bot_misses / sizeof *bot_misses; ++k) known |= bot_misses[k] == s;
            if (won) ++cleared;
            else if (!known) { ++unexpected; printf("stage %d not cleared (NumPlay clears it)\n", s + 1); }
        } else {
            int t;
            tm_start(&B, s, 7);
            for (t = 0; t < 60 * 20 && B.alive && !B.ev_won; ++t) tm_step(&B, (t / 30) % 4, false);
        }
        grid_free(&g);
    }
    printf("NumPlay stage rules on Android stages: bot cleared %d of 200 (NumPlay: 182), %d unexpected misses; %d stages ran\n",
           cleared, unexpected, n);
    return unexpected ? 1 : 0;
}
