#include "sfx.h"
#include "audio.h"
#include <string.h>

const SfxClip *sfx_find(const char *name)
{
    int i;
    for (i = 0; name && i < sfx_count; ++i)
        if (!strcmp(sfx_clips[i].name, name)) return &sfx_clips[i];
    return 0;
}

unsigned sfx_gain(double volume) { return (unsigned)(96 * volume + 0.5); }

void sfx_play(const char *name, double pitch, double volume)
{
    const SfxClip *c = sfx_find(name);
    if (c && volume > 0) audio_play_pcm_ex(c->pcm, c->samples, (unsigned)(0x8000 * pitch + 0.5), sfx_gain(volume));
}
