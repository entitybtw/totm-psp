/* Tomb of the Mask: Color -- sounds (see audio.h).
 * The TotM rules' moments (tm_sound_hook) -> the package's clips. Player clips
 * are PlayerController's fields (landAudio Landing, deathAudio Death,
 * portalAudio Portal, tramplinAudio Tramplin, coinAudio Coin, reviveAudio
 * Revive, exitAudio Roulette_win), the traps GameController's
 * (shotCannonAudio, shotFishesAudio, shotFishesOutAudio); the rest go by the
 * clip names. Screens: GameStateController soundScreenFade Fade_zoom /
 * soundBtnDown Button, LevelCompletedBlockController popupSound PopUp,
 * PopupReviveController popupAudio PopUp / saveAudio Rescue_yes / exitAudio
 * Rescue_no (the caller's color_play). */
#include "color/audio.h"
#include "arcade/hooks.h"
#include "common/mask.h"
#include "platform/sfx.h"

void color_play(const char *name) { sfx_play(name, 1, 1); }

/* PlayerController's coin pitch run, as the TotM port's pickup_pitch
 * (src/totm/app_audio.c): each coin adds 0.02 to the pitch before playing and
 * restarts a 0.1 s timer; when it runs out the pitch goes back to 1, so a
 * quick chain of coins rises into one long sound */
static double coin_pitch(const tm_game *g)
{
    static float pitch = 1;
    static uint32_t last;
    if (g->tick < last || g->tick - last >= 6) pitch = 1;   /* 0.1 s = 6 steps; a new run */
    pitch += 0.02f;
    last = g->tick;
    return pitch;
}

void color_sound_hook(const tm_game *g, int snd, int32_t x, int32_t y)
{
    static const char *const names[TS_PW_NONE + 1] = {
        [TS_STOP] = "Landing", [TS_COIN] = "Coin", [TS_TELEPORT] = "Portal", [TS_TRAMP] = "Tramplin",
        [TS_DIE] = "Death", [TS_DOOR] = "Portal", [TS_BAT] = "Bat", [TS_ARROW] = "Cannon",
        [TS_TRAP_ON] = "Spikesinwalls_attack", [TS_TRAP_OFF] = "Spikesinwalls_off", [TS_MONKEY_SHOW] = "Monkey_in",
        [TS_MONKEY_HIDE] = "Monkey_out", [TS_MONKEY_BALL] = "Monkey_stone_drop", [TS_FISH_ATTACK] = "Hedgehogfish_attack",
        [TS_FISH_OFF] = "Hedgehogfish_off", [TS_SNAKE_APPEAR] = "Snake_prestart", [TS_SNAKE_RUN] = "Snake_start",
        [TS_TIMER_ON] = "Locked_cube_open", [TS_TIMER_OFF] = "Locked_cube",
    };
    (void)x; (void)y;
    if (snd == TS_MOVE) { color_play(mask_clip(mask_worn())); return; }
    /* GameController.UpdateTimers shoots every stage's fishes; Hedgehogfish_attack / _off play at
     * the volume the ones near the player set (fish_vol: 1 - d^2 / 2.25 within 1.5 units), so a
     * stage without fishes, or with them far off, stays silent (as the TotM port's app_tm_sound) */
    if (snd == TS_FISH_ATTACK || snd == TS_FISH_OFF) { sfx_play(names[snd], 1, g->fish_vol / 255.0); return; }
    if (snd == TS_COIN) { sfx_play(names[snd], coin_pitch(g), 1); return; }
    if (snd > 0 && snd <= TS_PW_NONE) color_play(names[snd]);
}
