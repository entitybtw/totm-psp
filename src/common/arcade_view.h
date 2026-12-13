#ifndef TOTM_ARCADE_VIEW_H
#define TOTM_ARCADE_VIEW_H
#include "pak.h"
#include "arcade/game.h"

void arcade_view_draw(const tm_game *g, const Pak *pak);
/* the angle (degrees, anticlockwise) GameController.ShakeGame turns the game by now */
float arcade_view_shake(const tm_game *g);
/* map_size 1..3: 12, 24, 36 px a cell; stages draw without the arcade HUD */
void arcade_view_draw_zoom(const tm_game *g, const Pak *pak, double map_size);
void arcade_view_set_map_size(double map_size);   /* the Settings map size, as the stages */
/* the shown view's half height in game units at a map size (tm_game.view_half) */
int32_t arcade_view_half(double map_size);
/* story stages: the reference's stage start (entry portal at the start cell, map
 * fade-in; timer = seconds since ResetMap) and the player hidden once won or
 * dead (reference GameStatus >= 5) */
void arcade_view_set_story(int on, double timer, int32_t ex, int32_t ey, int hide_player);
/* the walls' colour in the last draw (the zone's GameController.activeColor: the HUD's unearned stars) */
uint32_t arcade_view_wall_rgb(void);
/* Color: cells flagged in painted (w x h, y * w + x) are filled with rgb under the tiles; 0 turns it off */
void arcade_view_set_paint(const uint8_t *painted, uint32_t rgb);
/* PlayerController.Resurrect: the player hidden while PlayerSaveEffect plays
 * (Hero_death_10..1 = the death frames backwards) for 0.2 s from g's tick */
void arcade_view_save_effect(const tm_game *g);
int arcade_view_save_effect_on(void);   /* still running (tests) */
#endif
