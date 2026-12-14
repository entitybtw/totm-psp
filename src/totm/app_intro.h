/* The TotM title screen (app_intro.c). */
#ifndef TOTM_APP_INTRO_H
#define TOTM_APP_INTRO_H
#include <stdint.h>

void intro_reset(void);               /* entering StartGame */
void draw_intro(double dt);
void intro_click(void);
void ti_sprite(const char *name, float x, float y, uint32_t rgba);   /* an Image at 1:1, pivot (x, y) */
#endif
