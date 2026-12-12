/* Music is recorded ahead on a low-priority producer.  The audio feeder only
 * reads a fixed PCM ring, so it never performs Vorbis decoding or file I/O. */
#include <pspkernel.h>
#include <string.h>
#define STB_VORBIS_NO_STDIO
#include "../tools/vendor/stb_vorbis.c"
#include "audio.h"

#include "data.h"
#define RING 32768
static short ring[RING];
static volatile unsigned read_pos, write_pos;
static volatile unsigned skip_to;      /* a new track: the feeder drops what was recorded before */
static volatile int requested, running;
static volatile int gain = 256;        /* 0..256, music_gain; music_set restores full */
static int thread_id = -1;

static int produce(SceSize args, void *arg)
{
    stb_vorbis *decoder = 0;
    int current = 0, error;
    short pcm[512];
    (void)args; (void)arg;
    while (running) {
        int want = requested, n, i;
        if (want != current) {
            if (decoder) stb_vorbis_close(decoder);
            decoder = 0; current = want;
            skip_to = write_pos;           /* the old track's samples still in the ring go */
            if (want > 0 && want <= 3) {
                /* 1 menu, 2 game, 3 the logo jingle (data entries, Vorbis) */
                DataBlob b = data_get(want == 1 ? "music_menu.ogg" : want == 2 ? "music_game.ogg" : "music_logo.ogg");
                if (b.ptr) decoder = stb_vorbis_open_memory(b.ptr, (int)b.size, &error, 0);
            }
        }
        if (!decoder || write_pos - read_pos > RING - 1024) {
            sceKernelDelayThread(5000); continue;
        }
        n = stb_vorbis_get_samples_short_interleaved(decoder, 1, pcm, 512);
        if (!n) { stb_vorbis_seek_start(decoder); continue; }
        for (i = 0; i < n; i++) ring[(write_pos + i) & (RING - 1)] = pcm[i];
        __asm__ volatile("" ::: "memory");
        write_pos += n;
    }
    if (decoder) stb_vorbis_close(decoder);
    return 0;
}

/* Called only by the 44.1 kHz feeder; each 22.05 kHz sample is played twice. */
int music_sample(void)
{
    static int repeat, last;
    if (!requested) return 0;
    if (repeat) { repeat = 0; return last; }
    if ((int)(skip_to - read_pos) > 0) read_pos = skip_to;
    if (read_pos == write_pos) return 0;
    last = ring[read_pos & (RING - 1)] * gain >> 8;
    __asm__ volatile("" ::: "memory");
    read_pos++;
    repeat = 1;
    return last;
}

void music_init(void)
{
    running = 1;
    thread_id = sceKernelCreateThread("music_decode", produce, 0x30, 0x10000, 0, 0);
    if (thread_id < 0 || sceKernelStartThread(thread_id, 0, 0) < 0) {
        if (thread_id >= 0) sceKernelDeleteThread(thread_id);
        thread_id = -1; running = 0;
    }
}
void music_set(int track)
{
    if (track >= 0 && track <= 3) { requested = track; gain = 256; }
}
void music_gain(int g) { gain = g < 0 ? 0 : g > 256 ? 256 : g; }
void music_shutdown(void)
{
    running = 0;
    if (thread_id >= 0) { sceKernelWaitThreadEnd(thread_id, 0); sceKernelDeleteThread(thread_id); }
    thread_id = -1;
}
