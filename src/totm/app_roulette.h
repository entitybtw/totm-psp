/* The TotM chest popup (app_roulette.c). */
#ifndef TOTM_APP_ROULETTE_H
#define TOTM_APP_ROULETTE_H

extern int roulette_open;             /* PopupRoulette shown */
extern int rl_nocoins;                /* PopupNoCoins shown */
int chest_is_free(void);
void draw_nocoins(void);
/* mask i's idle frame as a shop / prize icon centred on canvas (x, y) */
void mask_icon(int i, int frame, float x, float y, int dim);

void roulette_open_popup(void);
void roulette_close(void);
void roulette_spin(void);
void roulette_claim(void);
void roulette_step(double dt);
void roulette_drop(void);             /* a run starting: a shown prize is claimed */
void draw_roulette(void);
#endif
