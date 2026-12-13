/* State of the reference's Engine sprite and the global variables it uses. */
#ifndef TOTM_ENGINE_H
#define TOTM_ENGINE_H
#include "sval.h"

typedef struct {
    /* lists */
    SList map_fixed, mapi_fixed, map_special, mapi_special, map_coll, mapi_coll;
    SList map_effects, mapi_effects, checked, history, tool_list_length;
    /* Stage variables used by the engine */
    double Px, Py, Xforce, Yforce, previous_Px, previous_Py;
    double MapX, MapY, MapZoom;
    double TickNb, tick_per_s, GameTIMER, GameStatus, FPS, Lava;
    double GameTimeSpent, CurrentGameTimeSpent;
    double Coins, CollectedStars;
    double trailX, trailY, trailSTEP;
    double temp_collision_pos, temp_collision_pos1, temp_collision_pos2;
    double temp_checkblock, temp_tick, temp_x, temp_y, temp_index, temp_count, temp_xf, temp_yf;
    char temp_count_s[SV_LEN];
    SV temp_collision, temp_collision_side1, temp_collision_side2, previous_temp_collision;
    int is_player_on_a_wall, EditorMode, hd_graphics, in_game_backdrop;
    /* arrow keys held (sensing_keypressed) */
    int key_up, key_down, key_left, key_right;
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
