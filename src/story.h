/* Story stages on the NumPlay stage rules (the original's, verified by
 * NumPlay's bot on the Android stages), with the reference UI around them. */
#ifndef TOTM_STORY_H
#define TOTM_STORY_H
#include <stdint.h>
#include "arcade/game.h"

int story_begin(const uint8_t *cells, int w, int h, int lava, int index);
void story_restart(void);
/* dir: 0 left 1 right 2 up 3 down, -1 none (a press, like a swipe) */
void story_step(double dt, int dir);
tm_game *story_game(void);
int story_active(void);
void story_entry(int32_t *x, int32_t *y);   /* the start cell, units */
/* the shop loadout (shields, upgrades) copied into every restart */
void story_set_loadout(const tm_progress *p);
void story_use_shield(void);            /* on the next step (double tap / the PSP key) */
int story_shields(void);
void story_add_shields(int n);
int story_revive(void);                 /* back to the last landing; 0 when none left */
int story_revives_left(void);
void story_copy_missions(tm_progress *to, const tm_progress *from);
void story_end(tm_progress *out);       /* SaveGameResults: xp and missions into out */
#endif
