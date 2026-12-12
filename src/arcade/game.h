/* Tomb of the Mask's rules: the original's numbers, from its web build (see README.md and the spec kept with the
 * reference). world.c builds the stages and the arcade's climb, player.c moves the player, things.c the rest,
 * game.c steps it all 60 times a second (the original's fixed step), progress.c is the shop, masks, missions and
 * the wheel. A tile is TT units; y goes up. */
#ifndef TM_GAME_H
#define TM_GAME_H
#include <stdbool.h>
#include <stdint.h>

#define TT 4096                  /* units in a tile (0.12 of the original's units) */
#define TM_W 64                  /* the arcade's world: two 13-wide lanes 19 void columns apart, wrapping round */
/* The original's portrait view: a 13-tile lane across 9:16 shows ~1.39 units above and below the centre
 * (derived, the camera's base orthographic size was not read). The monkeys enter 0.21 above it and hang
 * at 0.75 = 0.54 of it. */
#define TM_VIEW_HALF ((int32_t)(1.39f / 0.12f * TT + 0.5f))
#define TM_H 64                  /* ...and the rows it keeps (a ring) */
/* the run's start sound. WebGL: ShowContent's first step after its 0.3 s wait, GameHud's "Start" (the APK's
 * Start_195 gate rumble). PSP (maintainer AP1): the story stage's LevelEntry on the first step, with the fade-in */
#define TM_START_SOUND 1
/* GameHud ShowContent (WebGL 55134) waits 0.3 + 0.2 + 0.3 + 0.3 + 0.6 s, ActivateGame, then 1.0 s more before
 * GameController.CloseGates and touchesEnabled (WebGL: the gates close 2.7 s in, 14 frames at 20 fps).
 * PSP (maintainer G1, 2026-12-04: "точь в точь как в stage"): input is not held (AP1) and the gates close on
 * the story stage's own timeline from its LevelEntry (reference Display Map | Run: entry1, 12 frames over
 * TIMER 2.0..2.5 s): Gates_1..14 spread over the 30 steps from 2.0 s after TM_START_SOUND */
#define TM_GATES_CLOSE (TM_START_SOUND + 120)
#define TM_GATES_STEPS 30
/* BlinkGame's short blink: _yellowColor (1, 0.9647, 0) lerped to black at deltaTime * 5 a frame (11/12 a step)
 * until r + g + b <= 0.1, 35 steps */
#define TM_PW_BLINK 35
/* GameHudController.ProcessPowerupName: the name banner's life, 1.38 s (0.1 + 4 x 0.06 + 1 + 0.1 - 0.06) */
#define TM_PW_NAME_STEPS 83
/* PlayerController.BlinkWithColor(activeColor): mask colour -> active colour in 0.1 s, back in 0.2 s */
#define TM_NO_SHIELD_BLINK 18
/* GameController.ReadTouches: a press within dblTapTime (0.19 s, GameController..ctor) of the last one is a double
 * tap (ProcessDblTap: the shield). The hosts take a double press of X the same way */
#define TM_DBL_TAP_MS 190
/* a press of the key: 1 when it is the second within TM_DBL_TAP_MS (*left_ms: the window left, ticked by dt_ms) */
static inline int tm_dbl_tap(uint32_t *left_ms, int pressed, uint32_t dt_ms) {
  *left_ms = *left_ms > dt_ms ? *left_ms - dt_ms : 0;
  if (!pressed) return 0;
  if (*left_ms) return 1;
  *left_ms = TM_DBL_TAP_MS;
  return 0;
}
#define TM_CELLS 4608            /* also holds the biggest Android stage (60 x 70 = 4200 cells) */
#define TM_ACTORS 64
#define TM_ROTORS 8
#define TM_ROTOR_PARTS 48       /* the biggest rotor in the supported paks: 44 parts (story stage 125) */
#define TM_PLATFORMS 8
#define TM_PLAT_BRICKS 12
#define TM_SNAKES 3
#define TM_SNAKE_LINES 3
#define TM_SNAKE_LEN 24
#define TM_BALLS 6
#define TM_BALL_PATH 64
#define TM_TIMER_WALLS 12
#define TM_FX 16
#define TM_LANE 13               /* a section's width */
#define TM_GAP 19                /* the void between the arcade's lanes */

/* tiles (the original's LevelTileType) */
enum {
  T_EMPTY = 0, T_ENTER = 1, T_EXIT = 2, T_WALL = 3, T_STAR = 4, T_INNER = 5, T_DOOR = 6, T_ICE = 7, T_SPIKES = 8,
  T_CLOSE = 12, T_MONKEYS = 13, T_COIN = 19,
  T_SWITCHER = 25, T_SW_ON = 26, T_SW_OFF = 27,   /* WallSwitcher/On/Off (APK LevelTileType); not in NumPlay */ T_BALL_TRIGGER = 23, T_BALL = 24, T_DOT = 31, T_ZONE_EXIT = 43,
  T_PORTAL_H = 49, T_TRAMP_DR = 56, T_TRAMP_DL = 57, T_PORTAL_V = 61, T_TRAMP_UR = 68, T_TRAMP_UL = 69,
  T_CANNON_L = 73, T_CANNON_R = 74, T_BAT_R = 76, T_BAT_L = 77, T_PLAT_R = 78, T_PLAT_L = 79, T_SNAKE_ENTER = 80,
  T_CANNON_U = 85, T_BAT_U = 88, T_BAT_D = 89, T_PLAT_U = 90, T_PLAT_D = 91, T_CANNON_D = 97, T_MSPIKES = 98,
  T_FISH = 102, T_ROTOR_CW = 109, T_ROTOR_CCW = 110, T_TEETH_R = 113, T_BONUS_WALL = 114, T_TEETH_L = 115,
  T_TIMER_WALL = 121, T_ADDICT = 145, T_FREEZE = 146, T_MAGNET = 147, T_BOOST = 148,
  T_BRICK = 200,                 /* a wall made later (close bricks, the zone's bricks): drawn on its own */
  T_TRIGGER = 201                /* a monkey or snake trigger's cell once its coin is taken (nothing to draw) */
};

enum { PW_SHIELD, PW_ADDICT, PW_FREEZE, PW_MAGNET, PW_BOOST, PW_COUNT, PW_NONE = 6 };
enum { MODE_ARCADE, MODE_STAGE };
enum { ST_ARRIVE = 1, ST_IDLE, ST_JUMP, ST_LONG, ST_RUN };   /* the player's look (PlayerState) */
enum { BONUS_NONE, BONUS_RUN, BONUS_PIPES };
enum { A_NONE, A_BAT, A_BULLET, A_ROCK, A_MONKEY, A_SPIKESM, A_MTRIGGER, A_STRIGGER, A_PULL };   /* A_PULL: a dot or
                                                                                          coin the magnet pulls */
enum { FX_LANDING = 1, FX_DOT, FX_COIN, FX_POWER, FX_ICE /* dx 1: freeze-coloured particles */, FX_PORTAL, FX_BANG, FX_DEATH, FX_JUMP, FX_BRICK,
       FX_CANNON, FX_SHOT,    /* CannonAttackEffect, BulletBangEffect (dx, dy: the shot's way) */
       FX_ROCK,               /* RockController.OnRemove: IceDestroyEffect in green (dx 1: freeze colour) */
       FX_BAT };              /* BatController.OnRemove: the same, its particles green to activeColor */

/* what the save keeps (save.c): the original's PlayerPrefs that matter */
typedef struct {
  uint32_t coins, best, xp;            /* xp: the original's allScore (all the points ever made) */
  uint32_t chest_wait;                 /* seconds of play before the next free chest */
  uint8_t stars[200];                  /* best stars per stage */
  uint8_t dots_paid[25];               /* a stage's all-dots reward taken, a bit per stage */
  uint8_t reached;                     /* the last stage unlocked (0..199) */
  uint8_t mask, shields, upgrades[4];  /* upgrades: coin addict, freeze, magnet, score booster */
  uint16_t masks;                      /* masks bought, a bit each (Travelboy always) */
  uint8_t mission_type[3], mission_index[3];
  uint32_t mission_progress[3];
  uint8_t missions_done[8];            /* a bit per level done, per mission type */
  uint16_t wheel_plays;
  uint8_t chest_free;                  /* the first chest is free */
  uint8_t max_zone;
  uint8_t guide;                       /* first-run guides read: 1 the arcade, 2 the stages */
  uint8_t spare[3];
} tm_progress;

typedef struct { int32_t x, y; } tm_pt;

typedef struct {
  uint8_t type, frozen, state, frame;
  int8_t dx, dy;                       /* direction */
  int16_t timer, wait;
  int32_t x, y;                        /* centre, in units */
  int32_t v;                           /* rocks: falling speed (the original's units a second, x 65536);
                                          monkeys: their sway; bats: a step's fraction */
  int32_t aux;                         /* monkeys: height above the view; spikes M: its trap's side */
} tm_actor;

typedef struct {
  uint8_t active, ccw, count, turning;
  uint8_t turns;                       /* quarter turns made (RotorIcon keeps them; the view needs the parity) */
  int16_t timer;                       /* steps into a turn (it takes 7) */
  int32_t x, y;                        /* its cell */
  int8_t px[TM_ROTOR_PARTS], py[TM_ROTOR_PARTS];
  uint8_t tile[TM_ROTOR_PARTS], look[TM_ROTOR_PARTS];
  uint8_t under[TM_ROTOR_PARTS], under_look[TM_ROTOR_PARTS];   /* what a part covers (an exit, a coin: not the
                                                                  rotor's, they stay when it turns on) */
} tm_rotor;

typedef struct {
  uint8_t active, count, frame, frame_timer;
  int8_t dx, dy;
  int16_t wait;
  int32_t x, y;                        /* its origin in units; bricks at origin + (bx, by) cells */
  int8_t bx[TM_PLAT_BRICKS], by[TM_PLAT_BRICKS];
} tm_platform;

typedef struct {
  int32_t x, y;                        /* the wall it comes out of */
  int8_t dx, dy;
  uint8_t n;                           /* open[i]: the cell i+1 from the wall is open */
  uint8_t open[TM_SNAKE_LEN];
} tm_snake_line;

typedef struct {
  uint8_t active, frozen, line, lines, frame, frame_timer;
  int16_t delay;                       /* warning steps before it moves */
  int32_t q;                           /* how far its head has gone along the line, units */
  int32_t end;                         /* how far it goes */
  tm_snake_line l[TM_SNAKE_LINES];
} tm_snake;

typedef struct {
  uint8_t active, awake, n, next;
  uint8_t frame, frame_timer;          /* LightBallController: lightning_1..3 at 10 fps once awake */
  uint8_t lit;                         /* _spritesActive shown (set when the first 0.3 s delay ends) */
  int16_t wait;
  int32_t speed;                       /* units a step */
  int32_t x, y, home_x, home_y, trig_x, trig_y;
  tm_pt path[TM_BALL_PATH];
} tm_ball;

/* TimerWallController: left > 0 solid (steps left), else passable since step idle_tick (OnReset or the
 * moment it went passable: its sprites loop restarts there) */
typedef struct { int32_t x, y; int16_t left; uint32_t idle_tick; } tm_timer_wall;

typedef struct {
  /* the world */
  uint8_t mode, lane, bonus;           /* bonus: BONUS_* while in a bonus zone */
  int16_t stage;
  int16_t w, h;                        /* a stage's size; the arcade: TM_W x TM_H, rows in a ring */
  int32_t ring_top;                    /* the arcade: one past the highest row made */
  int32_t lane_base[2];                /* the arcade: the lowest row made in each lane (below it: wall) */
  uint8_t tile[TM_CELLS];
  uint8_t look[TM_CELLS];              /* walls: style 0..6 (3 bits), section's bottom row 8, top row 16, the arcade's
                                          seam rule 64; ice and close bricks: their coin roll won 32 */
  /* the player */
  int32_t x, y;                        /* centre, in units */
  int8_t dx, dy;                       /* moving direction (0, 0: standing) */
  uint8_t face;                        /* the wall it rests against: 0 below, 1 right, 2 above, 3 left */
  uint8_t pstate, anim;                /* ST_*; frame periods since the state began, 1..n after the first (tm_mask_frame) */
  int16_t anim_timer;
  int8_t buf_dx, buf_dy, buf_timer;    /* a dash pressed while moving, for 6 steps */
  uint8_t skip, running, run_go, alive;
  int8_t ride;                         /* the platform it rides + 1, or -(rotor + 1) */
  uint32_t step_acc;
  int32_t prev_x, prev_y;              /* the last landing (revives and shield bounces) */
  uint8_t prev_face, bounce;           /* bounce: flying back to prev after a shield hit */
  int32_t trail;                       /* length of the dash trail, units */
  int16_t blink;                       /* steps left of the player's "none left" BlinkWithColor (TM_NO_SHIELD_BLINK) */
  int16_t pw_blink;                    /* steps left of the game's yellow blink on a powerup on / off */
  uint8_t pw_name;                     /* the powerup whose name banner is up + 1, or 0 */
  int16_t pw_name_t;                   /* steps since that banner started (restarts on each ActivatePowerup) */
  int16_t in_x[4], in_y[4];            /* the close bricks and timer walls it is in (in_n of them) */
  uint8_t in_n;
  uint8_t rest_on;                     /* it stands against the closed timer wall at rest_x, rest_y */
  int16_t rest_x, rest_y;
  int32_t tramp_cell, portal_cell;     /* the tramplin/portal it is inside (index + 1), so it fires once */
  int32_t switcher_cell;               /* the wall switcher it is inside (index + 1): OnTriggerEnter2D once */
  /* things */
  tm_actor a[TM_ACTORS];
  tm_rotor rotor[TM_ROTORS];
  tm_platform plat[TM_PLATFORMS];
  tm_snake snake[TM_SNAKES];
  tm_ball ball[TM_BALLS];
  tm_timer_wall tw[TM_TIMER_WALLS];
  tm_snake_line sline[6];              /* a stage's snakes, waiting for their triggers */
  /* timers (steps) */
  uint32_t tick;
  int16_t t_cannon, t_fish, t_rotor;
  /* FishController (all fishes share GameController's DoFishesShot, so one state): fish_attack = its attackTimer
   * (0.8 s), fish_anim 0 = the idle sprites fish_hedgehog_1..4, 1 = the attack ones; fish_frame their index,
   * stepped every fish_frame_timer (0.1 s); fish_spikes = FishSpikes active; fish_green = the attack's
   * _greenColor tint (else the wall colour); fish_frozen = the freeze state last seen; fish_off counts to
   * PlayShotFishesOut (0.7 s after the shot), fish_vol = the shot's volume (GameController offset 700, 0..255) */
  int16_t fish_attack, fish_frame, fish_frame_timer, fish_off;
  uint8_t fish_anim, fish_spikes, fish_green, fish_frozen, fish_vol;
  uint8_t fish_inside;                 /* the player was inside a FishSpikes trigger last step */
  /* the lava */
  uint8_t lava_on, lava_back, reviving;
  int32_t lava_y;                      /* its top, units (and lava_sub 256ths) */
  int32_t lava_sub;
  int32_t lava_speed, lava_max;        /* the original's units a second, x 2^24 (0: no lava) */
  /* powerups */
  int32_t pw_time[PW_COUNT], pw_full[PW_COUNT];
  uint8_t pw_next;                     /* the next one to place (PW_NONE: none waiting) */
  uint8_t pw_bar[2];                   /* HUD NodeBars slots, left / right: the powerup shown (PW_NONE: free) */
  int32_t pw_cooldown;                 /* steps; counts while > 0 */
  int16_t addict_left;                 /* coin addict: spots still to turn into coins */
  uint8_t pw_spot;                     /* a powerup was put in a section, at row pw_spot_y */
  int32_t pw_spot_y;
  uint8_t mult;                        /* the score multiplier: the level, +5 boosted */
  /* the run */
  uint32_t score;
  uint16_t coins, dots, dots_all, stars, stars_all;
  uint8_t revives, used_revive, played;
  /* the arcade's maker (GameController) */
  uint8_t zone, zone_len, in_zone, zone_changed;
  uint8_t zone_snd_timer;              /* PlayerController field 272: New_zone_landing 1.2 s after New_zone */
  /* wall switches (WallSwitcherController / WallSwitchController, all in step): the switchers' state;
   * the sprite index of the switchers (0 on .. 3 off), of the cells now on (T_SW_ON) and now off
   * (T_SW_OFF; 6 = hidden); the ticks to the next 20 fps frame */
  uint8_t sw_on, sw_frame, sw_frame_on, sw_frame_off, sw_timer;
  uint8_t style, styles[4];            /* wall style now; the order of styles 1..4 */
  uint8_t colors, color_order[13];     /* the colour pair now; the pairs' order */
  uint8_t slot_type[6], chances[6];    /* the zone's six section slots and their weights */
  uint8_t bonus_count, bonus_len, bonus_active, bonus_left;
  uint8_t want_platforms, want_tramplins, want_portals, want_bonus, snake_mode, snakes_left;
  uint8_t zone_monkeys, zone_platforms, zone_snakes;
  int32_t cd_platforms, cd_tramplins, cd_portals, cd_bonus, cd_monkeys, cd_snakes;   /* steps */
  int32_t snake_y;                     /* the snake lines start above this row (units) */
  int32_t build_y;                     /* the next section's bottom row */
  int16_t lane_x;                      /* the lane's first column */
  uint16_t order[517];                 /* each type's sections in their "stack" order (used ones go to the back) */
  /* the mask's effects */
  int32_t coin_chance, bonus_coin_chance;   /* x 65536 */
  int32_t pw_cool, pw_cool_var, bonus_cool, bonus_cool_var;   /* steps */
  int16_t pw_weight[5];
  uint8_t no_snakes, no_monkeys;
  /* the view */
  int32_t cam_x, cam_y;                /* the view's centre, units */
  int32_t view_half;                   /* the shown view's half height, units (TM_VIEW_HALF unless the host
                                          sets it): the monkeys hang from its top edge */
  int32_t cam_slide_speed, cam_target_x, cam_lead;
  uint8_t cam_slide;
  int32_t cam_ease;                    /* x 1024: grows to 1 in a second after each landing */
  /* the last GameController.ShakeGame: amplitude in tenths of a degree, rot = the smooth
   * swinging one (death), else the jolt (+a for 0.03a s, -a, 0); shake_tick its step */
  uint8_t shake_amp, shake_rot;
  uint32_t shake_tick;
  int16_t gate_frame;                  /* the arcade's gates: frame of their closing (TM_GATES_CLOSE, TM_GATES_STEPS) */
  int16_t color_wait;                  /* steps until the zone's new colours */
  int16_t cannon_flash;                /* steps the cannons show their shot */
  /* effects (drawn only) */
  tm_actor fx[TM_FX];
  /* what happened, for the screens */
  uint8_t ev_dead, ev_won, ev_zone, ev_power, ev_reward;
  uint32_t rng;
  tm_progress p;
  const struct tm_mask_info *mask;     /* PSP port: the worn mask's APK data (kept by tm_start; NULL: none) */
} tm_game;

/* The original's balance data, extracted from the user's APK by the builder (builder/totm_builder/economy.py ->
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

/* PSP port: called for every effect (FX_*), so the front end can play sounds. */
extern void (*tm_fx_hook)(uint8_t kind);
/* PSP port: the moments the reference plays a sound, at (x, y) in units */
enum {
  TS_MOVE = 1, TS_STOP, TS_DOT, TS_COIN, TS_STAR, TS_POWER, TS_ICE, TS_TELEPORT, TS_TRAMP, TS_DIE, TS_EXIT,
  TS_DOOR, TS_BAT, TS_ARROW, TS_TRAP_ON, TS_TRAP_OFF, TS_MONKEY_SHOW, TS_MONKEY_HIDE, TS_MONKEY_BALL,
  TS_FISH_ATTACK, TS_FISH_OFF, TS_ROTOR, TS_SNAKE_APPEAR, TS_SNAKE_RUN, TS_MBLOCK, TS_BALL, TS_BRICK,
  TS_BALL_STOP,           /* LightBallController.stopAudio, quieter with the player's distance */
  TS_ZONE, TS_ZONE_LAND,  /* WebGL PlayerController New_zone (ChangeZone), New_zone_landing */
  TS_START,               /* the arcade run's GameHud "Start" (TM_START_SOUND) */
  TS_SWITCH,              /* PlayerController StoneStart at pitch 1.8 on a wall switcher */
  TS_TIMER_ON,            /* TimerWallController.ActivateWall: openAudio (Locked_cube_open), the wall goes solid */
  TS_TIMER_OFF,           /* TimerWallController.OnUpdate: closeAudio (Locked_cube), passable again */
  TS_PW_ON,               /* WebGL ActivatePowerup audioClips: TS_PW_ON + PW_SHIELD .. PW_BOOST on, */
  TS_PW_OFF = TS_PW_ON + PW_COUNT,   /* Powerup_Off when one ends */
  TS_PW_NONE              /* the shield key with no shield left */
};
extern void (*tm_sound_hook)(const tm_game *g, int snd, int32_t x, int32_t y);
/* tests: when set and it returns true, it picks the arcade's next section instead of
   GetNextSectionIndex (type SEC_*, index into g->order of that type, mirrored) */
extern bool (*tm_section_hook)(tm_game *g, int *type, int *index, bool *inverted);

void tm_new_progress(tm_progress *p);
bool tm_progress_ok(const tm_progress *p);
unsigned tm_level(uint32_t xp);
uint32_t tm_rand(tm_game *g);
int tm_range(tm_game *g, int lo, int hi);             /* Random.Range(lo, hi): lo..hi-1 */

void tm_start(tm_game *g, int stage, uint32_t seed);  /* stage -1: the arcade */
/* PSP port: an Android stage's cells and lava (hundredths of a unit a second) for tm_start */
void tm_set_stage_source(const uint8_t *cells, int w, int h, int lava);
int tm_stage_lava(void);
void tm_step(tm_game *g, int dir, bool shield);        /* dir 0 left 1 right 2 up 3 down, -1 none */
void tm_end_run(tm_game *g);                           /* the run's results into the progress */
bool tm_revive(tm_game *g);                            /* 200 coins: back to the last landing */
int tm_revives_left(const tm_game *g);
uint8_t tm_tile(const tm_game *g, int x, int y);
uint8_t tm_look(const tm_game *g, int x, int y);
bool tm_wallish(uint8_t t);
bool tm_solid_tile(uint8_t t);                         /* the Wall layer: stops a light ball */
bool tm_solid(const tm_game *g, int x, int y);
bool tm_timer_wall_on(const tm_game *g, int x, int y);
int tm_cell(int32_t u);                                /* the cell of a coordinate in units */
bool tm_standing(const tm_game *g);
int tm_mask_anim(const tm_game *g);                    /* the player's TM_MASK_* list for its state (UpdatePlayerState) */
int tm_mask_frame(const tm_game *g);                   /* the frame of that list shown now, from 0 (UpdateFrames) */
int32_t tm_lava_shown(const tm_game *g);              /* the lava's top as drawn, units */

/* the shop, masks, missions and the wheel (progress.c) */
bool tm_buy_shield(tm_progress *p);
bool tm_buy_upgrade(tm_progress *p, int which);
bool tm_mission_ready(const tm_progress *p, int slot);
uint32_t tm_mission_goal_of(const tm_progress *p, int slot);
uint32_t tm_mission_shown(const tm_progress *p, int slot);
bool tm_claim_mission(tm_progress *p, int slot, uint32_t *rng);
void tm_mission_add(tm_progress *p, int type, uint32_t amount);
void tm_mission_new_run(tm_progress *p);
void tm_mission_credit_stages(tm_progress *p, uint32_t cleared);   /* PSP: type 0 from stages already cleared */
bool tm_chest_free(const tm_progress *p);
int tm_mission_kind(int type);                         /* 0 adds up, 1 one run (at least), 2 exactly */
typedef struct {
  int32_t angle;                       /* the wheel's turn, 1024ths of a degree (it turns the negative way) */
  int32_t speed;                       /* 65536ths of a degree a step */
  int delay;                           /* steps before it slows */
  int peg, peg_angle;                  /* stopping on a peg: it rolls back */
  int sector, kind, amount;            /* the result: sector 0..7; kind 0 coins, 1 a mask, 3 a shield */
  bool spinning, done;
} tm_wheel;
/* RouletteContent: sector i's (kind, value): 0 coins x roulette_coin_base, 1 a box, 3 a shield */
extern const uint8_t tm_wheel_content[8][2];
#define TM_CHEST_COST (tm_eco.chest_cost)
#define TM_CHEST_WAIT ((long long)tm_eco.chest_cooldown)   /* seconds between free chests (the reference app counts real time) */
bool tm_wheel_start(tm_progress *p, tm_wheel *w, uint32_t *rng);   /* false: no free chest and too few coins */
void tm_wheel_step(tm_progress *p, tm_wheel *w, uint32_t *rng);
#endif
