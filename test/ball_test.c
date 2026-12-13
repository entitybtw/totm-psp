/* Light balls (LightBallController): OnFixedUpdate raycasts with the mask the .ctor sets, 0x200, the Wall
 * layer (9) only. So a ball goes through a closed timer wall (TimerWall, layer 12) and is stopped by a wall,
 * which it leaves as it is (StoppedByTransform: stopAudio, RemoveWithEffect). The first stage with a ball. */
#include <stdio.h>
#include "common/pak.h"
#include "arcade/game.h"
#include "arcade/inner.h"

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

/* the ball at (bx, y) runs left to (bx - 5, y) past a block at (bx - 3, y); 1 if it gets there */
static int run(tm_game *g, tm_ball *b, int bx, int y)
{
    tm_wake_ball(g, b->trig_x, b->trig_y);
    b->path[0].x = (bx - 5) * TT, b->path[0].y = y * TT, b->n = 1;
    for (int i = 0; i < 600 && b->active && b->next < b->n; ++i) tm_things_step(g);
    return b->active && b->x == (bx - 5) * TT;
}

int main(int argc, char **argv)
{
    static tm_game G;
    Pak pak;
    if (argc < 2 || pak_open(&pak, argv[1]) != 0) return 1;
    for (int s = 0; s < (int)pak.hdr->n_levels; ++s) {
        Grid g = {0};
        if (grid_load(&pak, s, &g) != 0) break;
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_start(&G, s, 7);
        tm_ball *b = &G.ball[0];
        if (!b->active) continue;
        int bx = tm_cell(b->home_x), y = tm_cell(b->home_y);
        int open = 1;
        for (int x = bx - 5; x < bx; ++x) open &= x >= 0 && tm_tile(&G, x, y) == T_EMPTY;
        if (!open) continue;
        G.x = G.y = -100 * TT;                       /* the player out of the way */
        tm_set(&G, bx - 3, y, T_TIMER_WALL);
        tm_activate_timer_wall(&G, bx - 3, y);
        CHECK(tm_solid(&G, bx - 3, y) && !tm_solid_tile(T_TIMER_WALL));
        CHECK(run(&G, b, bx, y));                    /* through the closed timer wall */
        tm_ball_reset(&G, b);
        tm_set(&G, bx - 3, y, T_WALL);
        CHECK(!run(&G, b, bx, y) && !b->active);     /* stopped by the wall */
        CHECK(tm_tile(&G, bx - 3, y) == T_WALL);     /* and the wall stays */
        printf("light ball tests passed (stage %d, ball %d,%d)\n", s + 1, bx, y);
        return 0;
    }
    printf("FAIL no stage with a ball and room left of it\n");
    return 1;
}
