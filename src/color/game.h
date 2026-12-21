/* Tomb of the Mask: Color -- the stage rules on top of the TotM engine (src/arcade/):
 * the level data, painting, the win test, death and revive, progression.
 * No PSP calls: the host test (test/color_game_test.c) links it as is.
 * Facts: docs/research/color-format.md. */
#ifndef COLOR_GAME_H
#define COLOR_GAME_H
#include "arcade/game.h"

#define COLOR_REVIVE_COST 50   /* HMRemoteConfigValues default (color-format.md) */
/* PlayerController.ResetState(Arrive) in StartGame: opacity 0, FadeTo(1, 1 s) eased (1 - t)^2,
 * then Idle (APK 0x1ccb4b8, Update 0x1cc8dbc); engine ticks at 60 a second */
#define COLOR_ARRIVE_TICKS 60
#define COLOR_REVIVE_TIMEOUT 5.0   /* DataManager.get_reviveTimeout: a constant, seconds */
#define COLOR_REVIVES 255      /* no limit in 1.10.57 (BtnContinueCoinsPressed only pays); the uint8 cap */

/* the "levels", "palettes" and "masks" data entries (builder/totm_builder/color/extract.py); 0 if any is bad */
int color_load(const void *levels, unsigned levels_size, const void *palettes, unsigned palettes_size,
               const void *masks, unsigned masks_size);
int color_level_count(void);                 /* levels of three stages */

/* start stage 0..2 of level 0..count-1 with `coins` in the wallet */
int color_begin(int level, int stage, uint32_t coins, uint32_t seed);
void color_step(double dt, int dir);         /* dir: tm_step's (0 left 1 right 2 up 3 down), -1 none */
int color_revive(void);                      /* COLOR_REVIVE_COST coins: back to the last landing */
int color_revives_left(void);

tm_game *color_game(void);
int color_level(void);
int color_stage(void);
int color_won(void);                         /* every paintable cell painted */
int color_dead(void);
int color_painted(void);                     /* painted / paintable cells */
int color_paintable(void);
const uint8_t *color_paint_map(void);        /* w x h, y * w + x: 1 painted */
uint32_t color_paint_rgb(void);              /* traceColor = mainColors[level % 13] (0xRRGGBB) */
/* the level scale setting: Auto (0) or x1..x3 (12, 24 or 36 px a cell); a stage larger than
 * the viewport follows the player, clamped to its edges, and a stage that fits is centred.
 * Auto picks x2 when the whole stage fits the viewport at x2, otherwise x1. */
enum { COLOR_SCALE_AUTO = 0, COLOR_SCALE_X1 = 1, COLOR_SCALE_X2 = 2, COLOR_SCALE_X3 = 3 };
void color_set_scale(int scale);
int color_get_scale(void);                   /* the setting: 0 Auto, 1..3 fixed */
/* the stage in screen rows top .. bottom at the level scale; returns the pixel-perfect map
 * size actually used (1, 2 or 3) */
double color_view(int top, int bottom);
int32_t color_view_half(void);               /* half the shown viewport height, game units */
int32_t color_entry_x(void);
int32_t color_entry_y(void);
#endif
