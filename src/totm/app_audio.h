/* TotM sounds: the reference's sound names, the user's package clips and the
 * arcade sound controllers (app_audio.c). */
#ifndef TOTM_APP_AUDIO_H
#define TOTM_APP_AUDIO_H
#include "arcade/game.h"

void play_apk_pitch(const char *name, double pitch);   /* a package clip, pitch as a rate */
void play_apk(const char *name);
void play_sound(const char *name);                      /* a reference sound name */
void music(int track);                                  /* 1 Menu Music, 2 GameMusic, 3 IntroWater, 0 off */

void app_tm_sound(const tm_game *g, int snd, int32_t x, int32_t y);
void app_game_sounds(const tm_game *g, int reset);
void app_game_sounds_pause(int paused);
#endif
