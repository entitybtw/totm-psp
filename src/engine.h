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
void setup_player(void);
void TickLoop(void);
void cam_pos_loop(void);
void QuickDelete(double pos, double length, const char *tool);
void QuickAdd(SV x, SV y, const char *type, SV s1, SV s2, SV s3, SV s4, SV s5, SV s6, SV xf,
              SV yf);
void CheckBlock_Special(SV x, SV y, const char *tool, const char *source, SV pos);
void CheckBlock_Fixed(SV x, SV y, const char *tool, const char *source, SV pos);
void CheckEnemiesCollisions(SV x, SV y, SV pos, const char *source, int no_reset);
void CreateEffect(SV x, SV y, const char *type, SV orientation, int pics_trap);
double engine_tool_length(const char *tool);

/* Provided by the front end: "Sound : <name>" broadcasts, other broadcasts
 * (GameWin, GameDie), and the reference's random integer pick. */
void engine_sound(const char *name);
void engine_broadcast(const char *name);
int engine_random_int(int lo, int hi);
#endif
