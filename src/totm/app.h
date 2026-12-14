/* The Stage's global variables and lists of the reference that the screens use
 * (the engine's own state is in engine.h). */
#ifndef TOTM_APP_H
#define TOTM_APP_H
#include "sval.h"
#include "stage.h"

typedef struct {
    char backdrop[24];                  /* StartGame, Welcome, Home, Game, Editor, ... */
    double TIMER, DisplayProgress, GameSpeed;
    int PopUp;                          /* $PopUp? */
    char Transition[16];                /* $Transition?: "0" or a target */
    char MenuTab[16];
    double HomeLevelScroll, HomeLevelScrollProgress, HomeShopScroll, HomeShopScrollProgress;
    double UnlockedLevels, CurrentLevel;
    double WallColor, WallBrightness;
    int Welcome;                        /* $#Welcome? */
    SList popup, level_stats, settings;
    int level_count;                    /* Android stages available */
    int wheel_plays;
} TotmApp;

extern TotmApp A;

int app_setting(const char *name);      /* TotM Settings[name] == true */
void click_sound(void);                 /* UIClick once per press (after ui_input) */
void app_draw_hints(void);              /* the PSP button hints */
int app_random_int(int lo, int hi);    /* reference pick random lo to hi */
double app_random_unit(void);           /* reference random(0.0, 1.0) */
#endif
