/* The TotM backdrops: entering a screen (StartGame, Welcome, Home, Game)
 * and the hide from Home into the arcade run and back. */
#include "app_backdrop.h"
#include "app.h"
#include "app_audio.h"
#include "app_home.h"
#include "app_intro.h"
#include "app_map.h"
#include "app_roulette.h"
#include "app_screen.h"
#include "app_stage.h"
#include "engine.h"
#include "host.h"
#include "common/mask.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* GameOverController.BtnPlayArcadePressed -> HideContent(2, StartArcade):
 * HideContentCoroutine (WebGL func 55101) scales the ArcadeNode to 1.1 in
 * 0.05 s (ease out), then PlayPopupSound(1.4) and down to 0 in 0.15 s (ease
 * in), then the run starts. ar_hide: A.TIMER at the press, or -1. */
double ar_hide = -1;
static int ar_snd;
/* HideContent's music fade (0.3 s from the press): A.TIMER of it, or -1 */
static double ar_fade = -1;
#define AR_FADE 0.3
/* the arcade run to open (NumPlay arcade), handed to main.c once */
static int open_arcade;

void ar_start(void)
{
    if (ar_hide < 0) { ar_hide = ar_fade = A.TIMER; ar_snd = 0; }
}

/* PSP: BlockTop / BlockBottom slide out with the node (WebGL MoveTo off
 * screen; here one ease-in over the whole hide) and stay out while the
 * screen change to the run plays. 0 in place .. 1 off screen. */
float ar_slide(void)
{
    double u;
    if (ar_hide < 0) return !strcmp(A.Transition, "Arcade") ? 1.0f : 0.0f;
    u = fmin(1, (A.TIMER - ar_hide) / (AR_GROW + AR_SHRINK));
    return (float)(u * u);
}

/* ------------------------------------------------------------ backdrops: entering */
/* Home's shop and map scrolled to the current mask and level */
void home_scroll_sync(void)
{
    shop_show(0, (mask_worn() - 1) * 97.0);   /* clamped by draw_shop */
    A.HomeLevelScroll = A.HomeLevelScrollProgress = sm_scroll_for((int)fmin(A.UnlockedLevels, A.level_count) - 1 - (su_pending() > 0));
}

/* A run (a stage or the arcade) starting: the Home popups have no frames
 * there to finish their hide in, so they go now (a reached level waits for
 * Home again, a chest prize is claimed). */
static void drop_home_popups(void)
{
    roulette_drop();
    home_popups_drop();
    si_open = rl_nocoins = 0;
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
        E.previous_temp_collision = sv_s("wall");
        E.in_game_backdrop = 1;
        music(2);
    } else if (!strcmp(name, "Welcome")) {
        music(1);
    }
}

void app_switch_backdrop(const char *name)
{
    snprintf(A.backdrop, sizeof A.backdrop, "%s", name);
    enter_backdrop(name);
}

/* ------------------------------------------------------------ the arcade run */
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
        open_arcade = 1;
        ar_fade = -1;                      /* main.c starts GameMusic at full volume */
    }
    r = open_arcade;
    open_arcade = 0;
    return r;
}

/* back on Home from the run: it fades in from black like a screen change */
void app_back_from_arcade(void)
{
    pause_arcade_reset();   /* a run left from its pause (boot test) */
    music(1); screen_open(); home_after_arcade();
}

/* the run's fade-in under the same glitch mask (Popup_and_Loading_Layer):
 * main.c skips app_frame while the run is on, so it steps here */
void app_arcade_fade(double dt)
{
    screen_tick(dt);
    ChangeDisplayProgress(dt);
    if (A.DisplayProgress > 0.0001) {
        float f = (float)(A.DisplayProgress * 2);
        glitch_mask(0.784f * (f > 1 ? 1 : f), f);
    }
    screen_window();
}
