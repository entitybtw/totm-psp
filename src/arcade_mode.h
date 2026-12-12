#ifndef TOTM_ARCADE_MODE_H
#define TOTM_ARCADE_MODE_H
#include <stdint.h>
#include "pak.h"
#include "arcade/game.h"

/* sections: the Android "sections" TextAsset blob (kept by reference). */
int arcade_mode_init(const uint8_t *sections, uint32_t size);
int arcade_mode_ready(void);
void arcade_mode_load(void);   /* Settings > Load: ARCADE.BIN again (kept if missing) */
void arcade_mode_begin(uint32_t seed);
/* hit: PSP buttons newly pressed; mx, my, down: the pointer (stage units,
 * X held) for the run's popups. Returns 0 when the player leaves to the menu. */
int arcade_mode_frame(unsigned hit, float mx, float my, int down, uint32_t dt_ms);
int arcade_mode_popup(void);   /* a pointer-driven popup (the revive) is up */
void arcade_mode_draw(const Pak *pak);
const tm_game *arcade_mode_game(void);
void arcade_mode_sound(int on);
tm_progress *arcade_mode_progress(void);
void arcade_mode_save(void);
/* ArcadeNode's BlockScore / BlockBestScore: the last run's score (0 before
 * one this session), the best, and whether that run beat the old best */
void arcade_mode_scores(unsigned *score, unsigned *best, int *record);
#endif
