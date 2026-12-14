/* The TotM in-game HUD (app_hud.c); the arcade's app_arcade_hud is in host.h. */
#ifndef TOTM_APP_HUD_H
#define TOTM_APP_HUD_H
#include "arcade/game.h"

void hud_countdown(int n);            /* the resume countdown 3, 2, 1 */
void hud_coins(unsigned coins);
void hud_shield(const tm_game *g, unsigned shields);
void hud_mask_top(float bottom, float transparency);
void hud_powerup_name(const tm_game *g);
void hud_powerup_bars(const tm_game *g);
#endif
