/* The TotM backdrops (app_backdrop.c): switching screens and the hide into
 * the arcade run. app_take_arcade_request, app_back_from_arcade and
 * app_arcade_fade are declared in host.h. */
#ifndef TOTM_APP_BACKDROP_H
#define TOTM_APP_BACKDROP_H

void app_switch_backdrop(const char *name);   /* StartGame, Welcome, Home, Game, ... */
void home_scroll_sync(void);          /* Home's shop and map at the current mask and level */

/* HideContent: the arcade node's hide before the run */
extern double ar_hide;                /* A.TIMER at the press, or -1 */
#define AR_GROW 0.05
#define AR_SHRINK 0.15
void ar_start(void);                  /* OpenArcade */
float ar_slide(void);
#endif
