/* The Stage's global variables and lists of the reference that the screens use
 * (the engine's own state is in engine.h). */
#ifndef TOTM_APP_H
#define TOTM_APP_H
#include "sval.h"

typedef struct {
    char backdrop[24];                  /* StartGame, Welcome, Home, Game, Editor, ... */
    double TIMER, DisplayProgress, GameSpeed;
    int PopUp;                          /* $PopUp? */
    char Transition[16];                /* $Transition?: "0" or a target */
    char MenuTab[16];
    double HomeLevelScroll, HomeLevelScrollProgress, HomeShopScroll, HomeShopScrollProgress;
    double CSLScroll, CSLScrollProgress;
    double UnlockedLevels, CurrentLevel, CollectedDots;
    double WallStyle, WallColor, WallBrightness;
    double color_wall, color_elements, color_ennemies;   /* ColorEffects */
    int Welcome;                        /* $#Welcome? */
    char CollectedDots_text[16];        /* the win popup's '+N' bonus text */
    double resume_until;                /* resumegame countdown end (TIMER) */
    double resume_status;
    SList popup, level_stats, settings;
    int level_count;                    /* Android stages available */
    /* what the arcade button opens (NumPlay arcade) */
    int open_arcade;
    double lava;
    int wheel_plays;                        /* the loaded stage's %Lava */
} TotmApp;

extern TotmApp A;

int app_setting(const char *name);      /* TotM Settings[name] == true */
void app_switch_backdrop(const char *name);   /* StartGame, Welcome, Home, Game, ... */
void click_sound(void);                 /* UIClick once per press (after ui_input) */
void app_draw_hints(void);              /* the PSP button hints */
#endif
