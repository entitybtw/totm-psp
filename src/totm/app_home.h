/* The TotM home screen (app_home.c) and what it uses from app.c. */
#ifndef TOTM_APP_HOME_H
#define TOTM_APP_HOME_H
#include "arcade/game.h"

void shop_show(int tab, double scroll);
void shop_buy(int which);             /* -1 a shield, 0.. an upgrade */
void draw_shop(void);

/* app.c */
extern int rl_nocoins;                /* PopupNoCoins shown */
int menu_clickable(void);
unsigned player_level(void);
tm_progress *app_powerups(void);
void app_powerups_save(void);
void mask_icon(int i, int frame, float x, float y, int dim);
void draw_nocoins(void);
void save_progress(void);
#endif
