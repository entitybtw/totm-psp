/* TotM progress and settings (app_save.c). */
#ifndef TOTM_APP_SAVE_H
#define TOTM_APP_SAVE_H

void app_set_setting(const char *name, int on);   /* TotM Settings[name] = on */
void progress_defaults(void);                     /* a fresh game's progress and settings */
void save_progress(void);
/* the free chest (app.c's roulette), kept in the save */
extern int chest_free;
extern long long chest_stamp;                     /* time() when the cooldown started */
#endif
