/* The Sounds sprite of the reference project and the arcade sound controllers
 * (pickup pitch runs, the snake's move loop), rewritten in C. */
#include "app_audio.h"
#include "app.h"
#include "host.h"
#include "engine.h"
#include "platform/sfx.h"
#include "platform/audio.h"
#include "arcade/game.h"
#include "common/mask.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ sounds (Sounds sprite) */
/* The reference's sound names -> clips of the user's package (the "sfx" entry).
 * PlayerMove is MaskDefault, now and then the worn mask's clip (mask_clip). ASSUMPTION (R2): matched by
 * name, not yet checked against the runtime controllers or by ear; AllDotsCollected
 * has no package clip and stays silent. Resume3..1 are played by t_resume. */
static const char *const sound_map[][2] = {
    {"Resume0", "PopUp"}, {"BatBounce", "Bat_2"}, {"FishBig", "Hedgehogfish_attack"},
    {"FishSmall", "Hedgehogfish_off"}, {"Arrow", "Cannon"}, {"PlayerStop", "Landing"},
    {"TrapON", "Spikesinwalls_on_off"}, {"TrapOFF", "Spikesinwalls_on_off"},
    {"TrampolineBounce", "Tramplin"}, {"Teleporter", "Portal"}, {"Dot", "Coin_3"},
    {"Coin", "Coin_1"}, {"Star", "Star_pick_up"}, {"Ice", "Ice"}, {"MBlockBounce", "Platform"},
    {"MonkeyShow", "Monkey_in"}, {"MonkeyHide", "Monkey_out"}, {"MonkeyBall", "Monkey_stone_drop"},
    {"BuzzsawStart", "Rotator"}, {"BuzzsawDie", "Rotator"}, {"PlayerDie", "Death"},
    {"PlayerWin", "Win"}, {"Star1", "1_star"}, {"Star2", "2_star"}, {"Star3", "3_star"},
    {"DotProgress", "Score_count"}, {"SnakeRun", "Snake_start"}, {"SnakeAppear", "Snake_prestart"},
    {"SnakeMove", "Snake_move"}, {"Buy", "Buy"}, {"LevelEntry", "Start"}, {"PopUpShow", "PopUp"},
    {"PopUpHide", "PopUp"}, {"UIClick", "Button_2"}
};

#ifdef TOTM_BOOT_TEST
#include <pspdebug.h>
#include <pspiofilemgr.h>
int sceIoDevctl(const char *dev, unsigned int cmd, void *indata, int inlen, void *outdata, int outlen);
#endif

static void log_apk(const char *name)
{
#ifdef TOTM_BOOT_TEST
    char m[64]; int n = snprintf(m, sizeof m, "SND apk:%s %.2f\n", name, A.TIMER); sceIoDevctl("emulator:", 2, m, n, 0, 0);
#else
    (void)name;
#endif
}

/* a clip of the user's package (the "sfx" entry), at a volume of 0..1 */
static void play_apk_ex(const char *name, double pitch, double volume)
{
    log_apk(name);
    if (app_setting("effects")) sfx_play(name, pitch, volume);
}

void play_apk_pitch(const char *name, double pitch) { play_apk_ex(name, pitch, 1); }
void play_apk(const char *name) { play_apk_pitch(name, 1); }

/* PlayerController field 0x214: the moves left before the mask's own move clip can play
 * (5 when the player is made; app_game_sounds resets it with every stage and run) */
static int move_count = 5;

/* a reference sound with a pitch effect (10 per semitone) */
static void engine_sound_pitch(const char *name, double pitch)
{
    unsigned i;
    if (!strcmp(name, "PlayerMove")) {
        /* Sounds sprite: PlayerMove gets a random pitch effect of 0..10 x 5. The clip is
         * PlayerController.JumpWithDirection's: its own jumpAudio (MaskDefault) while the
         * counter is above 0 or Random.Range(0, 10) != 0 (counter - 1), else the worn mask's
         * jumpAudio and the counter back to 10 */
        const char *clip = "MaskDefault";
        if (move_count > 0 || engine_random_int(0, 9) != 0) --move_count;
        else clip = mask_clip(mask_worn()), move_count = 10;
        play_apk_pitch(clip, pow(2.0, (pitch + 5.0 * engine_random_int(0, 10)) / 120.0));
        return;
    }
    for (i = 0; i < sizeof sound_map / sizeof sound_map[0]; ++i)
        if (!strcmp(sound_map[i][0], name)) {
            play_apk_pitch(sound_map[i][1], pow(2.0, pitch / 120.0));
            return;
        }
    log_apk(name);   /* no package clip */
}

void engine_sound(const char *name) { engine_sound_pitch(name, 0); }
void play_sound(const char *name) { engine_sound_pitch(name, 0); }

/* WebGL PlayerController pickup pitch runs (fields 204/208 coin + scull, 212/216 dot,
 * 220/224 ice): each pickup adds 0.02 to the pitch before playing and restarts a
 * 0.1 s timer; Update puts the pitch back to 1 when the timer runs out. The same
 * PlayerController runs the stages, so they rise too. Returns a pitch effect. */
static double pickup_pitch(const tm_game *g, int snd)
{
    static float pitch[3] = {1, 1, 1};
    static uint32_t last[3];
    int k = snd == TS_COIN ? 0 : snd == TS_DOT ? 1 : 2;
    if (g->tick < last[k] || g->tick - last[k] >= 6) pitch[k] = 1;   /* 0.1 s = 6 steps; a new run */
    pitch[k] += 0.02f;
    last[k] = g->tick;
    return 120.0 * log2(pitch[k]);
}

/* WebGL SnakeController (the Snake prefab's clips Snake_prestart, Snake_move, Snake_start). OnReset
 * plays Snake_prestart and starts Snake_move looped at volume 0.1 (source @108, volume @120); Update
 * raises the volume by deltaTime up to 1, pauses the loop while the game is paused (GameController @81)
 * and when the freeze powerup starts (IsPowerupActive(2), @116). One snake line here is one
 * SnakeController there, so each line starts a new loop. */
static struct {
    const SfxClip *clip;
    float vol;
    int on, frozen, freeze_was, dead, menu;
} snake_loop;

static void snake_loop_apply(void)
{
    if (snake_loop.on)
        audio_set_pcm(snake_loop.clip->pcm, sfx_gain(snake_loop.vol),
                      snake_loop.frozen || snake_loop.dead || snake_loop.menu);
}

static void snake_loop_stop(void)
{
    if (snake_loop.on) audio_stop_pcm(snake_loop.clip->pcm);
    snake_loop.on = 0;
}

static void snake_loop_start(void)
{
    snake_loop_stop();
    log_apk("Snake_move");
    snake_loop.clip = sfx_find("Snake_move");
    if (!snake_loop.clip || !app_setting("effects")) return;
    snake_loop.on = 1;
    snake_loop.vol = 0.1f;
    snake_loop.frozen = snake_loop.freeze_was = snake_loop.dead = snake_loop.menu = 0;
    audio_loop_pcm(snake_loop.clip->pcm, snake_loop.clip->samples, 0x8000, sfx_gain(snake_loop.vol));
}

/* The reference's sounds at the moments its engine plays them, from the
 * NumPlay rules' sound hook (tm_sound_hook, called where the thing happens):
 * the player's own sounds always, the others only for things near the view
 * (the reference map only ticks what is around the player). */
void app_tm_sound(const tm_game *g, int snd, int32_t x, int32_t y)
{
    static const char *const names[] = {
        0, "PlayerMove", "PlayerStop", "Dot", "Coin", "Star", 0 /* TS_POWER: ActivatePowerup's clip */, "Ice", "Teleporter", "TrampolineBounce",
        "PlayerDie", "PlayerWin", "Teleporter", "BatBounce", "Arrow", "TrapON", "TrapOFF", "MonkeyShow",
        "MonkeyHide", "MonkeyBall", 0, 0, "BuzzsawStart", "SnakeAppear", "SnakeRun",
        "MBlockBounce", 0 /* TS_BALL: above */, "Ice"
    };
    /* the zone change has no reference sound: WebGL's ProcessCollider plays
     * New_zone after GameController.ChangeZone / CreateBonusZone and sets a
     * 1.2 s timer; PlayerController.Update plays New_zone_landing when it ends */
    if (snd == TS_ZONE) { play_apk("New_zone"); return; }
    if (snd == TS_ZONE_LAND) { play_apk("New_zone_landing"); return; }
    /* PlayerController StoneStart (field 80) = the APK's Stone_start, at pitch 1.8 */
    if (snd == TS_SWITCH) { play_apk_pitch("Stone_start", 1.8); return; }
    /* TimerWallController openAudio (ActivateWall) / closeAudio (OnUpdate), volume 1 */
    if (snd == TS_TIMER_ON) { play_apk("Locked_cube_open"); return; }
    if (snd == TS_TIMER_OFF) { play_apk("Locked_cube"); return; }
    if (snd == TS_START) { play_sound("LevelEntry"); return; }
    /* LightBallController startAudio / stopAudio (the LightBall prefab's Stone_start / Stone_stop):
     * ActivateWithFirstCheckPoint at volume 1; StoppedByTransform only within 2.25 units of the player,
     * at volume 1 - distance / 2.25 */
    if (snd == TS_BALL) { play_apk("Stone_start"); return; }
    if (snd == TS_BALL_STOP) {
        double d = hypot((double)(x - g->x), (double)(y - g->y)) / TT * 0.12;
        if (d < 2.25) play_apk_ex("Stone_stop", 1, 1 - d / 2.25);
        return;
    }   /* AP1: the story stage's entry sound */
    /* WebGL GameController.audioClips (data.unity3d): Powerup_Shield, _CoinsAddict, _Freeze, _Magnet,
     * _ScoreBooster, _Off = the APK's Shield, Coin_addict, Freeze_1, Magnet, Score_booster, Power_up_off.
     * DoubleTap for the shield key with none left (assumed: no WebGL call site found) */
    if (snd >= TS_PW_ON && snd <= TS_PW_NONE) {
        static const char *const pw[] = {"Shield", "Coin_addict", "Freeze_1", "Magnet", "Score_booster",
                                         "Power_up_off", "DoubleTap"};
        play_apk(pw[snd - TS_PW_ON]);
        return;
    }
    /* GameController.audioClips[1..2]: Hedgehogfish_attack at the shot, Hedgehogfish_off 0.7 s later, at the
     * volume the fishes near the player set (fish_vol; silent with none within 1.5 units) */
    if (snd == TS_FISH_ATTACK || snd == TS_FISH_OFF) {
        if (g->fish_vol)
            play_apk_ex(snd == TS_FISH_ATTACK ? "Hedgehogfish_attack" : "Hedgehogfish_off", 1, g->fish_vol / 255.0);
        return;
    }
    /* arcade: SnakeController.OnReset and OnFixedUpdate (the Snake prefab's clips), wherever the snake is;
     * story stages keep the reference's SnakeAppear / SnakeRun (and SnakeMove, app_game_sounds) */
    if (g->stage < 0 && snd == TS_SNAKE_APPEAR) { play_apk("Snake_prestart"); snake_loop_start(); return; }
    if (g->stage < 0 && snd == TS_SNAKE_RUN) { play_apk("Snake_start"); return; }
    const int32_t near = 9 * TT;
    if (snd <= 0 || (unsigned)snd >= sizeof names / sizeof names[0] || !names[snd]) return;
    if (snd >= TS_BAT && (labs((long)(x - g->cam_x)) > 2 * near || labs((long)(y - g->cam_y)) > near)) return;
    engine_sound_pitch(names[snd], snd == TS_DOT || snd == TS_COIN || snd == TS_ICE ? pickup_pitch(g, snd) : 0);
}

/* Per step: the snake's Snake_move loop (snake_loop_start, above) follows SnakeController.Update and
 * stops with the snake (OnRemove: StopAllEffects), a win, or reset. ASSUMPTION: a dead player counts as
 * the paused game (GameController @81); the run's quit and restart pass reset. */
static int totm_snake_ticks;

void app_game_sounds(const tm_game *g, int reset)
{
    int i, any = 0, freeze;
    if (reset) totm_snake_ticks = 0, move_count = 5;
    if (g->stage >= 0 && !reset) {
        /* story stages: reference SnakeAppear starts SnakeMove "forever" (replayed until done) while a snake
         * is on the map and the game is not over */
        for (i = 0; i < TM_SNAKES; ++i) any |= g->snake[i].active && !g->snake[i].frozen;
        if (!any || !g->alive || g->ev_won) { totm_snake_ticks = 0; return; }
        if (totm_snake_ticks <= 0) { engine_sound("SnakeMove"); totm_snake_ticks = 64; }   /* 1.07 s */
        --totm_snake_ticks;
        return;
    }
    if (!snake_loop.on) return;
    for (i = 0; i < TM_SNAKES; ++i) any |= g->snake[i].active;
    if (reset || !any || g->ev_won) { snake_loop_stop(); return; }
    snake_loop.dead = !g->alive;
    freeze = g->pw_time[PW_FREEZE] > 0;
    if (!snake_loop.dead && freeze != snake_loop.freeze_was) {
        snake_loop.freeze_was = freeze;
        if (freeze) snake_loop.frozen = 1;   /* PauseAudioSource; nothing unpauses it when the freeze ends */
    }
    if (!snake_loop.dead && !freeze && snake_loop.vol < 1) {
        snake_loop.vol += 1.0f / 60;      /* volume + deltaTime, at most 1 */
        if (snake_loop.vol > 1) snake_loop.vol = 1;
    }
    snake_loop_apply();
}

/* the arcade pause popup: GameStateController.PauseGame -> SoundController.PauseAllSounds (every
 * playing AudioSource.Pause; the music is MusicController's and plays on), its closing timer
 * (ShowTimer) -> ResumeAllSounds, which also unpauses a loop the freeze paused. paused: 1 pause,
 * 0 resume, -1 the run is restarted or left instead: the held sounds are dropped */
void app_game_sounds_pause(int paused)
{
    audio_hold_all(paused);
    if (!snake_loop.on) return;
    snake_loop.menu = paused > 0;
    if (!paused) snake_loop.frozen = 0;
    snake_loop_apply();
}

/* music: one stream on the PSP; 1 Menu Music, 2 GameMusic, 3 IntroWater */
void music(int track)
{
    if (host.music) host.music(app_setting("music") ? track : 0);
}
