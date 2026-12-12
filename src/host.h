/* The reference front end as seen by the PSP main loop. */
#ifndef TOTM_HOST_H
#define TOTM_HOST_H
#include "arcade/game.h"

typedef struct {
    void (*music)(int track);               /* 0 off, 1 menu, 2 game, 3 intro */
    int (*load_level)(int index);           /* Android stage -> engine lists */
    void (*load_save)(void);                /* re-read the saved progress */
    void (*arcade_icon)(float x, float y, float size);
    int (*save_write)(const char *text, int len);
    int (*save_read)(char *buf, int cap);   /* bytes read, or <= 0 */
    /* the last run's score (0 before one), the best, and whether that run set it */
    void (*arcade_scores)(unsigned *score, unsigned *best, int *record);
    void (*draw_story)(double map_size);   /* the story stage, reference art */
    void (*wheel_art)(float x, float y, float size, float angle);   /* Android wheel */
    void (*chest_icon)(float x, float y, float size, int pressed);  /* Android chest */
    void (*add_shield)(void);             /* a roulette shield for the arcade */
    void *(*powerups)(void);                /* the arcade's shields and upgrades (the shop) */
    void (*powerups_save)(void);
    void (*music_gain)(int gain);           /* 0..256, reset by music() */
} AppHost;

void app_init(const AppHost *host, int level_count);
/* mouse in stage units; arrows: up, down, left, right held */
void app_frame(double dt, float mouse_x, float mouse_y, int mouse_down, const int arrows[4],
               int click_now);
void app_draw(void);
int app_reveal_active(void);   /* the title's AnimatedMask fading out (tests) */
int app_title_ready(void);     /* 0 while the title has not shown TAP TO PLAY (tests) */
int app_take_arcade_request(void);
void app_back_from_arcade(void);
void app_screen_close(void);    /* the screen closing like a popup (then app_screen_closed) */
int app_screen_closed(void);
void app_arcade_fade(double dt);       /* the run's fade-in from the screen change */
int app_load_progress(void);
const char *A_backdrop(void);
int A_popup(void);
/* a PopupNewLevel waiting for an idle Home (its count ended elsewhere) */
int app_new_level_pending(void);
void app_action(const char *name);   /* a broadcast, as a click would send */
void app_home_scroll(int dir);
/* the shop's D-pad block selection: a press (returns 1 if used), the selected
 * button to put the focus on (reference units), the analog stick taking over */
int app_shop_nav(int dx, int dy, float cur_x, float cur_y);
int app_focus_hint(float *x, float *y, float *w, float *h);
void app_focus_release(void);
void app_home_tab(int dir);        /* L / R: the previous / next Home tab */
void app_home_chest(void);         /* TRIANGLE: the chest (roulette) */
void app_draw_hints(void);         /* the PSP button hints */
double app_map_size(void);        /* Settings: map size x1..x3 (stages and arcade) */
double app_coins(void);           /* one wallet for story, arcade and roulette */
void app_set_coins(double c);
/* PopupSaveGame over the arcade run: open it, then each frame feed the
 * pointer (stage units, X held) and O presses (returns 1 revived, 2 declined
 * once the popup has hidden), draw */
void app_arcade_revive_open(int revives_left, double coins, int (*revive)(void));
int app_arcade_revive_frame(double dt, float mx, float my, int down, int o);
/* PopupPause over the arcade run, the story's draw_pause: open it, then each
 * frame feed the pointer and O/START (close = resume); returns 1 once the
 * 3-2-1 has run out, 2 restart, 3 exit; draw over the run */
void app_arcade_pause_open(void);
int app_arcade_pause_frame(double dt, float mx, float my, int down, int close);
int app_arcade_pause_counting(void);   /* the 3-2-1 is running (no pointer) */
void app_arcade_pause_draw(void);
void app_arcade_hud(const tm_game *g);    /* the run's HUD (WebGL ScreenHud) */
/* the WebGL AnimatedMask under every popup: black layer 'dim' and the
 * flipping stripes 'stripes', both 0..1 (the arcade overlays use it too) */
void glitch_mask(float dim, float stripes);
void app_arcade_revive_draw(void);   /* the Home map's arrow-key scroll */
/* the level loader reports the stage's style through this */
void app_set_level_style(double wall_style, double wall_color, double wall_brightness, double lava);
#endif
