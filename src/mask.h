/* mask.h -- the player's masks, all from the user's APK: the list, the shop order, unlock rules and features are
 * its MaskData (tm_masks, src/arcade/economy.c), the art its sprite lists (res.pak sprites
 * mask<index>_<anim><frame>, builder/totm_builder/assets.py _mask_sprites), the move sound its jumpAudio clip.
 * This file keeps which masks the player owns and which one is worn. */
#ifndef TOTM_MASK_H
#define TOTM_MASK_H
#include "arcade/game.h"

/* how a mask is had (MaskType):
 *   Default                      owned from the start;
 *   UnlockWithLevel              bought for its coins once the player reaches levelToUnlock;
 *   everything else              won from a chest box (the PSP has no subscription, store or video ads). */
enum { MASK_OWNED, MASK_BUY, MASK_AT_LEVEL, MASK_CHEST };

void mask_reset(void);                       /* only the Default masks owned, the first of them worn */
int mask_worn(void);                         /* index into tm_masks */
const tm_mask_info *mask_worn_info(void);    /* NULL before the economy is loaded */
int mask_owned(int i);
void mask_give(int i);
int mask_wear(int i);                        /* 0 if i is not owned */
int mask_state(int i, unsigned player_level);
int mask_chest_count(void);                  /* masks a chest box can still give */
int mask_chest_pick(int r);                  /* the r-th of them (0 .. count - 1) */

/* the res.pak sprite of mask i's animation anim (TM_MASK_*), frame counted from 0 and wrapped; the idle
 * frames stand in for an animation the APK leaves empty; -1 if there is no art */
int mask_sprite(int i, int anim, int frame);
int mask_frames(int i, int anim);
/* the worn mask drawn like the player: centred on (x, y), size (100 = 12 art pixels a cell of 12 units), turned
 * to direction (reference degrees, 90 upright), its white tinted rgb (black stays black, as in Unity) */
void mask_stamp(int i, int anim, int frame, float x, float y, float size, float direction, uint32_t rgb,
                float alpha);
/* the move clip (MaskData.jumpAudio), else "MaskDefault" */
const char *mask_clip(int i);
/* the shop's name and bonus line in the current language */
const char *mask_title(int i, char *out, int n);
const char *mask_bonus(int i, char *out, int n);

/* the save: "mask=<name>" and "ownedmasks=<name>,<name>..." (names, so a save survives another APK version) */
int mask_save(char *buf, int n);
int mask_load(const char *key, const char *v);   /* 1 if key was a mask field */
#endif
