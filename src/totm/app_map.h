/* The TotM story map (app_map.c). */
#ifndef TOTM_APP_MAP_H
#define TOTM_APP_MAP_H

#define SM_K 2.0f                     /* story map: pixels per canvas unit */
#define SM_PURPLE 0xd600ffu           /* the prefab's (0.839, 0, 1) */

void LevelList(void);
float sm_max_scroll(void);
double sm_scroll_for(int i);          /* the content scroll centring stage i (0-based) */

/* AnimateLastStage: the new-stage animation */
void su_queue(int stage);             /* a win unlocked stage: play it when the map shows */
void su_reset(void);
int su_pending(void);                 /* the stage queued or playing, 0 none */
int su_active(void);                  /* playing (the map input is off) */
void su_update(void);                 /* each Home map frame */
#endif
