/* A batched 2D renderer for the reference build: the reference's 4-bit pages with
 * their palette, linear filtering, GU_SPRITES quads, and pen rectangles drawn
 * from each page's white block so they stay in the same batch. */
#ifndef TOTM_DRAW_H
#define TOTM_DRAW_H
#include <stdint.h>

void dr_page(int page);                                   /* bind a page (flushes if it changes) */
void dr_sprite(int u, int v, int w, int h, float x, float y, float dw, float dh, uint32_t c);
void dr_sprite_rot(int u, int v, int w, int h, float x, float y, float dw, float dh,
                   float cx, float cy, float angle, uint32_t c);
void dr_rect(float x, float y, float w, float h, uint32_t c);
void dr_quad(const float xs[4], const float ys[4], uint32_t c);   /* TL TR BL BR */
void dr_flush(void);
void dr_image(const char *name, float x, float y, uint32_t c);   /* a full-colour res_images picture */
void dr_silhouette(int on);      /* art drawn in the vertex colour (black kept) until off */
void dr_linear(int on);           /* bilinear filtering on/off (default off) */
void dr_scene_rotation(float deg);   /* turn everything drawn next round the screen centre (0 = off) */
void dr_scene_zoom(float k, float cx, float cy);  /* (cx, cy) to the screen centre, scaled k (1, 240, 136 = off) */
void dr_clip(int l, int t, int r, int b);   /* draw only inside [l, r) x [t, b) (0, 0, 480, 272 = off) */
void dr_invalidate(void);        /* someone else drew with the GE state */
#endif
