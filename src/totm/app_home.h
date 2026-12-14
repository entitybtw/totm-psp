/* The TotM home screen (app_home.c) and what it uses from app.c. */
#ifndef TOTM_APP_HOME_H
#define TOTM_APP_HOME_H
#include "arcade/game.h"
#include "host.h"

void shop_show(int tab, double scroll);
void shop_buy(int which);             /* -1 a shield, 0.. an upgrade */
void draw_shop(void);

/* the rest of Home */
extern int ms_open, nl_open;          /* PopupMissions, PopupNewLevel shown */
#define CHEST_H 24                    /* the chest button's height, pixels */
void chest_button_rect(float *l, float *t, float *w);
void draw_home(void);
void draw_missions(void);
void draw_new_level(void);
int home_idle(void);                  /* Home shown, nothing else on it */
void missions_open(void);
void missions_close(void);
void mission_claim(int slot);
void new_level_close(void);
void home_popups_drop(void);          /* a run starting */
void home_reset(void);                /* ResetGame */
void home_after_arcade(void);         /* back on Home from the arcade */

/* app.c */
extern AppHost host;
#define TAB_W 210.0f                  /* the Home tabs, widened for 16:9 (reference: 160) */
#define SM_K 2.0f                     /* story map: pixels per canvas unit */
#define SM_PURPLE 0xd600ffu           /* the prefab's (0.839, 0, 1) */
void ti_sprite(const char *name, float x, float y, uint32_t rgba);   /* an Image at 1:1, pivot (x, y) */
extern double ar_hide;                /* the arcade node's hide (A.TIMER at the press, or -1) */
#define AR_GROW 0.05
#define AR_SHRINK 0.15
float ar_slide(void);
void ar_shift(float dy);
extern int roulette_open;
int chest_is_free(void);
int su_active(void);
void su_update(void);
void ns_update(void);
void LevelList(void);
float sm_max_scroll(void);
int behind_black(void);
/* the StarsEffect emitter's rect (centre, size), rate and prefab count (Star_1,
 * Star_2, then Star_3 for the rest); get_newStarPosition picks
 * 2 * Random.Range(-round(w / 4), round(w / 4) + 1) (likewise y) */
typedef struct { float cx, cy, w, h, rate; int prefabs; } SeRect;
void stars_effect(const SeRect *r, float alpha);
extern int rl_nocoins;                /* PopupNoCoins shown */
int menu_clickable(void);
unsigned player_level(void);
tm_progress *app_powerups(void);
void app_powerups_save(void);
void mask_icon(int i, int frame, float x, float y, int dim);
void draw_nocoins(void);
void save_progress(void);
#endif
