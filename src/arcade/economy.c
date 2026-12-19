/* The original's balance data (prices, powerups, XP, missions, masks), read at start-up from the "economy" data
 * entry the builder extracts from the user's APK (builder/totm_builder/totm/economy.py, pack()).
 *
 * Layout (little endian): "TMECON3\0", u32 tm_features (TM_FEAT_*, builder/totm_builder/features.py), the tm_economy fields in declaration order (no padding), wall colours
 * 26 x u32, freeze colour u32, level XP 20 x u32, u8 n upgrades, upgrade costs n x u16, powerup seconds
 * 4 x (n + 1) x u8, mission goals 8 x 7 x u32, rewards 8 x 7 x u16, levels / repeatable / rule 8 x u8 each, then
 * u32 n_masks and per mask (in the shop's order): u8 name length, the name, a NUL, i16 id, i8 type, i8 level,
 * u16 cost, 6 x u8 features, u8 custom colour, u32 main RGB, 6 x u8 shop text features, the name key and the
 * jump clip (u8 length, the string, a NUL each), 5 x u8 frames per animation.  Strings point into the blob,
 * which must stay loaded. */
#include "game.h"
#include <string.h>

tm_economy tm_eco;
uint32_t tm_features;
uint32_t tm_wall_rgb[13][2];
uint32_t tm_freeze_rgb;
uint32_t tm_level_xp[20];
int tm_upgrade_count;
uint16_t tm_upgrade_cost[TM_UPGRADES_MAX];
uint8_t tm_powerup_secs[4][TM_UPGRADES_MAX + 1];
uint32_t tm_mission_goal[8][7];
uint16_t tm_mission_reward[8][7];
uint8_t tm_mission_levels[8], tm_mission_repeatable[8], tm_mission_rule[8];
static tm_mask_info masks[TM_MASKS_MAX];
const tm_mask_info *tm_masks = masks;
int tm_mask_count;
const char *const tm_mask_anim_name[TM_MASK_ANIMS] = {"idle", "run", "jump", "long_jump", "arrive"};

typedef struct { const uint8_t *p, *end; int ok; } rd;

static const uint8_t *take(rd *r, uint32_t n)
{
    const uint8_t *p = r->p;
    if (!r->ok || (uint32_t)(r->end - r->p) < n) { r->ok = 0; return 0; }
    r->p += n;
    return p;
}
static uint32_t u32(rd *r) { const uint8_t *p = take(r, 4); return p ? p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24 : 0; }
static uint16_t u16(rd *r) { const uint8_t *p = take(r, 2); return p ? (uint16_t)(p[0] | p[1] << 8) : 0; }
static uint8_t u8(rd *r) { const uint8_t *p = take(r, 1); return p ? *p : 0; }
static float f32(rd *r) { uint32_t v = u32(r); float f; memcpy(&f, &v, 4); return f; }
static void bytes(rd *r, uint8_t *out, uint32_t n) { const uint8_t *p = take(r, n); if (p) memcpy(out, p, n); }
/* u8 length, the bytes, a NUL; NULL if malformed */
static const char *str(rd *r)
{
    uint8_t len = u8(r);
    const uint8_t *s = take(r, len + 1u);
    return s && !s[len] ? (const char *)s : 0;
}

int tm_economy_load(const void *data, uint32_t size)
{
    rd r = { data, (const uint8_t *)data + size, 1 };
    tm_economy *e = &tm_eco;
    int i, j;
    const uint8_t *magic = take(&r, 8);
    if (!magic || memcmp(magic, "TMECON3", 8)) return 0;
    tm_features = u32(&r);
    e->shield_cost = u16(&r); e->shields_max = u16(&r); e->shield_secs = u16(&r); e->revive_cost = u16(&r);
    e->revive_timeout = f32(&r); e->revives_arcade = u8(&r); e->revives_story = u8(&r);
    e->chest_cost = u16(&r); e->chest_cooldown = u32(&r);
    e->roulette_coin_base = u8(&r); e->roulette_coin_min = u8(&r); e->roulette_coin_max = u8(&r);
    e->roulette_w_coins = u8(&r); e->roulette_w_shield = u8(&r); e->all_dots_reward = u16(&r);
    e->coin_chance = (int32_t)u32(&r); e->bonus_coin_chance = (int32_t)u32(&r);
    e->pw_cool = f32(&r); e->pw_cool_var = f32(&r); e->bonus_cool = f32(&r); e->bonus_cool_var = f32(&r);
    for (i = 0; i < 4; ++i) e->pw_weight[i] = (int16_t)u16(&r);
    e->score_add = u8(&r);
    for (i = 0; i < 13; ++i) { tm_wall_rgb[i][0] = u32(&r); tm_wall_rgb[i][1] = u32(&r); }
    tm_freeze_rgb = u32(&r);
    for (i = 0; i < 20; ++i) tm_level_xp[i] = u32(&r);
    tm_upgrade_count = u8(&r);
    if (!r.ok || tm_upgrade_count < 1 || tm_upgrade_count > TM_UPGRADES_MAX) return 0;
    for (i = 0; i < tm_upgrade_count; ++i) tm_upgrade_cost[i] = u16(&r);
    for (i = 0; i < 4; ++i) bytes(&r, tm_powerup_secs[i], (uint32_t)tm_upgrade_count + 1);
    for (i = 0; i < 8; ++i) for (j = 0; j < 7; ++j) tm_mission_goal[i][j] = u32(&r);
    for (i = 0; i < 8; ++i) for (j = 0; j < 7; ++j) tm_mission_reward[i][j] = u16(&r);
    bytes(&r, tm_mission_levels, 8); bytes(&r, tm_mission_repeatable, 8); bytes(&r, tm_mission_rule, 8);
    for (i = 0; i < 8; ++i)
        if (tm_mission_levels[i] < 1 || tm_mission_levels[i] > 7 || tm_mission_rule[i] > 2) return 0;
    tm_mask_count = (int)u32(&r);
    if (!r.ok || tm_mask_count < 1 || tm_mask_count > TM_MASKS_MAX) { tm_mask_count = 0; return 0; }
    for (i = 0; i < tm_mask_count; ++i) {
        tm_mask_info *m = &masks[i];
        m->name = str(&r);
        if (!m->name || !m->name[0]) { tm_mask_count = 0; return 0; }
        m->id = (int16_t)u16(&r); m->type = (int8_t)u8(&r); m->level = (int8_t)u8(&r); m->cost = u16(&r);
        bytes(&r, &m->feature[0][0], 6);
        m->custom_color = u8(&r); m->main_rgb = u32(&r);
        bytes(&r, &m->desc[0][0], 6);
        m->name_key = str(&r); m->jump_audio = str(&r);
        bytes(&r, m->frames, TM_MASK_ANIMS);
        if (!m->name_key || !m->jump_audio) { tm_mask_count = 0; return 0; }
    }
    if (!r.ok || r.p != r.end) { tm_mask_count = 0; return 0; }
    return 1;
}
