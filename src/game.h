#ifndef TOTM_GAME_H
#define TOTM_GAME_H

#include <stddef.h>
#include <stdint.h>

/* Native port in progress: map bytes come from the Android asset pack.
 * Coordinates are in grid cells, with Y increasing upwards. */
enum TotmState { TOTM_PLAY, TOTM_WIN, TOTM_DEAD };
typedef struct {
    uint8_t cells[64 * 128];
    int width, height;
    float x, y;
    int dx, dy, face, stopped;
    int dots, stars, coins;
    /* reference "ice" item state (Map | Special field +5) per cell:
     * 0 intact, 1 cracked while the player is on it, then ice_setting
     * (2 stays cracked and passable, 3 becomes a wall for the player). */
    uint8_t ice_state[64 * 128];
    int ice_setting;  /* reference field +4; editor default "#ice" is 3 */
    int ice_breaks;   /* count of "Sound : Ice" + breakice effect events */
    enum TotmState state;
} TotmGame;

int totm_game_init(TotmGame *g, const uint8_t *cells, int w, int h);
/* Treats Android tile 7 as reference "ice". The mapping and the default
 * setting (3) are assumptions recorded in next.md, not verified parity. */
void totm_game_tick(TotmGame *g, int held_x, int held_y);

/* Map portal tile to its pair ID and direction (H=0, V=1). */
int totm_portal_lookup(int tile, int *pair_id, int *direction);

#endif
