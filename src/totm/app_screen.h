/* The TotM screen layer (app_screen.c). */
#ifndef TOTM_APP_SCREEN_H
#define TOTM_APP_SCREEN_H

/* a screen change opening / closing like a popup (screen_window draws it) */
void screen_open(void);
void screen_close(void);
int screen_closed(void);
void screen_tick(double dt);          /* the clock of screen_open/close */
void screen_window(void);
/* DisplayProgress: the popup / screen-change fade, per 1/60 s */
void ChangeDisplayProgress(double dt);
void Popup_and_Loading_Layer(void);
int dp_below(double v);
int dp_above(double v);
int behind_black(void);               /* a screen change is opaque now */
void ar_shift(float dy);              /* moves what follows by dy pixels down until ar_shift(0) */

/* the StarsEffect emitter's rect (centre, size), rate and prefab count (Star_1,
 * Star_2, then Star_3 for the rest); get_newStarPosition picks
 * 2 * Random.Range(-round(w / 4), round(w / 4) + 1) (likewise y) */
typedef struct { float cx, cy, w, h, rate; int prefabs; } SeRect;
void stars_effect(const SeRect *r, float alpha);   /* r 0: stop */
int stars_step(const SeRect *r);                   /* runs the emitter, the star count */
const char *stars_star(int i, float *x, float *y); /* star i's sprite and place */
#endif
