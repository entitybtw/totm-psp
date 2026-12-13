#include <ctype.h>
/* The Stage, Intro, Game UI (screens and popups) and Sounds sprites of
 * the reference project, rewritten in C. Scripts that wait ("wait until",
 * "wait N seconds") are written as small tasks stepped every frame. */
#include "app.h"
#include <pspdisplay.h>
#include <psputility.h>
#include "engine.h"
#include "level.h"
#include "res.h"
#include "lang.h"
#include "draw.h"
#include "data.h"
#include "ui.h"
#include "host.h"
#include "story.h"
#include "sfx.h"
#include "arcade_view.h"
#include "arcade/game.h"
#include "arcade/inner.h"
#include "audio.h"
#include "mask.h"
#include <math.h>
#include "fastmath.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

TotmApp A;
static AppHost host;

static SV S(const char *s) { return sv_s(s); }

static int ieq(const char *a, const char *b) { return sv_eq(S(a), S(b)); }
static double frac(double v) { return v - floor(v); }
static double rnd(double lo, double hi) { return lo + (hi - lo) * (rand() / (RAND_MAX + 1.0)); }
static int rndi(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

int engine_random_int(int lo, int hi) { return rndi(lo, hi); }
double engine_random_unit(void) { return rnd(0, 1); }

/* ------------------------------------------------------------ settings (TotM Settings) */
int app_setting(const char *name)
{
    int i = sl_index_of(&A.settings, S(name));
    return i && sv_true(sl_item(&A.settings, i + 1));
}

void app_set_setting(const char *name, int on)
{
    int i = sl_index_of(&A.settings, S(name));
    if (i) sl_replace(&A.settings, i + 1, S(on ? "true" : "false"));
    else { sl_append(&A.settings, S(name)); sl_append(&A.settings, S(on ? "true" : "false")); }
    if (!strcmp(name, "effects")) audio_enable(on);
}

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

/* a clip of the user's package (the "sfx" entry), at a volume of 0..1 */
static const SfxClip *apk_clip(const char *name)
{
    int i;
    for (i = 0; i < sfx_count; ++i)
        if (!strcmp(sfx_clips[i].name, name)) return &sfx_clips[i];
    return 0;
}

static void log_apk(const char *name)
{
#ifdef TOTM_BOOT_TEST
    char m[64]; int n = snprintf(m, sizeof m, "SND apk:%s %.2f\n", name, A.TIMER); sceIoDevctl("emulator:", 2, m, n, 0, 0);
#else
    (void)name;
#endif
}

static unsigned apk_gain(double volume) { return (unsigned)(96 * volume + 0.5); }

static void play_apk_ex(const char *name, double pitch, double volume)
{
    const SfxClip *c = apk_clip(name);
    log_apk(name);
    if (c && app_setting("effects"))
        audio_play_pcm_ex(c->pcm, c->samples, (unsigned)(0x8000 * pitch), apk_gain(volume));
}

static void play_apk_pitch(const char *name, double pitch) { play_apk_ex(name, pitch, 1); }
static void play_apk(const char *name) { play_apk_pitch(name, 1); }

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
        if (move_count > 0 || rndi(0, 9) != 0) --move_count;
        else clip = mask_clip(mask_worn()), move_count = 10;
        play_apk_pitch(clip, pow(2.0, (pitch + 5.0 * rndi(0, 10)) / 120.0));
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
static void play_sound(const char *name) { engine_sound_pitch(name, 0); }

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
        audio_set_pcm(snake_loop.clip->pcm, apk_gain(snake_loop.vol),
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
    snake_loop.clip = apk_clip("Snake_move");
    if (!snake_loop.clip || !app_setting("effects")) return;
    snake_loop.on = 1;
    snake_loop.vol = 0.1f;
    snake_loop.frozen = snake_loop.freeze_was = snake_loop.dead = snake_loop.menu = 0;
    audio_loop_pcm(snake_loop.clip->pcm, snake_loop.clip->samples, 0x8000, apk_gain(snake_loop.vol));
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
static void music(int track)
{
    if (host.music) host.music(app_setting("music") ? track : 0);
}

/* ------------------------------------------------------------ tasks */
typedef struct Task Task;
struct Task { void (*fn)(Task *); int step; double t; double arg; };
#define MAX_TASKS 16
static Task tasks[MAX_TASKS];

static Task *task_start(void (*fn)(Task *), double arg)
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i)
        if (!tasks[i].fn) {
            tasks[i].fn = fn; tasks[i].step = 0; tasks[i].t = A.TIMER; tasks[i].arg = arg;
            return &tasks[i];
        }
    return 0;
}

static void task_stop_all(void (*fn)(Task *))
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i) if (tasks[i].fn == fn) tasks[i].fn = 0;
}

static void tasks_step(void)
{
    int i;
    for (i = 0; i < MAX_TASKS; ++i) if (tasks[i].fn) tasks[i].fn(&tasks[i]);
}

/* ------------------------------------------------------------ popups */
/* the PSP's list popups (A.popup rows: width, height, title, "-", then rows;
 * buttons are name/kind/label/action). Settings: no benchmark, no hd
 * graphics, no map size (fixed x2); credits name the PSP port's author (full
 * credits are in README.md); the progress save is a PSP save file. */
static const char *const pp_settings[] = {
    "420", "294", "settings", "-", "Ingame progress",
    "Button13", "Text", "Load", "LoadGameProgress", "Button23", "Text", "Save", "SaveGameProgress",
    "Button33", "Text", "Reset", "ResetGame", "-", "Game",
    "SetButton13", "Picture", "Music", "ToogleMusic", "SetButton23", "Picture", "Effects", "ToogleEffects",
    "SetButton33", "Text", "60 fps", "Toogle60fps",
    "-", "button12", "text", "credits", "ViewCredits", "button22", "text", "%language", "NextLanguage"};
static const char *const pp_credits[] = {
    "480", "250", "credits", "-", "original game & sounds", "playgendary limited", "-",
    "psp version", "this project is made by entitybtw", "-", "full credits in README.md"};
static const char *const pp_saved[] = {
    "400", "130", "save your game progress", "-", "your game progress has been saved!"};
static const char *const pp_load[] = {
    "400", "180", "load game progress?", "-",
    "progress made since the last save will be lost.",
    "button12", "text", "cancel", "ClosePopUp", "button22", "text", "load", "GameProgress : Load"};
static const struct { const char *id; const char *const *items; int n; } popups[] = {
#define PP(id, a) {id, a, (int)(sizeof a / sizeof *a)}
    PP("#Settings", pp_settings), PP("#Credits", pp_credits),
    PP("#SaveGameProgress", pp_saved), PP("#LoadGameProgress", pp_load)
#undef PP
};

static void PopUp_Load(const char *id)
{
    unsigned i;
    for (i = 0; i < sizeof popups / sizeof *popups; ++i)
        if (!strcmp(popups[i].id, id)) { sl_load(&A.popup, popups[i].items, popups[i].n); return; }
}

static const char *P(int i) { return sl_str(&A.popup, i); }
static double PN(int i) { return sl_numat(&A.popup, i); }

/* The win popup's StageStarEffect (StageResultsController.AnimateStageProgress,
 * StageStarController.AnimateImage of the WebGL build): each earned star is a
 * StageStarEffect instance on the star, Star_get_1..10 at 30 fps, its clip
 * 1_star..3_star with it; the empty star shows under it until the last frame.
 * sa_fx_t: when each star's effect started, -1 none (draw_results). */
static double sa_fx_t[3] = {-1, -1, -1};
#define SA_FX_FRAMES 10
static int sa_fx_frame(int number)   /* 0..9 while playing, else -1 */
{
    double el;
    if (number < 0 || number > 2 || sa_fx_t[number] < 0) return -1;
    el = (A.TIMER - sa_fx_t[number]) * 30;
    return el < SA_FX_FRAMES ? (int)fmax(0, el) : -1;
}

static int clickable_popup(void) { return A.PopUp == 1; }

/* a popup text as shown: "%language" is the current language's own name;
 * other languages translate the titles the APK has (str.*) and the PSP
 * popups' own rows (port.*, data/port_strings.json); English stays as is */
static const char *popup_label(const char *t)
{
    static const char *const keys[][2] = {
        {"settings", "str.settings"}, {"credits", "str.credits"}, {"pause", "str.pause"},
        {"Ingame progress", "port.progress"}, {"Load", "port.load"}, {"Save", "port.save"},
        {"Reset", "port.reset"}, {"Game", "port.game"}, {"60 fps", "port.fps60"},
        {"save your game progress", "port.saveTitle"}, {"your game progress has been saved!", "port.saved"},
        {"original game & sounds", "port.credits.original"}, {"psp version", "port.credits.psp"},
        {"full credits in README.md", "port.credits.full"}};
    static const char by[] = "this project is made by ";
    static char made[96];
    unsigned i;
    if (!strcmp(t, "%language")) return lang_name(lang_current());
    if (!lang_current()) return t;
    if (!strncmp(t, by, sizeof by - 1)) return tr_str(made, sizeof made, "port.credits.madeBy", t + sizeof by - 1);
    for (i = 0; i < sizeof keys / sizeof *keys; ++i)
        if (ieq(t, keys[i][0])) return tr(keys[i][1]);
    return t;
}

static void PopUp_Content(int list_pos, double y)
{
    double W = PN(1);
    char buf[96];
    while (list_pos <= sl_len(&A.popup) && P(list_pos)[0]) {
        const char *row = P(list_pos);
        if (!strcmp(row, "-")) {
            static const int dl[6] = {40, 36, 32, 28, 22, 16};
            int k;
            ui_line((float)(W / -2 + 44), (float)(y - 5), (float)(W / 2 - 44), (float)(y - 5));
            for (k = 0; k < 6; ++k) {
                ui_dot((float)(W / -2 + dl[k]), (float)(y - 5), 0, 2);
                ui_dot((float)(W / 2 - dl[k]), (float)(y - 5), 0, 2);
            }
            list_pos += 1; y -= 20;
        } else if (sv_contains(row, "SetButton")) {
            double nx = sv_num(sv_letter(S(row), 10)), ny = sv_num(sv_letter(S(row), 11));
            double cw = (W - 60) / ny, x = W / -2 + 30 + cw / 2 + cw * (nx - 1);
            ui_toggle_button((float)x, (float)(y - 20), (float)(cw - 6), 40, 0, 0, 0x000000,
                             P(list_pos + 1), P(list_pos + 2), popup_label(P(list_pos + 2)), app_setting(P(list_pos + 2)),
                             clickable_popup(), P(list_pos + 3));
            list_pos += 4; y -= 46 * (nx == ny);
        } else if (sv_contains(row, "Button")) {
            double nx = sv_num(sv_letter(S(row), 7)), ny = sv_num(sv_letter(S(row), 8));
            double cw = (W - 60) / ny, x = W / -2 + 30 + cw / 2 + cw * (nx - 1);
            ui_action_button((float)x, (float)(y - 20), (float)(cw - 6), 40, 0, 0, 0x000000,
                             P(list_pos + 1), popup_label(P(list_pos + 2)), clickable_popup(), P(list_pos + 3), 0);
            list_pos += 4; y -= 46 * (nx == ny);
        } else if (!strcmp(row, "slider")) {
            char xs[24];
            float *v = 0;
            snprintf(xs, sizeof xs, "%g", W / -2 + 30);
            ui_set_fx(0, -100, 0);
            snprintf(buf, sizeof buf, "%g", y);
            ui_print_ww("", xs, "0", buf, "", 'l', 't', 0, P(list_pos + 1));
            {
                static float tmp;
                const char *src = P(list_pos + 4);
                tmp = (float)(ieq(src, "%wallcolor") ? A.WallColor : A.WallBrightness);
                v = &tmp;
                if (ui_slider((float)(y - 5), (float)(W / -2 + 40 + ui_last_width), (float)(W / 2 - 60),
                              (float)PN(list_pos + 2), (float)PN(list_pos + 3), v, clickable_popup(),
                              P(list_pos + 5))) {
                    if (ieq(src, "%wallcolor")) A.WallColor = sv_round(*v);
                    else A.WallBrightness = sv_round(*v);
                }
            }
            list_pos += 6; y -= 20;
        } else {
            char a[24], b[24], c[24];
            int lines;
            ui_set_fx(0, -100, 0);
            snprintf(a, sizeof a, "%g", W / -2 + 30);
            snprintf(b, sizeof b, "%g", W / 2 - 30);
            snprintf(c, sizeof c, "%g", y);
            lines = ui_print_ww("", a, b, c, "", 'c', 't', 0, popup_label(row));
            list_pos += 1; y = y - 16 * lines - 4;
        }
    }
}

static void PopUp_Dimensions(double X, double Y, double dp)
{
    ui_rect(0, 0, (float)(X * (1 / dp)), (float)(Y * dp), 1, 0xfbff00, 0, 0, 1, "100100100");
    ui_pen_color(0xfaff00);
    ui_set_fx(0, -100, (float)(100 * (1 - dp)));
    {
        char ys[8];
        (void)ys;
        ui_print("", "", 3, 'c', popup_label(P(3)), "", (float)(Y / 2 - 25));
    }
    ui_pen_color(0x000000);
    if (!strcmp(P(4), "victory") || !strcmp(P(4), "defeat") ||
        (!strcmp(A.backdrop, "Game") && sl_has(&A.popup, S("starsX"))))
        ui_icon_button((float)(X / 2 - 25), (float)(Y / 2 - 25), 20, 20, "100100100", A.PopUp == 1,
                       "LeaveEditor", "close", 4);
    else
        ui_icon_button((float)(X / 2 - 25), (float)(Y / 2 - 25), 20, 20, "100100100", A.PopUp == 1,
                       "ClosePopUp", "close", 4);
    PopUp_Content(4, Y / 2 - 45);
}

/* PSP: popups are drawn at the 1x canvas scale (maintainer: every popup the
 * size of the stage info window, not zoomed); popup_view only moves the box
 * centre (canvas units, y up) to the middle of the screen, the click zones
 * follow. popup_view(1, 0) turns it off. */
static float popup_k = 1, popup_cy;

static void popup_view(float k, float cy)
{
    popup_k = k; popup_cy = cy;
    dr_scene_zoom(k, 240, 136 - cy);
    ui_zone_zoom(k, 0, cy / RES_SCALE);
}

/* PSP addition: the WebGL build's AnimatedMask (OverlayLoading and every
 * popup): a black layer at alpha 0.784 under a tiled 16x16 mask whose rows
 * are 2 clear / 2 black, shifted by half a period (ScreenMask <->
 * ScreenMaskInvert, shader AnimatedMask: fract(_Time.y * 5) > 0.5) every
 * 0.1 s. 2 px stripes on the PSP screen. 'dim' and 'stripes' are 0..1.
 * The phase follows the display's vblank count (6 vblanks = 0.1 s), not the
 * frame-time sum A.TIMER: on a real PSP a slow frame made the flips uneven
 * (maintainer: it "lags" and reads as plain blinking there), and A.TIMER
 * stands still over the arcade overlays. */
void glitch_mask(float dim, float stripes)
{
    /* WebGL inverts all stripes every 0.1 s; on the PSP LCD that whole-screen
     * flip reads as blinking (G1), so the stripes scroll 1 px every 3 vblanks
     * instead: the same 4 px / 0.2 s cycle, a quarter of the rows changing */
#ifdef TOTM_BOOT_TEST
    int y, off = 0;                    /* vblanks shift when PPSSPP misses one: pinned for frame compares */
#else
    int y, off = (int)(sceDisplayGetVcount() / 3) & 3;
#endif
    float k = popup_k, cy = popup_cy;
    if (dim > 1) dim = 1;
    if (stripes > 1) stripes = 1;
    ui_flush();
    popup_view(1, 0);                                  /* the mask is screen-sized, never zoomed */
    if (dim > 0.004f) dr_rect(0, 0, 480, 272, (uint32_t)(dim * 255) << 24);
    if (stripes > 0.004f && dim < 0.996f)
        for (y = off - 4; y < 272; y += 4)
            dr_rect(0, (float)(y < 0 ? 0 : y), 480, (float)(y < 0 ? 2 + y : 2), (uint32_t)(stripes * 255) << 24);
    popup_view(k, cy);
}


/* reference skips a screen while its layer is opaque (DP > 0.5); with the
 * WebGL glitch mask only a screen change is opaque, popups show the screen. */
/* PSP: a screen change to Home (after the title, leaving a stage, back from
 * the arcade) opens and closes the screen the way PopupController shows and
 * hides img_background (popup_anim_at), the screen being the box: shown, a
 * 2 px line across grows to (w - 6, h + 6) in 0.1 s then settles to the
 * screen in 0.06 s; hidden, the same backwards, then black. Black outside.
 * (maintainer 2026-12-03: no glitch mask on these, "like a popup opens") */
static float tw(double t, double t0, double d, float a, float b);
static double scr_t0 = -1, scr_clock;   /* scr_clock: app_frame's and the arcade run's time */
static int scr_closing;

static void screen_open(void) { scr_t0 = scr_clock; scr_closing = 0; A.DisplayProgress = 0; }
static void screen_close(void) { scr_t0 = scr_clock; scr_closing = 1; }
static int screen_closed(void) { return scr_closing && scr_t0 >= 0 && scr_clock - scr_t0 >= 0.2; }
void app_screen_close(void) { screen_close(); }
int app_screen_closed(void) { return screen_closed(); }

static void screen_window(void)
{
    double t;
    float w, h, x0, y0, k = popup_k, cy = popup_cy;
    if (scr_t0 < 0) return;
    t = scr_clock - scr_t0;
    if (scr_closing) {
        if (t < 0.06) { w = tw(t, 0, 0.06, 480, 474); h = tw(t, 0, 0.06, 272, 278); }
        else if (t < 0.16) { w = tw(t, 0.06, 0.1, 474, 490); h = tw(t, 0.06, 0.1, 278, 2); }
        else w = h = 0;
    } else {
        if (t >= 0.16) { scr_t0 = -1; return; }
        if (t < 0.1) { w = tw(t, 0, 0.1, 490, 474); h = tw(t, 0, 0.1, 2, 278); }
        else { w = tw(t, 0.1, 0.06, 474, 480); h = tw(t, 0.1, 0.06, 278, 272); }
    }
    if (w > 480) w = 480;
    if (h > 272) h = 272;
    x0 = floorf((480 - w) / 2 + 0.5f); y0 = floorf((272 - h) / 2 + 0.5f);
    w = 480 - 2 * x0; h = 272 - 2 * y0;
    ui_flush();
    popup_view(1, 0);
    if (h <= 0 || w <= 0) dr_rect(0, 0, 480, 272, 0xff000000u);
    else {
        if (y0 > 0) { dr_rect(0, 0, 480, y0, 0xff000000u); dr_rect(0, y0 + h, 480, 272 - y0 - h, 0xff000000u); }
        if (x0 > 0) { dr_rect(0, y0, x0, h, 0xff000000u); dr_rect(x0 + w, y0, 480 - x0 - w, h, 0xff000000u); }
    }
    popup_view(k, cy);
}

/* PopupStageResults/StarsEffect (StarsEffectController of the WebGL build,
 * funcs 55288..55290, 8278, 17691..17693; serialized: autoStart, duration
 * inf, colour (255, 246, 0), rate 30, prefabs Star_1, Star_2, Star_3 x4).
 * ActivateEmitter adds 20 stars at once, Update one every 1/rate s, each at a
 * random spot of the full-screen rect, behind the popup box. A star is a
 * SpriteEffect that shows its frames once and destroys itself: Star_1 4
 * frames at 10 fps, Star_2 5 at 10 fps, Star_3 one frame at 0.5 fps (2 s).
 * Art at the same scale as Star_get (1 texel = 1 canvas unit). */
#define SE_MAX 112
static struct { float x, y; double t0; unsigned char kind; } se_star[SE_MAX];
static int se_n, se_on;
static double se_next;
static uint32_t se_rng = 0x51a7e5u;

static uint32_t se_rand(void)
{
    se_rng ^= se_rng << 13; se_rng ^= se_rng >> 17; se_rng ^= se_rng << 5;
    return se_rng;
}

/* the emitter's rect (centre, size), rate and prefab count (Star_1,
 * Star_2, then Star_3 for the rest); get_newStarPosition picks
 * 2 * Random.Range(-round(w / 4), round(w / 4) + 1) (likewise y) */
typedef struct { float cx, cy, w, h, rate; int prefabs; } SeRect;

static void se_add(const SeRect *r)
{
    int qx = (int)lroundf(r->w / 4), qy = (int)lroundf(r->h / 4);
    if (se_n >= SE_MAX) return;
    se_star[se_n].x = r->cx + 2.0f * (float)((int)(se_rand() % (unsigned)(2 * qx + 1)) - qx);
    se_star[se_n].y = r->cy + 2.0f * (float)((int)(se_rand() % (unsigned)(2 * qy + 1)) - qy);
    se_star[se_n].kind = (unsigned char)(1 + (int)(se_rand() % (unsigned)r->prefabs));   /* the prefab array */
    if (se_star[se_n].kind > 3) se_star[se_n].kind = 3;
    se_star[se_n].t0 = A.TIMER;
    ++se_n;
}

/* the frame a star shows now, -1 once its SpriteEffect is done */
static int se_frame(int i)
{
    static const float fps[4] = {0, 10, 10, 0.5f};
    static const int frames[4] = {0, 4, 5, 1};
    int kd = se_star[i].kind, f = (int)((A.TIMER - se_star[i].t0) * fps[kd]);
    return f >= frames[kd] ? -1 : f < 0 ? 0 : f;
}

/* ActivateEmitter (20 at once), then one every 1 / rate s; drops the done */
static void se_run(const SeRect *r)
{
    int i, j;
    if (!se_on) {
        se_on = 1; se_n = 0;
        for (i = 0; i < 20; ++i) se_add(r);
        se_next = A.TIMER + 1.0 / r->rate;
    }
    while (A.TIMER >= se_next) { se_add(r); se_next += 1.0 / r->rate; }
    for (i = j = 0; i < se_n; ++i)
        if (se_frame(i) >= 0) se_star[j++] = se_star[i];
    se_n = j;
}

/* PopupStageResults/StarsEffect: the whole screen (stage units), rate 30 */
static const SeRect se_results = {0, 0, 2 * RES_HALF_W, 360, 30, 6};

static void stars_effect(const SeRect *r, float alpha)
{
    float k = popup_k, cy = popup_cy;
    int i;
    if (!r) { se_on = 0; se_n = 0; return; }
    se_run(r);
    ui_flush();
    popup_view(1, 0);                               /* the rect is the whole screen */
    for (i = 0; i < se_n; ++i) {
        char n[16];
        snprintf(n, sizeof n, "Star_%d_%d", se_star[i].kind, se_frame(i) + 1);
        /* colour (255, 246, 0): hue 57.9 deg = reference colour 32.2 */
        ui_stamp_of(n, se_star[i].x, se_star[i].y, 100,
                    (ResFx){32.2f, 0, (1 - alpha) * 100}, 90);
    }
    popup_view(k, cy);
}

static int behind_black(void)
{
    return A.DisplayProgress > 0.499 && strcmp(A.Transition, "0") != 0;
}

/* Popup and Loading Layer */
static void Popup_and_Loading_Layer(void)
{
    if (A.DisplayProgress > 0.0001) {
        /* reference: black at transparency (0.5 - DP) * 200, opaque from DP 0.5,
         * which hid the screen behind a popup. Popups now keep it visible
         * under the WebGL glitch mask; screen changes still end on black
         * (the backdrop swaps there) and glitch on the way. */
        float f = (float)(A.DisplayProgress * 2);
        int screen_change = strcmp(A.Transition, "0") != 0;
        if (f > 1) f = 1;
        if (scr_t0 >= 0) ;                              /* screen_window draws it */
        else if (screen_change && A.DisplayProgress > 0.499) glitch_mask(1, 0);
        else glitch_mask(0.784f * f, f);
    }
    if (A.DisplayProgress > 0.5) {
        if (!strcmp(A.Transition, "0") && sl_len(&A.popup) != 0) {
            PopUp_Dimensions(PN(1), PN(2), 2 * (A.DisplayProgress - 0.5));
        } else {
            sl_clear(&A.popup);
        }
    }
}

/* ChangeDisplayProgress & Animations (per 1/60 s) */
static void ChangeDisplayProgress(double dt)
{
    int i, n = (int)ceil(dt * 60 - 1e-6);
    if (n < 1) n = 1;
    for (i = 0; i < n; ++i) {
        if (A.PopUp == 1 || strcmp(A.Transition, "0")) {
            if (A.DisplayProgress > 0.499) A.DisplayProgress += (1 - A.DisplayProgress) / 4;
            else A.DisplayProgress += (0.5 - A.DisplayProgress) / 4;
        } else {
            if (A.DisplayProgress < 0.501) A.DisplayProgress += (0 - A.DisplayProgress) / 4;
            else A.DisplayProgress += (0.5 - A.DisplayProgress) / 4;
        }
        A.HomeShopScroll += (A.HomeShopScrollProgress - A.HomeShopScroll) / 12;
        A.HomeLevelScroll += (A.HomeLevelScrollProgress - A.HomeLevelScroll) / 12;
        A.CSLScroll += (A.CSLScrollProgress - A.CSLScroll) / 12;
    }
}

/* the map's new-stage animation (AnimateLastStage, see LevelList) */
static int su_stage;          /* the stage to unlock on the map, 0 none */
static double su_t0 = -1;     /* A.TIMER at the start, -1 not started */
static double su_from;        /* the content scroll at the MoveTo */
static int su_sounded;

/* the roulette's state (its code is further down) */
static int roulette_open;
static tm_wheel wheel;
static tm_progress wheel_p;
static uint32_t wheel_rng = 0x5eed1234u;
/* DataManager's freeSpins / freeSpinTimestamp (WebGL): at most one free chest;
 * when it is used the clock starts, and 14400 s of real time later
 * (spinCooldown) it is free again. chest_wait is the time left, for the text. */
static double chest_wait;
static int chest_free = 1;
static long long chest_stamp;         /* time() when the cooldown started */
static int rl_nocoins;                /* PopupNoCoins over the chest panel */
/* PopupStageInfo (the shield offer before a stage) and PopupSaveGame (revive) */
static int si_open, rv_open, rv_declined, pz_open;   /* pz: PopupPause (WebGL) */
/* PopupPause over the arcade run (app_arcade_pause_*): pz_result 1 resumed after
 * the 3-2-1, 2 restart, 3 exit; pz_count 3..1 while the countdown runs */
static int pz_arcade, pz_result, pz_count;
static double pz_end;
static int ms_open;                    /* PopupMissions (draw_missions) */
static void missions_open(void);
static void missions_close(void);
static void mission_claim(int slot);
static void draw_missions(void);
static int nl_open;
static void new_level_close(void);
static int home_idle(void);
static void draw_new_level(void);
/* PopupStageInfo's PopupController timeline (draw_stage_info): si_t0 = open,
 * si_hide = Close (-1 while shown), si_play = BtnPlayPressed (DestroyPopup
 * then starts the stage instead of returning to the map), si_snd = the
 * PlayPopupSound of the show already played. */
static double si_t0, si_hide = -1;
static int si_play, si_snd;
/* PopupSaveGame (SaveGameController, read from the APK's libil2cpp.so, see
 * research/revive-popup.md): rv_type = ScreenType 0 (revive for coins) or 3
 * (no revives left: GAME OVER skull); rv_end = what ends it (RV_*), rv_t0 its
 * start; rv_hide = the hide animation's start; rv_time = the timer (runs only
 * while waiting, stops under PopupNoCoins); rv_hudsnd = the HUD hide sound
 * of a give-up has played. */
enum { RV_WAIT, RV_SAD, RV_HAPPY, RV_SKULL };
static int rv_type, rv_end, rv_revived, rv_popsnd, rv_hudsnd;
static double rv_start, rv_t0, rv_hide, rv_time, rv_prev;
#define RV_TIME ((double)tm_eco.revive_timeout)   /* DataManager.get_reviveTimeout */
/* the arcade uses the same popup (WebGL: one SaveGameController for both):
 * rv_arcade on, its revives left, the run's revive (tm_revive) and the
 * result once hidden (1 revived, 2 declined) */
static int rv_arcade, rv_arcade_left, rv_result;
static int (*rv_arcade_revive)(void);
static int rv_left(void) { return rv_arcade ? rv_arcade_left : story_revives_left(); }

/* GameOverController.BtnPlayArcadePressed -> HideContent(2, StartArcade):
 * HideContentCoroutine (WebGL func 55101) scales the ArcadeNode to 1.1 in
 * 0.05 s (ease out), then PlayPopupSound(1.4) and down to 0 in 0.15 s (ease
 * in), then the run starts. ar_hide: A.TIMER at the press, or -1. */
static double ar_hide = -1;
static int ar_snd;
#define AR_GROW 0.05
#define AR_SHRINK 0.15
/* HideContent's music fade (0.3 s from the press): A.TIMER of it, or -1 */
static double ar_fade = -1;
#define AR_FADE 0.3
/* PSP: BlockTop / BlockBottom slide out with the node (WebGL MoveTo off
 * screen; here one ease-in over the whole hide) and stay out while the
 * screen change to the run plays. 0 in place .. 1 off screen. */
static float ar_slide(void)
{
    double u;
    if (ar_hide < 0) return !strcmp(A.Transition, "Arcade") ? 1.0f : 0.0f;
    u = fmin(1, (A.TIMER - ar_hide) / (AR_GROW + AR_SHRINK));
    return (float)(u * u);
}
/* moves what follows by dy screen pixels (down) until ar_shift(0) */
static void ar_shift(float dy)
{
    ui_flush();
    dr_scene_zoom(1, 240, 136 - dy);
}
static void revive_open(void);
static void shake_start(void);
static void roulette_spin(void);
static void roulette_open_popup(void);
static void roulette_close(void);
static void roulette_claim(void);

/* ------------------------------------------------------------ backdrops */
static void enter_backdrop(const char *name);

void app_switch_backdrop(const char *name)
{
    snprintf(A.backdrop, sizeof A.backdrop, "%s", name);
    enter_backdrop(name);
}

static int dp_below(double v) { return A.DisplayProgress < v; }
static int dp_above(double v) { return A.DisplayProgress > v; }

/* ------------------------------------------------------------ save data */
static void save_progress(void);
static int shop_tab;                                 /* the shop: 0 masks, 1 powerups */
static int shop_sel = -1;                            /* D-pad: the selected block, -1 none */
static int shop_fvalid;                              /* shop_f*: its button this frame (reference units) */
static float shop_fx, shop_fy, shop_fw, shop_fh;
static void shop_buy(int which);
static const char *coins_label(const char *pre, int n)   /* "@200": a price from the APK data */
{
    static char b[4][16];
    static int k;
    k = (k + 1) & 3;
    snprintf(b[k], sizeof b[k], "%s%d", pre, n);
    return b[k];
}

/* ------------------------------------------------------------ tasks of the handlers */
static void ResetMap_Game(void);

/* the pause timer's tick: GameHudController.ShowTimer plays its timerSound (Coin_3 in 1.15.1
 * and 1.2.28) on 3, 2 and 1 at pitch 2.4 - 0.2 * n, volume 1, nothing on 0 */
static void resume_tick(int n) { play_apk_pitch("Coin_3", 2.4 - 0.2 * n); }

/* resumegame (Status, time): 3, 2, 1 then back to the game */
static void t_resume(Task *t)
{
    double end = t->arg;
    switch (t->step) {
    case 0: E.GameStatus = 4; resume_tick(3); t->step = 1; /* fallthrough */
    case 1: if (end - A.TIMER < 1.67) { E.GameStatus = 3; resume_tick(2); t->step = 2; } break;
    case 2: if (end - A.TIMER < 0.83) { E.GameStatus = 2; resume_tick(1); t->step = 3; } break;
    case 3: if (end - A.TIMER < 0.01) { audio_hold_all(0); engine_sound("Resume0"); E.GameStatus = A.resume_status; t->fn = 0; } break;
    }
}

static void t_leave(Task *t)       /* LeaveEditor: back to Home */
{
    if (t->step == 0 && dp_below(0.501)) { snprintf(A.Transition, sizeof A.Transition, "Home"); screen_close(); t->step = 1; }
    else if (t->step == 1 && screen_closed()) { app_switch_backdrop("Home"); screen_open(); t->fn = 0; }
}

static void t_restart(Task *t)     /* GameRestart */
{
    if (dp_below(0.6)) { ResetMap_Game(); t->fn = 0; }
}

static void load_level(void)
{
    if (host.load_level) host.load_level((int)A.CurrentLevel - 1);
}

static void t_start_game(Task *t)  /* HomeStartGame + LoadLevelFromDefault */
{
    switch (t->step) {
    case 0:
        if (!dp_below(0.501)) break;
        E.EditorMode = 0;
        snprintf(A.Transition, sizeof A.Transition, "Game");
        t->step = 1;
        break;
    case 1:
        if (!dp_above(0.5)) break;
        load_level();
        snprintf(A.Transition, sizeof A.Transition, "0");
        ResetMap_Game();
        if (strcmp(A.backdrop, "Game")) app_switch_backdrop("Game");
        t->fn = 0;
        break;
    }
}

static void HomeLevel_popup(void)
{
    /* WebGL: a stage opens PopupStageInfo directly (stars, dots, shield, PLAY);
     * the reference's #HomeLevel popup is not shown any more */
    si_open = 1; si_t0 = A.TIMER; si_hide = -1; si_play = 0; si_snd = 0;
}

/* PopupController.Close (StageInfoController.BtnPlayPressed sets the play
 * flag first): once, with PlayPopupSound(1.4); HideContentAnimated runs in
 * draw_stage_info and DestroyPopup ends it. */
static void stage_info_close(int play)
{
    if (!si_open || si_hide >= 0) return;
    si_hide = A.TIMER; si_play = play;
    play_apk_pitch("PopUp", 1.4);
}

/* HomeNextLevel = WebGL StageResultsController.BtnNextStagePressed (func
 * 55305): select min(stage + 1, stagesCount), GameStateController.PrepareToExit
 * and close -> back on the map, where the next stage's PopupStageInfo opens
 * (after AnimateLastStage, if a stage was unlocked). Closing that popup then
 * leaves the player on the map. */
static int ns_stage;               /* the stage whose info opens on the map, 0 none */
static void t_next_level(Task *t)
{
    ns_stage = (int)fmin(A.CurrentLevel + 1, A.level_count);
    t_leave(t);
}

/* called each Home map frame after su_update */
static void ns_update(void)
{
    if (!ns_stage || su_stage || !home_idle()) return;
    A.CurrentLevel = ns_stage;
    ns_stage = 0;
    HomeLevel_popup();
}

static void t_wait_popup(Task *t)  /* PopUp? 0, wait until DP < 0.501, then load popup #arg */
{
    static const char *const ids[] = {"#Credits", "#SaveGameProgress", "#LoadGameProgress"};
    if (!dp_below(0.501)) return;
    PopUp_Load(ids[(int)t->arg]);
    A.PopUp = 1;
    t->fn = 0;
}

/* PopupStageResults (StageResultsController of the WebGL build, reference
 * 55297..55319, 17695, 29962..29966; GameController.StageCompleted 54593).
 * StageCompleted, before the popup: unless the stage's prize was taken
 * (DataManager.StageSpinGained) the dots cell is shown (DataManager field 45),
 * and if every dot was collected the prize is granted at once:
 * get_prizeIndex = (stage index % 3 == 2) ? 2 : 1, i.e. stages 3, 6, 9, ...
 * give one shield (set_pwShieldsCount + 1), the others ChangeCoinsCountBy(25).
 * The popup then shows: header "STAGE n" + close, CLEAR + line, the 3 stars,
 * cell_dots (DOTS COLLECTED, the DotsProgress bar with the prize icon at its
 * right end), cell_nextStage (NEXT STAGE). cell_chest is always inactive.
 * sr_stars = stars earned, sr_dots = cell_dots shown, sr_full = all dots
 * (prize granted), sr_prize = 1 coins / 2 shield, sr_frac = dots collected /
 * dots in the stage, sr_ev = timeline events already fired, sr_action = the
 * broadcast run once the popup is destroyed (Close / BtnNextStagePressed). */
static int sr_open, sr_snd, sr_ev, sr_stars, sr_dots, sr_full, sr_prize;
static double sr_t0, sr_hide = -1, sr_frac;
static const char *sr_action;

static int stage_prize(double stage) { return ((int)stage - 1) % 3 == 2 ? 2 : 1; }

static void results_open(void)
{
    const tm_game *g = story_game();
    SV stat = sl_item(&A.level_stats, A.CurrentLevel);
    sr_open = 1; sr_t0 = A.TIMER; sr_hide = -1; sr_snd = 0; sr_ev = 0; sr_action = 0;
    sa_fx_t[0] = sa_fx_t[1] = sa_fx_t[2] = -1;
    sr_stars = (int)fmin(3, E.CollectedStars);
    sr_prize = stage_prize(A.CurrentLevel);
    sr_dots = strcmp(sv_letter(stat, 2).s, "1") != 0;
    sr_frac = g->dots_all ? fmin(1, (double)g->dots / g->dots_all) : 0;
    sr_full = sr_dots && g->dots_all && g->dots >= g->dots_all;
    if (sr_full) {
        char v[16];
        snprintf(v, sizeof v, "%s1", sv_letter(stat, 1).s);     /* SetStageSpinGained */
        sl_replace(&A.level_stats, A.CurrentLevel, S(v));
        if (sr_prize == 2) { if (host.add_shield) host.add_shield(); }
        else E.Coins += 25;
    }
}

/* AnimateStageProgress runs when the content is live (0.76 s, popup_anim_at):
 * the stars 0.1 s in and 0.3 s apart, then StartDotProgressAnimation (if
 * cell_dots is shown) 0.3 s after the last star; the bar fills over 1 s
 * (dotProgressTime 1 -> 0, factor 1). In s after sr_t0. */
#define SR_LIVE 0.76
static double results_star_time(int k) { return SR_LIVE + 0.1 + 0.3 * k; }
static double results_dots_start(void) { return results_star_time(sr_stars); }

/* PopupController.Close: the hide animation, then sr_action */
static void results_close(const char *action)
{
    if (!sr_open || sr_hide >= 0) return;
    sr_hide = A.TIMER; sr_action = action;
    play_apk_pitch("PopUp", 1.4);
}

/* SaveGameResults for a stage (a win, or a give-up after the death): the
 * level points and the missions into the player's progress, once a run */
static void story_save_results(void)
{
    if (!host.powerups || !story_game() || story_game()->played) return;
    story_end((tm_progress *)host.powerups());
    if (host.powerups_save) host.powerups_save();
}

static void t_game_end(Task *t)    /* GameWin (arg 1) / GameDie (arg 0) */
{
    /* death: ProcessPlayerDeath's Invoke(..., 2.0 s) in every mode (APK
     * 0x9873b4); win: ProcessStageCompleted's Invoke("StageCompleted", 1.0 s)
     * (WebGL func 29486), which then opens the results popup at once */
    if (A.TIMER - t->t < (t->arg ? 1.0 : 2.0)) return;
    t->fn = 0;
    if (strcmp(A.backdrop, "Game")) {
        level_reset_for_game(0);
        if (!E.EditorMode) E.GameStatus = 1;
        return;
    }
    if (t->arg == 0) {
        /* PSP: no PopupStageDefeat; a declined revive already left for the map */
        if (!rv_declined) revive_open();
        return;
    }
    if (A.UnlockedLevels == A.CurrentLevel) {
        A.UnlockedLevels += 1;
        if (A.UnlockedLevels <= A.level_count) { su_stage = (int)A.UnlockedLevels; su_t0 = -1; }
    }
    if (E.CollectedStars > sv_num(sv_letter(sl_item(&A.level_stats, A.CurrentLevel), 1))) {
        char v[16];
        snprintf(v, sizeof v, "%g%s", E.CollectedStars, sv_letter(sl_item(&A.level_stats, A.CurrentLevel), 2).s);
        sl_replace(&A.level_stats, A.CurrentLevel, S(v));
    }
    results_open();
    save_progress();
}

/* ------------------------------------------------------------ broadcasts */
static int story_coins_seen, story_end_sent;

/* ResetMap (game): the story stage starts again on the NumPlay rules */
static void ResetMap_Game(void)
{
    if (host.powerups) story_set_loadout((const tm_progress *)host.powerups());
    story_restart();
    rv_declined = 0; rv_open = 0;
    app_game_sounds(story_game(), 1);
    play_sound("LevelEntry");          /* Sounds: when I receive TotM : ResetMap : Game */
    story_coins_seen = (int)story_game()->p.coins;
    story_end_sent = 0;
    E.CollectedStars = 0;
    E.GameStatus = 0;
    A.TIMER = 0;
    A.GameSpeed = 0.2;
}

/* the player's level (LevelProgress), 1 without the arcade progress */
static unsigned player_level(void)
{
    const tm_progress *p = host.powerups ? (const tm_progress *)host.powerups() : 0;
    return p ? tm_level(p->xp) : 1;
}

/* 'MaskBuy<i>' or 'Mask<i>': buy (MaskData.unlockCost, once the level allows it) and wear, or wear */
static void mask_click(const char *c)
{
    int buy = !strncmp(c, "MaskBuy", 7), i = atoi(c + (buy ? 7 : 4));
    if (buy) {
        if (mask_state(i, player_level()) != MASK_BUY || tm_masks[i].cost > E.Coins) return;
        E.Coins -= tm_masks[i].cost;
        mask_give(i);
        engine_sound("Buy");
    }
    mask_wear(i);
    save_progress();
}

static void reset_game(void);
static void home_scroll_sync(void);

void app_broadcast(const char *b)
{
    if (ieq(b, "GoMapTab") || ieq(b, "GoShopTab") || ieq(b, "GoArcadeTab")) shop_sel = -1;
    if (ieq(b, "GoMapTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "map");
    else if (ieq(b, "GoShopTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "shop");
    else if (ieq(b, "GoArcadeTab")) snprintf(A.MenuTab, sizeof A.MenuTab, "arcade");
    else if (ieq(b, "SettingsPopUp")) {
        PopUp_Load("#Settings");
        A.PopUp = 1;
    } else if (ieq(b, "ClosePopUp") && rl_nocoins) {
        /* PopupNoCoins sits on top of whatever opened it (stage info,
         * revive, chest, shop): O closes it first */
        rl_nocoins = 0; play_sound("PopUpHide");
    } else if (ieq(b, "ClosePopUp") && nl_open) {
        new_level_close();
    } else if (ieq(b, "ClosePopUp") && ms_open) {
        missions_close();
    } else if ((ieq(b, "ClosePopUp") && rv_open) || ieq(b, "ReviveNo")) {
        /* BtnExitPressed -> Close: man Sad, Rescue_no, hide after 1 s */
        if (!rv_open || rv_type != 0 || rv_end != RV_WAIT || A.TIMER - rv_start < 0.45) return;
        rv_end = RV_SAD; rv_t0 = A.TIMER; play_apk("Rescue_no");
    } else if (ieq(b, "ReviveCoins")) {
        /* BtnSaveCoinsPressed -> Save: man Happy, Rescue_yes, hide after 0.6 s */
        if (!rv_open || rv_type != 0 || rv_end != RV_WAIT || A.TIMER - rv_start < 0.45) return;
        if (E.Coins < tm_eco.revive_cost) { rl_nocoins = 1; return; }
        if (rv_arcade ? rv_arcade_revive() : story_revive()) {
            E.Coins -= tm_eco.revive_cost;          /* the arcade's tm_revive paid its own wallet */
            rv_end = RV_HAPPY; rv_t0 = A.TIMER; rv_revived = 1;
            play_apk("Buy"); play_apk("Rescue_yes");   /* UI.PlayBuySound, then Save */
            if (rv_arcade) --rv_arcade_left;
            else {
                save_progress();
                task_stop_all(t_game_end);
                story_end_sent = 0;
            }
        }
    } else if ((ieq(b, "ClosePopUp") && si_open) || ieq(b, "StageInfoClose")) {
        stage_info_close(0);
    } else if (ieq(b, "StageInfoBuy")) {
        shop_buy(-1);
    } else if (ieq(b, "StageInfoPlay")) {
        stage_info_close(1);
#ifdef TOTM_BOOT_TEST
    } else if (ieq(b, "TestReviveShow")) { revive_open();
    } else if (ieq(b, "TestReviveShow3")) { revive_open(); rv_type = 3;
    } else if (ieq(b, "TestReviveHide")) { rv_open = 0;
    } else if (ieq(b, "TestShake")) { shake_start();
    } else if (ieq(b, "TestDie")) {      /* a real story death (tm_hurt, no shield) */
        tm_game *g = story_game();
        g->pw_time[PW_SHIELD] = 0;
        tm_hurt(g, g->x, g->y);
    } else if (ieq(b, "TestUndie")) {    /* back to play after TestDie (tests only) */
        tm_game *g = story_game();
        task_stop_all(t_game_end);
        g->alive = 1; g->ev_dead = 0; story_end_sent = 0;
        E.GameStatus = 1;
    } else if (ieq(b, "TestWin")) {      /* a stage exit: ev_won as at T_EXIT, then GameWin */
        story_game()->ev_won = 1; story_end_sent = 1; story_save_results();
        app_broadcast("GameWin");
    } else if (ieq(b, "TestStars3")) { story_game()->stars = 3; E.CollectedStars = 3; sr_stars = 3;   /* the win popup's three star effects */
    } else if (ieq(b, "TestNodePrize")) {   /* the win popup's dots -> prize slide, 0.2 s in */
        sr_dots = sr_full = 1; sr_frac = 1; sr_ev = 0xff & ~0x20;
        sr_t0 = A.TIMER - (results_dots_start() + 1.5 + 0.2);
    } else if (ieq(b, "TestCredits")) { PopUp_Load("#Credits"); A.PopUp = 1;
#endif
    } else if (ieq(b, "UseShield")) {
        if (!strcmp(A.backdrop, "Game") && E.GameStatus >= 0 && E.GameStatus <= 1 && !A.PopUp) {
            story_use_shield();     /* the engine's ProcessDblTap: a shield or "none left", its sound */
        }
    } else if ((ieq(b, "ClosePopUp") && pz_open) || ieq(b, "PauseResume")) {
        /* PopupPause close / resume: back to the game through the 3-2-1 */
        if (!pz_open) return;
        pz_open = 0;
        if (pz_arcade) { pz_end = A.TIMER + 2.5; pz_count = 3; resume_tick(3); return; }
        A.resume_status = E.GameStatus + 2;
        task_start(t_resume, A.TIMER + 2.5);
    } else if (ieq(b, "ResultsNext")) {
        results_close("HomeNextLevel");
    } else if (ieq(b, "ResultsClose") || (ieq(b, "ClosePopUp") && sr_open)) {
        results_close("LeaveEditor");
    } else if (ieq(b, "ClosePopUp") && roulette_open) {
        app_broadcast("RouletteClose");
    } else if (ieq(b, "ClosePopUp")) {
        /* O must not resume a game that has ended (GameStatus 5 win, 6 death):
         * the win popup has no close button */
        if (!strcmp(A.backdrop, "Game") && E.GameStatus >= 5) return;
        A.PopUp = 0;
        if (!strcmp(A.backdrop, "Game")) {
            Task *t;
            A.resume_status = E.GameStatus + 2;
            t = task_start(t_resume, A.TIMER + 2.5);
            (void)t;
        }
    } else if (ieq(b, "ToogleMusic")) {
        app_set_setting("music", !app_setting("music"));
        music(!strcmp(A.backdrop, "Game") ? 2 : 1);
        save_progress();
    } else if (ieq(b, "ToogleEffects")) {
        app_set_setting("effects", !app_setting("effects"));
        save_progress();
    } else if (ieq(b, "Toogle60fps")) {
        app_set_setting("60 fps", !app_setting("60 fps"));
        save_progress();
    } else if (ieq(b, "HomeLevel")) {
        HomeLevel_popup();
    } else if (ieq(b, "HomeStartGame")) {
        /* WebGL: the stage popup's PLAY goes through PopupStageInfo (shields) */
        A.PopUp = 0;
        si_open = 1;
    } else if (ieq(b, "GamePause")) {
        /* the pause button's own condition (the PSP START/O keys call this
         * directly): not during the 3-2-1 resume, the win/die or the start */
        if (A.PopUp || A.DisplayProgress >= 0.5 || !(E.GameStatus == 0 || E.GameStatus == 1) ||
            A.TIMER <= 2)
            return;
        if (pz_open || si_open || rv_open) return;
        pz_open = 1;                   /* WebGL PopupPause instead of the reference #Pause */
        E.GameStatus -= 2;               /* -2 / -1: paused (the step and UseShield want 0 / 1) */
        audio_hold_all(1);             /* PauseGame -> PauseAllSounds (app_game_sounds_pause) */
    } else if (ieq(b, "GameRestart") && pz_arcade) {
        pz_open = 0; pz_result = 2;
    } else if (ieq(b, "LeaveEditor") && pz_arcade) {
        pz_open = 0; pz_result = 3;
    } else if (ieq(b, "GameRestart")) {
        A.PopUp = 0; pz_open = 0;
        audio_hold_all(-1);
        task_start(t_restart, 0);
    } else if (ieq(b, "LeaveEditor")) {
        A.PopUp = 0; pz_open = 0;
        audio_hold_all(-1);
        task_stop_all(t_resume);
        task_start(t_leave, 0);
    } else if (ieq(b, "GameWin") || ieq(b, "GameDie")) {
        int win = ieq(b, "GameWin");
        task_stop_all(t_resume);   /* it would restore the play status afterwards */
        /* (Exit / PlayerDie were played by the rules' sound hook at the moment itself) */
        E.GameStatus = win ? 5 : 6;
        if (!win) shake_start();       /* ProcessPlayerDeath: ShakeGame(4, false) */
        task_start(t_game_end, win);
    } else if (ieq(b, "HomeNextLevel")) {
        A.PopUp = 0;
        task_start(t_next_level, 0);
    } else if (ieq(b, "NextLanguage")) {                  /* PSP: cycles the APK's languages */
        lang_set((lang_current() + 1) % lang_count());
        save_progress();
    } else if (ieq(b, "ViewCredits")) { A.PopUp = 0; task_start(t_wait_popup, 0); }
    else if (ieq(b, "SaveGameProgress")) { save_progress(); A.PopUp = 0; task_start(t_wait_popup, 1); }
    else if (ieq(b, "LoadGameProgress")) { A.PopUp = 0; task_start(t_wait_popup, 2); }
    else if (ieq(b, "GameProgress : Load")) {
        A.PopUp = 0;
        if (host.load_save) host.load_save();
        home_scroll_sync();
    }
    else if (ieq(b, "ResetGame")) { reset_game(); }
    else if (ieq(b, "BenchSize1") || ieq(b, "BenchSize2") || ieq(b, "BenchSize3")) {
        E.MapZoom = sv_num(sv_letter(S(b), 10));
        A.PopUp = 0;          /* BenchmarkGo: the benchmark stage is not ported */
    } else if (!strncmp(b, "WallStyle", 9)) {
        A.WallStyle = sv_num(S(b + 9));
    } else if (ieq(b, "NewLevelClose")) {
        new_level_close();
    } else if (ieq(b, "MissionsOpen")) {
        missions_open();
    } else if (ieq(b, "MissionsClose")) {
        missions_close();
    } else if (!strncmp(b, "MissionClaim", 12)) {
        mission_claim(b[12] - '0');
    } else if (ieq(b, "RouletteOpen")) {
        if (!roulette_open) roulette_open_popup();
    } else if (ieq(b, "RouletteClose")) {
        roulette_close();
    } else if (ieq(b, "RouletteSpin")) {
        roulette_spin();
    } else if (ieq(b, "RouletteNoCoinsOk")) {
        if (rl_nocoins) { rl_nocoins = 0; play_sound("PopUpHide"); }
    } else if (ieq(b, "RouletteClaim")) {
        roulette_claim();
    } else if (ieq(b, "OpenArcade")) {
        if (ar_hide < 0) { ar_hide = ar_fade = A.TIMER; ar_snd = 0; }
    } else if (sv_contains(b, "HomeLevel") && strlen(b) > 9) {
        /* CurrentLevel = letters 10.. of 'HomeLevelNNN' */
        A.CurrentLevel = sv_num(S(b + 9));
        app_broadcast("HomeLevel");
    } else if (!strncmp(b, "ShopTab", 7)) {
        shop_tab = b[7] == '1';
        shop_sel = -1;
        A.HomeShopScroll = A.HomeShopScrollProgress = 0;
    } else if (ieq(b, "ShopBuyShield")) {
        shop_buy(-1);
    } else if (!strncmp(b, "ShopUpgrade", 11)) {
        shop_buy(b[11] - '0');
    } else if (sv_contains(b, "Mask")) {
        mask_click(b);
    }
}

static void fire(const char *action) { app_broadcast(action); }

/* Sounds: wait until CurrentClick is set and not a scroll, UIClick; wait
 * until it is empty again (so a click sounds when pressed, once) */
static void click_sound(void)
{
    static int clicked;
    const char *c = ui_current_click();
    if (!clicked && c[0] && !strstr(c, "Scroll")) { clicked = 1; play_sound("UIClick"); }
    else if (clicked && !c[0]) clicked = 0;
}

/* the Home tabs, widened for the 16:9 screen (reference: 160) */
#define TAB_W 210.0f

/* ------------------------------------------------------------ Welcome */
static void draw_welcome(void)
{
    if (behind_black()) return;
    ui_set_fx(33, 0, 0);
    ui_print("", "", 3, 'c', tr_or("port.welcome.title", "Welcome to tomb of the mask !"), "", 140);
    ui_set_fx(100, 0, 0);
    ui_print("", "", 2, 'c', tr_or("port.welcome.madeBy", "PSP version, made by entitybtw"), "", 112);
    ui_set_fx(160, 0, 0);
    ui_print("", "", 3, 'c', tr_or("port.welcome.controls", "controls"), "", 78);
    ui_set_fx(33, 0, 0);
    ui_print("", "", 2, 'c', tr_or("port.welcome.move", "D-pad: move, select"), "", 50);
    ui_print("", "", 2, 'c', tr_or("port.welcome.press", "X: press, X X: shield"), "", 30);
    ui_print("", "", 2, 'c', tr_or("port.welcome.back", "O: back, START: pause"), "", 10);
    ui_print("", "", 2, 'c', tr_or("port.welcome.tabs", "L / R: menu tabs, triangle: chest"), "", -10);
    ui_print("", "", 2, 'c', tr_or("port.welcome.stick", "analog stick: the cursor"), "", -30);
    ui_action_button(0, -135, 160, 50, 1, 0xfbff00, 0x000000, "text", lang_current() ? tr_or("str.play", "play") : "play", A.DisplayProgress < 0.5 && A.PopUp == 0,
                     "Leaveeditor", 0);
}

/* ------------------------------------------------------------ Home */
static int su_active(void);
static double sm_scroll_for(int i);
static int menu_clickable(void) { return A.DisplayProgress < 0.5 && !strcmp(A.Transition, "0") && ar_hide < 0 && A.PopUp == 0 && !rl_nocoins && !si_open && !rv_open && !pz_open && !ms_open && !nl_open && !su_active(); }

/* ScrollLevelsController.AnimateLastStage (WebGL reference <AnimateLastStage>d__25,
 * research notes), played when the map opens after a win unlocked a
 * stage: the won stage's stars set one by one (0.06 s each, 0..stars), the
 * border ScaleTo 0.5 (0.2 s easeIn), the content MoveTo the new stage (0.3 s
 * easeOut), then ShowUnlockAnimation + the Stage_unlock clip, 0.3 s later
 * set_disabled(false), 0.1 s later the border on the new stage ScaleTo 1
 * (0.2 s easeIn), done 0.3 s later. ShowUnlockAnimation instantiates an effect
 * prefab: the lock gives way to StageUnlockEffect (SpriteEffect, 8 frames
 * stage_unlock_1..8 at 30 fps, removed after the last one). */

static double su_stars(void) { return sv_num(sv_letter(sl_item(&A.level_stats, su_stage - 1), 1)); }
static double su_time(void) { return su_t0 < 0 ? 0 : A.TIMER - su_t0; }
static double su_t_border(void) { return 0.06 * (su_stars() + 1); }   /* T1: ScaleTo 0.5 */
#define SU_T_MOVE (su_t_border() + 0.2)
#define SU_T_UNLOCK (SU_T_MOVE + 0.3)
#define SU_T_ENABLE (SU_T_UNLOCK + 0.3)
#define SU_T_GROW (SU_T_ENABLE + 0.1)
#define SU_T_END (SU_T_GROW + 0.3)

static double su_ease_in(double p) { p = p < 0 ? 0 : p > 1 ? 1 : p; return p * p; }
static double su_ease_out(double p) { p = p < 0 ? 0 : p > 1 ? 1 : p; return 1 - (1 - p) * (1 - p); }

static void su_finish(void)
{
    if (su_stage && su_t0 >= 0) A.CurrentLevel = su_stage;
    su_stage = 0; su_t0 = -1;
}

/* called each Home map frame: start once the transition is over, end it */
static void su_update(void)
{
    double t, to;
    if (!su_stage) return;
    if (su_t0 < 0) {
        if (!home_idle()) return;
        su_t0 = A.TIMER; su_sounded = 0;
    }
    t = su_time();
    to = sm_scroll_for(su_stage - 1);
    if (t < SU_T_MOVE) su_from = A.HomeLevelScroll;
    else A.HomeLevelScroll = A.HomeLevelScrollProgress = su_from + (to - su_from) * su_ease_out((t - SU_T_MOVE) / 0.3);
    if (t >= SU_T_UNLOCK && !su_sounded) { su_sounded = 1; play_apk("Stage_unlock"); }
    if (t >= SU_T_END) su_finish();
}

static int su_active(void) { return su_stage && su_t0 >= 0; }

static void LevelList(void);

/* ------------------------------------------------------------ the roulette
 * The original game's chest popup (PopupRoulette prefab of the Android APK,
 * research/roulette.md): drawn at one PSP pixel per canvas unit, as the
 * original's 284-unit-high canvas is about the PSP's 272 rows. Three panels
 * take turns in the middle, as on the phone: the chest (CHEST, the chest, the
 * free-chest text, OPEN, CANCEL), the wheel, the prize (YOU WON, CLAIM). The
 * spin is NumPlay's port of SpinWheel/FixedUpdate (arcade/progress.c). */

enum { RL_CHEST, RL_WHEEL, RL_REWARD };
static int rl_panel, rl_leaving, rl_close_after;
/* the chest panel opens and closes like the other popups (popup_anim_at, maintainer 2026-12-03) */
static double rl_pop_t0 = -1, rl_pop_hide = -1;
/* slide 0..1 into place; hold: after the stop; arrow: the pointer's swing (degrees);
 * unlock: the reward's Unlock sound countdown */
static double rl_slide = 1, rl_hold, rl_arrow, rl_unlock;
/* the stopped sector's BlinkGreenYellow start; the reward's StarsEffect start */
static double rl_blink_t0 = -1, rl_stars_t0 = -1;
static int rl_prize_kind, rl_prize_amount;          /* 0 coins, 1 mask, 3 shield */
static int rl_prize_mask;                           /* the mask won (tm_masks index) */

#define RL_YELLOW 0xfff600u                          /* the prefab's (1, 0.965, 0) */
static uint32_t rl_rgb(uint32_t rgb) { return res_pen_rgba(rgb, 0); }
static float RX(float x) { return 240.0f + x; }      /* canvas units (y up, centre 0) -> pixels */
static float RY(float y) { return 136.0f - y; }

/* mask i's idle frame `frame` as a shop / prize icon centred on canvas (x, y): about 28 px high at a whole
 * number of pixels an art pixel, yellow (GameSettings._yellowColor, the mask's own colour if it has one), dim
 * when not owned */
static void mask_icon(int i, int frame, float x, float y, int dim)
{
    const ResSprite *m = res_sprite_at(mask_sprite(i, TM_MASK_IDLE, frame));
    uint32_t rgb = i >= 0 && i < tm_mask_count && tm_masks[i].custom_color ? tm_masks[i].main_rgb : RL_YELLOW;
    float k;
    if (!m || !m->w) return;
    k = floorf(28.0f / ((float)m->h / m->res) + 0.5f) / m->res;
    if (k <= 0) k = 1.0f / m->res;
    dr_page(m->page);
    dr_sprite(m->x, m->y, m->w, m->h, floorf(RX(x) - m->w * k / 2), floorf(RY(y) - m->h * k / 2),
              m->w * k, m->h * k, res_pen_rgba(rgb, dim ? 50 : 0));
}

static const ResSprite *rl_art(const char *name) { return res_sprite_at(res_sprite(name)); }

/* a sprite centred on (x, y) units, k pixels per texel row of art */
static void rl_sprite(const char *name, float x, float y, float k, uint32_t rgb)
{
    const ResSprite *c = rl_art(name);
    float s;
    if (!c || !c->w) return;
    s = k / c->res;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, floorf(RX(x) - c->w * s / 2 + 0.5f), floorf(RY(y) - c->h * s / 2 + 0.5f),
              c->w * s, c->h * s, rl_rgb(rgb));
}

/* Unity's sliced Image: corners kept, edges and middle stretched; x, y the
 * box's left and top in pixels */
static void rl_sliced_k(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                        float k, uint32_t rgb);
static void rl_sliced(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                      uint32_t rgb)
{
    rl_sliced_k(name, l, t, w, h, bl, bt, br, bb, 1, rgb);
}

/* a 1-px vertical line h pixels tall centred on (x, y) units: Vertical_line
 * (1 x 120), stretched to h */
static void rl_vline(float x, float y, float h, uint32_t rgb);

/* the same with the borders drawn kx by ky pixels per texel (a scaled transform) */
static void rl_sliced_xy(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                         float kx, float ky, uint32_t tint)
{
    const ResSprite *c = rl_art(name);
    int col, row;
    if (!c || !c->w) return;
    /* borders wider than the art shrink to fit it, in proportion */
    if (bl + br > c->w) { bl = c->w * bl / (bl + br); br = c->w - bl; }
    if (bt + bb > c->h) { bt = c->h * bt / (bt + bb); bb = c->h - bt; }
    dr_page(c->page);
    for (row = 0; row < 3; ++row)
        for (col = 0; col < 3; ++col) {
            int su = col == 0 ? 0 : col == 1 ? bl : c->w - br, sw = col == 0 ? bl : col == 1 ? c->w - bl - br : br;
            int sv = row == 0 ? 0 : row == 1 ? bt : c->h - bb, sh = row == 0 ? bt : row == 1 ? c->h - bt - bb : bb;
            /* no middle texels (Pop_up is 4 x 4 with 2-texel borders): stretch the
             * last border texel, as Unity does */
            if (col == 1 && sw <= 0) { su = bl - 1; sw = 1; }
            if (row == 1 && sh <= 0) { sv = bt - 1; sh = 1; }
            float dx = col == 0 ? l : col == 1 ? l + bl * kx : l + w - br * kx, dw = col == 1 ? w - (bl + br) * kx : sw * kx;
            float dy = row == 0 ? t : row == 1 ? t + bt * ky : t + h - bb * ky, dh = row == 1 ? h - (bt + bb) * ky : sh * ky;
            if (sw > 0 && sh > 0 && dw > 0 && dh > 0) dr_sprite(c->x + su, c->y + sv, sw, sh, dx, dy, dw, dh, tint);
        }
}

/* the same with the borders drawn k pixels per texel */
static void rl_sliced_k(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb,
                        float k, uint32_t rgb)
{
    rl_sliced_xy(name, l, t, w, h, bl, bt, br, bb, k, k, rl_rgb(rgb));
}

static void rl_vline(float x, float y, float h, uint32_t rgb)
{
    rl_sliced("Vertical_line", floorf(RX(x)), floorf(RY(y) - h / 2 + 0.5f), 1, h, 0, 0, 0, 0, rgb);
}

/* the hm_pxl_01 font (the original's): k pixels per font pixel */
/* a character's glyph: the res.pak sprite hm_<code> (builder/totm_builder/lang_art.py) */
static const ResSprite *rl_glyph(unsigned ch) { return res_sprite_at(res_glyph(ch)); }

static int rl_text_w(const char *t, float k)
{
    int w = 0;
    unsigned ch;
    while ((ch = lang_next_char(&t)) != 0) w += lang_glyph_adv(ch == '\n' ? ' ' : ch);
    return (int)((w ? w - 1 : 0) * k);
}

/* centred on x; y = the middle of the caps line (5 font pixels high) */
static void rl_text_c(const char *t, float x, float y, float k, uint32_t tint);
static void rl_text(const char *t, float x, float y, float k, uint32_t rgb)
{
    rl_text_c(t, x, y, k, rl_rgb(rgb));
}

/* t drawn with the pen starting at pixel column px, kx by ky pixels per font
 * pixel, cut of its gaps between characters (each a font pixel of blank,
 * spread evenly over the gaps) dropped */
static void rl_text_cut(const char *t, float px, float y, float kx, float ky, int cut, int gaps, uint32_t tint)
{
    float base = floorf(RY(y) + 2.5f * ky + 0.5f);
    unsigned ch;
    int j = 0;
    while ((ch = lang_next_char(&t)) != 0) {
        const ResSprite *c = rl_glyph(ch);
        if (c && c->w) {
            dr_page(c->page);
            dr_sprite(c->x, c->y, c->w, c->h, px + c->left * kx, base + c->top * ky, c->w * kx, c->h * ky, tint);
        }
        px += (lang_glyph_adv(ch == '\n' ? ' ' : ch) - (j < gaps && (j + 1) * cut / gaps > j * cut / gaps)) * kx;
        ++j;
    }
}

static void rl_text_xy(const char *t, float px, float y, float kx, float ky, uint32_t tint)
{
    rl_text_cut(t, px, y, kx, ky, 0, 1, tint);
}

/* t drawn with the pen starting at pixel column px */
static void rl_text_from(const char *t, float px, float y, float k, uint32_t tint)
{
    rl_text_xy(t, px, y, k, k, tint);
}

/* the same with a final vertex colour (alpha included) */
static void rl_text_c(const char *t, float x, float y, float k, uint32_t tint)
{
    rl_text_from(t, floorf(RX(x) - rl_text_w(t, k) / 2.0f + 0.5f), y, k, tint);
}

/* a CJK glyph (drawn ~11 px high, a line may break on either side of it) */
static int rl_wide_char(unsigned ch) { return ch >= 0x2e80; }

/* centred on x at 1 px a font pixel and fitted to maxw pixels (translated
 * names and labels the original's wider cells hold): first the blank pixel
 * between characters is dropped where needed, nothing of a glyph lost; still
 * too wide, the text is squeezed across. CJK (2 texels a font pixel, glyphs
 * touching once their gap is gone) is only squeezed. */
static void rl_text_fit(const char *t, float x, float y, int maxw, uint32_t rgb)
{
    const char *p = t;
    int w = rl_text_w(t, 1), gaps = -1, cjk = 0, cut = 0;
    unsigned ch;
    float kx = 1;
    while ((ch = lang_next_char(&p)) != 0) {
        ++gaps;
        cjk |= rl_wide_char(ch);
    }
    if (gaps < 1) gaps = 1;
    if (w > maxw && cjk) kx = (float)maxw / (float)w;
    else if (w > maxw && w - maxw <= gaps) cut = w - maxw;
    else if (w > maxw) {
        cut = gaps;
        kx = (float)maxw / (float)(w - gaps);
    }
    rl_text_cut(t, floorf(RX(x) - (w - cut) * kx / 2.0f + 0.5f), y, kx, 1, cut, gaps, rl_rgb(rgb));
}

/* CJK punctuation and small kana that must not start a line */
static int rl_no_line_start(unsigned ch)
{
    static const unsigned no[] = {0x3001, 0x3002, 0x300d, 0x30fc, 0xff09, 0xff0c, 0xff0e, 0xff01, 0xff1f,
                                  0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085, 0x3087,
                                  0x30a1, 0x30a3, 0x30a5, 0x30a7, 0x30a9, 0x30c3, 0x30e3, 0x30e5, 0x30e7};
    unsigned i;
    if (ch < 0x80) return strchr(".,!?:;)%", (int)ch) != 0;
    for (i = 0; i < sizeof no / sizeof *no; ++i)
        if (no[i] == ch) return 1;
    return 0;
}

/* t's '\n' lines, each further broken to maxw pixels at spaces or beside a
 * CJK glyph (a word wider than maxw breaks where it overflows); returns the
 * line count, *wide set if any line holds a CJK glyph */
static int rl_wrap(const char *t, int maxw, char (*out)[96], int max, int *wide)
{
    int n = 0;
    *wide = 0;
    while (*t && n < max) {
        const char *s, *p, *end = 0, *next = 0, *q;
        unsigned ch, prev = 0;
        int w = 0;
        while (*t == ' ') ++t;
        s = p = t;
        for (;; p = q, prev = ch) {
            q = p;
            ch = lang_next_char(&q);
            if (!ch || ch == '\n') { end = p; next = q; break; }
            if (p > s && (ch == ' ' || ((rl_wide_char(ch) || rl_wide_char(prev)) && !rl_no_line_start(ch)))) {
                end = p;
                next = ch == ' ' ? q : p;
            }
            if (rl_wide_char(ch)) *wide = 1;
            w += lang_glyph_adv(ch);
            if (w - 1 > maxw && p > s) {
                if (!end) end = next = p;
                break;
            }
        }
        while (end > s && end[-1] == ' ') --end;
        snprintf(out[n++], sizeof out[0], "%.*s", (int)(end - s), s);
        t = next;
    }
    return n;
}

/* centred on x by the glyphs' ink, not their advances (badge counts: a "1"
 * is narrower than its advance and would sit off the circle's middle) */
static void rl_text_ink(const char *t, float x, float y, float k, uint32_t rgb)
{
    int pen = 0, lo = 1 << 30, hi = -(1 << 30);
    const char *s = t;
    unsigned ch;
    while ((ch = lang_next_char(&s)) != 0) {
        const ResSprite *c = rl_glyph(ch);
        if (c && c->w) {
            if (pen + c->left < lo) lo = pen + c->left;
            if (pen + c->left + c->w > hi) hi = pen + c->left + c->w;
        }
        pen += lang_glyph_adv(ch == '\n' ? ' ' : ch);
    }
    if (lo > hi) return;
    rl_text_from(t, floorf(RX(x) - (lo + hi) * k / 2.0f + 0.5f), y, k, rl_rgb(rgb));
}

/* two lines split at '\n', centred on (x, y); the font's line height is 11 */
/* lines 11 apart, centred on y as a block (translations may have three) */
static void rl_text2(const char *t, float x, float y, uint32_t rgb)
{
    char a[128];
    const char *p;
    int n = 1, i;
    for (p = t; *p; ++p) n += *p == '\n';
    for (i = 0; i < n; ++i) {
        const char *nl = strchr(t, '\n');
        int len = nl ? (int)(nl - t) : (int)strlen(t);
        snprintf(a, sizeof a, "%.*s", len, t);
        rl_text(a, x, y + (n - 1) * 5.5f - i * 11.0f, 1, rgb);
        t += len + (nl ? 1 : 0);
    }
}

/* ------------------------------------------------------------ Title (StartGame) */
/* The WebGL ScreenLogo, LogoScreenController (research/webgl-title.md).
 * Canvas units are pixels (RX, RY), y up, 0 at the screen centre. */
#define TI_RGB 0xd600ffu        /* the prefabs' colour (0.839, 0, 1) */
#define TI_W 490.0f             /* Start: the canvas width + 10 */
#define TI_CLOUDS 7
static struct { float x, y, speed; int kind, z; } ti_cloud[TI_CLOUDS];
static int ti_z, ti_logo_snd, ti_music;
static double ti_t0, ti_label, ti_tap;
static const SeRect ti_stars = {0, 80, 480, 112, 10, 6};   /* StarsEffect: rect, rate, prefabs */

static void ti_cloud_new(int i, float x)
{
    ti_cloud[i].x = x;
    ti_cloud[i].kind = rndi(1, 3);
    ti_cloud[i].speed = (float)rnd(8, 12);
    ti_cloud[i].z = --ti_z;                      /* SetAsFirstSibling: behind the rest */
}

/* SplashScreen (SplashScreenController, once per boot): on black, LogoPG
 * (red plate, white text) and LogoHM fade in over 0.3 s (scene 0), stay
 * until 1 s from the start (FadeOutAndStartGame) and fade out over 0.3 s;
 * then the logo screen starts. Canvas 1370 x 2436 matched to the height. */
#define SP_IN 0.3
#define SP_OUT 1.0
static double ti_splash = -1;
static int ti_splash_done;

static void intro_start(void);
static void ti_sprite(const char *name, float x, float y, uint32_t rgba);

static int draw_splash(void)
{
    double t = A.TIMER - ti_splash, a;
    const float k = 272.0f / 2436;
    uint32_t al;
    if (ti_splash < 0) return 0;
    if (t >= SP_OUT + 0.3) { ti_splash = -1; ti_splash_done = 1; intro_start(); return 0; }
    a = t < SP_IN ? t / SP_IN : t < SP_OUT ? 1 : 1 - (t - SP_OUT) / 0.3;
    al = (uint32_t)(fmax(0, fmin(1, a)) * 255 + 0.5) << 24;
    ui_flush();
    dr_rect(0, 0, 480, 272, 0xff000000u);
    /* LogoPG: top at 430 units, LogoHM: top at -20; both pivoted at the top
     * centre: the WebGL sprites themselves, scaled to the canvas (1018 x 162 ->
     * 114 x 18, 822 x 460 -> 92 x 51) in full colour (res_images, dr_image) */
    dr_image("LogoPG", floorf(RX(-57) + 0.5f), floorf(RY(430 * k) + 0.5f), al | 0xffffffu);
    dr_image("LogoHM", floorf(RX(-46) + 0.5f), floorf(RY(-20 * k) + 0.5f), al | 0xffffffu);
    return 1;
}

static void intro_reset(void)
{
    se_on = 0;
    if (!ti_splash_done) { ti_splash = A.TIMER; ti_t0 = A.TIMER + 1e9; ti_label = ti_tap = -1; return; }
    intro_start();
}

static void intro_start(void)
{
    int i;
    ti_t0 = A.TIMER; ti_label = ti_tap = -1;
    ti_logo_snd = ti_music = 0;
    se_on = 0;                                   /* the emitter's ActivateEmitter */
    for (i = 0; i < TI_CLOUDS; ++i) {
        ti_cloud[i].y = -60.0f + 15.0f * i;
        ti_cloud_new(i, (float)rnd(-TI_W, TI_W * 0.5f));
    }
}

/* an Image at 1:1 whose pivot is (x, y), on whole pixels */
static void ti_sprite(const char *name, float x, float y, uint32_t rgba)
{
    const ResSprite *c = rl_art(name);
    if (!c || !c->w) return;
    dr_page(c->page);
    dr_sprite(c->x, c->y, c->w, c->h, floorf(RX(x) + c->left + 0.5f), floorf(RY(y) + c->top + 0.5f),
              c->w, c->h, rgba);
}

/* MainTower / MainWater / MainBoat: n frames at 6 fps, looped */
static int ti_frame(double t, int n) { return (int)fmod(t * 6, n) + 1; }

/* TapToPlay (1.3 s loop, 20 fps clip): r, g, b as cubic segments
 * a dt^3 + b dt^2 + c dt + d from each key */
static float ti_curve(const float key[6], const float co[6][3][4], int ch, float t)
{
    int i = 0;
    float dt;
    while (i < 5 && t >= key[i + 1]) ++i;
    dt = t - key[i];
    return ((co[i][ch][0] * dt + co[i][ch][1]) * dt + co[i][ch][2]) * dt + co[i][ch][3];
}

static uint32_t ti_label_rgba(double e)
{
    static const float key[6] = {0, 0.35f, 0.6f, 0.7f, 0.95f, 1.3f};
    static const float co[6][3][4] = {
        {{2.625f, -0.919f, 0, 0.839f}, {15.75f, -5.513f, 0, 0}, {-16.327f, 5.714f, 0, 1}},
        {{-10.29f, 3.859f, 0.322f, 0.839f}, {-61.741f, 23.153f, 1.929f, 0}, {64, -24, -2, 1}},
        {{0, -3.216f, 0.322f, 1}, {0, -19.294f, 1.929f, 0.965f}, {0, 20, -2, 0}},
        {{10.29f, -3.859f, -0.322f, 1}, {61.741f, -23.153f, -1.929f, 0.965f}, {-64, 24, 2, 0}},
        {{-2.625f, 1.838f, -0.322f, 0.839f}, {-15.75f, 11.025f, -1.929f, 0}, {16.327f, -11.429f, 2, 1}},
        {{0, 0, 0, 0.839f}, {0, 0, 0, 0}, {0, 0, 0, 1}}};
    float r = 0.839f, g = 0, b = 1, a = 1;
    if (e < 0.7) a = (float)((-5.831 * e + 6.122) * e * e);     /* TapToPlayAppear: alpha */
    else if (e >= 1.0) {                                         /* exit time 1.001: TapToPlay */
        float t = (float)fmod(e - 1.0, 1.3);
        r = ti_curve(key, co, 0, t); g = ti_curve(key, co, 1, t); b = ti_curve(key, co, 2, t);
    }
#define TI_C(v) ((uint32_t)(fminf(fmaxf(v, 0), 1) * 255 + 0.5f))
    return TI_C(a) << 24 | TI_C(b) << 16 | TI_C(g) << 8 | TI_C(r);
#undef TI_C
}

/* the background's scale after the tap: DOScale 0.96 in 0.2 s OutQuad, then
 * 120 in 0.5 s InOutQuad, then StartGame */
static float ti_zoom(double e)
{
    double u;
    if (e < 0.2) { u = e / 0.2; return (float)(1 - 0.04 * (1 - (1 - u) * (1 - u))); }
    u = fmin((e - 0.2) / 0.5, 1);
    u = u < 0.5 ? 2 * u * u : 1 - (2 - 2 * u) * (2 - 2 * u) / 2;
    return (float)(0.96 + 119.04 * u);
}

static void draw_intro(double dt)
{
    double t = A.TIMER - ti_t0;
    int i, j, order[TI_CLOUDS];
    char n[24];
    if (draw_splash()) return;
    t = A.TIMER - ti_t0;
    /* StartGameRoutine: 0.1 s, the Logo and its sound; 2.0 s more, the mask
     * fades out (2 s) with music_logo fading in; the label once it is gone */
    if (!ti_logo_snd && t >= 0.1) { ti_logo_snd = 1; play_apk("Logo"); }
    if (!ti_music && t >= 2.1) { ti_music = 1; music(3); }
    if (ti_label < 0 && t >= 4.1) ti_label = A.TIMER;
    if (host.music_gain) {
        if (ti_tap >= 0) host.music_gain((int)(256 * fmax(0, 1 - (A.TIMER - ti_tap) / 0.7)));
        else if (ti_music) host.music_gain((int)(256 * fmin(1, (t - 2.1) / 2)));
    }
    ui_flush();
    dr_rect(0, 0, 480, 272, 0xff000000u);                     /* ScreenLogo's own black Image */
    if (ti_tap >= 0) dr_scene_zoom(ti_zoom(A.TIMER - ti_tap), 240, 136);
    /* StarsEffect: the newest star is the first sibling, drawn first */
    se_run(&ti_stars);
    for (i = se_n - 1; i >= 0; --i) {
        snprintf(n, sizeof n, "Star_%d_%d", se_star[i].kind, se_frame(i) + 1);
        ti_sprite(n, se_star[i].x, se_star[i].y, res_pen_rgba(TI_RGB, 0));
    }
    /* CloudsContainer (centre (0, 80)): pivot at the cloud's right bottom */
    for (i = 0; i < TI_CLOUDS; ++i) {
        ti_cloud[i].x += (float)dt * ti_cloud[i].speed;
        if (ti_cloud[i].x > TI_W * 0.5f + 55) ti_cloud_new(i, (float)rnd(-TI_W, -TI_W * 0.5f));
        for (j = i; j > 0 && ti_cloud[order[j - 1]].z > ti_cloud[i].z; --j) order[j] = order[j - 1];
        order[j] = i;
    }
    for (i = 0; i < TI_CLOUDS; ++i) {
        const ResSprite *c;
        snprintf(n, sizeof n, "Cloud_%d", ti_cloud[order[i]].kind);
        c = rl_art(n);
        if (!c || !c->w) continue;
        dr_page(c->page);
        dr_sprite(c->x, c->y, c->w, c->h, RX(ti_cloud[order[i]].x) - c->w, RY(80 + ti_cloud[order[i]].y) - c->h,
                  c->w, c->h, res_pen_rgba(TI_RGB, 0));
    }
    /* Tower (bottom centre (0, -14), 108 x 35) and its sliced TowerTop
     * (62 x 232.1 from 17 above the tower's middle; borders bottom 28, top 1) */
    snprintf(n, sizeof n, "Tower_%d", ti_frame(t, 8));
    ti_sprite(n, 0, 3.5f, res_pen_rgba(TI_RGB, 0));
    rl_sliced_k("Tower_top", RX(-31), RY(20.5f + 232.1f), 62, 232.1f, 0, 1, 0, 28, 1, TI_RGB);
    /* Water: the 496 x 52 intro_water art in a 526 x 41 rect (bottom centre
     * (0, -55)), stretched as the Image does */
    {
        const ResSprite *c;
        snprintf(n, sizeof n, "intro_water_0%d", ti_frame(t, 4));
        c = rl_art(n);
        if (c && c->w) {
            float sx = 526.0f / 496, sy = 41.0f / 52;
            dr_page(c->page);
            dr_sprite(c->x, c->y, c->w, c->h, RX(0) + c->left * sx, RY(-34.5f) + c->top * sy,
                      c->w * sx, c->h * sy, res_pen_rgba(TI_RGB, 0));
        }
    }
    snprintf(n, sizeof n, "Ship_%d", ti_frame(t, 16));                /* Boat: left bottom (41, -17) */
    ti_sprite(n, 53.5f, -7, res_pen_rgba(TI_RGB, 0));
    ti_sprite("Shelzy", 0, -116, res_pen_rgba(0xd400ffu, 0));        /* white Image, magenta art */
    if (ti_label >= 0 && ti_tap < 0)                                  /* BtnTapToPlay/label, size 8 */
        rl_text_c(tr_or("port.pressXToPlay", "PRESS X TO PLAY"), 0.5f, -76.5f, 1, ti_label_rgba(A.TIMER - ti_label));
    /* the AnimatedMask (opaque, then FadeOut(2, 1): black linear over 2 s,
     * the stripes InQuad over the last 1 s); the Logo stays above it */
    if (t < 4.1) {
        double u = t < 2.1 ? 0 : t - 2.1, v = u < 1 ? 0 : u - 1;
        glitch_mask((float)(1 - u / 2), (float)(1 - v * v));
    }
    /* Logo (centre (0, 60), yellow): MainLogo, Logo_reveal_1..13 at 15 fps */
    if (t >= 0.1) {
        snprintf(n, sizeof n, "Logo_reveal_%d", (int)fmin(13, floor((t - 0.1) * 15) + 1));
        ti_sprite(n, 0, 60, rl_rgb(RL_YELLOW));
    }
    dr_scene_zoom(1, 240, 136);
    if (ti_tap >= 0 && A.TIMER - ti_tap >= 0.7) {                     /* the callback: StartGame */
        se_on = 0;
        music(0);
        if (!A.Welcome) app_switch_backdrop("Home");
        else { A.Welcome = 0; save_progress(); app_switch_backdrop("Welcome"); }
        screen_open();
    }
}

/* BtnTapToPlayPressed: only while the label is shown; hides it */
static void intro_click(void)
{
    if (ti_label < 0 || ti_tap >= 0) return;
    ti_tap = A.TIMER;
    play_apk("Fade_zoom_1");                                         /* GameStateController.PlayFadeSound */
}

int app_title_ready(void) { return strcmp(A.backdrop, "StartGame") || ti_label >= 0; }

int app_reveal_active(void)
{
    double t = A.TIMER - ti_t0;
    return !strcmp(A.backdrop, "StartGame") && t >= 2.1 && t < 4.1;
}


/* a header line with its label on a yellow plate (line_header + label_container) */
static void rl_header(const char *label, float ox, float y)
{
    int w = rl_text_w(label, 1) + 8;
    rl_sprite("Line_for_settings", ox, y + 0.5f, 1, 0x000000);
    dr_rect(floorf(RX(ox) - w / 2.0f), RY(y) - 6, (float)w, 12, rl_rgb(RL_YELLOW));
    rl_text(label, ox, y + 0.5f, 1, 0x000000);
}

/* a button: bottom-centre (x, y) units, w x h; the label 1 unit above centre */
static void rl_button_k(float x, float y, float w, float h, uint32_t rgb, const char *label, float k,
                        const char *action, int clickable)
{
    int down = !strcmp(ui_current_click(), action);
    float l = floorf(RX(x - w / 2) + 0.5f), t = floorf(RY(y + h) + 0.5f) + (down ? 2 : 0);
    ui_click_zone((x) / RES_SCALE, (y + h / 2) / RES_SCALE, w / RES_SCALE, h / RES_SCALE, action, clickable);
    rl_sliced("Button", l, t, w, h - (down ? 2 : 0), 10, 10, 10, 10, rgb);
    /* a translated label wider than the button drops to whole-pixel scales
     * that fit (k 2 -> 1); one still too wide is squeezed across */
    while (k > 1 && rl_text_w(label, k) > w - 8) k -= 1;
    if (k == 1) rl_text_fit(label, x, y + h / 2 + 1 - (down ? 2 : 0), (int)w - 8, 0x000000);
    else rl_text(label, x, y + h / 2 + 1 - (down ? 2 : 0), k, 0x000000);
}

static void rl_button(float x, float y, float w, float h, uint32_t rgb, const char *label, const char *action,
                      int clickable)
{
    rl_button_k(x, y, w, h, rgb, label, 1, action, clickable);
}

/* ------------------------------------------------------------ the story map
 * WebGL ScrollLevels (research/webgl-story-map-tree.txt; reference
 * ScrollLevelsController.Initialize / ContentOffsetWithStagePosition,
 * ButtonArcadeLevelController.set_disabled / set_starsCount /
 * ShowUnlockAnimation / OnPointerDown). Stage i (0-based) sits at content x
 * 21 + 54 * (i / 2) units, in the top row when i % 4 is 0 or 3, else the
 * bottom one; a line joins it to stage i - 1 (left for even i, up for
 * i % 4 == 1, down for i % 4 == 3), yellow when stage i is open, else
 * purple, and a purple line leads from the last stage to NodeComingSoon
 * (61 units further). The border (ImgActive) marks the last open stage and
 * the content scrolls so it is centred (clamped to the content). A button
 * open: Button sprite, yellow, its number, three Star_small (yellow per star
 * won, else purple), the AllDotsIndicator while the stage's prize is not
 * taken (StageSpinGained false); pressed: Button_tap, label 2 units down.
 * Locked: Button_tap, purple, a black Lock_icon.
 * PSP: drawn at 2x like the arcade node; the rows are 70 px apart instead of
 * 104 and NodeComingSoon fills the band (140 px instead of 154) so the map fits
 * between the header text and the chest bar. ImgActive's Animator2d is not
 * recorded (drawn still). */
#define SM_K 2.0f                     /* pixels per canvas unit */
#define SM_VIEW (480.0f / SM_K)       /* the viewport, units */
#define SM_Y 14.0f                    /* the rows' middle, pixels (y up) */
#define SM_ROW 35.0f                  /* half the rows' distance, pixels */
#define SM_TOP 77.0f                  /* the band NodeComingSoon fills, pixels */
#define SM_BOTTOM (-63.0f)
#define SM_PURPLE 0xd600ffu           /* the prefab's (0.839, 0, 1) */

static float sm_x(int i) { return 21.0f + 54.0f * (i / 2); }
static float sm_y(int i) { int r = i % 2; return SM_Y + (i % 4 >= 2 ? r : !r) * 2 * SM_ROW - SM_ROW; }
static float sm_max_scroll(void) { float m = sm_x(A.level_count - 1) + 61 - SM_VIEW / 2; return m > 0 ? m : 0; }
static double sm_scroll_for(int i)
{
    double s = sm_x(i) - SM_VIEW / 2;
    return s < 0 ? 0 : s > sm_max_scroll() ? sm_max_scroll() : s;
}
static float sm_px(float x) { return SM_K * (float)(x - A.HomeLevelScroll) - 240.0f; }   /* units -> pixels */

/* a w x h pixel rectangle centred on (x, y) pixels */
static void sm_rect(float x, float y, float w, float h, uint32_t rgb)
{
    dr_rect(floorf(RX(x - w / 2) + 0.5f), floorf(RY(y + h / 2) + 0.5f), w, h, rl_rgb(rgb));
}

/* Coming_soon_frame_vert/horiz cut to len texels, drawn SM_K per texel from
 * the pixel (l, t) */
static void sm_frame(const char *name, float l, float t, int len)
{
    const ResSprite *c = rl_art(name);
    int vert = c && c->h > c->w;
    if (!c || !c->w) return;
    dr_page(c->page);
    dr_sprite(c->x, c->y, vert ? c->w : len, vert ? len : c->h, RX(l), RY(t),
              (vert ? c->w : len) * SM_K, (vert ? len : c->h) * SM_K, rl_rgb(SM_PURPLE));
}

static void sm_coming_soon(float cx)
{
    float l = cx - 31 * SM_K, r = cx + 31 * SM_K, h = SM_TOP - SM_BOTTOM, cy = (SM_TOP + SM_BOTTOM) / 2;
    int vlen = (int)(h / SM_K) - 2;                  /* 75 of WebGL's 77 */
    if (r < -240 || l > 240) return;
    sm_rect(cx, cy, r - l, h, 0x000000);
    sm_frame("Coming_soon_frame_vert", l + SM_K, cy + vlen * SM_K / 2, vlen);
    sm_frame("Coming_soon_frame_vert", r - 2 * SM_K, cy + vlen * SM_K / 2, vlen);
    sm_frame("Coming_soon_frame_horiz", cx - 30 * SM_K, SM_TOP - SM_K, 60);
    sm_frame("Coming_soon_frame_horiz", cx - 30 * SM_K, SM_BOTTOM + 2 * SM_K, 60);
    /* str.comingSoon.header (size 8) 12 units over the middle, .text (size 12)
     * 16 under it; the offsets squeezed with the node */
    {
        char l[48];
        rl_text(tr_line(l, sizeof l, "str.comingSoon.header", "NEW\nADVENTURES", 0), cx, cy + 22 + 11, SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.header", "NEW\nADVENTURES", 1), cx, cy + 22 - 11, SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.text", "ARE\nCOMING", 0), cx, cy - 29 + 16.5f, 1.5f * SM_K, SM_PURPLE);
        rl_text(tr_line(l, sizeof l, "str.comingSoon.text", "ARE\nCOMING", 1), cx, cy - 29 - 16.5f, 1.5f * SM_K, SM_PURPLE);
    }
}

static void LevelList(void)
{
    int i, n = A.level_count, open = (int)fmin(A.UnlockedLevels, n);
    double t = su_time();
    int unlocking = su_stage && su_stage <= A.UnlockedLevels && t < SU_T_ENABLE;   /* su_stage still disabled */
    int border_at = (su_stage && t < SU_T_GROW ? su_stage - 1 : open) - 1;
    double border_k = !su_stage ? 1 : t < su_t_border() ? 1 : t < SU_T_GROW
        ? 1 - 0.5 * su_ease_in((t - su_t_border()) / 0.2) : 0.5 + 0.5 * su_ease_in((t - SU_T_GROW) / 0.2);
    /* only the columns on screen (soft-float doubles cost on the PSP) */
    int i0 = 2 * (int)floor((A.HomeLevelScroll - 21 - 54) / 54), i1 = 2 * (int)ceil((A.HomeLevelScroll + SM_VIEW - 21 + 54) / 54) + 1;
    if (i0 < 0) i0 = 0;
    if (i1 > n - 1) i1 = n - 1;
    /* Lines */
    for (i = i0 > 0 ? i0 : 1; i <= i1; ++i) {
        float x = sm_px(sm_x(i)), y = sm_y(i);
        uint32_t c = i < A.UnlockedLevels ? RL_YELLOW : SM_PURPLE;
        if (i % 2 == 0) sm_rect(x - 25 * SM_K, y, 50 * SM_K, 2 * SM_K, c);
        else sm_rect(x, SM_Y, 2 * SM_K, 2 * SM_ROW, c);
    }
    if (i1 == n - 1) sm_rect(sm_px(sm_x(n - 1)) + 29 * SM_K, sm_y(n - 1), 50 * SM_K, 2 * SM_K, SM_PURPLE);
    /* ImgActive */
    if (border_at >= i0 && border_at <= i1 && border_k > 0) {
        char act[24];
        snprintf(act, sizeof act, "HomeLevel%d", border_at + 1);
        rl_sprite(strcmp(ui_current_click(), act) ? "Map_selected" : "Map_selected_tap", sm_px(sm_x(border_at)),
                  sm_y(border_at), (float)(SM_K * border_k), 0xffffff);
    }
    sm_coming_soon(sm_px(sm_x(n - 1) + 61));
    /* the buttons */
    for (i = i0; i <= i1; ++i) {
        float x = sm_px(sm_x(i)), y = sm_y(i), l = floorf(RX(x - 16 * SM_K) + 0.5f), top = floorf(RY(y + 13 * SM_K) + 0.5f);
        int p = i + 1, j, stars;
        char act[24], num[8];
        if (x < -240 - 20 * SM_K || x > 240 + 20 * SM_K) continue;
        snprintf(act, sizeof act, "HomeLevel%d", p);
        if (p > A.UnlockedLevels || (unlocking && p == su_stage)) {
            double e = p == su_stage && unlocking && t >= SU_T_UNLOCK ? t - SU_T_UNLOCK : -1;
            /* ShowUnlockAnimation: yellow, the number back, the lock -> StageUnlockEffect */
            rl_sliced_k("Button_tap", l, top, 32 * SM_K, 26 * SM_K, 10, 10, 10, 10, SM_K, e >= 0 ? RL_YELLOW : SM_PURPLE);
            if (e < 0) { rl_sprite("Lock_icon", x, y + SM_K, SM_K, 0x000000); continue; }
            snprintf(num, sizeof num, "%d", p);
            rl_text(num, x, y - 2 * SM_K, 2 * SM_K, 0x000000);
            if ((int)(e * 30) < 8) {
                char fx[24];
                snprintf(fx, sizeof fx, "stage_unlock_%d", (int)(e * 30) + 1);
                rl_sprite(fx, x, y + SM_K, SM_K, RL_YELLOW);
            }
            continue;
        }
        {
            int down = !strcmp(ui_current_click(), act);
            ui_click_zone(x / RES_SCALE, y / RES_SCALE, 32 * SM_K / RES_SCALE, 26 * SM_K / RES_SCALE, act, menu_clickable());
            rl_sliced_k(down ? "Button_tap" : "Button", l, top, 32 * SM_K, 26 * SM_K, 10, 10, 10, 10, SM_K, RL_YELLOW);
            snprintf(num, sizeof num, "%d", p);
            rl_text(num, x, y - (down ? 2 * SM_K : 0), 2 * SM_K, 0x000000);
        }
        if (strcmp(sv_letter(sl_item(&A.level_stats, p), 2).s, "1")) {     /* the prize not taken yet */
            rl_sprite("AllDotsIndicator", x + 11.5f * SM_K, y + 8.5f * SM_K, SM_K, 0x000000);
            sm_rect(x + 11.5f * SM_K, y + 8.5f * SM_K, 3 * SM_K, 3 * SM_K, RL_YELLOW);
        }
        stars = su_stage && p == su_stage - 1   /* set_starsCount(0..stars), 0.06 s apart */
            ? (int)fmin(su_stars(), floor(t / 0.06)) : (int)sv_num(sv_letter(sl_item(&A.level_stats, p), 1));
        for (j = 0; j < 3; ++j)
            rl_sprite("Star_small", x + (j - 1) * 10 * SM_K, y - 16 * SM_K, SM_K, j < stars ? RL_YELLOW : SM_PURPLE);
    }
}

/* get_freeSpins: freeSpins <= 0 and a whole cooldown since the stamp ->
 * freeSpins = min(1, ...), the stamp moves on by whole cooldowns */
static void chest_update(void)
{
    long long now = (long long)time(NULL), el;
    if (now < chest_stamp) chest_stamp = now;          /* the clock was turned back */
    el = now - chest_stamp;
    if (!chest_free && el >= TM_CHEST_WAIT) {
        chest_free = 1;
        chest_stamp += el / TM_CHEST_WAIT * TM_CHEST_WAIT;
        el = now - chest_stamp;
    }
    chest_wait = chest_free ? 0 : (double)(TM_CHEST_WAIT - el);
}

static int chest_is_free(void) { chest_update(); return chest_free; }

static void rl_go(int panel)
{
    rl_panel = panel; rl_slide = 0; rl_leaving = 0;
    if (panel != RL_CHEST) rl_pop_t0 = rl_pop_hide = -1;
    /* SetContentType: every sector's Animator gets disabled = true (BlinkReset)
     * and StarsEffect.StopEmitter; ShowContentReward's Sequence calls
     * ActivateEmitter right after its DOSizeDelta (0.06 s), 0.34 s after
     * HideContent. ASSUMED: that callback is <ShowContentReward>b__96_1 (the
     * one that calls ActivateEmitter; lambda order from the metadata tokens). */
    rl_blink_t0 = -1;
    rl_stars_t0 = panel == RL_REWARD ? A.TIMER + 0.34 + 0.06 : -1;
    stars_effect(NULL, 0);
}

static void roulette_open_popup(void)
{
    roulette_open = 1; A.PopUp = 2;
    memset(&wheel, 0, sizeof wheel);
    rl_close_after = 0; rl_hold = 0; rl_arrow = 0; rl_unlock = 0; rl_nocoins = 0;
    rl_go(RL_CHEST);
    rl_slide = 1; rl_pop_t0 = A.TIMER; rl_pop_hide = -1;
    play_sound("PopUpShow");
}

static void roulette_close(void)
{
    if (rl_nocoins) { rl_nocoins = 0; play_sound("PopUpHide"); return; }
    if (rl_panel == RL_REWARD) { roulette_claim(); return; }   /* the prize is never lost */
    if (wheel.spinning || rl_panel == RL_WHEEL || rl_leaving) return;
    if (rl_panel == RL_CHEST) { if (rl_pop_hide < 0) rl_pop_hide = A.TIMER; }
    else { rl_leaving = 1; rl_slide = 0; rl_close_after = 1; }
    play_sound("PopUpHide");
}

/* BtnOpenPressed: a free chest, or 200 coins; then the wheel comes in and spins */
static void roulette_spin(void)
{
    if (wheel.spinning || rl_panel != RL_CHEST || rl_leaving) return;
    memset(&wheel_p, 0, sizeof wheel_p);
    wheel_p.coins = (uint32_t)E.Coins;
    wheel_p.masks = 0xFFFF;                  /* the box is resolved here (rl_box) */
    wheel_p.chest_free = chest_is_free();
    wheel_p.chest_wait = wheel_p.chest_free ? 0 : 1;
    wheel_p.wheel_plays = (uint16_t)A.wheel_plays;
    if (!tm_wheel_start(&wheel_p, &wheel, &wheel_rng)) {
        /* BtnOpenPressed, Coins: ChangeCoinsCountBy(-200) failed -> ShowCoinsShop
         * = GameStateController's notEnoughCoinsPopupPrefab (PopupNoCoins) */
        rl_nocoins = 1;
        play_sound("PopUpShow");
        return;
    }
    /* set_freeSpins(0) from 1 stamps the time */
    if (chest_is_free()) { chest_free = 0; chest_stamp = (long long)time(NULL); chest_wait = TM_CHEST_WAIT; }
    E.Coins = wheel_p.coins;
    A.wheel_plays = wheel_p.wheel_plays;
    if (host.powerups) {                     /* tm_wheel_start's mission 7 on the real progress */
        tm_mission_add((tm_progress *)host.powerups(), 7, 1);
        if (host.powerups_save) host.powerups_save();
    }
    rl_prize_kind = -1;
    save_progress();
    rl_go(RL_WHEEL);
    play_apk("Wheel_start");                 /* RouletteController: Wheel_start */
}

/* ProcessPrize for the box, with the APK's weights (tm_eco, research/il2cpp-economy.md):
 * a mask (weight: the chest masks still locked, mask.h), coins base x min..max, a shield.
 * Energy and skipit (online features) have no PSP counterpart and are left out. */
static void rl_box(void)
{
    int locked = mask_chest_count(), r = rand() % (locked + tm_eco.roulette_w_coins + tm_eco.roulette_w_shield);
    if (r < locked) {
        rl_prize_mask = mask_chest_pick(r);
        mask_give(rl_prize_mask);
        mask_wear(rl_prize_mask);
        rl_prize_kind = 1; rl_prize_amount = 1;
    } else if (r < locked + tm_eco.roulette_w_coins) {
        rl_prize_kind = 0; rl_prize_amount = tm_eco.roulette_coin_base * rndi(tm_eco.roulette_coin_min, tm_eco.roulette_coin_max);
    } else {
        rl_prize_kind = 3; rl_prize_amount = 1;
    }
}

static void roulette_step(double dt)
{
    int n = (int)(dt * 60 + 0.5), i;
    if (n < 1) n = 1;
    if (rl_slide < 1) {
        rl_slide += dt / 0.3;
        if (rl_slide >= 1) {
            rl_slide = 1;
            if (rl_leaving && rl_close_after) {
                roulette_open = 0; A.PopUp = 0; rl_leaving = 0; rl_close_after = 0;
                memset(&wheel, 0, sizeof wheel);
                rl_stars_t0 = -1;
                stars_effect(NULL, 0);
                return;
            }
        }
    }
    /* RouletteController.FixedUpdate (WebGL reference func 55462): within 8 degrees past
     * a peg the arrow rides it (5 x the overlap), else it falls back at 600
     * degrees/s; when a forward-turning wheel lets the arrow go, the Wheel pip
     * plays at pitch Random.Range(1, 1.04). A peg left by the roll-back is silent. */
    for (i = 0; i < n && rl_panel == RL_WHEEL && rl_slide >= 1; ++i) {
        int peg = wheel.peg;
        int32_t g;
        if (wheel.spinning) tm_wheel_step(&wheel_p, &wheel, &wheel_rng);
        g = -wheel.angle;
        while (g > 45 * 1024) g -= 45 * 1024;
        if (wheel.spinning && g >= 0 && g <= 8 * 1024) rl_arrow = g * 5 / 1024.0;
        else {
            rl_arrow = rl_arrow > 10 ? rl_arrow - 10 : 0;
            if (peg && !wheel.peg && !wheel.done) play_apk_pitch("Wheel", 1 + (rand() % 1001) / 25000.0);
        }
        if (wheel.done && rl_prize_kind < 0) {
            /* AnimateSector: Wheel_stop, ProcessPrize, HideContent(reward, 1.0) */
            if (wheel.sector == 3) rl_box();
            else if (wheel.kind == 3) { rl_prize_kind = 3; rl_prize_amount = 1; }
            else { rl_prize_kind = 0; rl_prize_amount = wheel.amount; }
            play_apk("Wheel_stop");
            rl_blink_t0 = A.TIMER;               /* AnimateSector: SetBool(disabled, false) */
            rl_hold = 1.0;
        }
    }
    if (rl_panel == RL_WHEEL && !wheel.spinning && rl_prize_kind >= 0 && rl_hold > 0) {
        rl_hold -= dt;
        if (rl_hold <= 0) {
            rl_go(RL_REWARD);
            /* HideContent: +0.34 s ShowContentReward, whose Sequence reaches
             * AnimateReward (Unlock, every prize) after DOSizeDelta 0.06 s,
             * 0.19 s and DOScale 0.1 s. ASSUMED: its first AppendInterval
             * (a variable) is 0. */
            rl_unlock = 0.34 + 0.06 + 0.19 + 0.1;
        }
    }
    if (rl_unlock > 0 && (rl_unlock -= dt) <= 0 && rl_panel == RL_REWARD) play_apk("Unlock");
}

/* ClaimPrize: the prize is given when claimed */
static void roulette_claim(void)
{
    if (rl_panel != RL_REWARD || rl_leaving) return;
    if (rl_prize_kind == 0) E.Coins += rl_prize_amount;
    else if (rl_prize_kind == 3 && host.add_shield) host.add_shield();
    engine_sound("Buy");
    save_progress();
    rl_leaving = 1; rl_slide = 0; rl_close_after = 1;
}

/* the panels come in from the left and leave to the right... as on the phone,
 * where they sit a screen apart: ease out over 0.3 s */
static float rl_offset(int panel)
{
    double e = 1 - (1 - rl_slide) * (1 - rl_slide) * (1 - rl_slide);
    if (panel != rl_panel) return 9999;
    return rl_leaving ? (float)(-300 * e) : (float)(300 * (1 - e));
}

/* PopupNoCoins (WebGL prefab): AnimatedMask; a yellow Pop_up 114 x 130 with a
 * vertical stack of cells, from the top: cell_header 20 ("OOPS!" str.oops,
 * the black Line_for_settings 1 unit under it), cell_1 40 (StarsEffect and the
 * yellow shop_FistfulOfCoins_0 30 x 30 at y -2; its Animator2d frames are not
 * in the bundle, the first frame is drawn), cell_2 30 ("NOT ENOUGH\nCOINS"
 * port.notEnoughCoins: no APK has the key), cell_3 40 (Button (ButtonExt _imgBgColor yellow) 72 x 26, "OK" str.btn.ok). */
static void draw_nocoins(void)
{
    float k = popup_k, cy = popup_cy;
    glitch_mask(0.784f, 1);
    popup_view(1, 0);
    rl_sliced("Pop_up", RX(-57), RY(65), 114, 130, 2, 2, 2, 2, RL_YELLOW);
    rl_text(tr_or("str.oops", "OOPS!"), 0, 55.5f, 1, 0x000000);
    rl_sprite("Line_for_settings", 0, 44.5f, 1, 0x000000);
    rl_sprite("shop_FistfulOfCoins_0", 0, 23, 1, RL_YELLOW);
    rl_text2(tr_or("port.notEnoughCoins", "NOT ENOUGH\nCOINS"), 0, -10, 0x000000);
    rl_button(0, -45 - 13, 72, 26, RL_YELLOW, tr_or("str.btn.ok", "OK"), "RouletteNoCoinsOk", 1);
    popup_view(k, cy);
}

/* Line_for_settings (100 x 1, sliced 42/42) w units wide, centred on x, at y */
static void rl_line(float x, float y, float w)
{
    rl_sliced("Line_for_settings", floorf(RX(x - w / 2) + 0.5f), floorf(RY(y) + 0.5f), w, 1, 42, 0, 42, 0, 0x000000);
}

/* left-aligned text lines from (x, y) = the middle of the block, step apart */
static void rl_text_left(const char *t, float x, float y, float step, uint32_t rgb)
{
    char b[6][96];
    int n = 0, i;
    while (*t && n < 6) {
        const char *nl = strchr(t, '\n');
        int len = nl ? (int)(nl - t) : (int)strlen(t);
        snprintf(b[n++], sizeof b[0], "%.*s", len, t);
        t += len + (nl ? 1 : 0);
    }
    for (i = 0; i < n; ++i)
        rl_text(b[i], x + rl_text_w(b[i], 1) / 2.0f, y + (n - 1) * step / 2 - i * step, 1, rgb);
}

/* PopupSaveGame radialBar: img_background grown by 8 (sizeDelta 8, 8) =
 * a Radial_bar mask (12 x 12 sprite, Sliced, 5 px border, mask graphic
 * hidden) over a yellow progressBar of type Filled, Radial360, origin Top,
 * counter-clockwise (WebGL prefab bytes), fillAmount f. The sprite's opaque
 * band is only 2 px: its outer edge sits 4 px outside the popup, leaving a
 * 2 px dark gap between the ring and the yellow background. Drawn by
 * sampling the 9-sliced alpha over the 5 px border band, 1 px steps. */
static const unsigned short rl_radial_bar[5] = {   /* corner cell rows, bit x = col x */
    0x18, 0x1c, 0x0e, 0x07, 0x03
};
static int rl_radial_bar_px(int x, int w)          /* sliced column/row index 0..4 or 5 (middle) */
{
    return x < 5 ? x : x >= w - 5 ? w - 1 - x : 5;
}
static void rl_radial_ring(float f, float hw, float hh, float cy, uint32_t rgb)
{
    int w = (int)(hw * 2), h = (int)(hh * 2), x, y;
    float x0 = RX(0) - hw, y0 = RY(cy) - hh;
    uint32_t c = rl_rgb(rgb);
    if (f <= 0) return;
    for (y = 0; y < h; ++y)
        for (x = 0; x < w; ++x) {
            int sx = rl_radial_bar_px(x, w), sy = rl_radial_bar_px(y, h), on;
            float dx, dy, a;
            if (sx == 5 && sy == 5) { x = w - 6; continue; }   /* skip the hollow middle */
            if (sx == 5) on = sy < 2;                          /* straight edges: 2 px band */
            else if (sy == 5) on = sx < 2;
            else on = (rl_radial_bar[sy] >> sx) & 1;
            if (!on) continue;
            dx = x + 0.5f - hw; dy = y + 0.5f - hh;            /* y grows down */
            a = atan2f(-dx, -dy);                              /* 0 up, +pi/2 left (counter-clockwise) */
            if (a < 0) a += 2 * 3.14159265f;
            if (a / (2 * 3.14159265f) < f) dr_rect(x0 + x, y0 + y, 1, 1, c);
        }
}

#define HD_ROW (136 - 20)               /* header row centre, canvas units */

/* GameSettings.blinkAnimationMaterial (ui_blink_green_yellow, shader
 * HappyMagenta/UI/DefaultBlink): the vertex colour runs
 * lerp(_Color1 #00FFD2, _Color2 #FFF600, |2 fract(t * 2.5) - 1|), a 0.4 s
 * triangle wave; badges and blinking ButtonExts use it */
static uint32_t blink_green_yellow(void)
{
    double f = A.TIMER * 2.5, w;
    w = fabs(2 * (f - floor(f)) - 1);
    return ((uint32_t)(255 * w + 0.5) << 16) | ((uint32_t)(255 - 9 * w + 0.5) << 8) | (uint32_t)(210 * (1 - w) + 0.5);
}

/* the BlinkGreenYellow Animator clip (sector images): Image colour from
 * (1, 0.965, 0) to (0, 0.965, 0.824) and back, cubic ease in-out
 * (2s^3 - 3s^2 + 1), 1/6 s each way, looping; t from the clip's start */
static uint32_t blink_sector_rgb(double t)
{
    double p = fmod(t * 6, 2), s = p < 1 ? p : 2 - p, w = 3 * s * s - 2 * s * s * s;
    return ((uint32_t)(255 * (1 - w) + 0.5) << 16) | (0xf6u << 8) | (uint32_t)(210 * w + 0.5);
}


static void revive_open(void)
{
    rv_open = 1; rv_start = rv_prev = A.TIMER; rv_time = 0; rv_hide = 0; rv_revived = 0; rv_popsnd = 0; rv_hudsnd = 0;
    rv_end = RV_WAIT;
    rv_type = rv_left() > 0 ? 0 : 3;                /* revivesRest <= 0 -> ScreenType 3 */
}

/* an AnimationClip of 1/12 s sprite keys from the WebGL bundle: frame k
 * shows key 1 for the first two steps, then key k, and key 0 once it ends
 * (ReviveManHappy 8 keys, ReviveManSad 12, ReviveSkull 11) */
static int rv_clip_key(double t, int keys)
{
    int k = (int)(t * 12);
    return k < 2 ? 1 : k < keys ? k : 0;
}

/* DOTween's default ease (OutQuad) from a to b over [t0, t0 + d] */
static float tw(double t, double t0, double d, float a, float b)
{
    double p = (t - t0) / d;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    return a + (b - a) * (float)(1 - (1 - p) * (1 - p));
}

/* PopupController (WebGL reference, research notes; notes in next.md):
 * PrepareToShow: the mask at 0, img_background inactive at (screen + 10) x 2
 * and the cells_container children moved out to x -490, +490, -490, ...
 * ShowContentAnimated: ScreenMaskController.FadeIn(0.6, 0.2) (black DOFade
 * 0.6 linear, stripes DOFade 1 InQuad), then the ShowContent Sequence:
 * background on, +0.2 s PlayPopupSound(1), DOSizeDelta (w - 6, h + 6) 0.1 s,
 * then (w, h) 0.06 s while every cell does DOAnchorPosX(+-6, 0.1) and then
 * (0, 0.06); +0.26 s the content is live (touches). HideContentAnimated:
 * PlayPopupSound(1.4), cells to (+-6, 0.06) and out the other way (0.1 s);
 * the Sequence: 0.06 s, (w - 6, h + 6) 0.06 s, (490, 2) 0.1 s, FadeOut(0.2)
 * (black linear, stripes InQuad), background off, DestroyPopup after 0.03 s.
 * Returns 0 while shown or hiding, 1 once DestroyPopup is due. */
typedef struct { float black, stripes, w, h, dx[5]; int bg, live; } popup_anim;

static int popup_anim_at(double t, double h, float bw, float bh, int cells, popup_anim *o)
{
    int i;
    float sign = 1;
    if (h >= 0.45) return 1;
    o->live = h < 0 && t >= 0.76;
    if (h < 0) {
        float m = (float)(t / 0.2 > 1 ? 1 : t / 0.2);
        o->black = 0.6f * m; o->stripes = m * m;
        o->bg = t >= 0.2;
        if (t < 0.5) { o->w = tw(t, 0.4, 0.1, 490, bw - 6); o->h = tw(t, 0.4, 0.1, 2, bh + 6); }
        else { o->w = tw(t, 0.5, 0.06, bw - 6, bw); o->h = tw(t, 0.5, 0.06, bh + 6, bh); }
        for (i = 0; i < cells; ++i, sign = -sign)
            o->dx[i] = t < 0.6 ? tw(t, 0.5, 0.1, -sign * 490, sign * 6) : tw(t, 0.6, 0.06, sign * 6, 0);
    } else {
        float m = (float)(h < 0.22 ? 0 : (h - 0.22) / 0.2 > 1 ? 1 : (h - 0.22) / 0.2);
        o->black = 0.6f * (1 - m); o->stripes = 1 - m * m;
        o->bg = h < 0.42;
        if (h < 0.12) { o->w = tw(h, 0.06, 0.06, bw, bw - 6); o->h = tw(h, 0.06, 0.06, bh, bh + 6); }
        else { o->w = tw(h, 0.12, 0.1, bw - 6, 490); o->h = tw(h, 0.12, 0.1, bh + 6, 2); }
        for (i = 0; i < cells; ++i, sign = -sign)
            o->dx[i] = h < 0.06 ? tw(h, 0, 0.06, 0, sign * 6) : tw(h, 0.06, 0.1, sign * 6, -sign * 490);
    }
    return 0;
}

/* img_background (Pop_up, 9-sliced) centred at y cy; a 2 px line while thin */
static void popup_bg(float w, float h, float cy)
{
    int thin = h < 4;
    rl_sliced("Pop_up", floorf(RX(-w / 2) + 0.5f), floorf(RY(cy + h / 2) + 0.5f), floorf(w + 0.5f),
              thin ? 2 : floorf(h + 0.5f), thin ? 1 : 2, thin ? 1 : 2, thin ? 1 : 2, thin ? 1 : 2, RL_YELLOW);
}

/* PopupSaveGame as SaveGameController runs it (APK libil2cpp.so, notes in
 * research/revive-popup.md; prefab from webgl_ui_dump.py):
 * - Start: ScreenType 0 (revives left) or 3 (none: GAME OVER); img_background
 *   sizes[type] = 114 x 124 / 114 x 76, its top at y 68, first 300 x 2;
 *   content moved out sideways by 200 (the man block and the buttons from
 *   the right/left, the header from the left, the close button +200).
 * - ShowContent: ScreenMask fade (0.3 s), +0.2 s background on, +0.1 s
 *   PopUp sound and resize to (w - 6, h + 8) in 0.06 s, then to (w, h) with
 *   the content sliding in, 0.06 s (+0.03 s settle); then the radialBar and
 *   the timer (5 s; the bar fills 0 -> 1) or, for type 3, ReviveSkull with
 *   the Game_over sound and Close after 1 s.
 * - Close (X, O, timeout): ReviveManSad + Rescue_no, hide after 1 s.
 *   Save (@200): ReviveManHappy + Rescue_yes, revives - 1, hide after 0.6 s.
 *   Hide: PopUp at pitch 1.4, the show run backwards; after a revive the
 *   player's Resurrect plays reviveAudio (WebGL clip "Revive", APK Revive_2).
 * Content (cells_container, VerticalLayoutGroup middle centre, no spacing):
 * cell_icon 50 (img_player 40 x 40: ReviveManIdle Revive_pop_1..5 at 10 fps;
 * revives_counter; btn_close at the corner), cell_header 30 ("REVIVE" /
 * "GAME OVER" at +5), cell_coins 34 (yellow 70 x 22 "@200"). The PSP has no
 * adverts, so btn_continueVideo (cell_video) is left out. ASSUMED: the
 * cells keep the type-0 top (57) for type 3 too, so the skull takes the
 * man's place (centred, its header would fall under the 76-unit box). */
static void draw_revive(void)
{
    char n[24];
    double el = A.TIMER - rv_start, he = rv_hide > 0 ? A.TIMER - rv_hide : -1, k, dim;
    /* PSP layout, compact like the PopupPause: no video cell, so the box is
     * 114 x 92 (prefab 114 x 124); the man at y 45, the header at 14 and the
     * prefab's 70 x 22 coins button centred at -9 (box top 68, bottom -24) */
    float bh = rv_type == 3 ? 76 : 92, bw = 114, bcy, w, h, slide, man_y = 45;
    int waiting = rv_end == RV_WAIT && el >= 0.45 && he < 0;
    /* the timer (Update: only while timeoutActive and no coins shop) */
    if (waiting && rv_type == 0 && !rl_nocoins) rv_time += A.TIMER - rv_prev;
    rv_prev = A.TIMER;
    if (waiting && rv_type == 0 && rv_time >= RV_TIME) {
        rv_time = RV_TIME; rv_end = RV_SAD; rv_t0 = A.TIMER; play_apk("Rescue_no");
    }
    if (rv_type == 3 && rv_end == RV_WAIT && el >= 0.45) {
        rv_end = RV_SKULL; rv_t0 = A.TIMER; play_apk("Game_over");
    }
    /* every give-up (timeout, X, no revives) also runs GiveUp ->
     * GameStateController.PrepareToExit -> GameHudController.FadeOutContent-
     * AndEnableGates: the HUD pulses (0.05 s), waits 0.05 s and hides with
     * PlayPopupSound(1.4) (WebGL reference <HideContentCoroutine>d__66) */
    if (!rv_hudsnd && (rv_end == RV_SAD || rv_end == RV_SKULL) && A.TIMER - rv_t0 >= 0.05) {
        rv_hudsnd = 1; play_apk_pitch("PopUp", 1.4);
    }
    if (rv_hide <= 0 && rv_end != RV_WAIT && A.TIMER - rv_t0 >= (rv_end == RV_HAPPY ? 0.6 : 1.0)) {
        rv_hide = A.TIMER; he = 0; play_apk_pitch("PopUp", 1.4);
    }
    if (he >= 0.3) {                                   /* hidden: what comes next */
        rv_open = 0;
        if (rv_arcade) {
            rv_result = rv_revived ? 1 : 2;
            if (rv_revived) play_apk("Revive_2");
            return;
        }
        if (rv_revived) {                              /* PlayerController.Resurrect: reviveAudio, save effect */
            E.GameStatus = 1; play_apk("Revive_2");
            if (story_game()) arcade_view_save_effect(story_game());
        }
        /* PSP: a give-up goes straight back to the map (LeaveEditor's
         * transition) instead of PopupStageDefeat */
        else { rv_declined = 1; story_save_results(); app_action("LeaveEditor"); }
        return;
    }
    if (!rv_popsnd && el >= 0.3) { rv_popsnd = 1; play_apk("PopUp"); }   /* PlayPopupSound(1) */
    /* time along the show (0 .. 0.45), or backwards along the hide */
    k = he >= 0 ? 0.45 - he * 1.5 : el;
    dim = he >= 0 ? 1 - he / 0.3 : el / 0.3;
    if (dim > 1) dim = 1;
    if (dim < 0) dim = 0;
    glitch_mask(0.784f * (float)dim, (float)dim);
    if (k < 0.2) return;                               /* the background still off */
    bcy = 68 - bh / 2;
    popup_view(1, bcy);                          /* PSP: the box centred on the screen */
    if (k < 0.3) { w = 300; h = 2; }
    else if (k < 0.36) { float p = (float)((k - 0.3) / 0.06); w = 300 + (bw - 6 - 300) * p; h = 2 + (bh + 8 - 2) * p; }
    else if (k < 0.42) { float p = (float)((k - 0.36) / 0.06); w = bw - 6 + 6 * p; h = bh + 8 - 8 * p; }
    else { w = bw; h = bh; }
    popup_bg(w, h, bcy);
    if (k < 0.36) return;                              /* the content still out at +-200 */
    slide = k < 0.42 ? (float)(200 * (1 - (k - 0.36) / 0.06)) : 0;
    if (rv_type == 0 && k >= 0.45 && he < 0)
        rl_radial_ring((float)(rv_time / RV_TIME), bw / 2 + 4, bh / 2 + 4, bcy, RL_YELLOW);
    /* cell_icon: the man (or the skull), from the right */
    if (rv_type == 3) {
        int key = rv_end == RV_SKULL ? rv_clip_key(A.TIMER - rv_t0, 11) : 1;
        snprintf(n, sizeof n, "GameOver_%d", key + 1);
    } else if (rv_end == RV_HAPPY) snprintf(n, sizeof n, "Revive_%d", rv_clip_key(A.TIMER - rv_t0, 8) + 1);
    else if (rv_end == RV_SAD) snprintf(n, sizeof n, "Give_up_%d", rv_clip_key(A.TIMER - rv_t0, 12) + 1);
    else snprintf(n, sizeof n, "Revive_pop_%d", 1 + (int)(el * 10) % 5);
    rl_sprite(n, slide, man_y, 1, RL_YELLOW);
    if (rv_type == 0) {
        /* revives_counter at (17, -19) of the icon, pivot (0, 0), 13 x 13 */
        dr_rect(floorf(RX(17 + slide)), RY(man_y - 19 + 13), 13, 13, rl_rgb(0x000000));
        snprintf(n, sizeof n, "%d", rv_left());
        rl_text(n, 17 + slide + 6.5f + 0.5f, man_y - 19 + 6.5f, 1, RL_YELLOW);
        ui_click_zone((47 + slide) / RES_SCALE, 58 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "ReviveNo",
                      waiting && !rl_nocoins);
        rl_sprite("Close", 47 + slide, 58, 1, 0x000000);
    }
    rl_text(rv_type == 3 ? tr_or("str.gameOver", "GAME OVER") : tr_or("str.revive", "REVIVE"), -slide, 14, 1, 0x000000);
    if (rv_type == 0)                                  /* cell_coins */
        rl_button(-slide, -20, 70, 22, RL_YELLOW, coins_label("@", tm_eco.revive_cost), "ReviveCoins",
                  waiting && !rl_nocoins);
    if (rl_nocoins) draw_nocoins();
}

/* PopupSaveGame for the arcade run (arcade_mode.c): the same pointer as the
 * story's popups (main.c: D-pad focus or stick cursor, X held = touch),
 * O closes (the NoCoins popup first, then ReviveNo). */
void app_arcade_revive_open(int revives_left, double coins, int (*revive)(void))
{
    ui_input(-1000, -1000, 0, 0);       /* no stale press from the menus */
    rv_arcade = 1; rv_arcade_left = revives_left; rv_arcade_revive = revive; rv_result = 0;
    rl_nocoins = 0;
    E.Coins = coins;
    revive_open();
}

int app_arcade_revive_frame(double dt, float mx, float my, int down, int o)
{
    if (dt > 0.1) dt = 0.1;
    A.TIMER += dt;
    if (rv_result) { int r = rv_result; rv_arcade = 0; rv_result = 0; return r; }
    ui_input(mx, my, down, fire);
    click_sound();
    if (o) app_broadcast("ClosePopUp");
    return 0;
}

void app_arcade_revive_draw(void)
{
    if (rv_open) draw_revive();
    app_draw_hints();
    popup_view(1, 0);
}

static void hud_countdown(int n);
static void draw_pause(void);

void app_arcade_pause_open(void)
{
    ui_input(-1000, -1000, 0, 0);       /* no stale press from the run */
    pz_arcade = 1; pz_open = 1; pz_result = 0; pz_count = 0;
    rl_nocoins = 0;
}

/* the story's t_resume timing for the arcade: 3 at once, 2 and 1 then play */
int app_arcade_pause_frame(double dt, float mx, float my, int down, int close)
{
    if (dt > 0.1) dt = 0.1;
    A.TIMER += dt;
    if (pz_count == 3 && pz_end - A.TIMER < 1.67) { pz_count = 2; resume_tick(2); }
    if (pz_count == 2 && pz_end - A.TIMER < 0.83) { pz_count = 1; resume_tick(1); }
    if (pz_count == 1 && pz_end - A.TIMER < 0.01) { engine_sound("Resume0"); pz_count = 0; pz_result = 1; }
    if (pz_result) { int r = pz_result; pz_arcade = 0; pz_result = 0; return r; }
    if (!pz_open) return 0;
    ui_input(mx, my, down, fire);
    click_sound();
    if (close) app_broadcast("ClosePopUp");
    return 0;
}

int app_arcade_pause_counting(void) { return pz_count != 0; }

void app_arcade_pause_draw(void)
{
    if (pz_open) draw_pause();
    if (pz_count) hud_countdown(pz_count);
    app_draw_hints();
    popup_view(1, 0);
}

/* The arcade run's HUD: WebGL ScreenHud (webgl_ui_dump.py ScreenHud,
 * GameHudController), drawn at 2x like the menus. Everything is
 * GameSettings._yellowColor (Update/ActivatePowerup set_color(get_yellowColor))
 * on black backings; the zone colour pair only reaches the gates and the
 * stage stars, not these labels.
 *  BlockTop/BlockHeader (4, -12) left: BlockCoins Coin_icon + label size 8
 *    on a black label_bg;
 *  block_score (0, -12): label size 16 on black, multiply_contaner (0, -11)
 *    "X" + GameController multiplier, size 8 on black;
 *  BtnPause (-5, -12) 14 x 14 pivot right: Pause_button (START here);
 *  NodeBars (16, 12) width - 42, height 12, bottom: PowerupBarL / R, each
 *    Progress_bar_back sliced (2), Bar inset 12 left / 1 right / 1 top+bottom
 *    filled to the time left (BarMask yellow), Icon (6, 0) 12 x 12;
 *  BtnShield (21, 21) 30 x 30 bottom-left: pw_Shield_big 15 above the
 *    button's bottom, the shield count size 8 on black at its bottom-right.
 *  PowerupNameBg / PowerupLine: hud_powerup_name.
 * TimerBg (the resume countdown): hud_countdown. Not drawn: the tutorial
 * hands. */
/* the resume countdown (GameHudController.ShowTimer, TimerBg): story and arcade */
static void hud_countdown(int n)
{
    char t[4];
    ui_pen_color(0xfaff00); ui_pen_size(40);
    ui_line(-RES_HALF_W, 100, RES_HALF_W, 100);
    ui_set_fx(0, -100, 0);
    snprintf(t, sizeof t, "%d", n);
    ui_print("", "", 4, 'c', t, "", 100);
}

static void hud_label(const char *t, float x, float y, float k, int align)
{
    float w = rl_text_w(t, k), l = align < 0 ? x : align > 0 ? x - w : x - w / 2;
    dr_rect(floorf(RX(l) - k + 0.5f), floorf(RY(y + 5.5f * k / 2 + k) + 0.5f), w + 2 * k, 7 * k + 2 * k, rl_rgb(0));
    rl_text(t, l + w / 2, y, k, RL_YELLOW);
}

/* BlockTop/BlockHeader BlockCoins, top left: Coin_icon and the count */
static void hud_coins(unsigned coins)
{
    const ResSprite *ci = rl_art("Coin_icon");
    char t[16];
    snprintf(t, sizeof t, "%u", coins);
    rl_sprite("Coin_icon", -240 + 8 + 14, 136 - 24, 2, RL_YELLOW);
    hud_label(t, -240 + 8 + (ci && ci->w ? 2.0f * ci->w / ci->res : 28) + 4, 136 - 24, 2, -1);
}

/* BtnShield bottom left: pw_Shield_big and the shields left. GameHudController.
 * Update keeps it yellow (the dot colour only during shieldCooldown, which
 * ProcessDblTap / ActivatePowerup only ever set to 0); ActivateShieldCooldown
 * (WebGL 17669) only calls a no-argument virtual (slot 25) of imgBtnShield
 * (field 72), taken as a Graphic redraw with nothing to show here. The
 * running shield and the "none left" blink show on the player (arcade_view.c
 * player). ShopPowerupsController's HighlightBtnShield is the shop tutorial
 * (tutorialStage), not this button. */
static void hud_shield(const tm_game *g, unsigned shields)
{
    float sx = -240 + 42, sy = -136 + 42;
    char t[16];
    (void)g;
    rl_sprite("pw_Shield_big", sx, sy, 2, RL_YELLOW);
    snprintf(t, sizeof t, "%u", shields);
    hud_label(t, sx + 30, sy - 30 + 8, 2, 1);
}

static void hud_powerup_bar(float l, float r, const char *icon, double fill)
{
    float y = -136 + 24, top = RY(y + 12), w = r - l, bl = l + 24, bw = w - 26;
    rl_sliced_k("Progress_bar_back", RX(l), top, w, 24, 2, 2, 2, 2, 2, 0xffffff);
    if (fill > 0) {
        float fw = floorf(bw * (float)(fill > 1 ? 1 : fill) + 0.5f);
        if (fw >= 8) rl_sliced_k("Progress_bar", RX(bl), top + 2, fw, 20, 2, 2, 2, 2, 2, RL_YELLOW);
    }
    rl_sprite(icon, l + 12, y, 2, RL_YELLOW);
}

/* ScreenHud BlockTop/MaskTop, shared by the arcade and the stages: Mask_top (2 x 100, solid black over a
 * 10-row dither at the bottom) tiled across the width (Image type 2), black, its bottom edge 28 units under
 * the top, so the score row sits on black that breaks up into the map */
static void hud_mask_top(float bottom, float transparency)
{
    const ResSprite *c = rl_art("Mask_top");
    float w, h, x;
    if (!c || !c->w) return;
    w = 2.0f * c->w / c->res, h = 2.0f * c->h / c->res * bottom / 56;
    dr_page(c->page);
    for (x = 0; x < 480; x += w) dr_sprite(c->x, c->y, c->w, c->h, x, bottom - h, w, h, res_pen_rgba(0, transparency));
}

/* ScreenHud PowerupNameBg (0, 48): Powerup_text_back sliced (6, 7, 6, 7),
 * HorizontalLayoutGroup padding 8 left / 7 right, ContentSizeFitter round
 * lbl_powerupName (hm_pxl_01 size 12, yellow, "str.powerup.<n>"), and
 * PowerupLine (0, 48) 220 x 2 yellow. GameHudController.ActivatePowerup
 * starts ProcessPowerupName (WebGL func 55127) at scale (8, 0.2) with the
 * line on; after 0.1 s the line goes off and the banner scales (linear,
 * 0.06 s each) to (0.9, 1.2), to 1, holds to 1.16 s, back to (0.9, 1.2), to
 * (8, 0.2); then the line is on for 0.1 s and both go off. The line is field
 * 120 of the controller, taken as PowerupLine (the only matching node).
 * Assumed: the banner is 16 units high (the sprite's own height).
 * PSP layout: (0, 48) from the centre of a tall portrait screen would sit on
 * the score row of the 272-pixel screen, so the banner's centre is 60 pixels
 * above the centre, just under the multiplier's box. */
static void hud_powerup_name(const tm_game *g)
{
    static const char *const names[PW_COUNT] = {"SHIELD", "COIN ADDICT", "FREEZE", "MAGNET", "SCORE BOOSTER"};
    static const float key_t[] = {0.1f, 0.16f, 0.22f, 1.16f, 1.22f, 1.28f};
    static const float key_x[] = {8, 0.9f, 1, 1, 0.9f, 8}, key_y[] = {0.2f, 1.2f, 1, 1, 1.2f, 0.2f};
    const char *name;
    float t, sx = 8, sy = 0.2f, w, h, cy = 60;
    int i, line;
    if (!g || !g->pw_name || g->pw_name > PW_COUNT) return;
    name = names[g->pw_name - 1];
    if (lang_current()) {
        char k[24];
        snprintf(k, sizeof k, "str.powerup.%d", g->pw_name - 1);
        name = tr(k);
    }
    t = g->pw_name_t / 60.0f;
    line = t < key_t[0] || t >= key_t[5];
    for (i = 1; i < 6; ++i)
        if (t >= key_t[i - 1] && t < key_t[i]) {
            float a = (t - key_t[i - 1]) / (key_t[i] - key_t[i - 1]);
            a = a > 1 ? 1 : a;
            sx = key_x[i - 1] + (key_x[i] - key_x[i - 1]) * a;
            sy = key_y[i - 1] + (key_y[i] - key_y[i - 1]) * a;
        }
    w = (rl_text_w(name, 3) + 2.0f * (8 + 7)) * sx;
    h = 2.0f * 16 * sy;
    rl_sliced_xy("Powerup_text_back", floorf(RX(-w / 2) + 0.5f), floorf(RY(cy) - h / 2 + 0.5f), w, h, 6, 7, 6, 7,
                 2 * sx, 2 * sy, rl_rgb(0xffffff));
    rl_text_xy(name, floorf(RX(sx * (2.0f * (8 - 7) / 2) - rl_text_w(name, 3) * sx / 2) + 0.5f), cy, 3 * sx, 3 * sy,
               rl_rgb(RL_YELLOW));
    if (line) dr_rect(RX(-220), RY(cy) - 2, 440, 4, rl_rgb(RL_YELLOW));
}

/* NodeBars: the two slots of tm_game pw_bar, left then right (both modes share ScreenHud; a stage only
 * gets them from the shield or a level's powerup tile). Assumed: the bar icons are the powerup spots'
 * sprites; the WebGL icon array (GameHudController field 96) is not recorded. */
static void hud_powerup_bars(const tm_game *g)
{
    /* GameHudController's icon array (ScreenHud prefab, serialized @328): 12 x 12 sprites; coin addict's
     * entry is empty (it never takes a slot) */
    static const char *const icons[PW_COUNT] = {"Shield", NULL, "Freeze", "Magnet", "Scores"};
    float l = -240 + 74, r = 240 - 10, mid = (l + r) / 2;
    int i;
    for (i = 0; i < 2; ++i) {
        int k = g->pw_bar[i];
        if (k >= PW_COUNT || !icons[k] || g->pw_time[k] <= 0) continue;
        hud_powerup_bar(i ? mid + 2 : l, i ? r : mid - 2, icons[k],
                        (double)g->pw_time[k] / (g->pw_full[k] ? g->pw_full[k] : 1));
    }
}

void app_arcade_hud(const tm_game *g)
{
    float top = 136 - 24;
    char t[24];
    hud_mask_top(56, 0);
    hud_coins((unsigned)g->p.coins);
    /* score and multiplier */
    snprintf(t, sizeof t, "%u", (unsigned)g->score);
    hud_label(t, 0, top, 4, 0);
    snprintf(t, sizeof t, "X%u", (unsigned)(g->mult ? g->mult : 1));
    hud_label(t, 0, top - 22, 2, 0);
    rl_sprite("Pause_button", 240 - 10 - 14, top, 2, RL_YELLOW);
    hud_powerup_bars(g);
    hud_shield(g, (unsigned)g->p.shields);
    hud_powerup_name(g);
}

/* a ButtonExt with an icon only: bottom-centre (x, y), w x h, the icon
 * (sprite, tint) 1 unit above the middle */
static void rl_icon_button(float x, float y, float w, float h, const char *icon, uint32_t tint, const char *action,
                           int clickable)
{
    int down = !strcmp(ui_current_click(), action);
    rl_button(x, y, w, h, RL_YELLOW, "", action, clickable);
    rl_sprite(icon, x, y + h / 2 + 1 - (down ? 2 : 0), 1, tint);
}

/* PopupPause (webgl_ui_dump.py PopupPause): Pop_up 114 x 94, cells_container
 * centred (VerticalLayoutGroup middle centre, no spacing): cell_header 20
 * ("PAUSE", btn_close at -10, -10, line at the bottom), cell_settings 34
 * (HorizontalLayoutGroup spacing 10: btn_music, btn_sound 20 x 20 with
 * Icon_music/Icon_sound on/off 14 x 12; a line at the cell bottom outside the
 * layout), cell_actions 40 (spacing 5: btn_exit Exit, btn_replay Restart,
 * btn_resume Play, 30 x 26). Every ButtonExt is yellow at runtime. The stage
 * number and the reference #Pause rows (hd graphics, map size) are gone. */
static void draw_pause(void)
{
    int ok = !rl_nocoins;
    glitch_mask(0.784f, 1);
    popup_view(1, 0);
    rl_sliced("Pop_up", RX(-57), RY(47), 114, 94, 2, 2, 2, 2, RL_YELLOW);
    rl_text(tr_or("str.pause", "PAUSE"), 0, 37, 1, 0x000000);
    ui_click_zone(47 / RES_SCALE, 37 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "PauseResume", ok);
    rl_sprite("Close", 47, 37, 1, 0x000000);
    rl_line(0, 27, 100);
    rl_icon_button(-30, 0, 20, 20, app_setting("music") ? "Icon_music_on" : "Icon_music_off", 0x000000,
                   "ToogleMusic", ok);
    rl_icon_button(0, 0, 20, 20, app_setting("effects") ? "Icon_sound_on" : "Icon_sound_off", 0x000000,
                   "ToogleEffects", ok);
    /* PSP addition: the frame rate, 60 or 30 (Settings' "60 fps") */
    rl_button(30, 0, 20, 20, RL_YELLOW, app_setting("60 fps") ? "60" : "30", "Toogle60fps", ok);
    rl_line(0, -7, 100);
    rl_icon_button(-35, -40, 30, 26, "Exit", 0xffffff, "LeaveEditor", ok);
    rl_icon_button(0, -40, 30, 26, "Restart", 0xffffff, "GameRestart", ok);
    rl_icon_button(35, -40, 30, 26, "Play", 0x000000, "PauseResume", ok);
}

/* PopupStageInfo (webgl_ui_dump.py), 144 x 164 Pop_up, cells from the top:
 * cell_header 20 ("STAGE n", btn_close at -10, -10, line 128 at the bottom),
 * cell_stars 40 (Star_big_1 unearned / Star_big_2 earned, 20 x 26 at -22/0/22, +3),
 * cell_description 32 (line 128 at its top with a 7 px yellow gap and the
 * AllDotsIndicator dot in the middle; the text at +1), cell_shield 30 (line at
 * its top, Shield_medium 20 x 20 at (-54, -2) with the black count box at its
 * bottom right, "PROTECT YOURSELF / FROM CRASHING / FOR 30 SEC." left at -41,
 * btn_buySields 48 x 20 at (40, -2): a free-by-video button in WebGL, here the
 * yellow Button "@200"), cell_btnPlay 42 (btn_play yellow 80 x 26 at +2). */
static void draw_stage_info(void)
{
    char t[128];
    tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
    int sh = pr ? pr->shields : 0, i, st, w, ok;
    SV stat = sl_item(&A.level_stats, A.CurrentLevel);
    popup_anim pa;
    float x;
    if (popup_anim_at(A.TIMER - si_t0, si_hide >= 0 ? A.TIMER - si_hide : -1, 144, 164, 5, &pa)) {
        si_open = 0;                                   /* StageInfoController.DestroyPopup */
        if (si_play) task_start(t_start_game, 0);
        return;
    }
    if (!si_snd && A.TIMER - si_t0 >= 0.4) { si_snd = 1; play_apk("PopUp"); }
    ok = pa.live && !rl_nocoins && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (!pa.bg) return;
    popup_view(1, 0);
    popup_bg(pa.w, pa.h, 0);
    /* cell_header: 82 .. 62 */
    x = pa.dx[0];
    if (lang_current()) tr_int(t, sizeof t, "str.stageValue", (long)A.CurrentLevel);
    else snprintf(t, sizeof t, "STAGE %g", A.CurrentLevel);
    rl_text(t, x, 72, 1, 0x000000);
    ui_click_zone((62 + x) / RES_SCALE, 72 / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "StageInfoClose", ok);
    rl_sprite("Close", 62 + x, 72, 1, 0x000000);
    rl_line(x, 62, 128);
    /* cell_stars: 62 .. 22 */
    x = pa.dx[1];
    st = (int)sv_num(sv_letter(stat, 1));
    /* prefab: all three default to Star_big_1 (black); the earned ones switch to Star_big_2 */
    for (i = 0; i < 3; ++i) rl_sprite(i < st ? "Star_big_2" : "Star_big_1", -22 + 22 * i + x, 45, 1, RL_YELLOW);
    /* cell_description: 22 .. -10 */
    x = pa.dx[2];
    rl_line(x, 22, 128);
    dr_rect(RX(-3.5f + x), RY(22), 7, 1, rl_rgb(RL_YELLOW));
    rl_sprite("AllDotsIndicator", x, 21.5f, 1, 0x000000);
    /* str.bonusDescription.<get_prizeIndex>: 1 coins, 2 shield (WebGL hides
     * the cell once the prize was taken; kept here as "collected") */
    rl_text2(!strcmp(sv_letter(stat, 2).s, "1") ? tr_or("str.dotsCollected", "DOTS COLLECTED")
             : stage_prize(A.CurrentLevel) == 2 ? tr_or("str.bonusDescription.2", "COLLECT ALL DOTS AT STAGE\nTO GET FREE SHIELD")
             : tr_or("str.bonusDescription.1", "COLLECT ALL DOTS AT STAGE\nTO GET FREE COINS"),
             x, 6 + 1, 0x000000);
    /* cell_shield: -10 .. -40 */
    x = pa.dx[3];
    rl_line(x, -10, 128);
    rl_sprite("Shield_medium", -54 + x, -27, 1, RL_YELLOW);
    snprintf(t, sizeof t, "%d", sh);
    w = rl_text_w(t, 1) + 3;
    dr_rect(RX(-44 + x) - w, RY(-37) - 9, (float)w, 9, rl_rgb(0x000000));
    rl_text(t, -44 + x - w / 2.0f + 0.5f, -37 + 4.5f, 1, RL_YELLOW);
    /* other languages: the shield's name and time (the APK's description is too wide here) */
    if (lang_current()) snprintf(t, sizeof t, "%s\n%d %s", tr("str.shield"), tm_eco.shield_secs, tr("str.seconds"));
    else snprintf(t, sizeof t, "PROTECTS\nFROM CRASH\nFOR %d SEC.", tm_eco.shield_secs);
    rl_text_left(t, -42 + x, -27, 8, 0x000000);   /* (WebGL text is narrower than this pixel font: shortened) */
    rl_button(40 + x, -27 - 10, 48, 20, RL_YELLOW, sh >= tm_eco.shields_max ? tr_or("str.btn.upgrade.max", "MAX") : coins_label("@", tm_eco.shield_cost),
              "StageInfoBuy", ok && sh < tm_eco.shields_max);
    /* cell_btnPlay: -40 .. -82 */
    rl_button(pa.dx[4], -59 - 13, 80, 26, RL_YELLOW, tr_or("str.play", "PLAY"), "StageInfoPlay", ok);
    if (rl_nocoins) draw_nocoins();
}

/* PopupStageResults (prefab from webgl_ui_dump.py; state and rules at
 * results_open): Pop_up 114 wide, as high as its active cells (header 20,
 * clear 20, stars 30, dots 30, nextStage 40), centred. Timeline from sr_t0:
 * the stars (StageStarEffect + n_star clip), the DotProgress loop and the bar
 * fill, and when every dot was collected AllDotsCollected, then
 * ShowNodePrize: 0.5 s, the DotsProgress bar to x -6 (easeOut 0.1 s), to +200
 * (linear 0.1 s) and hidden; lbl_prize ("+25 @" / "+1 ^") from -200 to +6
 * (0.1 s) and 0 (0.1 s); then PlayBuySound (the coins were already added).
 * The bar: Progress_bar_back black 80 x 8, Progress_bar yellow 78 x 6, and a
 * black pixel cover over it whose left edge (offsetMin.x) moves from 0 to
 * 63 * collected / total; the 16 x 20 prize icon covers the last 15 units.
 * Not ported: the close button's remote-settings delay (_btnCloseDelay), the
 * prize icon's BlinkGreenYellow Animator (its clip holds one constant
 * colour, the icon's own yellow), the first-run tutorial hand. */
static void results_events(double tt)
{
    int k;
    for (k = 0; k < sr_stars; ++k)
        if (!(sr_ev & 1 << k) && tt >= results_star_time(k)) {
            char n[16];
            sr_ev |= 1 << k;
            sa_fx_t[k] = sr_t0 + results_star_time(k);
            snprintf(n, sizeof n, "%d_star", k + 1);   /* the original's clips */
            play_apk(n);
        }
    if (!sr_dots) return;
    tt -= results_dots_start();
    if (!(sr_ev & 0x08) && tt >= 0) { sr_ev |= 0x08; engine_sound("DotProgress"); }
    if (!sr_full) return;
    if (!(sr_ev & 0x10) && tt >= 1) { sr_ev |= 0x10; engine_sound("AllDotsCollected"); }
    if (!(sr_ev & 0x20) && tt >= 1.5 + 0.4) { sr_ev |= 0x20; engine_sound("Buy"); }
}

static void draw_results(void)
{
    popup_anim pa;
    double tt = A.TIMER - sr_t0;
    float bh = sr_dots ? 140 : 110, top = bh / 2, x, y;
    int cells = sr_dots ? 5 : 4, i, ok;
    if (popup_anim_at(tt, sr_hide >= 0 ? A.TIMER - sr_hide : -1, 114, bh, cells, &pa)) {
        sr_open = 0;                                   /* DestroyPopup */
        stars_effect(NULL, 0);
        if (sr_action) app_broadcast(sr_action);
        return;
    }
    if (!sr_snd && tt >= 0.4) { sr_snd = 1; play_apk("PopUp"); }
    results_events(tt);
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    stars_effect(&se_results, pa.stripes);
    ui_flush();
    if (!pa.bg) return;
    popup_view(1, 0);
    popup_bg(pa.w, pa.h, 0);
    /* cell_header */
    {
        char t[24];
        x = pa.dx[0]; y = top - 10;
        if (lang_current()) tr_int(t, sizeof t, "str.stageValue", (long)A.CurrentLevel);
        else snprintf(t, sizeof t, "STAGE %g", A.CurrentLevel);
        rl_text(t, x, y, 1, 0x000000);
        ui_click_zone((47 + x) / RES_SCALE, y / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "ResultsClose", ok);
        rl_sprite("Close", 47 + x, y, 1, 0x000000);
    }
    /* cell_clear: lbl_clear at +4, img_line 100 at the bottom */
    x = pa.dx[1]; y = top - 30;
    rl_text(tr_or("str.clear", "CLEAR"), x, y + 4, 1, 0x000000);
    rl_line(x, top - 40, 100);
    /* cell_stars: ImageStar1..3 at (-22/0/22, -1); the earned one after its effect */
    x = pa.dx[2]; y = top - 56;
    for (i = 0; i < 3; ++i) {
        int f = sa_fx_frame(i);
        rl_sprite(sa_fx_t[i] >= 0 && f < 0 ? "Star_big_2" : "Star_big_1", -22 + 22 * i + x, y, 1, RL_YELLOW);
        if (f >= 0) {
            char n[16];
            snprintf(n, sizeof n, "Star_get_%d", f + 1);
            rl_sprite(n, -22 + 22 * i + x, y, 1, 0x000000);
        }
    }
    /* cell_dots: header_dots line at +6, DotsProgress 80 x 8 bottom at -13,
     * lbl_prize at -9 */
    if (sr_dots) {
        float c = top - 85, bx = 0, px = 0, fill;
        int bar = 1, prize = 0;
        double td = tt - results_dots_start(), ts = td - 1.5;
        x = pa.dx[3];
        rl_header(tr_or("str.dotsCollected", "DOTS COLLECTED"), x, c + 6);
        if (sr_full && ts >= 0) {
            if (ts < 0.1) bx = tw(ts, 0, 0.1, 0, -6);
            else if (ts < 0.2) bx = (float)(-6 + 206 * (ts - 0.1) / 0.1);
            else bar = 0;
            if (ts >= 0.2) {
                prize = 1;
                px = ts < 0.3 ? (float)(-200 + 206 * (ts - 0.2) / 0.1) : ts < 0.4 ? (float)(6 - 6 * (ts - 0.3) / 0.1) : 0;
            }
        }
        if (bar) {
            bx += x;
            fill = (float)(63 * sr_frac * (td < 0 ? 0 : td > 1 ? 1 : td));
            rl_sliced("Progress_bar_back", RX(bx - 40), RY(c - 5), 80, 8, 2, 2, 2, 2, 0x000000);
            rl_sliced("Progress_bar", RX(bx - 39), RY(c - 6), 78, 6, 2, 2, 2, 2, RL_YELLOW);
            dr_rect(RX(bx - 39 + fill), RY(c - 6), 78 - fill, 6, rl_rgb(0x000000));
            rl_sprite(sr_prize == 2 ? "Bonus_Shield" : "Bonus_Coin", bx + 32, c - 9, 1, RL_YELLOW);
        }
        if (prize) rl_text(sr_prize == 2 ? "+1 ^" : "+25 @", px + x, c - 9, 1, 0x000000);
    }
    /* cell_nextStage: btn_nextStage 88 x 26 centred */
    rl_button(pa.dx[cells - 1], -top + 20 - 13, 88, 26, RL_YELLOW, tr_or("str.nextStage", "NEXT STAGE"), "ResultsNext", ok);
}

/* contentWheel's Wheel (W2): drawn live instead of as a turned bitmap. A
 * 136-pixel wheel with a 5-pixel font cannot be turned as a picture and stay
 * readable (nearest sampling breaks the strokes, bilinear blurs them), so
 * the eight Fortune_piece sectors are geometry (a yellow disc with a black
 * rim and spokes every 45 degrees, rasterised crisp at any angle) and the
 * SectorContent labels and Middle ride the turn upright at pixel positions.
 * Deviation from the original: there the labels and Middle turn with it. */
static void rl_wheel(float ox)
{
    const ResSprite *m = rl_art("Middle");
    float cx = floorf(RX(ox) + 0.5f), cy = RY(0), wz = (float)(wheel.angle / 1024.0);
    char b[16];
    int i;
    static float rim_c[65], rim_s[65];                  /* the unit circle in 64 steps, made once */
    if (!m || !m->w) return;
    if (!rim_s[16])
        for (i = 0; i <= 64; ++i) { rim_c[i] = cosf(i * 6.2831853f / 64); rim_s[i] = sinf(i * 6.2831853f / 64); }
    dr_page(m->page);                                   /* any page: its white block draws the pen shapes */
    for (i = 0; i < 2; ++i) {                           /* the black rim, then the yellow inside it */
        float r = i ? 67.0f : 68.0f;
        uint32_t col = rl_rgb(i ? RL_YELLOW : 0x000000);
        int k;
        for (k = 0; k < 64; ++k) {
            float xs[4] = {cx, cx, cx + r * rim_c[k], cx + r * rim_c[k + 1]};
            float ys[4] = {cy, cy, cy + r * rim_s[k], cy + r * rim_s[k + 1]};
            dr_quad(xs, ys, col);
        }
    }
    if (rl_blink_t0 >= 0) {                             /* Sector_<stopped>: BlinkGreenYellow */
        uint32_t col = rl_rgb(blink_sector_rgb(A.TIMER - rl_blink_t0));
        int k;
        for (k = 0; k < 8; ++k) {
            float a0 = (45.0f * wheel.sector + 5.625f * k + wz) * 3.14159265f / 180.0f;
            float a1 = a0 + 5.625f * 3.14159265f / 180.0f;
            float xs[4] = {cx, cx, cx - 67 * sinf(a0), cx - 67 * sinf(a1)};
            float ys[4] = {cy, cy, cy - 67 * cosf(a0), cy - 67 * cosf(a1)};
            dr_quad(xs, ys, col);
        }
    }
    for (i = 0; i < 8; ++i) {                           /* the sectors' edges: 1 pixel wide */
        float a = (45.0f * i + wz) * 3.14159265f / 180.0f, dx = -sinf(a), dy = -cosf(a);
        float nx = -dy * 0.55f, ny = dx * 0.55f;
        float xs[4] = {cx + nx, cx - nx, cx + nx + dx * 67.5f, cx - nx + dx * 67.5f};
        float ys[4] = {cy + ny, cy - ny, cy + ny + dy * 67.5f, cy - ny + dy * 67.5f};
        dr_quad(xs, ys, rl_rgb(0x000000));
    }
    for (i = 0; i < 8; ++i) {                           /* SectorContent_i at 22.5 + 45 i degrees */
        int kind = tm_wheel_content[i][0], v = tm_wheel_content[i][1];
        float a = (22.5f + 45.0f * i + wz) * 3.14159265f / 180.0f;
        float r = kind == 1 ? 51.0f : 52.0f;            /* the box hangs from radius 60; upright text sits in a little so "@250" clears the rim */
        float ux = floorf(cx - r * sinf(a) + 0.5f) - 240.0f, uy = floorf(r * cosf(a) + 0.5f);
        if (kind == 1) { rl_sprite("Wheel_prize", ux, uy, 1, RL_YELLOW); continue; }
        if (kind == 3) snprintf(b, sizeof b, "^|%d", v);
        else snprintf(b, sizeof b, "@%d", tm_eco.roulette_coin_base * v);
        rl_text(b, ux, uy, 1, 0x000000);
    }
    rl_sprite("Middle", ox, 0, 1, RL_YELLOW);           /* Center */
}

static const SeRect rl_stars = {0, 0, 2 * RES_HALF_W, 360, 20, 6};

static void draw_roulette(void)
{
    char b[160];
    int clickable = rl_slide >= 1 && !rl_leaving && !rl_nocoins;
    float ox;
    popup_anim pa = {0};
    int chest_pop = rl_panel == RL_CHEST && rl_pop_t0 >= 0;
    ui_flush();
    if (chest_pop) {
        if (popup_anim_at(A.TIMER - rl_pop_t0, rl_pop_hide >= 0 ? A.TIMER - rl_pop_hide : -1, 114, 178, 4, &pa)) {
            roulette_open = 0; A.PopUp = 0; rl_pop_t0 = rl_pop_hide = -1;
            memset(&wheel, 0, sizeof wheel);
            return;
        }
        clickable = clickable && pa.live;
    } else pa.stripes = 1, pa.bg = 1;
    /* ScreenMask: RouletteController never drives its ScreenMaskController, so
     * it keeps the prefab state - black layer alpha 0, MaskAnimation stripes
     * alpha 1 (the moving glitch lines over the home screen); faded in and out
     * with the popup animation */
    glitch_mask(0, pa.stripes);
    /* PopupRoulette/StarsEffect (full screen, autoStart off, rate 20, prefabs
     * Star_1, Star_2, Star_3 x4), between the ScreenMask and the content */
    if (rl_stars_t0 >= 0 && A.TIMER >= rl_stars_t0) stars_effect(&rl_stars, 1);
    popup_view(1, 0);                    /* the chest / reward panels: 87 .. -95 */
    if ((ox = rl_offset(RL_CHEST)) < 999 && pa.bg) {              /* contentChest */
        float d0 = ox, d1 = ox, d2 = ox, d3 = ox;
        if (chest_pop) { popup_bg(pa.w, pa.h, -2); d0 = pa.dx[0]; d1 = pa.dx[1]; d2 = pa.dx[2]; d3 = pa.dx[3]; }
        else rl_sliced("Pop_up", RX(ox - 57), RY(-2 + 89), 114, 178, 2, 2, 2, 2, RL_YELLOW);
        rl_header(tr_or("str.chest", "CHEST"), d0, 70);
        rl_sprite("Chest_big", d1, 32, 1, RL_YELLOW);
        if (chest_is_free()) rl_text2(lang_current() ? tr_int(b, sizeof b, "str.chest.youHave.1", 1) : "YOU HAVE\n1 FREE CHEST",
                                      d2, -10, 0x000000);
        else {
            int s = (int)chest_wait;
            char hms[16];
            snprintf(hms, sizeof hms, "%02d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
            if (lang_current()) tr_str(b, sizeof b, "str.chest.next", hms);
            else snprintf(b, sizeof b, "NEXT FREE CHEST IN\n%s", hms);
            rl_text2(b, d2, -10, 0x000000);
        }
        if (chest_is_free()) snprintf(b, sizeof b, "%s", tr_or("str.btn.open", "OPEN"));
        else if (lang_current()) tr_int(b, sizeof b, "str.btn.openCoins", TM_CHEST_COST);
        else snprintf(b, sizeof b, "OPEN @%d", TM_CHEST_COST);
        rl_button(d3, -54, 92, 26, RL_YELLOW, b, "RouletteSpin", clickable);
        rl_button(d3, -83, 60, 23, RL_YELLOW, tr_or("str.btn.cancel", "CANCEL"), "RouletteClose", clickable);
    }
    if ((ox = rl_offset(RL_WHEEL)) < 999) {                       /* contentWheel */
        rl_wheel(ox);
        {   /* ArrowContaner: it rides the pegs (roulette_step) */
            const ResSprite *a = rl_art("Arrow");
            if (a && a->w) {
                dr_page(a->page);
                dr_sprite_rot(a->x, a->y, a->w, a->h, RX(ox) - 3.5f, RY(72) - 8, 7, 16, RX(ox), RY(78),
                              -(float)rl_arrow * 3.14159265f / 180.0f, rl_rgb(RL_YELLOW));
            }
        }
    }
    if ((ox = rl_offset(RL_REWARD)) < 999) {                      /* contentReward */
        rl_sliced("Pop_up_new_level", RX(ox - 57), RY(35 + 52), 114, 104, 0, 2, 0, 30, RL_YELLOW);   /* Unity border (L, B, R, T) = (0, 30, 0, 2) */
        rl_header(tr_or("str.youWon", "YOU WON"), ox, 70);
        if (rl_prize_kind == 0) { snprintf(b, sizeof b, "@%d", rl_prize_amount); rl_text(b, ox, 36, 2, 0x000000); }
        else if (rl_prize_kind == 3) rl_text("^|1", ox, 36, 2, 0x000000);
        else if (rl_prize_kind == 1) {
            mask_icon(rl_prize_mask, 0, ox, 36, 0);
        }
        rl_button(ox, -83, 60, 23, RL_YELLOW, tr_or("str.btn.claim", "CLAIM"), "RouletteClaim", clickable);
    }
    if (rl_nocoins) draw_nocoins();
}

/* BtnPlayRouletteFull (ScreenMain/BlockOffers): the cyan Pop_up plate with
 * the black Chest_small, "OPEN CHEST" and a white badge with "1" while a chest
 * is free. As in the WebGL build it spans the bottom dock (anchors 0..1 of the
 * same block as BtnShop/BtnStory/BtnArcade) and sits right above it, its
 * content centred. Registered before the tab content (so it wins the click)
 * and drawn after it (so it is on top). */
#define CHEST_H 24
static void chest_button_rect(float *l, float *t, float *w)
{
    float dock_top = floorf(res_sy(-150 + 30));                /* top of the tab buttons, pixels */
    *l = floorf(240.0f - RES_HALF_W * RES_SCALE) + 4;
    *w = 480.0f - 2 * *l;
    *t = dock_top - 2 - CHEST_H;
}

static void chest_button_click(void)
{
    float l, t, w;
    chest_button_rect(&l, &t, &w);
    ui_click_zone(0, (136 - (t + CHEST_H / 2.0f)) / RES_SCALE, w / RES_SCALE, CHEST_H / RES_SCALE,
                  "RouletteOpen", menu_clickable());
}

static void draw_chest_button(void)
{
    const char *label = tr_or("str.btn.openChest", "OPEN CHEST");
    int tw = rl_text_w(label, 1), cw = 14 + 4 + tw;
    float l, t, w, cx, cy;
    chest_button_rect(&l, &t, &w);
    if (!strcmp(ui_current_click(), "RouletteOpen")) t += 2;
    cy = 136 - (t + CHEST_H / 2.0f);
    cx = floorf(-cw / 2.0f);                                    /* content left, PSP units from centre */
    ui_flush();
    rl_sliced("Pop_up", l, t, w, (float)CHEST_H, 2, 2, 2, 2, 0x00ffd2);
    rl_sprite("Chest_small", cx + 7, cy, 1, 0x000000);
    rl_text(label, cx + 14 + 4 + tw / 2.0f, cy, 1, 0x000000);
    if (chest_is_free()) {
        rl_sprite("Circle", cx + cw + 12, cy, 1, blink_green_yellow());
        rl_text_ink("1", cx + cw + 12, cy, 1, 0x000000);
    }
    ui_flush();
}

/* ------------------------------------------------------------ the shop
 * WebGL ShopNode (research/webgl-shop-tree.txt), one PSP pixel per canvas unit
 * like the roulette: ShopPanel sits 3 units above the bottom dock, 160 high,
 * with the BtnMasks / BtnPowerups tabs (the shown tab uses ShopTabButton_disabled, the taller one joined to the panel)
 * on its top 30 units and the yellow scroll area below, blocks 97 units apart
 * separated by Vertical_line. Masks are the APK's MaskData in its shop order
 * (src/mask.h: names, features, unlock rules, art); powerups are the
 * arcade's (shield tm_eco.shield_cost, max shields_max; four upgrades at tm_upgrade_cost,
 * tm_upgrade_count levels). All powerups can be bought from the start (maintainer).
 * Assumed (not recorded from ShopPowerupsController): labels "BUY @n" /
 * "UPGRADE @n" / "MAX", bar fill = level / the APK's level count, both tab labels shown, the
 * tabs widened to half the screen each, no close button
 * (the Home tabs leave the shop), no StarsEffect. */
static float shop_base(void) { return 136.0f - (floorf(res_sy(-120)) - 3); }   /* panel bottom, canvas y */

/* a shop cell's text width: the cells are 97 px between their lines */
#define SHOP_TEXT_W 89

/* t's lines centred on (x, y), step apart (12 for CJK), in a cell's width
 * and max_h pixels. CJK wraps up to ~13% wider than the cell (its glyphs
 * have 2 texels a font pixel, so a slight squeeze loses nothing, while a
 * kana left over on a line reads badly); Latin (1 texel a font pixel) wraps
 * at the cell's width. Too many lines: wrapped wider; each line is then
 * squeezed into the cell. */
static void shop_text_lines(const char *t, float x, float y, float step, float max_h, uint32_t rgb)
{
    char b[8][96];
    int wide, n, i, ww;
    for (ww = SHOP_TEXT_W;; ww += 12) {
        n = rl_wrap(t, ww, b, 8, &wide);
        if (wide && ww == SHOP_TEXT_W) continue;
        if (wide && step < 12) step = 12;
        if ((n - 1) * step + (wide ? 11 : 5) <= max_h || ww >= 2 * SHOP_TEXT_W) break;
    }
    for (i = 0; i < n; ++i) rl_text_fit(b[i], x, y + (n - 1) * step / 2 - i * step, SHOP_TEXT_W, rgb);
}

/* the shop's tabs: two wide halves of the screen (maintainer: big tabs as in
 * WebGL), 4 units from the edges and 4 apart */
#define SHOP_TAB_W 234

static void shop_tab_button(float l, int which, const char *icon, const char *label)
{
    float top = shop_base() + 160, cx = l + SHOP_TAB_W / 2;
    char act[16];
    snprintf(act, sizeof act, "ShopTab%d", which);
    ui_click_zone((RX(cx) - 240) / RES_SCALE, (top - 15) / RES_SCALE, SHOP_TAB_W / RES_SCALE, 30 / RES_SCALE, act,
                  menu_clickable());
    rl_sliced(shop_tab == which ? "ShopTabButton_disabled" : "ShopTabButton_normal", floorf(RX(l)), RY(top),
              SHOP_TAB_W, 30, 4, 8, 4, 4, RL_YELLOW);
    /* the label at 2x (a whole scale keeps the pixel font's strokes even;
     * 1x if a translation is too wide), the icon left of it, the pair
     * centred on whole pixels in the visible tab (the normal tab's top is 4
     * units lower) */
    {
        const ResSprite *ic = rl_art(icon);
        float k = 2, iw = ic && ic->w ? (float)ic->w / ic->res : 0, lw, l0, my;
        if (iw + 4 + rl_text_w(label, k) > SHOP_TAB_W - 16) k = 1;
        lw = (float)rl_text_w(label, k);
        l0 = floorf(cx - (iw + 4 + lw) / 2);
        my = top - (shop_tab == which ? 15 : 17);
        rl_sprite(icon, l0 + iw / 2, my, 1, 0x000000);
        rl_text(label, l0 + iw + 4 + lw / 2, my, k, 0x000000);
    }
}

static double shop_width(void)
{
    return shop_tab ? 499 : 6 + 97.0 * tm_mask_count;
}

static int shop_count(void) { return shop_tab ? 5 : tm_mask_count; }

/* block i's button (centre cx, bottom by, 84 x 23): records it as the D-pad
 * focus when selected; returns whether it is wholly on screen (only those
 * take clicks, so the focus never lands on a hidden button) */
static int shop_btn(int i, float cx, float by)
{
    if (i == shop_sel) {
        shop_fvalid = 1;
        shop_fx = cx / RES_SCALE; shop_fy = (by + 11.5f) / RES_SCALE;
        shop_fw = 84 / RES_SCALE; shop_fh = 23 / RES_SCALE;
    }
    return cx - 42 >= -240 && cx + 42 <= 240;
}

/* the D-pad: select block i, scroll so that it is wholly on screen
 * (blocks are 97 units apart from x 6 on both tabs) */
static void shop_select(int i)
{
    double l;
    int n = shop_count();
    if (i < 0) i = 0;
    if (i > n - 1) i = n - 1;
    shop_sel = i;
    l = 6 + 97.0 * i;
    if (l - 6 < A.HomeShopScrollProgress) A.HomeShopScrollProgress = l - 6;
    if (l + 97 + 6 > A.HomeShopScrollProgress + 480) A.HomeShopScrollProgress = l + 97 + 6 - 480;
}

static void shop_masks(float x0, float cy)
{
    int p, n = tm_mask_count;
    unsigned level = player_level();
    for (p = 0; p < n; ++p) {
        float lx = x0 + 6 + p * 97, cx = lx + 49;
        int st = mask_state(p, level), cur = p == mask_worn(), vis;
        char t[160], act[16];
        rl_vline(lx + 0.5f, cy, 120, 0x000000);
        vis = shop_btn(p, cx, cy - 60);
        if (cx < -300 || cx > 300) continue;
        rl_text_fit(mask_title(p, t, sizeof t), cx, cy + 56.5f, SHOP_TEXT_W, 0x000000);
        mask_icon(p, cur ? (int)floor(frac(A.TIMER * 2) * mask_frames(p, TM_MASK_IDLE)) : 0, cx, cy + 30,
                  st != MASK_OWNED);
        shop_text_lines(mask_bonus(p, t, sizeof t), cx, cy + (st == MASK_OWNED || st == MASK_BUY ? -6 : 3), 9,
                        st == MASK_OWNED || st == MASK_BUY ? 30 : 18, 0x000000);
        snprintf(act, sizeof act, "%s%d", st == MASK_OWNED ? "Mask" : "MaskBuy", p);
        if (st == MASK_OWNED) {
            rl_button(cx, cy - 60, 84, 23, cur ? 0x000000 : RL_YELLOW, cur ? "" : tr_or("str.btn.select", "SELECT"), act, menu_clickable() && vis);
            if (cur) rl_text(tr_or("str.btn.selected", "SELECTED"), cx, cy - 60 + 12.5f, 1, RL_YELLOW);
        } else if (st == MASK_BUY) {
            if (lang_current()) tr_int(t, sizeof t, "str.btn.buy.coins", tm_masks[p].cost);
            else snprintf(t, sizeof t, "BUY @%u", (unsigned)tm_masks[p].cost);
            rl_button(cx, cy - 60, 84, 23, RL_YELLOW, t, act, menu_clickable() && vis);
        } else if (st == MASK_AT_LEVEL) {
            tr_int(t, sizeof t, "str.btn.unlocksAt", tm_masks[p].level);   /* UNLOCKS AT\nLVL {0} */
            shop_text_lines(t, cx, cy - 48, 9, 30, 0x000000);
        } else {
            shop_text_lines(tr_or("str.winNewMask", "WIN\nNEW MASK"), cx, cy - 48, 9, 30, 0x000000);   /* from chests */
        }
    }
    rl_vline(x0 + 6 + n * 97 + 0.5f, cy, 120, 0x000000);
}

static void shop_bar(float cx, float cy, int level)
{
    const ResSprite *c = rl_art("Powerup_upgrade_bar_full");
    rl_sprite("Powerup_upgrade_bar_empty", cx, cy - 3, 1, RL_YELLOW);
    if (c && c->w && level > 0) {
        int w = c->w * level / tm_upgrade_count;
        dr_page(c->page);
        dr_sprite(c->x, c->y, w, c->h, floorf(RX(cx - 31.5f) + 1), floorf(RY(cy + 1)), (float)w / c->res,
                  (float)c->h / c->res, rl_rgb(RL_YELLOW));
    }
}

static void shop_powerups(float x0, float cy)
{
    static const char *const head[4] = {"COIN ADDICT", "FREEZE", "MAGNET", "SCORE BOOSTER"};
    static const char *const icon[4] = {"pw_Coin_addict_big", "pw_Freeze_big", "pw_Magnet_big", "pw_Score_booster"};
    static const char *const desc[4] = {"TURN SURROUNDING\nDOTS INTO COINS", "FREEZE ENEMIES\nAND TRAPS",
                                        "ATTRACT\nNEARBY DOTS", "ADDS +%d TO\nSCORE MULTIPLIER"};
    static const char *const head_key[4] = {"str.powerup.1", "str.powerup.2", "str.powerup.3", "str.powerup.4"};
    static const char *const desc_key[4] = {"str.coinAddict.description", "str.freeze.description",
                                            "str.magnet.description", "str.scoreBooster.description"};
    tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
    char t[128], act[16];
    float cx = x0 + 6 + 4 + 44, tw;
    int i;
    if (!pr) return;
    /* BlockShield */
    rl_vline(x0 + 6.5f, cy, 120, 0x000000);
    rl_text_fit(tr_or("str.shield", "SHIELD"), cx, cy + 52, SHOP_TEXT_W, 0x000000);
    rl_sprite("pw_Shield_big", cx, cy + 26, 1, RL_YELLOW);
    snprintf(t, sizeof t, "%u", (unsigned)pr->shields);
    tw = (float)rl_text_w(t, 1);
    dr_rect(floorf(RX(cx + 18)), floorf(RY(cy + 20)), tw + 2, 9, rl_rgb(0x000000));
    rl_text(t, cx + 19 + tw / 2, cy + 15.5f, 1, RL_YELLOW);
    if (lang_current()) tr_int(t, sizeof t, "str.shield.description.short", tm_eco.shield_secs);
    else snprintf(t, sizeof t, "PROTECT YOURSELF\nFROM CRASHING\nFOR %d SEC.\nACTIVATES WITH O", tm_eco.shield_secs);
    shop_text_lines(t, cx, cy - 12, 9, 46, 0x000000);
    if (pr->shields >= tm_eco.shields_max) snprintf(t, sizeof t, "%s", tr_or("str.btn.upgrade.max", "MAX"));
    else if (lang_current()) tr_int(t, sizeof t, "str.btn.buy.coins", tm_eco.shield_cost);
    else snprintf(t, sizeof t, "BUY @%d", tm_eco.shield_cost);
    rl_button(cx, cy - 59, 84, 23, RL_YELLOW, t, "ShopBuyShield",
              shop_btn(0, cx, cy - 59) && menu_clickable() && pr->shields < tm_eco.shields_max);
    /* BlockCoinAddict .. BlockScoreBooster */
    for (i = 0; i < 4; ++i) {
        float lx = x0 + 103 + 97 * i;
        int lv = pr->upgrades[i];
        cx = lx + 49;
        rl_vline(lx + 0.5f, cy, 120, 0x000000);
        rl_text_fit(tr_or(head_key[i], head[i]), cx, cy + 52, SHOP_TEXT_W, 0x000000);
        rl_sprite(icon[i], cx, cy + 25, 1, RL_YELLOW);
        if (i == 3) {                                            /* lblBonusValue: get_powerupScoreAdd */
            snprintf(t, sizeof t, "+%d", tm_eco.score_add);
            rl_text(t, cx, cy + 25, 1, RL_YELLOW);
        }
        shop_bar(cx, cy, lv);
        if (lang_current()) tr_int(t, sizeof t, desc_key[i], tm_eco.score_add);
        else snprintf(t, sizeof t, desc[i], tm_eco.score_add);
        shop_text_lines(t, cx, cy - 23, 9, 30, 0x000000);
        if (lv >= tm_upgrade_count) snprintf(t, sizeof t, "%s", tr_or("str.btn.upgrade.max", "MAX"));
        else if (lang_current()) tr_int(t, sizeof t, "str.btn.upgrade.coins", (long)tm_upgrade_cost[lv]);
        else snprintf(t, sizeof t, "UPGRADE @%u", (unsigned)tm_upgrade_cost[lv]);
        snprintf(act, sizeof act, "ShopUpgrade%d", i);
        rl_button(cx, cy - 60, 84, 23, RL_YELLOW, t, act, shop_btn(1 + i, cx, cy - 60) && menu_clickable() && lv < tm_upgrade_count);
    }
    rl_vline(x0 + 491.5f, cy, 120, 0x000000);
}

static void shop_buy(int which)       /* -1 the shield, 0..3 an upgrade */
{
    tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
    double cost;
    if (!pr) return;
    if (which < 0) { if (pr->shields >= tm_eco.shields_max) return; cost = tm_eco.shield_cost; }
    else { if (pr->upgrades[which] >= tm_upgrade_count) return; cost = tm_upgrade_cost[pr->upgrades[which]]; }
    if (cost > E.Coins) { rl_nocoins = 1; return; }
    E.Coins -= cost;
    if (which < 0) pr->shields++;
    else pr->upgrades[which]++;
    engine_sound("Buy");
    if (host.powerups_save) host.powerups_save();
    save_progress();
}

static void draw_shop(void)
{
    float base = shop_base(), cy = base + 66, dx, dy;
    double maxs = shop_width() + 6 - 480;
    int started;
    if (ui_scroll_zone(0, (base + 69) / RES_SCALE, 2 * RES_HALF_W, 126 / RES_SCALE,
                       menu_clickable(), "HomeShopDrag", &dx, &dy, &started)) {
        static double b0;
        if (started) b0 = A.HomeShopScrollProgress;
        A.HomeShopScrollProgress = b0 - dx * RES_SCALE;
    }
    if (A.HomeShopScrollProgress > maxs) A.HomeShopScrollProgress = maxs;
    if (A.HomeShopScrollProgress < 0) A.HomeShopScrollProgress = 0;
    if (!menu_clickable()) shop_sel = -1;
    shop_fvalid = 0;
    /* ShopNode lbl_header "SHOP" (16.5 units high; drawn at 2x, a whole
     * scale, so the pixel font stays even) 170
     * units above the panel's bottom, BtnShopClose (20 x 20, the yellow Close
     * 14 x 14) 4 units from the right with its top 180 above it */
    rl_text(tr_or("str.shop", "SHOP"), 0, base + 170, 2, RL_YELLOW);
    ui_click_zone((240 - 4 - 10) / RES_SCALE, (base + 170) / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "GoMapTab",
                  menu_clickable());
    rl_sprite("Close", 240 - 4 - 10, base + 170, 1, RL_YELLOW);
    shop_tab_button(-240 + 4, 0, "Tab_Masks_icon", tr_or("str.masks", "MASKS"));
    shop_tab_button(240 - 4 - SHOP_TAB_W, 1, "Tab_Powerups_icon", tr_or("str.powerups", "POWERUPS"));
    ui_flush();
    dr_rect(0, floorf(RY(base + 131)), 480, 131, rl_rgb(RL_YELLOW));
    {
        float x0 = -240 - floorf((float)A.HomeShopScroll + 0.5f);
        if (shop_tab) shop_powerups(x0, cy);
        else shop_masks(x0, cy);
    }
    ui_flush();
    if (rl_nocoins) draw_nocoins();
}

/* PopupMissions (webgl_ui_dump.py PopupMissions; MissionsController,
 * MissionNodeController in the WebGL reference): Pop_up 152 x 216, cells from the top:
 * cell_header 21 ("MISSIONS", btn_close at +66), then three node_mission
 * cells 65 high: img_line 140 on the top edge, img_icon 26 x 26 at (-57,
 * -18), lbl_description from x -38 centred 12 down, ImgProgressBg 108 x 9
 * (Progress_bar_back, bottom 31 down, x 16) with img_progressBar 106 x 7
 * and "value/goal", buttons_container 140 x 24 centred 47.5 down with
 * BtnClaimReward ("CLAIM n@") once the mission is done. BtnComplete (skip by
 * Skipit/video) has no PSP counterpart. PopupController's show and hide
 * animation as the other popups (popup_anim_at). Strings: Language.en
 * str.mission.description.*. The icon per type follows the sprite names
 * (Mission_1_Map_1 .. Mission_8_Spin; assumed, not read from the code). */
static double ms_t0, ms_hide = -1;
static int ms_snd;

static void missions_open(void)
{
    if (ms_open || !host.powerups || !TM_HAS(TM_FEAT_MISSIONS)) return;
    ms_open = 1; ms_t0 = A.TIMER; ms_hide = -1; ms_snd = 0;
}

static void missions_close(void)
{
    if (!ms_open || ms_hide >= 0) return;
    ms_hide = A.TIMER;
    play_apk_pitch("PopUp", 1.4);
}

static int missions_ready_count(const tm_progress *p)
{
    int i, n = 0;
    for (i = 0; i < 3; ++i) n += tm_mission_ready(p, i);
    return n;
}

/* BtnClaimRewardPressed -> ClaimReward: the coins (PlayBuySound), the next
 * mission in the slot (DataManager), saved */
static void mission_claim(int slot)
{
    static uint32_t rng = 0x2545f491u;
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    uint32_t before;
    if (!p || slot < 0 || slot > 2 || !ms_open || ms_hide >= 0) return;
    before = p->coins;
    rng ^= (uint32_t)(A.TIMER * 1000);
    if (!tm_claim_mission(p, slot, &rng)) return;
    E.Coins += p->coins - before;
    play_apk("Buy");
    if (host.powerups_save) host.powerups_save();
    save_progress();
}

static void mission_text(char *out, size_t n, int type, uint32_t goal)
{
    if (lang_current()) {                  /* str.mission.description.<type>[.1 once/.2 twice/.3 n] */
        char k[40];
        if (type == 1 || type == 7) snprintf(k, sizeof k, "str.mission.description.%d.%d", type, goal <= 2 ? (int)goal : 3);
        else snprintf(k, sizeof k, "str.mission.description.%d", type);
        tr_int(out, (int)n, k, (long)goal);
        return;
    }
    static const char *const fmt[8] = {
        "COMPLETE STAGE %u\nIN STORY MODE", "PLAY ARCADE MODE\n%u TIMES", "COLLECT %u DOTS",
        "COLLECT %u STARS", "COMPLETE STAGE %u\nWITHOUT REVIVE", "COLLECT ALL DOTS\nIN %u STAGES",
        "GAIN SCORE %u IN\nARCADE IN ONE RUN", "OPEN CHEST %u TIMES"};
    if (type == 1 && goal <= 2) { snprintf(out, n, goal == 1 ? "PLAY ARCADE MODE ONCE" : "PLAY ARCADE MODE TWICE"); return; }
    if (type == 7 && goal <= 2) { snprintf(out, n, goal == 1 ? "OPEN CHEST ONCE" : "OPEN CHEST TWICE"); return; }
    snprintf(out, n, fmt[type & 7], (unsigned)goal);
}

static void draw_missions(void)
{
    static const char *const icon[8] = {"Mission_1_Map_1", "Mission_2_Arcade_1", "Mission_3_Dots",
        "Mission_4_Stars", "Mission_5_Map_2", "Mission_6_Map_3", "Mission_7_Arcade_2", "Mission_8_Spin"};
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    popup_anim pa;
    char t[128], a[16];
    int i, ok;
    if (!p || popup_anim_at(A.TIMER - ms_t0, ms_hide >= 0 ? A.TIMER - ms_hide : -1, 152, 216, 4, &pa)) {
        ms_open = 0;                                   /* MissionsController.DestroyPopup */
        return;
    }
    if (!ms_snd && A.TIMER - ms_t0 >= 0.4) { ms_snd = 1; play_apk("PopUp"); }
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (!pa.bg) return;
    popup_view(1, 0);
    popup_bg(pa.w, pa.h, 0);
    /* cell_header: 108 .. 87 */
    rl_text(tr_or("str.missions", "MISSIONS"), pa.dx[0], 97.5f, 1, 0x000000);
    ui_click_zone((66 + pa.dx[0]) / RES_SCALE, 97.5f / RES_SCALE, 20 / RES_SCALE, 20 / RES_SCALE, "MissionsClose", ok);
    rl_sprite("Close", 66 + pa.dx[0], 97.5f, 1, 0x000000);
    for (i = 0; i < 3; ++i) {
        float x = pa.dx[i + 1], top = 87 - 65.0f * i, fill;
        uint32_t goal = tm_mission_goal_of(p, i), v = tm_mission_shown(p, i);
        int type = p->mission_type[i] & 7;
        const char *nl;
        rl_line(x, top, 140);
        rl_sprite(icon[type], -57 + x, top - 18, 1, 0x000000);
        mission_text(t, sizeof t, type, goal);
        nl = strchr(t, '\n');
        if (nl) {
            char l1[96];
            snprintf(l1, sizeof l1, "%.*s", (int)(nl - t), t);
            rl_text(l1, -38 + x + rl_text_w(l1, 1) / 2.0f, top - 12 + 5.5f, 1, 0x000000);
            rl_text(nl + 1, -38 + x + rl_text_w(nl + 1, 1) / 2.0f, top - 12 - 5.5f, 1, 0x000000);
        } else
            rl_text(t, -38 + x + rl_text_w(t, 1) / 2.0f, top - 12, 1, 0x000000);
        /* ImgProgressBg: x -38 .. 70, top - 31 .. top - 22 */
        rl_sliced("Progress_bar_back", floorf(RX(-38 + x) + 0.5f), floorf(RY(top - 22) + 0.5f), 108, 9, 2, 2, 2, 2, 0x000000);
        fill = goal ? (float)v / (float)goal : 0;
        if (fill > 1) fill = 1;
        snprintf(a, sizeof a, "%u/%u", (unsigned)v, (unsigned)goal);
        /* value_container: a black plate (spaces either side) under the yellow
         * label. A fill ending a pixel or two past the plate would show its
         * end cap as a stroke right of the digits ("6/10" read as "6/101"),
         * so such an end is tucked under the plate. */
        {
            int w = rl_text_w(a, 1) + 4;
            float px = floorf(RX(16 + x) - w / 2.0f), fx = floorf(RX(-37 + x) + 0.5f);
            float fw = fmaxf(4, floorf(106 * fill + 0.5f)), pr = px + w;
            if (fx + fw > pr && fx + fw < pr + 4) fw = pr - fx;
            if (fill > 0)
                rl_sliced("Progress_bar", fx, floorf(RY(top - 23) + 0.5f), fw, 7, 2, 2, 2, 2, RL_YELLOW);
            dr_rect(px, floorf(RY(top - 22) + 0.5f), (float)w, 9, rl_rgb(0x000000));
            rl_text(a, 16 + x, top - 26.5f, 1, RL_YELLOW);
        }
        if (tm_mission_ready(p, i)) {
            char act[16];
            char r[16];
            snprintf(r, sizeof r, " %u@", (unsigned)tm_mission_reward[type][p->mission_index[i] % 7]);
            if (lang_current()) tr_str(t, sizeof t, "str.mission.claim", r);
            else snprintf(t, sizeof t, "CLAIM%s", r);
            snprintf(act, sizeof act, "MissionClaim%d", i);
            /* buttons_container 140 x 24 at (0, -15) from the 65-high cell's centre (rl_button y = bottom edge) */
            rl_button(x, top - 32.5f - 15 - 12, 140, 24, RL_YELLOW, t, act, ok);
        }
    }
}

/* ScreenMain BlockHeader (webgl_ui_dump.py ScreenMain): LevelProgress
 * (Exp_bar_back 70 x 12, "LVL" and the level on the left, Exp_bar 55 x 8
 * filled by DataManager.NextLevelProgressOnLevel(allScore, level)) and
 * BtnMissions below it (Missions_icon 14 x 14, a white Circle badge with the
 * count of done missions: UpdateMissionsCount). Part of the main HUD: drawn
 * on every Home tab but the shop (it has its own header), at 2x under the
 * coin counter (the WebGL canvas is 160 units wide on a phone).
 *
 * GameOverController.<UpdateScore>d__67 (reference) after a story
 * stage or an arcade run: Score_count plays looped while the bar counts the
 * new points in (and the arcade SCORE label counts up), over 0.5 s per level
 * crossed plus one (field 56 = 0.5 * (levels + 1): read as such, the exact
 * operand is not certain); then StopAudioSource, New_record with the NEW
 * label scaled 5 -> 1 in 0.2 s when the best was beaten, and
 * GameStateController.ShowNewLevel (PopupNewLevel) on a level up. The
 * SCORE xN / MAX plates are not drawn. */
static uint32_t lv_shown = 0xFFFFFFFFu, lv_from, lv_to;
static double lv_t0 = -1, lv_dur, lv_new_t = -1;
static int lv_after_arcade, nl_level;
/* a level reached by a count that ended off an idle Home (a stage or the
 * arcade starting, another popup up): PopupNewLevel waits for Home */
static int nl_pending;
static double nl_t0, nl_hide = -1;
static int nl_live;                     /* the box takes touches (PopupController) */
static int nl_snd;

static float level_fill(uint32_t xp)
{
    unsigned lv = tm_level(xp);
    if (lv >= 20 || tm_level_xp[lv] <= tm_level_xp[lv - 1]) return 1;
    return (float)(xp - tm_level_xp[lv - 1]) / (float)(tm_level_xp[lv] - tm_level_xp[lv - 1]);
}

/* 0..1 of the running count, or 1 with no count (the arcade score label) */
static double score_count_u(void)
{
    if (lv_t0 < 0) return 1;
    if (A.TIMER < lv_t0) lv_t0 = A.TIMER;   /* A.TIMER restarted (a story stage): count again */
    return fmin(1, (A.TIMER - lv_t0) / lv_dur);
}

/* Home with nothing on top and no screen change running: the only state a
 * popup may open in by itself */
static int home_idle(void)
{
    return !strcmp(A.backdrop, "Home") && A.DisplayProgress <= 0.01 && !strcmp(A.Transition, "0") && ar_hide < 0 && !A_popup() &&
           !roulette_open && !rl_nocoins && !su_active();
}

static void score_count_step(const tm_progress *p)
{
    const SfxClip *c = apk_clip("Score_count");
    static double loop_t;
    if (lv_shown == 0xFFFFFFFFu || lv_shown > p->xp) lv_shown = p->xp;
    if (nl_pending && !nl_open && home_idle()) {           /* ShowNewLevel */
        nl_open = 1; nl_level = nl_pending; nl_t0 = A.TIMER; nl_hide = -1; nl_snd = 0; nl_live = 0;
        nl_pending = 0;
    }
    if (lv_t0 < 0) {
        if ((lv_shown == p->xp && !lv_after_arcade) || A.DisplayProgress > 0.01 || A_popup()) return;
        lv_from = lv_shown; lv_to = p->xp; lv_t0 = A.TIMER;
        lv_dur = 0.5 * (tm_level(lv_to) - tm_level(lv_from) + 1);
        loop_t = -1;
    }
    if (score_count_u() < 1) {
        lv_shown = lv_from + (uint32_t)((lv_to - lv_from) * score_count_u());
        if (c && (loop_t < 0 || A.TIMER - loop_t >= c->samples / 22050.0)) { loop_t = A.TIMER; play_apk("Score_count"); }
        return;
    }
    lv_shown = lv_to; lv_t0 = -1;
    if (c) audio_stop_pcm(c->pcm);
    if (lv_after_arcade && host.arcade_scores) {
        unsigned sc = 0, best = 0; int record = 0;
        host.arcade_scores(&sc, &best, &record);
        if (record) { lv_new_t = A.TIMER; play_apk("New_record"); }
    }
    lv_after_arcade = 0;
    if (tm_level(lv_to) > tm_level(lv_from)) nl_pending = (int)tm_level(lv_to);
}

/* ScreenMain/BlockTop (webgl_ui_dump.py ScreenMain), at 2x: BlockHeader is
 * a 20-unit row at the top with LevelProgress (70 x 12, left 8) on the left
 * and BlockCoins (Coin_icon, the count at size 8, btnAddCoins Plus_button - not drawn on PSP;
 * right -4) on the right; under it BtnMissions (20 x 20 at (4, -20), badge
 * Circle with the ready count) on the left and BtnSettings (20 x 20 at
 * (-4, -20)) on the right, PSP: buttons moved up right under the row (maintainer 2026-12-02). The shop
 * keeps only the coins (it has its own header and close button). The
 * horizontal spacing of BlockCoins' layout group is assumed (2 units). */
#define HD_BTN (136 - 46)               /* BtnMissions / BtnSettings centre, right under the row */
static void draw_coins_block(void)
{
    /* BlockCoins without WebGL's Plus_button (maintainer 2026-12-02: no plus
     * next to the coins); the count stays a link to the shop. */
    const ResSprite *ic = rl_art("Coin_icon");
    float r = 240 - 8, iw = ic && ic->w ? 2.0f * ic->w / ic->res : 0;
    float x;
    char t[16];
    snprintf(t, sizeof t, "%g", E.Coins);
    x = r - rl_text_w(t, 2) / 2.0f;
    rl_text(t, x, HD_ROW, 2, RL_YELLOW);
    x -= rl_text_w(t, 2) / 2.0f + 4 + iw / 2;
    rl_sprite("Coin_icon", x, HD_ROW, 2, RL_YELLOW);
    ui_click_zone((x - iw / 2 + r) / 2 / RES_SCALE, HD_ROW / RES_SCALE, (r - x + iw / 2) / RES_SCALE, 40 / RES_SCALE,
                  "GoShopTab", menu_clickable());
}

static void header_button(float bx, const char *icon, const char *action)
{
    int down = !strcmp(ui_current_click(), action);
    ui_click_zone(bx / RES_SCALE, HD_BTN / RES_SCALE, 40 / RES_SCALE, 40 / RES_SCALE, action, menu_clickable());
    rl_sprite(icon, bx, HD_BTN - (down ? 2 : 0), 2, RL_YELLOW);
}

/* LevelProgress: the XP bar (not in an APK without the level table or its art, TM_FEAT_LEVELS) */
static void draw_xp_bar(const tm_progress *p)
{
    const ResSprite *c = rl_art("Exp_bar");
    float fill, l = -240 + 16, y = HD_ROW;
    char t[8];
    unsigned lv = tm_level(lv_shown);
    fill = level_fill(lv_shown);
    rl_sprite("Exp_bar_back", l + 70, y, 2, RL_YELLOW);
    rl_text(tr_or("str.lvl", "LVL"), l + 12.5f, y + 6.4f, 1, 0x000000);
    snprintf(t, sizeof t, "%u", lv);
    rl_text_ink(t, l + 12, y - 3, 1, 0x000000);   /* ink-centred in the LVL square (B1) */
    if (c && c->w && fill > 0) {
        float s = 2.0f / c->res, w = floorf(c->w * fill + 0.5f);
        dr_page(c->page);
        dr_sprite(c->x, c->y, w, c->h, floorf(RX(l + 26) + 0.5f), floorf(RY(y + 8) + 0.5f), w * s, c->h * s,
                  rl_rgb(RL_YELLOW));
    }
}

static void draw_level_block(void)
{
    tm_progress *p = host.powerups ? (tm_progress *)host.powerups() : 0;
    char t[8];
    int n;
    if (!p) return;
    score_count_step(p);                /* also the arcade score count-up, with or without the bar */
    if (TM_HAS(TM_FEAT_LEVELS)) draw_xp_bar(p);
    if (!TM_HAS(TM_FEAT_MISSIONS)) return;   /* BtnMissions: not in an APK without missions */
    /* BtnMissions; badge at (-2, -1) from the button's right middle, 18 x 18 */
    header_button(-240 + 28, "Missions_icon", "MissionsOpen");
    if (A.UnlockedLevels > 1) tm_mission_credit_stages(p, (uint32_t)A.UnlockedLevels - 1);
    n = missions_ready_count(p);
    if (n > 0) {
        float bx = -240 + 48 - 4, by = HD_BTN + 8;
        snprintf(t, sizeof t, "%d", n);
        rl_sprite("Circle", bx, by, 2, blink_green_yellow());
        rl_text_ink(t, bx, by, 2, 0x000000);   /* label Text size 8 (as the coins); WebGL offset (0.5, 0) dropped: ink-centred (B1) */
    }
}

static void draw_block_top(void)
{
    draw_coins_block();
    if (!strcmp(A.MenuTab, "shop")) return;
    header_button(240 - 28, "Settings_button", "SettingsPopUp");
    draw_level_block();                 /* slides out with BlockTop (ar_shift) */
}

/* PopupNewLevel (webgl_ui_dump.py PopupNewLevel, NewLevelController with the
 * New_level clip): Pop_up_new_level 114 x 160 at y +20, cells: header 20
 * "YOU HAVE REACHED", cell_level 14 ("LEVEL" over a line 100), cell_icon 50
 * (Eagle 100 x 42, the level in the 16-size font at +5), cell_reward 10
 * "REWARD", cell_description 36 "SCORE MULTIPLIER X{n}", cell_close 30 with
 * btn_close 72 x 26 (label "OK", str.btn.ok). "NEW MASK UNLOCKED" is not
 * shown.
 * Timeline (WebGL NewLevelController.ShowContent, func 55509, and
 * <ShowContentCoroutine>d__7, func 55507): ScreenMask FadeIn(0.6, 0.2), whose
 * callback turns animation_eagle on (160 x 160 at the screen centre, colour
 * (1, 0.965, 0), Animator ImageEagleAnimation, clip NewLevel: new_level_1..14
 * at 20 fps, Image disabled at 0.7 s). The coroutine waits each frame until
 * that Image is off, then StarsEffect.ActivateEmitter (the whole screen,
 * rate 40, prefabs Star_1, Star_2, Star_3 x3, not autoStart), the eagle off
 * and the base PopupController.ShowContent: the box comes in as in every
 * popup, from NL_BODY on, with its popup sound (New_level). */
#define NL_EAGLE 0.2                    /* FadeIn's callback */
#define NL_BODY (NL_EAGLE + 0.7)        /* the clip turns its Image off */
static const SeRect nl_stars = {0, 0, 2 * RES_HALF_W, 360, 40, 5};

static void new_level_close(void)
{
    if (!nl_open || nl_hide >= 0 || !nl_live) return;
    nl_hide = A.TIMER;
    play_apk_pitch("PopUp", 1.4);
}

static void draw_new_level(void)
{
    popup_anim pa;
    char t[128];
    int ok;
    double tt = A.TIMER - nl_t0, tb = tt - NL_BODY;
    if (popup_anim_at(tb < 0 ? 0 : tb, nl_hide >= 0 ? A.TIMER - nl_hide : -1, 114, 160, 5, &pa)) {
        nl_open = 0;
        stars_effect(NULL, 0);
        return;
    }
    if (nl_hide < 0 && tb < 0) {        /* the first FadeIn; the base one later is already there */
        float m = (float)(tt / 0.2 > 1 ? 1 : tt / 0.2);
        pa.black = 0.6f * m; pa.stripes = m * m;
    }
    /* New_level_5 (2.3 s fanfare, loud from its start) begins with the eagle so its rise plays over the
     * eagle clip and the box lands on its peak; it used to start 0.4 s into the box, after the eagle
     * (maintainer: out of sync). WebGL's exact trigger was not found statically. */
    if (!nl_snd && tt >= NL_EAGLE) { nl_snd = 1; play_apk("New_level_5"); }
    nl_live = pa.live;
    ok = pa.live && A.DisplayProgress < 0.5;
    glitch_mask(pa.black, pa.stripes);
    if (tb >= 0) stars_effect(&nl_stars, pa.stripes);
    ui_flush();
    popup_view(1, 0);
    if (nl_hide < 0 && tt >= NL_EAGLE && tb < 0) {
        int f = (int)((tt - NL_EAGLE) * 20);
        snprintf(t, sizeof t, "new_level_%d", (f > 13 ? 13 : f) + 1);
        ti_sprite(t, 0, 0, rl_rgb(RL_YELLOW));
    }
    if (!pa.bg) return;
    popup_bg(pa.w, pa.h, 0);
    rl_text(tr_or("str.youHaveReached", "YOU HAVE REACHED"), pa.dx[0], 70, 1, 0x000000);
    rl_text(tr_or("str.level", "LEVEL"), pa.dx[1], 53, 1, 0x000000);
    rl_line(pa.dx[1], 46, 100);
    rl_sprite("Eagle", pa.dx[2], 21, 1, 0x000000);
    snprintf(t, sizeof t, "%d", nl_level);
    rl_text(t, pa.dx[2], 26, 2, RL_YELLOW);
    rl_text(tr_or("str.reward", "REWARD"), pa.dx[3], -6, 1, 0x000000);
    if (lang_current()) tr_int(t, sizeof t, "str.scoreMultX", nl_level);
    else snprintf(t, sizeof t, "SCORE MULTIPLIER X%d", nl_level);
    rl_text(t, pa.dx[3], -20, 1, 0x000000);
    rl_button(pa.dx[4], -64, 72, 26, RL_YELLOW, tr_or("str.btn.ok", "OK"), "NewLevelClose", ok);
}

/* ScreenMain/ArcadeNode (WebGL ui tree, research/webgl-arcade-tab.md): the
 * description, the Gates image between two burning torches, SCORE | BEST and
 * PLAY ARCADE, centred on the screen. Purple (0.839, 0, 1) but the yellow
 * values and button; texts at font size 8 (1x), the button label at 14. */
#define AR_PURPLE 0xd600ffu
static void draw_arcade_node(void)
{
    unsigned score = 0, best = 0;
    int record = 0;
    float s = 1;
    char b[16], torch[8];
    if (ar_hide >= 0) {                 /* HideContentCoroutine's ArcadeNode scale */
        double t = A.TIMER - ar_hide, u;
        if (t < AR_GROW) { u = t / AR_GROW; s = (float)(1 + 0.1 * u * (2 - u)); }
        else { u = (t - AR_GROW) / AR_SHRINK; s = u >= 1 ? 0 : (float)(1.1 * (1 - u * u)); }
        if (s <= 0) return;
    }
    if (!strcmp(A.Transition, "Arcade")) return;   /* shrunk away; the screen change runs */
    if (host.arcade_scores) host.arcade_scores(&score, &best, &record);
    /* WebGL fits the 160-unit-wide canvas to a phone, where the gates fill
     * 3/8 of the width; the PSP draws the node's texts and art at 2x (crisp,
     * nearest) round the gates at y = 13 so it fits between the header and
     * the chest bar. The button keeps the PSP's 1x size like the popups'. */
    float z = 2 * s, gy = 13 * s;
    {
        char l[48];
        rl_text(tr_line(l, sizeof l, "str.arcade.description", "CLASSIC ENDLESS MODE", 0), 0, 86 * s, z, AR_PURPLE);
    }
    /* WebGL's "NO ENERGY REQUIRED" line left out: this port has no energy (A2, maintainer) */
    rl_sprite("Gates_1", 0, gy, z, AR_PURPLE);
    /* Torch_1/2: Image Torch_1, pivot at the bottom (+-22, -11), Animator
     * clip Torch = Torch_1..4 at 12 fps, looping */
    snprintf(torch, sizeof torch, "Torch_%d", (int)(A.TIMER * 12) % 4 + 1);
    rl_sprite(torch, -22 * z, gy - 6.5f * z, z, AR_PURPLE);
    rl_sprite(torch, 22 * z, gy - 6.5f * z, z, AR_PURPLE);
    rl_text(tr_or("str.score", "SCORE"), -50 * z, gy + 3 * z, z, AR_PURPLE);
    rl_sprite("score_separator", -50 * z, gy - 2.5f * z, z, 0xffffff);
    snprintf(b, sizeof b, "%u", lv_after_arcade ? (unsigned)(score * score_count_u()) : score);
    rl_text(b, -50 * z, gy - 8 * z, z, RL_YELLOW);
    if (record && !lv_after_arcade) {          /* NEW: scale 5 -> 1 in 0.2 s (OutQuad) after the count */
        /* A.TIMER restarts at 0 with a story stage: a start time ahead of it is an old one, the scale done */
        double u = lv_new_t < 0 || A.TIMER < lv_new_t ? 1 : fmin(1, (A.TIMER - lv_new_t) / 0.2);
        float k = (float)(5 - 4 * u * (2 - u));
        rl_text(tr_or("str.new", "NEW"), 50 * z, gy + 11 * z, z * k, 0xffffff);
    }
    rl_text(tr_or("str.best", "BEST"), 50 * z, gy + 3 * z, z, AR_PURPLE);
    rl_sprite("score_separator", 50 * z, gy - 2.5f * z, z, 0xffffff);
    snprintf(b, sizeof b, "%u", best);
    rl_text(b, 50 * z, gy - 8 * z, z, RL_YELLOW);
    rl_button_k(0, -60 * s, 110 * s, 26 * s, RL_YELLOW, tr_or("str.playArcade", "PLAY ARCADE"), 2 * s, "OpenArcade",
                menu_clickable() && ar_hide < 0);
}

static void draw_home(void)
{
    float dx, dy;
    int started;
    if (behind_black()) return;
    ui_set_fx(0, 0, 0);
    ar_shift(110 * ar_slide());
    ui_tab_button(0, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "map", !strcmp(A.MenuTab, "map"),
                  menu_clickable(), "GoMapTab", 0, 0);
    ui_tab_button(-TAB_W, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "shop", !strcmp(A.MenuTab, "shop"),
                  menu_clickable(), "GoShopTab", 0, 0);
    /* the stage editor is cut; its tab is the NumPlay arcade */
    ui_tab_button(TAB_W, -150, TAB_W, 60, 1, 0xfbff00, 0x000000, "webgl", "arcade", !strcmp(A.MenuTab, "arcade"),
                  menu_clickable(), "GoArcadeTab", 0, 0);
    if (strcmp(A.MenuTab, "shop")) chest_button_click();
    ar_shift(0);
    /* no tab title: WebGL BlockHeader is only the level and the coins */
    ui_set_fx(160, -20, 0);
    if (!strcmp(A.MenuTab, "map")) {
        if (ui_scroll_zone(0, 0, 2 * RES_HALF_W, 220, menu_clickable(), "HomeLevelScroll", &dx, &dy, &started)) {
            static double base;
            if (started) base = A.HomeLevelScrollProgress;
            A.HomeLevelScrollProgress = base + dx * RES_SCALE;   /* the old pixel speed, in 2-pixel units */
        }
        /* lbl_storyDescription (str.story.description); lbl_storyHeader "MAP"
         * left out as the arcade node's header is: the MAP tab names it */
        rl_text(tr_or("str.story.description", "STAGE BASED MODE"), 0, 86, SM_K, SM_PURPLE);
        su_update();
        ns_update();
        LevelList();
        if (A.HomeLevelScrollProgress < 0) A.HomeLevelScrollProgress = 0;
        if (A.HomeLevelScrollProgress > sm_max_scroll()) A.HomeLevelScrollProgress = sm_max_scroll();
    } else if (!strcmp(A.MenuTab, "arcade")) {
        draw_arcade_node();
    } else {
        draw_shop();
    }
    ar_shift(110 * ar_slide());
    if (strcmp(A.MenuTab, "shop")) draw_chest_button();
    ar_shift(-70 * ar_slide());
    draw_block_top();
    ar_shift(0);
}

/* ------------------------------------------------------------ Game */
/* GameController.ShakeGame(4, false) on the player's death (APK 0x985b58,
 * coroutine MoveNext 0xcb7974): the game transform turns towards +-4, -+3,
 * +-2, -+1 degrees (start sign random) at a * 10 degrees a second, each
 * step until within 0.1, then back to 0 at 10 degrees a second. */
static struct { int on, a, sign; double cur, prev; } shake;

static void shake_start(void)
{
    shake.on = 1; shake.a = 4; shake.sign = rand() & 1 ? -1 : 1; shake.cur = 0; shake.prev = A.TIMER;
}

static float shake_angle(void)
{
    double dt = A.TIMER - shake.prev, step;
    shake.prev = A.TIMER;
    if (!shake.on) return 0;
    if (dt > 0.1) dt = 0.1;
    if (shake.a > 0) {
        double target = shake.a * shake.sign;
        if (fabs(target - shake.cur) > 0.1) {
            step = dt * shake.a * 10;
            shake.cur = fabs(target - shake.cur) <= step ? target : shake.cur + (target > shake.cur ? step : -step);
        } else { shake.a -= 1; shake.sign = -shake.sign; }
    } else {
        step = dt * 10;
        if (fabs(shake.cur) <= 0.1 || fabs(shake.cur) <= step) { shake.cur = 0; shake.on = 0; }
        else shake.cur += shake.cur > 0 ? -step : step;
    }
    return (float)shake.cur;
}

static void draw_game(void)
{
    if (behind_black()) return;
    if (host.draw_story) {
        int32_t ex, ey;
        story_entry(&ex, &ey);
        arcade_view_set_story(1, A.TIMER, ex, ey, E.GameStatus >= 5);
        ui_flush();
        dr_scene_rotation(-(shake_angle() + arcade_view_shake(story_game())));   /* Unity z is anticlockwise */
        host.draw_story(E.MapZoom);
        ui_flush();
        dr_scene_rotation(0);
        arcade_view_set_story(0, 0, 0, 0, 0);
    }
    /* (the reference's in-level timers are removed on the maintainer's request)
     * PSP: the mask (bottom edge 56 px) covers a fifth of the landscape screen
     * (a sliver of the portrait one), where a stage's movers come and go
     * (stage 41), so on the stages it keeps its height but is half transparent:
     * what moves under the coin and star row stays in sight */
    hud_mask_top(56, 50);
    /* the same ScreenHud as the arcade: BlockCoins top left, BtnShield
     * bottom left ([] or /\ uses a shield on PSP) */
    hud_coins(E.Coins > 0 ? (unsigned)E.Coins : 0);
    hud_powerup_bars(story_game());
    hud_shield(story_game(), (unsigned)(story_shields() > 0 ? story_shields() : 0));
    hud_powerup_name(story_game());
    {   /* ScreenHud BlockTop: MaskTop, block_stars (0, -12): Star1..3 Star_small 10 x 10 at x -10, 0, 10,
         * GameHudController.UpdateStars: index < collected yellow, the others GameController.activeColor
         * (the walls' colour here); BtnPause (-5, -12) 14 x 14 pivot right */
        int i;
        for (i = 0; i < 3; ++i)
            rl_sprite("Star_small", (i - 1) * 20.0f, 136 - 24, 2, i < E.CollectedStars ? RL_YELLOW : arcade_view_wall_rgb());
        ui_click_zone((240 - 10 - 14) / RES_SCALE, (136 - 24) / RES_SCALE, 40 / RES_SCALE, 40 / RES_SCALE, "GamePause",
                      menu_clickable() && (E.GameStatus == 0 || E.GameStatus == 1) && A.TIMER > 2);
        rl_sprite("Pause_button", 240 - 10 - 14, 136 - 24, 2, RL_YELLOW);
    }
    /* a win or a death (GameStatus 5 / 6) draws nothing here: the original's
     * PlayerDeathEffect is arcade_view's FX_DEATH and the BlinkGame background
     * blink (blink_rgb; yellow on exit, green on death) the rest */
    if (E.GameStatus > 1 && E.GameStatus <= 4) hud_countdown((int)E.GameStatus - 1);
}

/* ------------------------------------------------------------ backdrops: entering */
/* Home's shop and map scrolled to the current mask and level */
static void home_scroll_sync(void)
{
    shop_tab = 0;
    shop_sel = -1;
    A.HomeShopScroll = A.HomeShopScrollProgress = (mask_worn() - 1) * 97.0;   /* clamped by draw_shop */
    A.HomeLevelScroll = A.HomeLevelScrollProgress = sm_scroll_for((int)fmin(A.UnlockedLevels, A.level_count) - 1 - (su_stage > 0));
}

/* A run (a stage or the arcade) starting: the Home popups have no frames
 * there to finish their hide in, so they go now (a reached level waits for
 * Home again, a chest prize is claimed). */
static void drop_home_popups(void)
{
    if (roulette_open && rl_panel == RL_REWARD) roulette_claim();
    roulette_open = 0; rl_leaving = 0; rl_close_after = 0; rl_pop_t0 = rl_pop_hide = -1;
    if (nl_open) { nl_pending = nl_level; nl_open = 0; }
    si_open = ms_open = rl_nocoins = 0;
}

static void enter_backdrop(const char *name)
{
    snprintf(A.Transition, sizeof A.Transition, "0");
    A.PopUp = 0;
    if (!strcmp(name, "StartGame")) {
        A.DisplayProgress = 0.5;
        intro_reset();
    } else if (!strcmp(name, "Home")) {
        home_scroll_sync();
        snprintf(A.MenuTab, sizeof A.MenuTab, "map");
        play_sound("PopUpShow");
        music(1);
        E.in_game_backdrop = 0;
    } else if (!strcmp(name, "Game")) {
        drop_home_popups();
        E.GameStatus = 0;
        E.previous_temp_collision = S("wall");
        E.in_game_backdrop = 1;
        music(2);
    } else if (!strcmp(name, "Welcome")) {
        music(1);
    }
}

/* ------------------------------------------------------------ save data
 * The reference exports its progress as text (GameProgress | Export); the PSP keeps
 * the same values in a small key=value file. */
static void save_progress(void)
{
    static char buf[8192];
    int n = 0, i;
    if (!host.save_write) return;
    n += snprintf(buf + n, sizeof buf - n, "coins=%g\nunlocked=%g\ncurrent=%g\nzoom=%g\n",
                  E.Coins, A.UnlockedLevels, A.CurrentLevel, E.MapZoom);
    n += mask_save(buf + n, sizeof buf - n);
    n += snprintf(buf + n, sizeof buf - n, "lang=%s\n", lang_code(lang_current()));
    n += snprintf(buf + n, sizeof buf - n, "music=%d\neffects=%d\nfps60=%d\nwelcome=%d\ntime=%g\n",
                  app_setting("music"), app_setting("effects"), app_setting("60 fps"), A.Welcome,
                  E.GameTimeSpent);
    n += snprintf(buf + n, sizeof buf - n, "cheststamp=%lld\nchestfree=%d\nwheelplays=%d\n", chest_stamp, chest_free,
                  A.wheel_plays);
    n += snprintf(buf + n, sizeof buf - n, "stats=");
    for (i = 1; i <= sl_len(&A.level_stats) && n < (int)sizeof buf - 4; ++i) {
        const char *s = sl_str(&A.level_stats, i);
        buf[n++] = s[0] ? s[0] : '0';
        buf[n++] = s[0] && s[1] ? s[1] : '0';
    }
    n += snprintf(buf + n, sizeof buf - n, "\n");
    host.save_write(buf, n);
}

static void defaults(void)
{
    int i;
    E.Coins = 0; A.UnlockedLevels = 1; A.CurrentLevel = 1; E.MapZoom = 2;
    mask_reset();
    A.Welcome = 1; E.GameTimeSpent = 0;
    sl_clear(&A.level_stats);
    for (i = 0; i < A.level_count; ++i) sl_append(&A.level_stats, S("00"));
    sl_clear(&A.settings);
    app_set_setting("music", 1);
    app_set_setting("effects", 1);
    /* PSP addition: the frame rate, 60 fps by default; "60 fps" off (Settings and
     * the pause) gives 30 fps, 2 vblanks a frame (main.c paces the frames) */
    app_set_setting("60 fps", 1);
}

int app_load_progress(void)
{
    static char buf[8192];
    char *line;
    int n;
    if (!host.save_read) return 0;
    n = host.save_read(buf, sizeof buf - 1);
    if (n <= 0) return 0;
    buf[n] = 0;
    defaults();          /* a field the save lacks gets its default, not the old value */
    for (line = strtok(buf, "\n"); line; line = strtok(0, "\n")) {
        char *v = strchr(line, '=');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(line, "coins")) E.Coins = atof(v);
        else if (!strcmp(line, "unlocked")) A.UnlockedLevels = atof(v);
        else if (!strcmp(line, "current")) A.CurrentLevel = atof(v);
        else if (mask_load(line, v)) {}
        else if (!strcmp(line, "zoom")) E.MapZoom = atof(v);
        else if (!strcmp(line, "music")) app_set_setting("music", atoi(v));
        else if (!strcmp(line, "effects")) app_set_setting("effects", atoi(v));
        else if (!strcmp(line, "fps60")) app_set_setting("60 fps", atoi(v));
        else if (!strcmp(line, "lang")) lang_set(lang_find(v));
        else if (!strcmp(line, "welcome")) A.Welcome = atoi(v);
        else if (!strcmp(line, "time")) E.GameTimeSpent = atof(v);
        else if (!strcmp(line, "chestwait"))       /* older saves: seconds of play left */
            chest_stamp = (long long)time(NULL) - (TM_CHEST_WAIT - (long long)atof(v));
        else if (!strcmp(line, "cheststamp")) chest_stamp = atoll(v);
        else if (!strcmp(line, "chestfree")) chest_free = atoi(v);
        else if (!strcmp(line, "wheelplays")) A.wheel_plays = atoi(v);
        else if (!strcmp(line, "stats")) {
            int i;
            for (i = 0; v[2 * i] && v[2 * i + 1] && i < sl_len(&A.level_stats); ++i) {
                char s[3] = {v[2 * i], v[2 * i + 1], 0};
                sl_replace(&A.level_stats, i + 1, S(s));
            }
        }
    }
    E.MapZoom = 2;                     /* fixed x2 (maintainer; no map size option any more): 24 px a cell */
    if (A.UnlockedLevels < 1) A.UnlockedLevels = 1;
    if (A.CurrentLevel < 1 || A.CurrentLevel > A.level_count) A.CurrentLevel = 1;
    return 1;
}

/* Reset wipes both saves: the reference progress (coins, levels, masks, stars)
 * and the arcade one in ARCADE.BIN (player level/xp, arcade best, missions,
 * shop, stage stars), plus the chest and wheel state kept here. */
static void reset_game(void)
{
    defaults();
    chest_free = 1; chest_stamp = 0; A.wheel_plays = 0;
    if (host.powerups) {
        tm_new_progress((tm_progress *)host.powerups());
        if (host.powerups_save) host.powerups_save();
    }
    su_stage = 0; su_t0 = -1; ns_stage = 0;
    nl_open = nl_pending = 0; lv_t0 = -1; lv_shown = 0xFFFFFFFFu; lv_after_arcade = 0;
    save_progress();
    app_switch_backdrop("StartGame");
}

/* ------------------------------------------------------------ init, frame, draw */
/* the PSP system language as a package language (lang_art.py LANGS), English
 * for one the package has no strings for (Dutch, Simplified Chinese) */
static int system_lang(void)
{
    static const char *const codes[] = {"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko", "zh-CHT", "zh-CHS"};
    int v = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH, i;
    if (sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &v) < 0) return 0;
    i = lang_find(v >= 0 && v < (int)(sizeof codes / sizeof *codes) ? codes[v] : "en");
    return i < 0 ? 0 : i;
}


void app_init(const AppHost *h, int level_count)
{
    memset(&A, 0, sizeof A);
    host = *h;
    A.level_count = level_count > 0 ? level_count : 1;
    engine_init_lists();
    sl_init(&A.popup, "UI | PopUp", 64);
    sl_init(&A.level_stats, "LevelStatistics", 600);
    sl_init(&A.settings, "TotM Settings", 8);
    defaults();
    if (!app_load_progress()) lang_set(system_lang());   /* the first run: the PSP's language */
    A.WallStyle = 1; A.WallColor = 165; A.WallBrightness = 0;
    A.GameSpeed = 1;
    E.FPS = 60;
    snprintf(A.Transition, sizeof A.Transition, "0");
    snprintf(A.MenuTab, sizeof A.MenuTab, "map");
    app_switch_backdrop("StartGame");
}

int app_take_arcade_request(void)
{
    int r;
    if (ar_fade >= 0 && host.music_gain)
        host.music_gain((int)(256 * fmax(0, 1 - (A.TIMER - ar_fade) / AR_FADE)));
    if (ar_hide >= 0) {
        if (!ar_snd && A.TIMER - ar_hide >= AR_GROW) { ar_snd = 1; play_apk_pitch("PopUp", 1.4); }
        /* then the screen change as a stage's (t_start_game): the glitch
         * mask to black, the run starts behind it and fades in */
        if (A.TIMER - ar_hide >= AR_GROW + AR_SHRINK) { ar_hide = -1; snprintf(A.Transition, sizeof A.Transition, "Arcade"); }
    }
    if (!strcmp(A.Transition, "Arcade") && dp_above(0.999)) {
        snprintf(A.Transition, sizeof A.Transition, "0");
        drop_home_popups();
        A.open_arcade = 1;
        ar_fade = -1;                      /* main.c starts GameMusic at full volume */
    }
    r = A.open_arcade;
    A.open_arcade = 0;
    return r;
}

/* back on Home from the run: it fades in from black like a screen change */
void app_back_from_arcade(void)
{
    pz_arcade = pz_open = pz_result = pz_count = 0;   /* a run left from its pause (boot test) */
    music(1); screen_open(); lv_after_arcade = 1; lv_new_t = -1;
}

/* the run's fade-in under the same glitch mask (Popup_and_Loading_Layer):
 * main.c skips app_frame while the run is on, so it steps here */
void app_arcade_fade(double dt)
{
    scr_clock += dt;
    ChangeDisplayProgress(dt);
    if (A.DisplayProgress > 0.0001) {
        float f = (float)(A.DisplayProgress * 2);
        glitch_mask(0.784f * (f > 1 ? 1 : f), f);
    }
    screen_window();
}

void app_frame(double dt, float mx, float my, int down, const int arrows[4], int click_now)
{
    int on_stage_game = !strcmp(A.backdrop, "Game");
    if (dt > 0.1) dt = 0.1;
    /* Stage timers */
    E.FPS = dt > 0 ? sv_round(1 / dt) : 60;
    if (E.FPS < 20) { if (A.GameSpeed > 0.3) A.GameSpeed -= 0.2; }
    if (E.FPS > 20) { if (A.GameSpeed < 0.975) A.GameSpeed += 0.05; }
    if ((E.GameStatus == 1 || E.GameStatus == 0) && !E.EditorMode)
        E.GameTIMER += dt * (on_stage_game ? A.GameSpeed : 1);
    A.TIMER += dt;
    scr_clock += dt;
    /* ColorEffects */
    A.color_wall = A.WallColor + 3 * sin(360 * A.TIMER * 3.14159265358979 / 180);
    A.color_elements = 50 * (sin((720 * A.TIMER + 180) * 3.14159265358979 / 180) + 1);
    A.color_ennemies = 50 * (sin(720 * A.TIMER * 3.14159265358979 / 180) + 1);
    /* the click loop, then the screens' scripts */
    if (!strcmp(A.backdrop, "StartGame")) { if (click_now) intro_click(); }
    ui_input(mx, my, down, fire);
    click_sound();
    E.key_up = arrows[0]; E.key_down = arrows[1]; E.key_left = arrows[2]; E.key_right = arrows[3];
    /* Home: the up/down arrow keys scroll the stage map by 100 */
    tasks_step();
    if (on_stage_game) {
        if (E.GameStatus == 0 && A.PopUp == 0 && (arrows[0] || arrows[1] || arrows[2] || arrows[3]))
            E.GameStatus = 1;
        static int prev[4];
        int k, dir = -1;
        tm_game *g = story_game();
        for (k = 0; k < 4; ++k) {
            if (arrows[k] && !prev[k]) dir = k == 0 ? 2 : k == 1 ? 3 : k == 2 ? 0 : 1;
            prev[k] = arrows[k];
        }
        if (E.GameStatus >= 0 && E.GameStatus <= 1 && A.PopUp == 0 && story_active()) {
            g->view_half = arcade_view_half(E.MapZoom);   /* the monkeys hang from the shown top */
            story_step(dt, dir);
            /* a shield used in the stage leaves the shop inventory */
            tm_progress *pr = host.powerups ? (tm_progress *)host.powerups() : 0;
            if (pr && pr->shields != story_shields()) {
                pr->shields = (uint8_t)story_shields();
                if (host.powerups_save) host.powerups_save();
            }
        }
        if ((int)g->p.coins != story_coins_seen) {
            E.Coins += (int)g->p.coins - story_coins_seen;
            story_coins_seen = (int)g->p.coins;
        }
        E.CollectedStars = g->stars;
        if (!story_end_sent && (g->ev_won || (g->ev_dead && !g->reviving))) {
            story_end_sent = 1;
            if (g->ev_won) story_save_results();
            app_broadcast(g->ev_won ? "GameWin" : "GameDie");
        }
    }
    if (roulette_open) roulette_step(dt);
    ChangeDisplayProgress(dt);
    /* Sounds sprite: wait until PopUp? = 1 and DisplayProgress > 0.5, PopUpShow;
     * wait until PopUp? = 0 and DisplayProgress < 0.65, PopUpHide */
    {
        static int popup_shown;
        if (!popup_shown && A.PopUp == 1 && A.DisplayProgress > 0.5) { popup_shown = 1; play_sound("PopUpShow"); }
        else if (popup_shown && A.PopUp == 0 && A.DisplayProgress < 0.65) { popup_shown = 0; play_sound("PopUpHide"); }
    }
}

void app_home_scroll(int dir)
{
    if (!strcmp(A.backdrop, "Home") && A.DisplayProgress < 0.5 && !strcmp(A.MenuTab, "map"))
        A.HomeLevelScrollProgress += dir * 54;               /* a column */
    if (!strcmp(A.backdrop, "Home") && A.DisplayProgress < 0.5 && !strcmp(A.MenuTab, "shop")) {
        if (shop_sel >= 0) shop_select(shop_sel + dir);
        else A.HomeShopScrollProgress += dir * 97;
    }
}

static int shop_shown(void)
{
    return !strcmp(A.backdrop, "Home") && !strcmp(A.MenuTab, "shop") && menu_clickable();
}

/* the D-pad in the shop. LEFT / RIGHT step from block to block (the list
 * scrolls to keep the selected one on screen); UP / DOWN from the tabs or
 * the dock enter the blocks at the one under the cursor, and from a block
 * leave to the ordinary focus. Returns whether the press was used. */
int app_shop_nav(int dx, int dy, float cur_x, float cur_y)
{
    float base, y = cur_y * RES_SCALE;
    if (!shop_shown()) { shop_sel = -1; return 0; }
    base = shop_base();
    if (shop_sel >= 0) {
        if (dx) { shop_select(shop_sel + dx); return 1; }
        shop_sel = -1;
        return 0;
    }
    if ((dx && y < base + 131 && y > base) || (dy < 0 && y >= base + 131) || (dy > 0 && y <= base)) {
        int i = (int)floor((cur_x * RES_SCALE + 240 + A.HomeShopScrollProgress - 6) / 97);
        int first = (int)ceil(A.HomeShopScrollProgress / 97), last = (int)floor((A.HomeShopScrollProgress + 480 - 103) / 97);
        if (i < first) i = first;
        if (i > last) i = last;
        shop_select(i);
        return 1;
    }
    return 0;
}

int app_focus_hint(float *x, float *y, float *w, float *h)
{
    if (shop_sel < 0 || !shop_fvalid || !shop_shown()) return 0;
    *x = shop_fx; *y = shop_fy; *w = shop_fw; *h = shop_fh;
    return 1;
}

void app_focus_release(void) { shop_sel = -1; }

/* ------------------------------------------------------------ PSP controls
 * Port additions (the original is touch only): L / R walk the Home tabs in
 * their on-screen order, TRIANGLE opens the chest where its button shows. */
void app_home_tab(int dir)
{
    static const char *const tab[3] = {"shop", "map", "arcade"};
    static const char *const go[3] = {"GoShopTab", "GoMapTab", "GoArcadeTab"};
    int i, n;
    if (strcmp(A.backdrop, "Home") || !menu_clickable()) return;
    for (i = 0; i < 3 && strcmp(A.MenuTab, tab[i]); ++i) {}
    n = (i < 3 ? i : 1) + dir;
    if (n < 0 || n > 2) return;
    play_sound("UIClick");
    app_broadcast(go[n]);
}

void app_home_chest(void)
{
    if (strcmp(A.backdrop, "Home") || !menu_clickable() || !strcmp(A.MenuTab, "shop")) return;
    play_sound("UIClick");
    app_broadcast("RouletteOpen");
}

/* Button hints: an HB_SZ x HB_SZ black badge with the button's 7 x 7 mark
 * (PSP pixels, l / t its top-left), its label in yellow on black to the right. */
enum { HB_CROSS, HB_CIRCLE, HB_TRIANGLE, HB_L, HB_R };
#define HB_SZ 11                        /* badge side: the 7 x 7 mark and 2 px of black around it */
#define HB_PAD ((HB_SZ - 7) / 2)
#define HB_LPAD 3                       /* black left and right of a label */
static void hint_badge(int b, float l, float t)
{
    static const char *const mark[3][7] = {
        {"X.....X", ".X...X.", "..X.X..", "...X...", "..X.X..", ".X...X.", "X.....X"},
        {"..XXX..", ".X...X.", "X.....X", "X.....X", "X.....X", ".X...X.", "..XXX.."},
        {"...X...", "...X...", "..X.X..", "..X.X..", ".X...X.", ".X...X.", "XXXXXXX"},
    };
    int x, y;
    dr_rect(l, t, HB_SZ, HB_SZ, rl_rgb(0));
    if (b > HB_TRIANGLE) {
        rl_text(b == HB_L ? "L" : "R", l + HB_SZ / 2.0f - 240, 136 - (t + HB_SZ / 2.0f), 1, RL_YELLOW);
        return;
    }
    for (y = 0; y < 7; ++y)
        for (x = 0; x < 7; ++x)
            if (mark[b][y][x] == 'X') dr_rect(l + HB_PAD + x, t + HB_PAD + y, 1, 1, rl_rgb(RL_YELLOW));
}

/* the hint row at the bottom right: pairs of a badge and its label */
static void hint_row(int n, const int *b, const char *const *label)
{
    float x = 476, t = 272 - 4 - HB_SZ;
    int i;
    for (i = n - 1; i >= 0; --i) {
        int w = rl_text_w(label[i], 1);
        x -= w + HB_LPAD;
        dr_rect(x - HB_LPAD, t, w + 2 * HB_LPAD, HB_SZ, rl_rgb(0));
        rl_text(label[i], x - 240 + w / 2.0f, 136 - (t + HB_SZ / 2.0f), 1, RL_YELLOW);
        x -= HB_LPAD + HB_SZ;           /* the badge joins the label's black */
        hint_badge(b[i], x, t);
        x -= 8;
    }
}

void app_draw_hints(void)
{
    if (!strcmp(A.backdrop, "StartGame") || (A.DisplayProgress > 0.5 && !rv_arcade)) return;
    popup_view(1, 0);
    if (rv_open) {
        static const int b[2] = {HB_CROSS, HB_CIRCLE};
        const char *l[2] = {tr_or("port.hint.select", "SELECT"),
                            rl_nocoins ? tr_or("port.hint.back", "BACK") : tr_or("port.hint.giveUp", "GIVE UP")};
        if (rv_type == 0 && rv_end == RV_WAIT) hint_row(2, b, l);
    } else if (roulette_open || rl_nocoins || A_popup()) {
        static const int b[2] = {HB_CROSS, HB_CIRCLE};
        const char *l[2] = {tr_or("port.hint.select", "SELECT"), tr_or("port.hint.back", "BACK")};
        hint_row(2, b, l);
    } else if (!strcmp(A.backdrop, "Home") && menu_clickable()) {
        /* L / R on the outer tabs' top corners, TRIANGLE on the chest button */
        float top = floorf(res_sy(-120)) + 3, l, t, w;
        if (strcmp(A.MenuTab, "shop")) hint_badge(HB_L, floorf(res_sx(-1.5f * TAB_W)) + 3, top);
        if (strcmp(A.MenuTab, "arcade")) hint_badge(HB_R, floorf(res_sx(1.5f * TAB_W)) - 3 - HB_SZ, top);
        if (strcmp(A.MenuTab, "shop")) {
            chest_button_rect(&l, &t, &w);
            hint_badge(HB_TRIANGLE, l + w - HB_SZ - 8, t + floorf((CHEST_H - HB_SZ) / 2.0f));
        }
    }
}

void app_draw(void)
{
    static double last;
    double dt = A.TIMER - last;
    last = A.TIMER;
    ui_invalidate_texture();          /* the GE state may have been changed by gfx.c */
    ui_frame_begin();
    if (!strcmp(A.backdrop, "StartGame")) draw_intro(dt);
    else if (!strcmp(A.backdrop, "Welcome")) draw_welcome();
    else if (!strcmp(A.backdrop, "Home")) draw_home();
    else if (!strcmp(A.backdrop, "Game")) draw_game();
    if (roulette_open) { draw_roulette(); popup_view(1, 0); }
    else if (strcmp(A.backdrop, "StartGame")) Popup_and_Loading_Layer();
    if (si_open) draw_stage_info();
    if (ms_open) draw_missions();
    if (nl_open) draw_new_level();
    if (sr_open) draw_results();
    if (pz_open) draw_pause();
    if (rv_open) draw_revive();
    app_draw_hints();
    popup_view(1, 0);
    screen_window();
    ui_flush();
}

void app_set_level_style(double ws, double wc, double wb, double lava)
{
    A.WallStyle = ws; A.WallColor = wc; A.WallBrightness = wb; A.lava = lava;
}

const char *A_backdrop(void) { return A.backdrop; }
int app_new_level_pending(void) { return nl_pending; }
int A_popup(void) { return A.PopUp || si_open || rv_open || pz_open || sr_open || ms_open || nl_open; }
void app_action(const char *name) { app_broadcast(name); }

void engine_broadcast(const char *name) { app_broadcast(name); }


double app_coins(void) { return E.Coins; }
double app_map_size(void) { return E.MapZoom; }
void app_set_coins(double c) { E.Coins = c; save_progress(); }
