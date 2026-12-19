/* Tomb of the Mask: Color -- the pad's pointer over the popups, as the TotM
 * port's (src/totm/main.c focus_move, stick_cursor, press_hides_cursor,
 * draw_cursor): screen pixels. */
#ifndef COLOR_NAV_H
#define COLOR_NAV_H
#include <pspctrl.h>

void nav_reset(void);
/* this frame's input over the shown buttons; the button clicked (X let go
 * over it), else -1 */
int nav_input(const SceCtrlData *pad, unsigned down, unsigned held, double dt);
int nav_pressed(void);          /* the pressed button while X is held over it */
/* active: a popup owns the screen; draws the focused frame or free cross */
void nav_draw_cursor(int active);
#endif
