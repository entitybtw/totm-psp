#include <pspkernel.h>
#include <pspaudio.h>
#include <string.h>
#include "audio.h"

#define BLOCK 256          /* ~5.8 ms per buffer at 44.1 kHz: low latency */
#define VOICES 8
/* pos and step: 16.16 fixed point in source samples per output sample (44.1 kHz);
 * pos is 64-bit: a 32-bit 16.16 position wrapped past 65535 source samples and
 * replayed longer clips (LevelEntry, 77542 samples) from the start forever */
/* loop: wraps to the start at the end; paused: kept but neither heard nor advanced;
 * held: the same, set by audio_hold_all for the game's pause (independent of paused) */
typedef struct { const short *data; unsigned long long pos; unsigned len, step, gain, age; char loop, paused, held; } Voice;
static Voice voices[VOICES];
static unsigned voice_age;
static short output[2][BLOCK * 2] __attribute__((aligned(64)));
static volatile int active;
static int effects_enabled = 1;
static int thread_id = -1, channel = -1, lock_id = -1;
extern int music_sample(void);

static int mixer(SceSize args, void *arg)
{
    int buffer = 0;
    (void)args; (void)arg;
    while (active) {
        int i, v;
        sceKernelWaitSema(lock_id, 1, 0);
        for (i = 0; i < BLOCK; i++) {
            int sample = music_sample() / 3;
            for (v = 0; v < VOICES; v++) {
                Voice *p = &voices[v];
                unsigned at;
                int s0, s1, f;
                if (!p->data || p->paused || p->held) continue;
                at = (unsigned)(p->pos >> 16);
                if (at >= p->len && p->loop) p->pos -= (unsigned long long)p->len << 16, at -= p->len;
                if (at >= p->len) { p->data = 0; continue; }
                /* linear interpolation between neighbouring source samples */
                s0 = p->data[at];
                s1 = at + 1 < p->len ? p->data[at + 1] : p->loop ? p->data[0] : 0;
                f = (int)(p->pos & 0xFFFF);
                s0 += ((s1 - s0) * f) >> 16;
                sample += (s0 * (int)p->gain) >> 8;
                p->pos += p->step;
            }
            /* soft knee above 24000 instead of hard clipping */
            if (sample > 24000) sample = 24000 + (sample - 24000) / 4;
            if (sample < -24000) sample = -24000 + (sample + 24000) / 4;
            if (sample > 32767) sample = 32767;
            if (sample < -32768) sample = -32768;
            output[buffer][i * 2] = output[buffer][i * 2 + 1] = (short)sample;
        }
        sceKernelSignalSema(lock_id, 1);
        sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, output[buffer]);
        buffer ^= 1;
    }
    return 0;
}

/* a free voice, else the one started longest ago (the newest sound wins) */
static int pick_voice(void)
{
    int i, best = 0;
    for (i = 0; i < VOICES; i++) if (!voices[i].data) return i;
    /* a looping voice is only taken when nothing else can be */
    for (i = 1; i < VOICES; i++)
        if (voices[best].loop || (!voices[i].loop && voices[i].age < voices[best].age)) best = i;
    return best;
}

static void start_voice(int i, const short *data, unsigned samples, unsigned step, unsigned gain)
{
    voices[i].data = data; voices[i].pos = 0; voices[i].len = samples;
    voices[i].step = step; voices[i].gain = gain; voices[i].age = ++voice_age;
    voices[i].loop = voices[i].paused = voices[i].held = 0;
}

void audio_init(void)
{
    lock_id = sceKernelCreateSema("audio_lock", 0, 1, 1, 0);
    if (lock_id < 0) return;
    channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO);
    if (channel < 0) { sceKernelDeleteSema(lock_id); lock_id = -1; return; }
    active = 1;
    thread_id = sceKernelCreateThread("audio_mixer", mixer, 0x18, 0x4000, 0, 0);
    if (thread_id < 0 || sceKernelStartThread(thread_id, 0, 0) < 0) {
        if (thread_id >= 0) sceKernelDeleteThread(thread_id);
        thread_id = -1; active = 0;
        sceAudioChRelease(channel); channel = -1;
        sceKernelDeleteSema(lock_id); lock_id = -1;
    }
}

void audio_shutdown(void)
{
    active = 0;
    if (thread_id >= 0) { sceKernelWaitThreadEnd(thread_id, 0); sceKernelDeleteThread(thread_id); }
    if (channel >= 0) sceAudioChRelease(channel);
    if (lock_id >= 0) sceKernelDeleteSema(lock_id);
    lock_id = -1;
    thread_id = channel = -1;
}

void audio_play_pcm_ex(const short *data, unsigned samples, unsigned step_q16, unsigned gain_q8)
{
    int i;
    if (!active || !effects_enabled || !data || !samples || !step_q16) return;
    if (sceKernelWaitSema(lock_id, 1, 0) < 0) return;
    /* the same clip again restarts its voice instead of stacking a copy on top
     * (a row of dots would otherwise pile up into a loud buzz) */
    for (i = 0; i < VOICES; i++) if (voices[i].data == data) break;
    if (i == VOICES) i = pick_voice();
    start_voice(i, data, samples, step_q16, gain_q8);
    sceKernelSignalSema(lock_id, 1);
}

/* play a clip over and over until audio_stop_pcm (restarted if already playing) */
void audio_loop_pcm(const short *data, unsigned samples, unsigned step_q16, unsigned gain_q8)
{
    int i;
    if (!active || !effects_enabled || !data || !samples || sceKernelWaitSema(lock_id, 1, 0) < 0) return;
    for (i = 0; i < VOICES; i++) if (voices[i].data == data) break;
    if (i == VOICES) i = pick_voice();
    start_voice(i, data, samples, step_q16, gain_q8);
    voices[i].loop = 1;
    sceKernelSignalSema(lock_id, 1);
}

/* the gain and pause state of the voice playing this clip, if any */
void audio_set_pcm(const short *data, unsigned gain_q8, int paused)
{
    int i;
    if (!active || !data || sceKernelWaitSema(lock_id, 1, 0) < 0) return;
    for (i = 0; i < VOICES; i++)
        if (voices[i].data == data) voices[i].gain = gain_q8, voices[i].paused = paused != 0;
    sceKernelSignalSema(lock_id, 1);
}

/* SoundController.PauseAllSounds / ResumeAllSounds: hold every voice now
 * playing (sounds started later play normally), release them, or drop the
 * held ones (the game was left or restarted instead of resumed) */
void audio_hold_all(int hold)
{
    int i;
    if (!active || sceKernelWaitSema(lock_id, 1, 0) < 0) return;
    for (i = 0; i < VOICES; i++) {
        if (hold > 0) voices[i].held = voices[i].data != 0;
        else if (voices[i].held) { voices[i].held = 0; if (hold < 0) voices[i].data = 0; }
    }
    sceKernelSignalSema(lock_id, 1);
}

/* silence the voice playing this clip, if any (a looped counter's stop) */
void audio_stop_pcm(const short *data)
{
    int i;
    if (!active || !data || sceKernelWaitSema(lock_id, 1, 0) < 0) return;
    for (i = 0; i < VOICES; i++) if (voices[i].data == data) voices[i].data = 0;
    sceKernelSignalSema(lock_id, 1);
}

void audio_play_pcm(const short *data, unsigned samples, int rate22050)
{
    /* 22050 Hz clips (the reference build's, levelled by tools/totm_assets.py):
     * half a source sample per output sample, at 3/8 gain; 44.1 kHz at half */
    audio_play_pcm_ex(data, samples, rate22050 ? 0x8000 : 0x10000, rate22050 ? 96 : 128);
}

void audio_enable(int enabled) { effects_enabled = enabled != 0; }
