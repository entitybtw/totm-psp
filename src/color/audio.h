/* Tomb of the Mask: Color -- sound clips for the stage rules' hook and the
 * screen controller's moments. */
#ifndef COLOR_AUDIO_H
#define COLOR_AUDIO_H
#include <stdint.h>
#include "arcade/game.h"

void color_play(const char *name);   /* one-shot clip at pitch 1, volume 1 */
/* tm_sound_hook: the rules' events -> the package's clips */
void color_sound_hook(const tm_game *g, int snd, int32_t x, int32_t y);
#endif
