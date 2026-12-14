/* The TotM stage screens (app_stage.c): the stage run, PopupStageInfo,
 * PopupSaveGame (revive), PopupPause and PopupStageResults. */
#ifndef TOTM_APP_STAGE_H
#define TOTM_APP_STAGE_H

extern int si_open, rv_open, pz_open, sr_open;   /* the stage popups shown */

void stage_info_open(void);           /* HomeLevel: PopupStageInfo for A.CurrentLevel */
void stage_info_close(int play);
void ns_update(void);                 /* each Home map frame: a queued next stage's info */
void ns_reset(void);
void stage_next(void);                /* HomeNextLevel */
void stage_step(double dt, const int arrows[4]);   /* each Game frame */
void stage_resume(void);              /* the 3-2-1, then back to play */
void stage_restart(void);             /* GameRestart */
void stage_leave(void);               /* LeaveEditor */
void stage_end(int win);              /* GameWin / GameDie */
void results_close(const char *action);
void revive_no(void);
void revive_coins(void);
int revive_arcade(void);               /* PopupSaveGame over an arcade run */
int revive_waiting(void);
void pause_resume(void);
void game_pause(void);
int pause_arcade_close(int result);   /* 0 when no arcade run is paused */
void pause_arcade_reset(void);
#ifdef TOTM_BOOT_TEST
int stage_test(const char *b);        /* the boot test's stage hooks, 0 not one */
#endif

void draw_game(void);
void draw_stage_info(void);
void draw_results(void);
void draw_pause(void);
void draw_revive(void);
#endif
