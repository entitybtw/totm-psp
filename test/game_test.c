#include "game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void)
{
    const unsigned char map[] = {
        3,3,3,3,3,3,
        3,1,31,4,2,3,
        3,3,3,3,3,3
    };
    TotmGame g;
    int i;
    assert(totm_game_init(&g, map, 6, 3));
    assert(g.dx == 0 && g.dy == -1);
    totm_game_tick(&g, 1, 0);
    assert(g.dx == 1 && g.dy == 0);
    totm_game_tick(&g, 0, 0);
    assert(fabsf(g.x - 1.4f) < 0.001f);
    for (i = 0; i < 30 && g.state == TOTM_PLAY; ++i)
        totm_game_tick(&g, 0, 0);
    assert(g.state == TOTM_WIN && g.dots == 1 && g.stars == 1);
    {
        const unsigned char corridor[] = {
            3,3,3,3,3,3,3,
            3,1,0,0,0,0,3,
            3,3,3,3,3,3,3
        };
        assert(totm_game_init(&g, corridor, 7, 3));
        totm_game_tick(&g, 1, 0);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.stopped && fabsf(g.x - 5.0f) < 0.001f);
        totm_game_tick(&g, -1, 0);
        assert(g.dx == -1);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.stopped && fabsf(g.x - 1.0f) < 0.001f);
    }
    {
        /* Arrow keys are read only while colliding (Engine / Tick). */
        const unsigned char corridor[] = {
            3,3,3,3,3,3,3,
            3,1,0,0,0,0,3,
            3,3,3,3,3,3,3
        };
        assert(totm_game_init(&g, corridor, 7, 3));
        totm_game_tick(&g, 1, 0);
        totm_game_tick(&g, 0, 0);
        totm_game_tick(&g, -1, 0);
        assert(g.dx == 1 && fabsf(g.x - 1.8f) < 0.001f);
    }
    {
        /* reference ice: passable while intact, cracks under the player and
         * becomes a player wall (setting 3) once the player has left it. */
        const unsigned char iced[] = {
            3,3,3,3,3,3,3,
            3,1,0,7,0,0,3,
            3,3,3,3,3,3,3
        };
        assert(totm_game_init(&g, iced, 7, 3));
        assert(g.ice_setting == 3 && g.ice_state[7 + 3] == 0);
        totm_game_tick(&g, 1, 0);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.state == TOTM_PLAY && g.stopped && fabsf(g.x - 5.0f) < 0.001f);
        assert(g.ice_state[7 + 3] == 3 && g.ice_breaks == 1);
        totm_game_tick(&g, -1, 0);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.stopped && fabsf(g.x - 4.0f) < 0.001f);

        /* Setting 2 leaves the cracked block passable. */
        assert(totm_game_init(&g, iced, 7, 3));
        g.ice_setting = 2;
        totm_game_tick(&g, 1, 0);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.ice_state[7 + 3] == 2);
        totm_game_tick(&g, -1, 0);
        for (i = 0; i < 30; ++i) totm_game_tick(&g, 0, 0);
        assert(g.stopped && fabsf(g.x - 1.0f) < 0.001f && g.ice_breaks == 1);
    }
    assert(!totm_game_init(&g, map, 0, 3));
    puts("reference native core tests passed");
    return 0;
}
