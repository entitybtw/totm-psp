#include "story.h"
#include "mask.h"
#include <string.h>

void app_game_sounds(const tm_game *g, int reset);   /* app.c */

static tm_game sg;
static uint8_t cells[TM_CELLS];
static int sw, sh, slava, sindex, active;
static uint32_t acc_ms, seed = 12345;
static int pending_dir = -1;
static int32_t start_x, start_y;
static tm_progress loadout;            /* the shop's shields and upgrades, the mask */
static int have_loadout, want_shield;

void story_set_loadout(const tm_progress *p) { if (p) { loadout = *p; have_loadout = 1; } }
void story_use_shield(void) { want_shield = 1; }
int story_shields(void) { return sg.p.shields; }
void story_add_shields(int n) { int v = sg.p.shields + n; sg.p.shields = (uint8_t)(v < 0 ? 0 : v > 10 ? 10 : v); }

/* SaveGame for coins (paid by the caller): 1 per stage */
int story_revive(void)
{
    int ok;
    if (tm_revives_left(&sg) <= 0) return 0;
    sg.p.coins += tm_eco.revive_cost;      /* tm_revive takes them back */
    ok = tm_revive(&sg);
    if (!ok) sg.p.coins -= tm_eco.revive_cost;
    return ok;
}
int story_revives_left(void) { return tm_revives_left(&sg); }

int story_begin(const uint8_t *c, int w, int h, int lava, int index)
{
    if (!c || w <= 0 || h <= 0 || w * h > TM_CELLS) return 0;
    memcpy(cells, c, (size_t)w * h);
    sw = w; sh = h; slava = lava; sindex = index;
    story_restart();
    return 1;
}

/* the player's level points and missions (DataManager), shared by both modes */
void story_copy_missions(tm_progress *to, const tm_progress *from)
{
    to->xp = from->xp;
    memcpy(to->mission_type, from->mission_type, sizeof to->mission_type);
    memcpy(to->mission_index, from->mission_index, sizeof to->mission_index);
    memcpy(to->mission_progress, from->mission_progress, sizeof to->mission_progress);
    memcpy(to->missions_done, from->missions_done, sizeof to->missions_done);
}

/* GameController.SaveGameResults at the stage's end (win or give-up): the
 * level points and missions go back to the player's progress */
void story_end(tm_progress *out)
{
    tm_end_run(&sg);
    if (out) story_copy_missions(out, &sg.p);
}

void story_restart(void)
{
    tm_progress keep;
    tm_new_progress(&keep);
    if (have_loadout) {
        int k;
        keep.shields = loadout.shields;
        for (k = 0; k < 4; ++k) keep.upgrades[k] = loadout.upgrades[k];
        story_copy_missions(&keep, &loadout);   /* SaveGameResults counts into them */
    }
    sg.p = keep;
    /* GameController.StartGame applies the worn mask's MaskFeatures in every
     * mode; on a stage only the coin chance (ProcessPointsAndCoins) reaches
     * play, the cooldowns, snakes and monkeys are arcade-only timers */
    sg.mask = mask_worn_info();
    tm_set_stage_source(cells, sw, sh, slava);
    seed = seed * 1664525u + 1013904223u;
    tm_start(&sg, sindex, seed | 1);
    start_x = sg.x; start_y = sg.y;       /* the entry cell (T_ENTER) */
    acc_ms = 0; pending_dir = -1; want_shield = 0;
    active = 1;
}

void story_step(double dt, int dir)
{
    int steps = 0;
    if (!active) return;
    if (dir >= 0) pending_dir = dir;
    if (dt > 0.1) dt = 0.1;
    acc_ms += (uint32_t)(dt * 60000.0 + 0.5);
    while (acc_ms >= 1000 && steps < 4) {
        acc_ms -= 1000; ++steps;
        tm_step(&sg, pending_dir, want_shield != 0);
        want_shield = 0;
        app_game_sounds(&sg, 0);
        pending_dir = -1;
    }
    if (acc_ms >= 1000) acc_ms = 0;
}

tm_game *story_game(void) { return &sg; }
int story_active(void) { return active; }
void story_entry(int32_t *x, int32_t *y) { *x = start_x; *y = start_y; }
