/* What a player keeps between runs: the original's settings (RSettings.InitDefaults), the shop, the masks
 * (BlockMaskController), the missions (DataManager's mission functions) and the chest's wheel
 * (RouletteController). */
#include <ctype.h>
#include <string.h>
#include "game.h"

/* The balance tables (levels, upgrades, powerups, missions, masks, wall colours) are generated from the
 * APK by the builder and loaded by economy.c (see game.h). */

static int32_t iabs32(int32_t v) { return v < 0 ? -v : v; }
static uint32_t next_rand(uint32_t *s) {
  uint32_t x = *s ? *s : 0x9E3779B9u;
  x ^= x << 13, x ^= x >> 17, x ^= x << 5;
  return *s = x;
}
static int range(uint32_t *s, int lo, int hi) { return hi > lo ? lo + (int)(next_rand(s) % (uint32_t)(hi - lo)) : lo; }

void tm_new_progress(tm_progress *p) {
  memset(p, 0, sizeof *p);
  p->masks = 1;
  p->chest_free = 1;
  p->mission_type[0] = 0, p->mission_type[1] = 1, p->mission_type[2] = 2;
}

bool tm_progress_ok(const tm_progress *p) {
  if (p->reached >= 200 || p->mask >= 16 || !(p->masks & 1) || !(p->masks >> p->mask & 1) || p->shields > tm_eco.shields_max)
    return false;
  for (int i = 0; i < 4; i++)
    if (p->upgrades[i] > TM_UPGRADES_MAX) return false;
  for (int i = 0; i < 200; i++)
    if (p->stars[i] > 4) return false;
  for (int i = 0; i < 3; i++) {
    if (p->mission_type[i] >= 8 || p->mission_index[i] >= tm_mission_levels[p->mission_type[i]]) return false;
    for (int j = 0; j < i; j++)
      if (p->mission_type[j] == p->mission_type[i]) return false;
  }
  for (int t = 0; t < 8; t++)
    if (p->missions_done[t] >> tm_mission_levels[t]) return false;
  return p->chest_free <= 1 && p->guide <= 3 && p->chest_wait <= TM_CHEST_WAIT;
}

unsigned tm_level(uint32_t xp) {
  unsigned n = 1;
  while (n < 20 && xp >= tm_level_xp[n]) n++;
  return n;
}

/* ------------------------------------------------------------------ the shop */
bool tm_buy_shield(tm_progress *p) {
  if (p->shields >= tm_eco.shields_max || p->coins < tm_eco.shield_cost) return false;
  p->coins -= tm_eco.shield_cost;
  p->shields++;
  return true;
}

bool tm_buy_upgrade(tm_progress *p, int which) {
  if (which < 0 || which > 3 || p->upgrades[which] >= tm_upgrade_count || p->coins < tm_upgrade_cost[p->upgrades[which]]) return false;
  p->coins -= tm_upgrade_cost[p->upgrades[which]];
  p->upgrades[which]++;
  return true;
}

/* ------------------------------------------------------------------ masks: the APK's MaskData by name */
const tm_mask_info *tm_mask_find(const char *name) {
  if (!name) return NULL;
  for (int m = 0; m < tm_mask_count; m++) {
    const char *a = tm_masks[m].name, *b = name;
    while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    if (!*a && !*b) return &tm_masks[m];
  }
  return NULL;
}

/* ------------------------------------------------------------------ missions */
/* the kind by type: complete stage N and stage N without a revive are exact, points in one run at least */
int tm_mission_kind(int type) { return type >= 0 && type < 8 ? tm_mission_rule[type] : 0; }

uint32_t tm_mission_goal_of(const tm_progress *p, int slot) {
  unsigned t = p->mission_type[slot], k = p->mission_index[slot];
  return t < 8 && k < tm_mission_levels[t] ? tm_mission_goal[t][k] : 0xFFFFFFFFu;   /* (never reached) */
}

bool tm_mission_ready(const tm_progress *p, int slot) {
  uint32_t goal = tm_mission_goal_of(p, slot), v = p->mission_progress[slot];
  return tm_mission_kind(p->mission_type[slot]) == 2 ? v == goal : v >= goal;
}

uint32_t tm_mission_shown(const tm_progress *p, int slot) {
  uint32_t goal = tm_mission_goal_of(p, slot), v = p->mission_progress[slot];
  if (tm_mission_kind(p->mission_type[slot]) == 2 && v != goal) return 0;   /* (a save from before the match rule) */
  return v > goal ? goal : v;
}

/* IncrementMissionProgress (libil2cpp 0xbfe154): a matchValue mission (kind 2) counts only an amount equal to its
 * target - "complete stage 5" takes stage 5 itself, not a later stage number - so its progress is 0 or the target */
void tm_mission_add(tm_progress *p, int type, uint32_t amount) {
  for (int i = 0; i < 3; i++) {
    if (p->mission_type[i] != type) continue;
    int kind = tm_mission_kind(type);
    uint32_t goal = tm_mission_goal_of(p, i);
    if (kind == 2 && amount != goal) continue;
    if ((kind == 1 && p->mission_progress[i] >= goal) || (kind == 2 && p->mission_progress[i] == goal)) continue;
    uint32_t v = p->mission_progress[i] + amount;
    p->mission_progress[i] = v < p->mission_progress[i] ? 0xFFFFFFFFu : v;
  }
}

/* PSP addition (maintainer 2026-12-02), not in the APK or WebGL: a "complete stage N in story mode" mission counts
 * as done when stage N was already cleared (`cleared` stages), so saves from before the missions existed and
 * missions handed out after their stage was passed need no replay. "Without revive" (type 4) is not credited:
 * whether those stages were cleared without a revive was not recorded. */
void tm_mission_credit_stages(tm_progress *p, uint32_t cleared) {
  for (int i = 0; i < 3; i++)
    if (p->mission_type[i] == 0 && tm_mission_goal_of(p, i) <= cleared) p->mission_progress[i] = tm_mission_goal_of(p, i);
}

/* ResetOneRunMissionsProgress */
void tm_mission_new_run(tm_progress *p) {
  for (int i = 0; i < 3; i++) {
    int kind = tm_mission_kind(p->mission_type[i]);
    uint32_t goal = tm_mission_goal_of(p, i);
    if ((kind == 1 && p->mission_progress[i] < goal) || (kind == 2 && p->mission_progress[i] != goal))
      p->mission_progress[i] = 0;
  }
}

/* the reward, and the slot refilled: the lowest level not done among the types not shown (one at random), or when
 * every mission is done, a repeatable type (MissionsToRepeat) at its last level */
bool tm_claim_mission(tm_progress *p, int slot, uint32_t *rng) {
  if (slot < 0 || slot > 2 || !tm_mission_ready(p, slot)) return false;
  int t = p->mission_type[slot], k = p->mission_index[slot];
  p->coins += tm_mission_reward[t][k];
  p->missions_done[t] |= (uint8_t)(1 << k);
  int best = 99, cand[8], n = 0;
  for (int u = 0; u < 8; u++) {
    if (u == p->mission_type[(slot + 1) % 3] || u == p->mission_type[(slot + 2) % 3]) continue;
    int lv = 0;
    while (lv < tm_mission_levels[u] && (p->missions_done[u] >> lv & 1)) lv++;
    if (lv >= tm_mission_levels[u]) continue;
    if (lv < best) best = lv, n = 0;
    if (lv == best) cand[n++] = u;
  }
  int nt, ni;
  if (n) {
    nt = cand[range(rng, 0, n)], ni = best;
  } else {
    for (int u = 0; u < 8; u++)   /* MissionsToRepeat: the repeatable types */
      if (tm_mission_repeatable[u] && u != p->mission_type[(slot + 1) % 3] && u != p->mission_type[(slot + 2) % 3])
        cand[n++] = u;
    nt = cand[range(rng, 0, n)], ni = tm_mission_levels[nt] - 1;
  }
  p->mission_type[slot] = (uint8_t)nt, p->mission_index[slot] = (uint8_t)ni, p->mission_progress[slot] = 0;
  return true;
}

/* ------------------------------------------------------------------ the chest's wheel */
bool tm_chest_free(const tm_progress *p) { return p->chest_free || p->chest_wait == 0; }

/* RouletteContent: (kind, value): 0 coins x 25, 1 a box, 3 a shield */
const uint8_t tm_wheel_content[8][2] = {{0, 1}, {0, 8}, {0, 1}, {1, 1}, {0, 1}, {0, 10}, {0, 1}, {3, 1}};

/* SpinWheel: 13 degrees a step; it starts slowing after 1.48 s and a bit (RouletteWinChances: the first spin lands
 * a big prize, the second one half the time) */
bool tm_wheel_start(tm_progress *p, tm_wheel *w, uint32_t *rng) {
  if (tm_chest_free(p)) {
    p->chest_free = 0;
    p->chest_wait = TM_CHEST_WAIT;
  } else if (p->coins >= TM_CHEST_COST) {
    p->coins -= TM_CHEST_COST;
  } else {
    return false;
  }
  memset(w, 0, sizeof *w);
  tm_mission_add(p, 7, 1);
  static const uint8_t win[3] = {100, 50, 0};
  w->speed = 13 << 16;
  if (range(rng, 0, 100) < win[p->wheel_plays > 2 ? 2 : p->wheel_plays])
    w->delay = (148 + 6 * (range(rng, 0, 2) ? 7 : 3)) * 60 / 100;
  else
    w->delay = (int)((1480 + (int64_t)480 * (next_rand(rng) >> 16) / 65536) * 60 / 1000);
  if (p->wheel_plays < 0xFFFF) p->wheel_plays++;
  w->spinning = true;
  return true;
}

/* the prize (ProcessPrize); a box holds a mask not yet had (weight: the masks still locked), coins (base x
 * min..max) or a shield, with the APK's weights (tm_eco). Energy / skipit boxes (online features) are left out.
 * The PSP front end resolves boxes itself (app.c rl_box) and passes masks = all owned. */
static void prize(tm_progress *p, tm_wheel *w, uint32_t *rng) {
  int kind = tm_wheel_content[w->sector][0], v = tm_wheel_content[w->sector][1];
  if (kind == 1) {
    int locked[16], n = 0;
    for (int m = 1; m < 16; m++)
      if (!(p->masks >> m & 1)) locked[n++] = m;
    int r = range(rng, 0, n + tm_eco.roulette_w_coins + tm_eco.roulette_w_shield);
    if (r < n) {
      int m = locked[r];
      p->masks |= (uint16_t)(1 << m);
      p->mask = (uint8_t)m;
      w->kind = 1, w->amount = m;
      return;
    }
    r -= n;
    if (r < tm_eco.roulette_w_coins) kind = 0, v = range(rng, tm_eco.roulette_coin_min, tm_eco.roulette_coin_max + 1);
    else kind = 3, v = 1;
  }
  w->kind = kind;
  if (kind == 3) {
    w->amount = 1;
    if (p->shields < tm_eco.shields_max) p->shields++;
    else p->coins += tm_eco.shield_cost;   /* (a full inventory: its price instead) */
  } else {
    w->amount = tm_eco.roulette_coin_base * v;
    p->coins += (uint32_t)w->amount;
  }
}

/* FixedUpdate and Update: the turn, the pegs every 45 degrees (a wheel stopping on one rolls back), the slowing
 * (x 0.98 a 60th of a second), and the sector under the pointer */
void tm_wheel_step(tm_progress *p, tm_wheel *w, uint32_t *rng) {
  if (!w->spinning) return;
  w->angle -= (int32_t)((int64_t)w->speed * 1024 >> 16);
  if (w->angle < -360 * 1024) w->angle += 360 * 1024;
  else if (w->angle >= 360 * 1024) w->angle -= 360 * 1024;
  int32_t g = -w->angle;
  while (g > 45 * 1024) g -= 45 * 1024;
  bool on_peg = g >= 0 && g <= 8 * 1024;
  if (on_peg) {
    w->peg_angle = g * 5;
    if (w->speed > 0) w->peg = 1;
  } else {
    w->peg = 0;
  }
  if (iabs32(w->speed) < 6554) {   /* 0.1 degree */
    if (w->peg) {
      w->peg = 0;
      w->speed = -(int32_t)(9830 + (int64_t)9830 * w->peg_angle / (40 * 1024));   /* -0.15 (1 + g / 40) */
    } else {
      w->spinning = false;
      int32_t z = w->angle < 0 ? w->angle + 360 * 1024 : w->angle;   /* the wheel's z angle, 0..360 */
      int32_t d = 360 * 1024 - z + 1024;
      if (d < 359 * 1024) d += 1024;
      int s = (d >> 10) / 45;
      w->sector = s >= 8 ? 0 : s;
      prize(p, w, rng);
      w->done = true;
      return;
    }
  }
  if (w->delay > 0) w->delay--;
  if (w->delay <= 0) w->speed = (int32_t)((int64_t)w->speed * 49 / 50);
}
