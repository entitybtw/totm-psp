/* Which tile values the Android stages leave in the NumPlay world after
 * tm_start, and whether arcade_view.c has art for them (list kept in sync by
 * hand with arcade_view.c cell()). Unknown = drawn as nothing on PSP. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common/pak.h"
#include "arcade/game.h"

static int drawn(int t)
{
    static const int known[] = {T_EMPTY, T_WALL, T_INNER, T_BONUS_WALL, T_BRICK, T_TIMER_WALL, T_CLOSE, T_SPIKES,
        T_TEETH_R, T_TEETH_L, T_MSPIKES, T_DOT, T_COIN, T_STAR, T_EXIT, T_ZONE_EXIT, T_ICE, T_ROTOR_CW, T_ROTOR_CCW,
        T_FISH, T_DOOR, T_ADDICT, T_FREEZE, T_MAGNET, T_BOOST, T_TRAMP_DR, T_TRAMP_DL, T_TRAMP_UR, T_TRAMP_UL,
        T_CANNON_L, T_CANNON_R, T_CANNON_U, T_CANNON_D, T_TRIGGER, T_ENTER, T_SWITCHER, T_SW_ON, T_SW_OFF,
        23, 35, 47, 59, 71, 83 /* LightBallTrigger1..6 (23 + 12 k): invisible */,
        /* not in 1.15.1's LevelTileType (stages 99, 190, 123): its LevelLoader.AddOthersTiles finds no prefab
         * and IsTileWall says no, so the original leaves plain empty floor (research/level-versions.md) */
        17, 163, 229};
    for (unsigned i = 0; i < sizeof known / sizeof *known; ++i) if (known[i] == t) return 1;
    return (t >= 49 && t <= 55) || (t >= 61 && t <= 67);
}

int main(int argc, char **argv)
{
    static tm_game G;
    Pak pak;
    static int count[256], first[256];
    if (argc < 2 || pak_open(&pak, argv[1]) != 0) return 1;
    for (int s = 0; s < (int)pak.hdr->n_levels; ++s) {
        Grid g = {0};
        if (grid_load(&pak, s, &g) != 0) break;
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_start(&G, s, 7);
        for (int y = -2; y < g.h + 2; ++y)
            for (int x = -2; x < g.w + 2; ++x) {
                int t = tm_tile(&G, x, y);
                if (!count[t]++) first[t] = s + 1;
            }
    }
    for (int t = 0; t < 256; ++t) if (count[t] && getenv("ALL")) printf("tile %d first %d count %d\n", t, first[t], count[t]);
    int bad = 0;
    for (int t = 0; t < 256; ++t)
        if (count[t] && !drawn(t)) { printf("tile %3d: %6d cells, first on stage %d - NOT DRAWN\n", t, count[t], first[t]); ++bad; }
    printf("%d tile values without art\n", bad);
    return 0;
}
