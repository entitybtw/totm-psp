/* TotM list popups and the popup view (app_popup.c). */
#ifndef TOTM_APP_POPUP_H
#define TOTM_APP_POPUP_H

void PopUp_Load(const char *id);                     /* A.popup <- the popup's rows */
void PopUp_Dimensions(double X, double Y, double dp); /* the box, its title, close button and rows */

/* the popup box's zoom and centre (canvas units, y up); popup_view(1, 0) is the plain screen */
extern float popup_k, popup_cy;
void popup_view(float k, float cy);

/* DOTween's default ease (OutQuad) from a to b over [t0, t0 + d] */
float tw(double t, double t0, double d, float a, float b);
/* PopupController's show/hide timeline (app_popup.c): t since the show,
 * h since the hide (-1 while shown) */
typedef struct { float black, stripes, w, h, dx[5]; int bg, live; } popup_anim;
int popup_anim_at(double t, double h, float bw, float bh, int cells, popup_anim *o);
void popup_bg(float w, float h, float cy);   /* img_background centred at y cy */
#endif
