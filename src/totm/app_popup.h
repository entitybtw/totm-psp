/* TotM list popups and the popup view (app_popup.c). */
#ifndef TOTM_APP_POPUP_H
#define TOTM_APP_POPUP_H

void PopUp_Load(const char *id);                     /* A.popup <- the popup's rows */
void PopUp_Dimensions(double X, double Y, double dp); /* the box, its title, close button and rows */

/* the popup box's zoom and centre (canvas units, y up); popup_view(1, 0) is the plain screen */
extern float popup_k, popup_cy;
void popup_view(float k, float cy);
#endif
