/* The reference's immediate-mode GUI ("Game UI" sprite procedures),
 * rewritten in C. Everything is drawn every frame in stage units, as the
 * project does with pen and stamps; clickables report their Action string
 * through the same CurrentClick protocol as the Stage's click loop. */
#ifndef TOTM_UI_H
#define TOTM_UI_H
#include <stdint.h>
#include "res.h"

/* ---- sprite-like drawing state (Game UI sprite) */
void ui_set_fx(float color, float brightness, float ghost);    /* Set Color / Set Graphics Effects */
void ui_set_fx_code(const char *code);                         /* "CCCBBBGGG" colour strings */
ResFx ui_fx(void);
void ui_set_size(float percent);                                /* looks_setsizeto */
void ui_pen_color(uint32_t rgb);                                /* pen_setPenColorToColor */
void ui_pen_transparency(float t);
void ui_pen_size(float s);

/* ---- pen and stamp primitives */
void ui_line(float x1, float y1, float x2, float y2);
void ui_dot(float x, float y, int pixel, float size);
void ui_square(float x, float y, float size);   /* filled square, 2 units at size 100, current fx colour */
/* pixel-exact: px_per_texel screen pixels a texel, snapped to whole pixels */
void ui_stamp_px(const char *sprite, float x, float y, float px_per_texel);
void ui_stamp_of(const char *sprite, float x, float y, float size, ResFx fx,
                 float direction);
void ui_rect(float x, float y, float w, float h, int fill, uint32_t fill_rgb, int outline,
             uint32_t outline_rgb, int pixel_corner, const char *pixel_code);
void ui_set_tint(uint32_t abgr);   /* the stamps' vertex colour instead of the fx tint (0 = off; ui_set_fx ends it) */
void ui_flush(void);
void ui_invalidate_texture(void);
/* the Game UI sprite's current sprite and direction (pen_stamp draws it) */
int ui_sprite_index(int res_index);   /* a sprite by res_sprite index (< 0: unchanged, 0 returned) */
/* sprite res_index centred on its rotation centre at (x, y), size %, turned to direction, in the current effect */
void ui_stamp_index(int res_index, float x, float y, float size, float direction);
void ui_direction(float degrees);
void ui_stamp_cur(float x, float y);
float ui_size(void);

/* ---- text (Print, _get width, Print WW) */
float ui_text_width(const char *text, float size);             /* _get width -> $_width */
void ui_print(const char *xleft, const char *xright, float size, char align, const char *text,
              const char *xstart, float ystart);
/* Print WW: bounds as reference strings ("" = default), returns the line count */
int ui_print_ww(const char *ystart, const char *xmin, const char *xmax, const char *ymax,
                const char *ymin, char xalign, char yalign, float size, const char *text);
extern float ui_last_width;     /* $_width after _get width / get line width */

/* ---- buttons (they set CurrentClick and draw pressed or not) */
void ui_draw_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                    uint32_t outline_rgb, int clicked);
void ui_button_content(float x, float y, const char *type, const char *text, const char *picture,
                       int big);
void ui_action_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                      uint32_t outline_rgb, const char *type, const char *content, int clickable,
                      const char *action, int big);
/* content names the setting and the picture; a text button shows "label | ON" */
void ui_toggle_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                      uint32_t outline_rgb, const char *type, const char *content, const char *label,
                      int status, int clickable, const char *action);
void ui_tab_button(float x, float y, float w, float h, int fill, uint32_t fill_rgb,
                   uint32_t outline_rgb, const char *type, const char *content, int status,
                   int clickable, const char *action, int reversed, int editor_button);
void ui_icon_button(float x, float y, float w, float h, const char *icon_code, int clickable,
                    const char *action, const char *icon, float press_dy);
void ui_text_button(float x, float y, float w, float h, const char *text, const char *action,
                    int clickable, const char *code);
void ui_text_tab_button(float x, float y, float w, float h, const char *text, const char *action,
                        int status, int clickable, const char *code);
void ui_zone_zoom(float k, float cx, float cy);   /* zones about (cx, cy) scaled k, moved to 0 (1, 0, 0 = off) */
void ui_click_zone(float x, float y, float w, float h, const char *action, int clickable);
/* Scroll Zone: returns 1 while this zone drags; *dx, *dy: mouse moved since press */
int ui_scroll_zone(float x, float y, float w, float h, int clickable, const char *id,
                   float *dx, float *dy, int *started);
/* UI | Slider: value in [min, max], returns 1 when changed */
int ui_slider(float y, float xs, float xe, float min, float max, float *value, int clickable,
              const char *action);

/* ---- input: the Stage's click loop, with a PSP virtual mouse */
typedef void (*UiActionFn)(const char *action);
void ui_input(float mouse_x, float mouse_y, int mouse_down, UiActionFn fire);
int ui_mouse_down(void);
float ui_mouse_x(void);
float ui_mouse_y(void);
const char *ui_current_click(void);
void ui_set_current_click(const char *s);
/* Clickables registered while drawing this frame (for D-pad focus). */
typedef struct { float x, y, w, h; char action[40]; } UiClickable;
int ui_clickables(const UiClickable **list);
void ui_frame_begin(void);
#endif
