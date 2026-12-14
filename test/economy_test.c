/* The balance data extracted from the APK (builder/totm_builder/totm/economy.py,
 * loaded by src/arcade/economy.c; the test links build/economy.c, the reference
 * JSON packed and loaded at start-up): sanity of the tables, the mask lookup by the
 * reference project's mask names, and the mask features reaching a run
 * (apply_mask in tm_start). Values are compared with what the APK 1.15.1
 * analysis found (research/apk-economy.md); a new APK version that changes
 * them should fail here and be reviewed. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "arcade/inner.h"

static tm_game G;

static void run_with(const char *mask)
{
    static const uint8_t cells[3 * 3] = {3, 3, 3, 3, 1, 3, 3, 3, 3};
    memset(&G, 0, sizeof G);
    tm_new_progress(&G.p);
    G.mask = tm_mask_find(mask);
    tm_set_stage_source(cells, 3, 3, 0);
    tm_start(&G, 0, 1);
}

int main(void)
{
    int i, t, matched = 0;
    /* constants (DataManager getters) */
    assert(tm_eco.shield_cost == 200 && tm_eco.shields_max == 10 && tm_eco.shield_secs == 30);
    assert(tm_eco.revive_cost == 200 && tm_eco.revive_timeout == 5.0f);
    assert(tm_eco.revives_arcade == 3 && tm_eco.revives_story == 1);
    assert(tm_eco.chest_cost == 200 && tm_eco.chest_cooldown == 14400);
    assert(tm_eco.roulette_coin_base == 25 && tm_eco.roulette_coin_min == 8 && tm_eco.roulette_coin_max == 12);
    assert(tm_eco.roulette_w_coins == 7 && tm_eco.roulette_w_shield == 4);
    assert(tm_eco.coin_chance == 3277 && tm_eco.bonus_coin_chance == 19661);
    /* 1.15.1 has every optional feature (builder/totm_builder/features.py) */
    assert(TM_HAS(TM_FEAT_MISSIONS) && TM_HAS(TM_FEAT_LEVELS) && TM_HAS(TM_FEAT_WALL_SWITCHES));
    /* tables */
    for (i = 1; i < 20; ++i) assert(tm_level_xp[i] > tm_level_xp[i - 1]);
    assert(tm_level_xp[0] == 0 && tm_level_xp[19] == 7645579);
    for (i = 1; i < 9; ++i) assert(tm_upgrade_cost[i] >= tm_upgrade_cost[i - 1]);
    for (t = 0; t < 4; ++t)
        for (i = 1; i < 10; ++i) assert(tm_powerup_secs[t][i] >= tm_powerup_secs[t][i - 1]);
    for (t = 0; t < 8; ++t) {
        assert(tm_mission_levels[t] >= 1 && tm_mission_levels[t] <= 7);
        for (i = 1; i < tm_mission_levels[t]; ++i) assert(tm_mission_goal[t][i] > tm_mission_goal[t][i - 1]);
        for (i = 0; i < tm_mission_levels[t]; ++i) assert(tm_mission_reward[t][i] > 0);
    }
    assert(tm_mission_goal[3][6] == 55 && tm_mission_goal[5][6] == 30);   /* 7 tiers in 1.15.1 */
    assert(tm_mission_kind(0) == 2 && tm_mission_kind(4) == 2 && tm_mission_kind(6) == 1 && tm_mission_kind(1) == 0);
    /* MaskData.get_mainColor: customColor only on spider and eagle (white) in 1.15.1 */
    for (i = 0; i < tm_mask_count; ++i)
        assert(tm_masks[i].custom_color == (tm_masks[i].id == 2007 || tm_masks[i].id == 407) &&
               tm_masks[i].main_rgb == (tm_masks[i].custom_color ? 0xffffffu : 0));
    /* masks: lookup by the reference Mask List names */
    {
        static const char *reference[] = {"travelboy", "anonym", "chef", "creepy", "cyclop", "dog", "eye", "jloau",
                                        "king", "kitty", "knight", "leopard", "monkey", "pirate", "rabbit", "robot",
                                        "screamy", "skull", "viking", "voodoo", "zombie"};
        printf("reference masks without APK data:");
        for (i = 0; i < (int)(sizeof reference / sizeof *reference); ++i) {
            if (tm_mask_find(reference[i])) matched++;
            else printf(" %s", reference[i]);
        }
        printf("\n");
        assert(matched == 17);
    }
    assert(tm_mask_find("CYCLOP") && tm_mask_find("CYCLOP")->level == 2 && tm_mask_find("CYCLOP")->cost == 200);
    assert(tm_mask_find("Crow")->level == 4 && tm_mask_find("Dog")->level == 6);
    assert(!tm_mask_find("") && !tm_mask_find(NULL) && !tm_mask_find("cyclo"));
    /* features reach the run */
    run_with("travelboy");
    assert(G.coin_chance == 3277 && !G.no_snakes && !G.no_monkeys && G.pw_weight[1] == 10);
    run_with("cyclop");                                   /* MoreCoins 20 */
    assert(G.coin_chance == 3277 * 120 / 100 && G.bonus_coin_chance == 19661 * 120 / 100);
    run_with("dog");                                      /* MoreCoins 20, NoSnakes */
    assert(G.no_snakes && !G.no_monkeys);
    run_with("pirate");                                   /* MoreCoins 20, NoMonkeys */
    assert(G.no_monkeys && !G.no_snakes);
    run_with("kitty");                                    /* MoreCoins 20, MoreMagnets 10 */
    assert(G.pw_weight[3] == 11 && G.pw_cool == SEC(5.0f) * 90 / 100);
    run_with("eye");                                      /* not in the APK: no features */
    assert(G.mask == NULL && G.coin_chance == 3277);
    /* every APK mask: each of its features changes the run as GameController.StartGame does */
    for (i = 0; i < tm_mask_count; ++i) {
        const tm_mask_info *m = &tm_masks[i];
        int k, coins = 100, pw = 100, bz = 100, w[4] = {100, 100, 100, 100}, nos = 0, nom = 0;
        run_with(m->name);
        assert(G.mask == m);
        for (k = 0; k < 3; ++k) {
            int f = m->feature[k][0], v = m->feature[k][1];
            if (f == TM_MF_COINS) coins = coins * (100 + v) / 100;
            else if (f >= TM_MF_ADDICTS && f <= TM_MF_BOOSTERS) pw = pw * (100 - v) / 100, w[f - 2] = w[f - 2] * (100 + v) / 100;
            else if (f == TM_MF_BONUS) bz = bz * (100 - v) / 100;
            else if (f == TM_MF_NO_SNAKES) nos = 1;
            else if (f == TM_MF_NO_MONKEYS) nom = 1;
        }
        assert(G.no_snakes == nos && G.no_monkeys == nom);
        assert(abs(G.coin_chance - 3277 * coins / 100) <= 1);
        assert(abs(G.pw_cool - SEC(tm_eco.pw_cool) * pw / 100) <= 2);
        assert(abs(G.bonus_cool - SEC(tm_eco.bonus_cool) * bz / 100) <= 2);
        for (k = 0; k < 4; ++k) assert(abs(G.pw_weight[k + 1] - tm_eco.pw_weight[k] * w[k] / 100) <= 1);
    }
    {   /* PSP stage credit: a "complete stage N" mission is done when N was cleared; type 4 is left alone */
        tm_progress q;
        memset(&q, 0, sizeof q);
        q.mission_type[0] = 0, q.mission_index[0] = 1;
        q.mission_type[1] = 4, q.mission_index[1] = 0;
        q.mission_type[2] = 2;
        tm_mission_credit_stages(&q, tm_mission_goal[0][1] - 1);
        assert(!tm_mission_ready(&q, 0));
        tm_mission_credit_stages(&q, 50);
        assert(tm_mission_ready(&q, 0) && q.mission_progress[0] == tm_mission_goal[0][1]);
        assert(q.mission_progress[1] == 0 && q.mission_progress[2] == 0);
        tm_mission_new_run(&q);
        assert(tm_mission_ready(&q, 0));
    }
    {   /* IncrementMissionProgress matchValue: "stage N without revive" counts only stage N itself */
        tm_progress q;
        uint32_t g;
        memset(&q, 0, sizeof q);
        q.mission_type[0] = 4, q.mission_index[0] = 0;
        g = tm_mission_goal[4][0];
        tm_mission_add(&q, 4, g + 3);
        assert(!tm_mission_ready(&q, 0) && tm_mission_shown(&q, 0) == 0);
        tm_mission_add(&q, 4, g);
        assert(tm_mission_ready(&q, 0) && tm_mission_shown(&q, 0) == g);
        tm_mission_add(&q, 4, g);
        assert(tm_mission_ready(&q, 0));
        q.mission_progress[0] = g + 3;                 /* a save from before the rule: shown 0/g, reset next run */
        assert(tm_mission_shown(&q, 0) == 0 && !tm_mission_ready(&q, 0));
        tm_mission_new_run(&q);
        assert(q.mission_progress[0] == 0);
    }
    printf("reference economy tests passed (%d masks, %d reference names matched)\n", tm_mask_count, matched);
    return 0;
}
