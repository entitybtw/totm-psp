/* Tomb of the Mask: Color -- the HUD and the screens drawn over the stage,
 * laid out from the game's own GameCanvas / ReviveCanvas / SplashScreen (reference
 * 160 x 284, portrait) and animated as their controllers do (HM.Animator2D threads,
 * BlinkController, OverlayMaskController, StarsEffectController; timings from
 * the package notes, docs/research/color-ui.md): the splash, the game logo, the level
 * label, the three stage dots, the level-completed block, TAP TO NEXT, the screen
 * overlay, the revive popup, the settings screen and the port's credits. Font and
 * labels: the "font" and "ui" data entries (builder/totm_builder/color/extract.py). */
#ifndef COLOR_HUD_H
#define COLOR_HUD_H
/* the in-game HUD at twice the canvas size: the level label's and the stage dots' centre rows;
 * the stage is drawn under HUD_BOTTOM */
#define HUD_LABEL_Y 16
#define HUD_DOTS_Y 44
#define HUD_BOTTOM 60
#include <stdint.h>

int hud_load(const void *font, unsigned font_size, const void *ui, unsigned ui_size);   /* 0 if bad */
void hud_init(void);   /* after gfx_init: upload the font */

/* SplashScreen (startScene): PLAYGENDARY and HM on black while the game loads, then the
 * content fades out (FadeOutAndStartGame: 0.03 a step over 0.3) */
#define HUD_SPLASH_HOLD 1.5   /* the port's stand-in for the scene load */
#define HUD_SPLASH_FADE 0.3
#define HUD_SPLASH_LOAD 1.0   /* ASSUMPTION: the preloader's time, the port's stand-in for the scene load */
#define HUD_SPLASH_END (HUD_SPLASH_HOLD + HUD_SPLASH_FADE + HUD_SPLASH_LOAD)
void hud_draw_splash(double t);   /* t: seconds since boot */

/* GameStateController's screen overlay (screenOverlay): fades in over 0.4 before a stage
 * is built (ProcessNewLevel*), out over 0.6 after a 0.1 wait once it is (RunNewLevel) */
#define HUD_FADE_IN 0.4
#define HUD_FADE_WAIT 0.1
#define HUD_FADE_OUT 0.6
void hud_draw_overlay(float alpha, double clock);   /* alpha 0: nothing */

/* the level-completed timing (AnimateLevelComplete): the game overlay waits 1, fades
 * in over 0.4, then TAP TO NEXT fades in over 0.1 and the button works */
#define HUD_TAP_AT 1.4

typedef struct {
    double clock;     /* seconds since boot: the blinks, the stars, the overlay mask */
    int level;        /* 0-based; the label shows level + 1 */
    int lit;          /* stage dots lit (StageIndicatorsController.index) */
    double lit_t;     /* seconds since the last dot lit (AnimateLastIndicator), < 0: none */
    uint32_t rgb;     /* the dots' colour (GameController.wallColor0) */
    double logo_t;    /* seconds since the game logo began (ProcessFirsRun), < 0: none */
    double start_t;   /* seconds since the first move hid it (ActivateStage), < 0: not yet */
    double won_t;     /* seconds since the level was completed, < 0: not */
    int congrats;     /* which of the package's congratulations (LevelCompletedBlockController) */
} HudState;
void hud_draw(const HudState *s);
int hud_congrats_count(void);

/* the revive popup (PopupReviveController): the time bar shows and runs, and the buttons take
 * input, HUD_RV_OPEN s after it opened; after a choice it plays the man's Revive_1..8 or
 * Give_up_1..12 (12 fps) and is gone when the last frame ends */
#define HUD_RV_OPEN 0.3
#define HUD_RV_HAPPY (8 / 12.0)
#define HUD_RV_SAD (12 / 12.0)
/* t: seconds since the popup opened; end: 0 waiting, 1 revived, 2 gave up, end_t seconds since;
 * left: the share of the revive time left (1 .. 0); pressed: the HUD_HIT_* held down
 * (Button_tap), -1 none */
void hud_draw_revive(double t, int end, double end_t, float left, uint32_t coins, int cost, int can_buy, int pressed);
/* the port's popups (the TotM port's small popups): settings, credits, the save dialogs */
enum { HUD_POP_SETTINGS = 1, HUD_POP_CREDITS, HUD_POP_SAVED, HUD_POP_LOAD };
/* the buttons the popups offer (HudHit.id): the settings popup's row 0 load / save / reset,
 * row 1 music / sound / fps, row 2 map scale / popup size, row 3 credits / language;
 * HUD_POP_LOAD's cancel / load; any popup's Close; the revive popup's coin button */
enum { HUD_SET_LOAD, HUD_SET_SAVE, HUD_SET_RESET, HUD_SET_MUSIC, HUD_SET_SOUND, HUD_SET_FPS, HUD_SET_MAP,
       HUD_SET_POPUP, HUD_SET_CREDITS, HUD_SET_LANG, HUD_HIT_CANCEL, HUD_HIT_OK, HUD_HIT_CLOSE, HUD_HIT_REVIVE };
/* map_scale: the level/map setting, 0 Auto or 1..3 (12, 24, 36 px a cell) */
typedef struct { int music, sound, fps60; int map_scale; } HudSettings;
/* popup size setting: 1 = original release x1 layout (default), 2 = compact x2 */
void hud_set_popup_scale(int scale);
int hud_popup_scale(void);
/* dp: the popup's DisplayProgress, 0 (gone) .. 0.5 (the mask only) .. 1 (open);
 * pressed: the HUD_HIT_* held down (Button_tap), -1 none */
void hud_draw_popup(int which, float dp, int pressed, const HudSettings *s);

/* The pad's pointer over the popups, as the TotM port's (src/totm/main.c focus_move, stick_cursor,
 * draw_cursor): the buttons drawn this frame (screen pixels, centre and size; hud_draw clears
 * the list), and the cyan frame round the focused one or the free cursor's cross at (x, y). */
typedef struct { float x, y, w, h; int id; } HudHit;
#define HUD_HITS_MAX 16
int hud_hits(const HudHit **list);
void hud_draw_cursor(float x, float y, int focus);   /* focus: a HUD_HIT_* id, -1 the cross */
#endif
