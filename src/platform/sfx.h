/* Original Android clips, 22050 Hz mono s16 (the "sfx" data entry). */
#ifndef TOTM_SFX_H
#define TOTM_SFX_H
typedef struct { const char *name; const short *pcm; unsigned samples; } SfxClip;
extern const SfxClip *sfx_clips;
extern int sfx_count;
int sfx_open(const void *blob, unsigned size);
/* a clip by name; 0 when the package has none or name is 0 */
const SfxClip *sfx_find(const char *name);
/* audio_play_pcm_ex's gain for a volume of 0..1: 96 at 1, the clips' level at 22050 Hz */
unsigned sfx_gain(double volume);
/* a clip at a pitch (1 = as is, the 22050 Hz step) and a volume (0..1); nothing at volume 0 */
void sfx_play(const char *name, double pitch, double volume);
#endif
