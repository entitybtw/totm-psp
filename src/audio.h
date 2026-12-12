#ifndef AUDIO_H
#define AUDIO_H
void audio_init(void);
void audio_shutdown(void);
void audio_enable(int enabled);
/* A mono s16 clip at 44100 Hz, or 22050 Hz when rate22050 is set. */
void audio_play_pcm(const short *data, unsigned samples, int rate22050);
/* step: source samples per 44.1 kHz output sample (16.16); gain: 256 = full.
 * Replaying a clip that is still playing restarts it. */
void audio_play_pcm_ex(const short *data, unsigned samples, unsigned step_q16, unsigned gain_q8);
void audio_stop_pcm(const short *data);
/* Loop a clip until audio_stop_pcm; audio_set_pcm changes its gain and pauses or resumes it. */
void audio_loop_pcm(const short *data, unsigned samples, unsigned step_q16, unsigned gain_q8);
void audio_set_pcm(const short *data, unsigned gain_q8, int paused);
/* 1: hold every playing voice (the game's pause); 0: release them; -1: stop them */
void audio_hold_all(int hold);
void music_init(void);
void music_set(int track);
void music_gain(int g);   /* 0..256 volume of the current track */
void music_shutdown(void);
#endif
