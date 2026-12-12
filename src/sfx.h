/* Original Android clips, 22050 Hz mono s16 (the "sfx" data entry). */
#ifndef TOTM_SFX_H
#define TOTM_SFX_H
typedef struct { const char *name; const short *pcm; unsigned samples; } SfxClip;
extern const SfxClip *sfx_clips;
extern int sfx_count;
int sfx_open(const void *blob, unsigned size);
#endif
