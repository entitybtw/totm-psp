/* The arcade's balance tables and mask list, loaded from the user's APK (economy.c). */
#ifndef TM_ECONOMY_H
#define TM_ECONOMY_H
#include <stdbool.h>
#include <stdint.h>

/* The original's balance data, extracted from the user's APK by the builder (builder/totm_builder/totm/economy.py ->
 * the "economy" data entry) and loaded by tm_economy_load (economy.c): DataManager getters, GameSettings,
 * MissionsSettings. */
typedef struct {
  uint16_t shield_cost, shields_max, shield_secs;      /* get_pwShieldCost, get_pwShieldsCountMax, get_pwShieldEffect */
  uint16_t revive_cost;                                /* get_reviveCost (0 during the tutorial) */
  float revive_timeout;                                /* get_reviveTimeout, seconds */
  uint8_t revives_arcade, revives_story;               /* get_revivesCountArcade / Story */
  uint16_t chest_cost;                                 /* get_spinCost */
  uint32_t chest_cooldown;                             /* get_spinCooldown, seconds */
  uint8_t roulette_coin_base, roulette_coin_min, roulette_coin_max;   /* coins = base x min..max */
  uint8_t roulette_w_coins, roulette_w_shield;         /* the box's weights (a mask: masks still locked) */
  uint16_t all_dots_reward;
  int32_t coin_chance, bonus_coin_chance;              /* x 65536 */
  float pw_cool, pw_cool_var, bonus_cool, bonus_cool_var;   /* powerup / bonus zone cooldowns, seconds */
  int16_t pw_weight[4];                                /* coin addict, freeze, magnet, score booster */
  uint8_t score_add;                                   /* get_powerupScoreAdd: the score booster's + to the multiplier */
} tm_economy;
extern tm_economy tm_eco;
/* The optional features the user's APK has (builder/totm_builder/features.py detects them from the APK's data and
 * art; an off feature's art is not in the EBOOT and its tables are neutral). */
enum { TM_FEAT_MISSIONS = 1, TM_FEAT_LEVELS = 2, TM_FEAT_WALL_SWITCHES = 4 };
extern uint32_t tm_features;
#define TM_HAS(f) ((tm_features & (f)) != 0)
/* economy.c: fills every table below from the "economy" data entry; 0 when it is malformed */
int tm_economy_load(const void *data, uint32_t size);
/* MaskFeatureType, mapped by name */
enum { TM_MF_COINS = 1, TM_MF_ADDICTS, TM_MF_FREEZES, TM_MF_MAGNETS, TM_MF_BOOSTERS, TM_MF_BONUS, TM_MF_NO_SNAKES,
       TM_MF_NO_MONKEYS };
#define TM_MASKS_MAX 128
#define TM_UPGRADES_MAX 128   /* upgrade levels; the blob and the save hold a byte */
/* a mask's animations, in the economy entry's order (builder economy.MASK_ANIMS) */
enum { TM_MASK_IDLE, TM_MASK_RUN, TM_MASK_JUMP, TM_MASK_LONG_JUMP, TM_MASK_ARRIVE, TM_MASK_ANIMS };
extern const char *const tm_mask_anim_name[TM_MASK_ANIMS];
typedef struct tm_mask_info {
  const char *name;
  int16_t id;
  int8_t type, level;                                  /* level to unlock, -1: not by level */
  uint16_t cost;
  uint8_t feature[3][2];                               /* (TM_MF_*, value) */
  uint8_t custom_color;                                /* MaskData.get_mainColor: main_rgb, else yellowColor */
  uint32_t main_rgb;                                   /* 0xRRGGBB */
  uint8_t desc[3][2];                                  /* the shop's text: (MaskFeatureType, value) -> str.char.description.<t> */
  const char *name_key;                                /* MaskData.nameKey / str.char.name.<id> */
  const char *jump_audio;                              /* MaskData.jumpAudio clip name ("" if none) */
  uint8_t frames[TM_MASK_ANIMS];                       /* frames per animation; art: res.pak mask<index>_<anim><1..n> */
} tm_mask_info;
/* MaskType */
enum { TM_MASK_DEFAULT, TM_MASK_LEVEL, TM_MASK_CHEST, TM_MASK_SUBSCRIPTION, TM_MASK_PURCHASABLE, TM_MASK_VIDEO };
extern const tm_mask_info *tm_masks;
extern int tm_mask_count;
const tm_mask_info *tm_mask_find(const char *name);   /* by name, any case; NULL if the APK has none */
extern uint32_t tm_level_xp[20];
extern int tm_upgrade_count;                           /* upgrade levels 0..tm_upgrade_count (the APK's) */
extern uint16_t tm_upgrade_cost[TM_UPGRADES_MAX];
extern uint8_t tm_powerup_secs[4][TM_UPGRADES_MAX + 1];
extern uint32_t tm_mission_goal[8][7];
extern uint16_t tm_mission_reward[8][7];
extern uint8_t tm_mission_levels[8];
extern uint8_t tm_mission_repeatable[8];
extern uint8_t tm_mission_rule[8];                     /* 0 adds up, 1 one run (at least), 2 exactly */
extern uint32_t tm_wall_rgb[13][2];                   /* GameSettings._wallColors (first, second) */
extern uint32_t tm_freeze_rgb;                       /* GameSettings._freezeColor */
#endif
