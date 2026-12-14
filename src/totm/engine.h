/* State of the reference's Engine sprite and the global variables it uses.
 * Reference Engine port, not used by the game; exercised by test-engine,
 * which supplies engine_sound/engine_broadcast/engine_random_int. */
#ifndef TOTM_ENGINE_H
#define TOTM_ENGINE_H
#include "sval.h"
#include "stage.h"

typedef struct {
    /* lists */
    SList map_fixed, mapi_fixed, map_special, mapi_special, map_coll, mapi_coll;
    SList map_effects, mapi_effects, checked, history, tool_list_length;
    /* Stage variables used by the engine */
    double Px, Py, Xforce, Yforce, previous_Px, previous_Py;
    double MapX, MapY;
    double TickNb, tick_per_s, FPS, Lava;
    double CurrentGameTimeSpent;
    double trailX, trailY, trailSTEP;
    double temp_collision_pos, temp_collision_pos1, temp_collision_pos2;
    double temp_checkblock, temp_tick, temp_x, temp_y, temp_index, temp_count, temp_xf, temp_yf;
    char temp_count_s[SV_LEN];
    SV temp_collision, temp_collision_side1, temp_collision_side2, previous_temp_collision;
    int is_player_on_a_wall, EditorMode, hd_graphics;
    /* GameStatus, Coins, CollectedStars, MapZoom, GameTIMER, GameTimeSpent,
     * in_game_backdrop and the arrow keys are shared with the app: Stage */
} TotmEngine;

extern TotmEngine E;

void engine_init_lists(void);
void TickLoop(void);

/* Provided by the front end: "Sound : <name>" broadcasts, other broadcasts
 * (GameWin, GameDie), and the reference's random integer pick. */
void engine_sound(const char *name);
void engine_broadcast(const char *name);
int engine_random_int(int lo, int hi);
#endif
