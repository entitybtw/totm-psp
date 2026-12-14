/* The live state of a stage that the app owns: the reference Stage's
 * variables the screens and the HUD read and write. The reference Engine port
 * (engine.h) reads the same struct. Names keep the reference's spelling. */
#ifndef TOTM_STAGE_H
#define TOTM_STAGE_H

typedef struct {
    int GameStatus;                     /* 0 ready, 1 running, 2..4 resume countdown, 5 won, 6 died; -2/-1 paused */
    double Coins, CollectedStars;
    double MapZoom;                     /* map size, 2 = 24 px a cell */
    double GameTIMER, GameTimeSpent;
    int in_game_backdrop;
    int key_up, key_down, key_left, key_right;   /* arrow keys held (sensing_keypressed) */
} TotmStage;

extern TotmStage Stage;
#endif
