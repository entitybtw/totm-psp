#include <string.h>
/* The NumPlay arcade port on the Android game's sections: the arcade start
 * checks and NumPlay's own bot run, whose hash must match NumPlay's reference
 * (tests/play.c: arcade_run(21, 150) == 0x93b0be5c). Equal hashes mean the
 * port and the extracted data behave exactly like NumPlay's arcade. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "arcade/inner.h"
#include "arcade/data.h"
#include "arcade_bot.h"

static tm_game B;

static uint32_t fnv(const void *d, uint32_t n)
{
    const uint8_t *b = d;
    uint32_t h = 2166136261u;
    while (n--) h = (h ^ *b++) * 16777619u;
    return h;
}

static uint32_t state_hash(const tm_game *t)
{
    uint32_t h = fnv(t->tile, 4096);   /* NumPlay's TM_CELLS: the arcade ring */
    h = (h ^ (uint32_t)t->x) * 16777619u, h = (h ^ (uint32_t)t->y) * 16777619u;
    h = (h ^ t->score) * 16777619u, h = (h ^ (uint32_t)t->lava_y) * 16777619u;
    for (int i = 0; i < TM_ACTORS; i++) h = (h ^ (uint32_t)t->a[i].x) * 16777619u, h = (h ^ (uint32_t)t->a[i].y) * 16777619u;
    return (h ^ t->rng ^ t->tick) * 16777619u;
}

static uint32_t arcade_run(uint32_t seed, int seconds, int *zone, int *bonus)
{
    int t = 0;
    uint8_t lastb = 0;
    tm_new_progress(&B.p);
    tm_start(&B, -1, seed);
    *bonus = 0;
    while (B.alive && t < 60 * seconds) {
        if (tm_standing(&B)) {
            int m = bot_arcade_move(&B, 150);
            if (m == 4) {
                for (int i = 0; i < BOT_WAIT && B.alive; i++) tm_step(&B, -1, false), t++;
                continue;
            }
            tm_step(&B, m < 0 ? 2 : m, false), t++;
        } else {
            tm_step(&B, -1, false), t++;
        }
        if (B.bonus && !lastb) ++*bonus;
        lastb = B.bonus;
        assert(B.ring_top - tm_cell(B.y) <= TM_H && B.lava_y < B.y + TT);
    }
    *zone = B.zone;
    return state_hash(&B);
}

static int fx_seen[16];
static void count_fx(uint8_t k) { if (k < 16) ++fx_seen[k]; }
static int zone_snd, zone_land_snd, pw_snd[TS_PW_NONE + 1], fish_atk_at = -1, fish_off_at = -1, snd_seen[64];
static void count_snd(const tm_game *g, int snd, int32_t x, int32_t y)
{
    (void)x; (void)y;
    if (g != &B) return;               /* the bot's look-ahead copies */
    if (snd >= 0 && snd < 64) ++snd_seen[snd];
    if (snd == TS_FISH_ATTACK) fish_atk_at = (int)g->tick;
    if (snd == TS_FISH_OFF) fish_off_at = (int)g->tick;
    if (snd >= TS_PW_ON && snd <= TS_PW_NONE) ++pw_snd[snd];
    zone_snd += snd == TS_ZONE;
    if (snd == TS_ZONE) assert(tm_mask_anim(g) == TM_MASK_LONG_JUMP);   /* the zone change's flight */
    zone_land_snd += snd == TS_ZONE_LAND;
}

int main(int argc, char **argv)
{
    static uint8_t blob[65536];
    FILE *f = fopen(argc > 1 ? argv[1] : "build/TombOfTheMask/sections.bin", "rb");
    size_t n;
    int z1, b1, z2, b2;
    uint32_t h1, h2;
    if (!f) { fprintf(stderr, "sections.bin missing (python -m totm_builder extract --sections <tom.apk>)\n"); return 1; }
    n = fread(blob, 1, sizeof blob, f);
    fclose(f);
    assert(tm_load_sections(blob, (uint32_t)n));
    assert(tm_section_count[0] == 5 && tm_section_count[1] == 106 && tm_section_first[14] == 490);

    tm_new_progress(&B.p);
    tm_start(&B, -1, 11);
    assert(B.lava_y == -LAVA_BELOW && B.x == 6 * TT && B.y == 0 && B.zone == 0 && B.zone_len == 10);

    /* NodeBars slots (GameHudController.ActivatePowerup): the shield takes one, coin addict none, a
     * third timed powerup none while both are held, a renewed one keeps its slot, a run-out one frees it */
    assert(B.pw_bar[0] == PW_NONE && B.pw_bar[1] == PW_NONE);
    tm_activate_powerup(&B, PW_SHIELD, true, 0);
    tm_activate_powerup(&B, PW_ADDICT, true, 0);
    tm_activate_powerup(&B, PW_FREEZE, true, 0);
    assert(B.pw_bar[0] == PW_SHIELD && B.pw_bar[1] == PW_FREEZE);
    tm_activate_powerup(&B, PW_MAGNET, true, 0);
    assert(B.pw_bar[0] == PW_SHIELD && B.pw_bar[1] == PW_FREEZE);
    tm_activate_powerup(&B, PW_FREEZE, true, 0);
    assert(B.pw_bar[1] == PW_FREEZE);
    tm_activate_powerup(&B, PW_SHIELD, false, 0);
    tm_activate_powerup(&B, PW_BOOST, true, 0);
    assert(B.pw_bar[0] == PW_BOOST && B.pw_bar[1] == PW_FREEZE);
    tm_start(&B, -1, 11);

    tm_fx_hook = count_fx;
    tm_sound_hook = count_snd;
    h1 = arcade_run(21, 150, &z1, &b1);
    /* New_zone once per zone or bonus zone entered, New_zone_landing 1.2 s
     * after each (the last may be cut by the death or the time limit) */
    assert(zone_snd == z1 + b1 && zone_land_snd >= zone_snd - 1 && zone_land_snd <= zone_snd);
    zone_snd = zone_land_snd = 0;
    h2 = arcade_run(21, 150, &z2, &b2);
    assert(h1 == h2);
    printf("arcade bot run: zone %d, %d bonus zones, hash %08x (NumPlay reference 93b0be5c)\n", z1, b1, h1);
    assert(fx_seen[FX_DOT] > 0 && fx_seen[FX_LANDING] > 0);
    if (h1 != 0x93b0be5cu) { fprintf(stderr, "hash differs from NumPlay's reference\n"); return 1; }

    {   /* PlayerController.UpdatePlayerState / UpdateFrames: the arrive list loops until CloseGates, a
         * state's frame 0 holds two periods (0.1 s each, 0.05 s running), then frames[1], ... wrapping */
        static const tm_mask_info m = {.frames = {6, 10, 3, 5, 8}};
        static const int8_t want[] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 0, 1};
        tm_new_progress(&B.p);
        B.mask = &m;
        tm_start(&B, -1, 5);
        for (int k = 0; k < (int)sizeof want; k++) {
            assert(B.pstate == ST_ARRIVE && tm_mask_anim(&B) == TM_MASK_ARRIVE && tm_mask_frame(&B) == want[k]);
            for (int t = 0; t < 6; t++) tm_step(&B, -1, false);
        }
        while (B.tick < TM_GATES_CLOSE) assert(B.pstate == ST_ARRIVE), tm_step(&B, -1, false);
        assert(tm_mask_anim(&B) == TM_MASK_IDLE && tm_mask_frame(&B) == 0);
        for (int t = 0; t < 6 * 7; t++) tm_step(&B, -1, false);
        assert(tm_mask_frame(&B) == 0);                       /* 6 idle frames: 0 0 1 2 3 4 5 0 */
        tm_step(&B, 2, false);                                 /* up */
        assert(!tm_standing(&B) && tm_mask_anim(&B) == TM_MASK_JUMP && tm_mask_frame(&B) == 0);
        B.mask = NULL;
    }

    {   /* FishController: DoShot at 0.8 s attack, sprites every 0.1 s (attack_0, _2, _3 with FishSpikes on, then
         * _4/_5 looping), DeactivateFish back to frame 2 and down to the idle loop; Hedgehogfish_off 0.7 s after
         * the shot, both clips at 1 - d^2/2.25 for a fish 3 cells (0.36 units) from the player */
        static const char want[] = "a0 a1 a2 a3 a4 a3 a4 a3 a2 a1 a0 i0 i1 ";
        char got[96] = "", step[24];
        int spikes_on = -1, spikes_off = -1, shot = -1;
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        tm_set(&B, tm_cell(B.x) + 3, tm_cell(B.y), T_FISH);
        tm_lava_activate(&B, true);
        B.t_fish = 1;
        for (int t = 0; t < 90 && B.alive; t++) {
            int anim = B.fish_anim, frame = B.fish_frame, spk = B.fish_spikes, tk = (int)B.tick;
            tm_step(&B, -1, false);
            if (B.fish_anim && !anim && shot < 0) shot = tk + 1;   /* tm_step counts the tick first */
            if (shot >= 0 && (B.fish_anim != anim || B.fish_frame != frame || tk + 1 == shot)) {
                snprintf(step, sizeof step, "%c%d ", B.fish_anim ? 'a' : 'i', B.fish_frame);
                strcat(got, step);
            }
            if (B.fish_spikes && !spk) spikes_on = tk + 1 - shot;
            if (!B.fish_spikes && spk) spikes_off = tk + 1 - shot;
        }
        printf("fish: %s(spikes %d..%d, off sound +%d, volume %d)\n", got, spikes_on, spikes_off,
               fish_off_at - shot, B.fish_vol);
        fflush(stdout);
        /* the fishes step after the timers (game.c animate), so the shot's own step counts: one step early */
        assert(B.alive && shot >= 0 && fish_atk_at == shot && fish_off_at - shot == SEC(0.7f) - 1);
        assert(!strncmp(got, want, strlen(want)) && spikes_on == SEC(0.2f) - 1 && spikes_off == SEC(0.8f) - 1);
        assert(B.fish_vol == (uint8_t)((1 - 0.36f * 0.36f / 2.25f) * 255 + 0.5f) && !B.fish_green);
    }
    /* the monkeys hang from the shown view's top: at the original's view they enter at 1.6 units and hang at
     * 0.75; a host view half that tall (the PSP's x2 map) keeps them inside it (were 6.3 tiles up, culled) */
    for (int k = 0; k < 2; k++) {
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        if (k) B.view_half = TM_VIEW_HALF / 2;
        tm_add_monkeys(&B, 1, B.x);
        tm_actor *m = 0;
        for (int i = 0; i < TM_ACTORS; i++) if (B.a[i].type == A_MONKEY) m = &B.a[i];
        assert(m && m->aux == B.view_half + UNITS(0.21f));
        for (int t = 0; t < 600 && m->state != 3; t++) tm_step(&B, -1, false);
        assert(m->state == 3 && m->aux < B.view_half * 6 / 10 && m->aux > B.view_half / 2);
        if (!k) assert(m->aux == UNITS(0.75f));
    }
    /* the shield key (ProcessDblTap) and ActivatePowerup: a clip and a short yellow blink on and off, the
     * "none left" sound with no shield; a death ends them silently */
    memset(pw_snd, 0, sizeof pw_snd);
    tm_new_progress(&B.p);
    B.p.shields = 1;
    tm_start(&B, -1, 5);
    while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
    tm_step(&B, -1, true);
    assert(B.p.shields == 0 && B.pw_time[PW_SHIELD] > 0 && pw_snd[TS_PW_ON + PW_SHIELD] == 1);
    assert(B.pw_blink == TM_PW_BLINK - 1);
    tm_step(&B, -1, true);                        /* one on already: nothing */
    assert(pw_snd[TS_PW_NONE] == 0 && pw_snd[TS_PW_ON + PW_SHIELD] == 1);
    tm_hurt(&B, B.x, B.y);                        /* the shield takes it: Powerup_Off */
    assert(B.alive && B.pw_time[PW_SHIELD] == 0 && pw_snd[TS_PW_OFF] == 1 && B.pw_blink == TM_PW_BLINK);
    tm_step(&B, -1, true);                        /* none left */
    assert(pw_snd[TS_PW_NONE] == 1 && B.blink > 0);
    tm_activate_powerup(&B, PW_MAGNET, true, 0);
    assert(pw_snd[TS_PW_ON + PW_MAGNET] == 1);
    assert(B.pw_name == PW_MAGNET + 1 && B.pw_name_t == 0);   /* ProcessPowerupName restarts */
    tm_hurt(&B, B.x, B.y);                        /* death: the magnet ends without a sound */
    assert(!B.alive && B.pw_time[PW_MAGNET] == 0 && pw_snd[TS_PW_OFF] == 1);
    for (int t = 0; t < TM_PW_BLINK; t++) tm_step(&B, -1, false);
    assert(B.pw_blink == 0);
    while (B.pw_name_t < TM_PW_NAME_STEPS - 1) assert(B.pw_name), tm_step(&B, -1, false);
    tm_step(&B, -1, false);                       /* the banner is gone after 1.38 s */
    assert(!B.pw_name);
    {   /* ProcessCollider: a bullet the shield takes does not shake the game (no ShakeGameWithRotation there) */
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
        tm_activate_powerup(&B, PW_SHIELD, true, 0);
        B.shake_amp = 0;
        tm_actor *b = tm_spawn(&B, A_BULLET, B.x, B.y, 0, 0);
        b->timer = 1;
        tm_things_touch(&B);
        assert(B.alive && B.pw_time[PW_SHIELD] == 0 && b->type == A_NONE && B.shake_amp == 0);
    }
    {   /* ProcessCollider "bat" with the shield: the bat and the shield go, the game shakes, no bounce back */
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
        tm_activate_powerup(&B, PW_SHIELD, true, 0);
        B.shake_amp = 0;
        int32_t x = B.x, y = B.y;
        tm_actor *b = tm_spawn(&B, A_BAT, B.x, B.y, 0, 0);
        tm_things_touch(&B);
        assert(B.alive && B.pw_time[PW_SHIELD] == 0 && b->type == A_NONE && B.shake_amp > 0);
        assert(B.x == x && B.y == y);
    }
    {   /* trap spikes out under a standing player with the shield: one hit (the shield), not a second one */
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
        while (!tm_standing(&B)) tm_step(&B, -1, false);
        tm_activate_powerup(&B, PW_SHIELD, true, 0);
        tm_actor *s = tm_spawn(&B, A_SPIKESM, tm_cell(B.x) * TT, tm_cell(B.y) * TT, 1, 0);
        s->frame = 1, s->wait = 60;
        for (int k = 0; k < 10; k++) tm_things_touch(&B);
        assert(B.alive && B.pw_time[PW_SHIELD] == 0);
        tm_activate_powerup(&B, PW_SHIELD, true, 0);   /* out and back in: a new entry, a new hit */
        s->timer = 0;
        tm_things_touch(&B);
        assert(B.alive && B.pw_time[PW_SHIELD] == 0);
        tm_things_touch(&B);
        assert(B.alive);
    }
    {   /* Q12: ProcessCollider "star" and the dash through "ice" = ShakeGameWithRotation(1, false) +
         * the IceDestroyEffect particles + the sound; a close brick turning into a wall does not shake */
        int cx, cy, fx0, star0;
        tm_new_progress(&B.p);
        tm_start(&B, -1, 5);
        while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
        cx = tm_cell(B.x), cy = tm_cell(B.y);
        B.shake_amp = 0, fx0 = fx_seen[FX_ICE], star0 = snd_seen[TS_STAR];
        tm_set(&B, cx, cy, T_STAR);
        tm_player_triggers(&B);
        assert(B.stars == 1 && tm_tile(&B, cx, cy) == T_EMPTY);
        assert(B.shake_amp == 10 && !B.shake_rot && fx_seen[FX_ICE] == fx0 + 1 && snd_seen[TS_STAR] == star0 + 1);

        B.shake_amp = 0, fx0 = fx_seen[FX_ICE], star0 = snd_seen[TS_ICE];
        tm_set(&B, cx + 1, cy, T_ICE);
        tm_set(&B, cx + 2, cy, T_EMPTY);
        tm_set(&B, cx + 3, cy, T_WALL);
        for (int k = 0; k < 4; k++) tm_set(&B, cx + k, cy - 1, T_WALL), tm_set(&B, cx + k, cy + 1, T_WALL);
        tm_step(&B, 1, false);
        for (int t = 0; t < 60 && B.alive && !tm_standing(&B); t++) tm_step(&B, -1, false);
        assert(B.alive && tm_tile(&B, cx + 1, cy) == T_EMPTY && tm_cell(B.x) == cx + 2);
        assert(B.shake_amp == 10 && !B.shake_rot && fx_seen[FX_ICE] == fx0 + 1 && snd_seen[TS_ICE] == star0 + 1);

        B.shake_amp = 0, fx0 = fx_seen[FX_BRICK];
        cx = tm_cell(B.x);
        tm_set(&B, cx, cy, T_CLOSE);
        tm_player_triggers(&B);                   /* inside: remembered */
        tm_set(&B, cx - 1, cy, T_EMPTY);
        tm_step(&B, 0, false);
        for (int t = 0; t < 60 && B.alive && !tm_standing(&B); t++) tm_step(&B, -1, false);
        assert(tm_tile(&B, cx, cy) == T_BRICK && fx_seen[FX_BRICK] == fx0 + 1 && B.shake_amp == 0);
    }
    {   /* the double press: the second within TM_DBL_TAP_MS */
        uint32_t w = 0;
        assert(!tm_dbl_tap(&w, 1, 16) && tm_dbl_tap(&w, 1, 100));
        w = 0;
        assert(!tm_dbl_tap(&w, 1, 16) && !tm_dbl_tap(&w, 0, 100) && !tm_dbl_tap(&w, 1, 100));
    }
    {   /* revive: a shot in flight anywhere is gone once the player is back, and the cannons start a full cycle */
        tm_new_progress(&B.p);
        B.p.coins = 1000;
        tm_start(&B, -1, 5);
        while (B.tick < TM_GATES_CLOSE + 1) tm_step(&B, -1, false);
        tm_actor *far = tm_spawn(&B, A_BULLET, B.x + 6 * TT, B.y, -1, 0);
        tm_hurt(&B, B.x, B.y);
        assert(!B.alive && far);
        B.prev_x = B.x, B.prev_y = B.y;
        assert(tm_revive(&B));
        for (int t = 0; t < 600 && !B.alive; t++) tm_step(&B, -1, false);
        assert(B.alive && !B.reviving && B.t_cannon >= SEC(1.1f) - 1);
        for (int i = 0; i < TM_ACTORS; i++) assert(B.a[i].type != A_BULLET && B.a[i].type != A_ROCK);
    }
    puts("reference arcade tests passed");
    return 0;
}
