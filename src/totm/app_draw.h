/* The TotM UI drawing helpers (app_draw.c). */
#ifndef TOTM_APP_DRAW_H
#define TOTM_APP_DRAW_H
#include <stdint.h>
#include "common/res.h"

#define RL_YELLOW 0xfff600u                          /* the prefab's (1, 0.965, 0) */

uint32_t rl_rgb(uint32_t rgb);
float RX(float x);
float RY(float y);
const ResSprite *rl_art(const char *name);
void rl_sprite(const char *name, float x, float y, float k, uint32_t rgb);
void rl_sliced(const char *name, float l, float t, float w, float h, int bl, int bt, int br, int bb, uint32_t rgb);
void rl_sliced_xy(const char *name, float l, float t, float w, float h, int bl, int bt, int br,
                  int bb, float kx, float ky, uint32_t tint);
void rl_sliced_k(const char *name, float l, float t, float w, float h, int bl, int bt, int br,
                 int bb, float k, uint32_t rgb);
void rl_vline(float x, float y, float h, uint32_t rgb);
int rl_text_w(const char *t, float k);
void rl_text(const char *t, float x, float y, float k, uint32_t rgb);
void rl_text_xy(const char *t, float px, float y, float kx, float ky, uint32_t tint);
void rl_text_c(const char *t, float x, float y, float k, uint32_t tint);
void rl_text_fit(const char *t, float x, float y, int maxw, uint32_t rgb);
int rl_wrap(const char *t, int maxw, char (*out)[96], int max, int *wide);
void rl_text_ink(const char *t, float x, float y, float k, uint32_t rgb);
void rl_text2(const char *t, float x, float y, uint32_t rgb);
/* wrapped and fitted lines centred on x and vertically on y; maxw in pixels */
void rl_text_box(const char *t, float x, float y, int maxw, uint32_t rgb);
void rl_header(const char *label, float ox, float y);
void rl_button_k(float x, float y, float w, float h, uint32_t rgb, const char *label, float k,
                 const char *action, int clickable);
void rl_button(float x, float y, float w, float h, uint32_t rgb, const char *label, const char *action,
               int clickable);
void rl_line(float x, float y, float w);
void rl_text_left(const char *t, float x, float y, float step, uint32_t rgb);
void rl_icon_button(float x, float y, float w, float h, const char *icon, uint32_t tint,
                    const char *action, int clickable);

#endif
