#ifndef TOTM_LEVEL_H
#define TOTM_LEVEL_H
/* Reference Engine port, not used by the game; exercised by test-engine. */
#include <stdint.h>

typedef struct { double wall_style, wall_color, wall_brightness, lava; } LevelStyle;

/* Builds the map lists from an Android grid (bottom row first). */
int level_load_android(const uint8_t *cells, int w, int h, int android_flag, int level_index,
                       LevelStyle *style);
/* ResetMap (game) + SetupPlayer; coin_chance = 0.1 * the mask's coin value */
void level_reset_for_game(double coin_chance);
/* reference random(0.0, 1.0); provided by the front end */
double engine_random_unit(void);
#endif
