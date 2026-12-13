/* Wall switches (WallSwitcherController.SwitchState / WallSwitchController):
 * the switcher is a trigger (layer 11, like coins and the exit), so a dash
 * goes through it; entering its cell on the first Android stage that has one
 * swaps every Wall_Switch_On / _Off cell, flips the switchers and plays the
 * switch sound once; the 20 fps sprite indices then run to their ends. */
#include <stdio.h>
#include "common/pak.h"
#include "arcade/game.h"
#include "arcade/inner.h"

static int sounds;
static void on_sound(const tm_game *g, int snd, int32_t x, int32_t y)
{
    (void)g, (void)x, (void)y;
    if (snd == TS_SWITCH) ++sounds;
}

static int count(const tm_game *g, uint8_t t)
{
    int n = 0;
    for (int y = 0; y < g->h; ++y)
        for (int x = 0; x < g->w; ++x) n += tm_tile(g, x, y) == t;
    return n;
}

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

int main(int argc, char **argv)
{
    static tm_game G;
    Pak pak;
    if (argc < 2 || pak_open(&pak, argv[1]) != 0) return 1;
    tm_sound_hook = on_sound;
    for (int s = 0; s < (int)pak.hdr->n_levels; ++s) {
        Grid g = {0};
        if (grid_load(&pak, s, &g) != 0) break;
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_start(&G, s, 7);
        if (!count(&G, T_SWITCHER)) continue;
        /* an empty cell left of a switcher */
        for (int y = 0; y < G.h; ++y)
            for (int x = 1; x < G.w; ++x) {
                if (tm_tile(&G, x, y) != T_SWITCHER || tm_tile(&G, x - 1, y) != T_EMPTY) continue;
                int on = count(&G, T_SW_ON), off = count(&G, T_SW_OFF);
                CHECK(G.sw_on == 1 && G.sw_frame == 0 && G.sw_frame_on == 0 && G.sw_frame_off == 6);
                CHECK(!tm_solid(&G, x, y));
                G.x = x * TT, G.y = y * TT, G.dx = 1, G.dy = 0;
                tm_player_triggers(&G);
                tm_player_triggers(&G);                 /* still inside: no second switch */
                CHECK(sounds == 1 && G.sw_on == 0);
                CHECK(count(&G, T_SW_ON) == off && count(&G, T_SW_OFF) == on);
                CHECK(G.sw_frame_on == 5 && G.sw_frame_off == 0);
                for (int i = 0; i < 2; ++i) tm_switches_step(&G);
                CHECK(G.sw_frame == 0 && G.sw_frame_on == 5);   /* the first frame after 1/20 s */
                tm_switches_step(&G);
                CHECK(G.sw_frame == 1 && G.sw_frame_on == 4 && G.sw_frame_off == 1);
                for (int i = 0; i < 60; ++i) tm_switches_step(&G);
                CHECK(G.sw_frame == 3 && G.sw_frame_on == 0 && G.sw_frame_off == 6);
                /* and back */
                G.x = (x - 1) * TT;
                tm_player_triggers(&G);                 /* out of it */
                G.x = x * TT;
                tm_player_triggers(&G);                 /* and in again */
                CHECK(sounds == 2 && G.sw_on == 1 && count(&G, T_SW_ON) == on);
                CHECK(G.sw_frame_on == 5 && G.sw_frame_off == 0);
                for (int i = 0; i < 60; ++i) tm_switches_step(&G);
                CHECK(G.sw_frame == 0 && G.sw_frame_on == 0 && G.sw_frame_off == 6);
                printf("wall switch tests passed (stage %d, cell %d,%d, %d on / %d off)\n", s + 1, x, y, on, off);
                return 0;
            }
    }
    printf("FAIL no stage with a reachable switcher\n");
    return 1;
}
