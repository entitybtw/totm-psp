/* The reference engine (src/totm/engine.c) on every Android stage: load,
 * reset, then 20 s of random dashes per stage. Checks it neither crashes nor
 * produces non-finite positions, and reports how many stages were won/died. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/pak.h"
#include "totm/engine.h"
#include "totm/level.h"

TotmStage Stage;
static int won, died;
void engine_sound(const char *name) { (void)name; }
void engine_broadcast(const char *name)
{
    if (!strcmp(name, "GameWin")) { won = 1; Stage.GameStatus = 5; }
    if (!strcmp(name, "GameDie")) { died = 1; Stage.GameStatus = 6; }
}
int engine_random_int(int lo, int hi) { return lo + rand() % (hi - lo + 1); }
double engine_random_unit(void) { return rand() / (RAND_MAX + 1.0); }

int main(int argc, char **argv)
{
    Pak pak;
    int i, n, wins = 0, deaths = 0, loaded = 0;
    double ticks = 0;
    const char *path = argc > 1 ? argv[1] : "build/TombOfTheMask/game.pak";
    if (pak_open(&pak, path) != 0) { fprintf(stderr, "cannot open %s\n", path); return 1; }
    engine_init_lists();
    n = (int)pak.hdr->n_levels;
    for (i = 0; i < n; ++i) {
        Grid g = {0};
        LevelStyle st;
        int t;
        if (grid_load(&pak, i, &g) != 0) continue;
        if (!level_load_android(g.cells, g.w, g.h, pak.index[i].flag, i, &st)) { grid_free(&g); continue; }
        grid_free(&g);
        ++loaded;
        level_reset_for_game(0.1);
        Stage.MapZoom = 2; E.FPS = 60; E.Lava = st.lava; E.hd_graphics = 1;
        won = died = 0;
        srand(1234 + i);
        for (t = 0; t < 60 * 20 && !won && !died; ++t) {
            int k = rand() % 4;
            Stage.key_up = k == 0; Stage.key_down = k == 1; Stage.key_left = k == 2; Stage.key_right = k == 3;
            if (Stage.GameStatus == 0) Stage.GameStatus = 1;
            Stage.GameTIMER += 1.0 / 60;
            TickLoop();
            if (!isfinite(E.Px) || !isfinite(E.Py)) { fprintf(stderr, "stage %d: bad position\n", i + 1); return 1; }
        }
        ticks += E.TickNb;
        wins += won; deaths += died;
    }
    printf("reference engine on %d Android stages: %d won, %d died by random play, %.0f ticks\n", loaded, wins, deaths, ticks);
    return loaded == n ? 0 : 1;
}
