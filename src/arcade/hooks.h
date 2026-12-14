/* The front end's hooks into the arcade rules: effects, sounds and (tests) the section pick. */
#ifndef TM_HOOKS_H
#define TM_HOOKS_H
#include "game.h"

/* PSP port: called for every effect (FX_*), so the front end can play sounds. */
extern void (*tm_fx_hook)(uint8_t kind);
/* PSP port: the moments the reference plays a sound, at (x, y) in units */
enum {
  TS_MOVE = 1, TS_STOP, TS_DOT, TS_COIN, TS_STAR, TS_POWER, TS_ICE, TS_TELEPORT, TS_TRAMP, TS_DIE, TS_EXIT,
  TS_DOOR, TS_BAT, TS_ARROW, TS_TRAP_ON, TS_TRAP_OFF, TS_MONKEY_SHOW, TS_MONKEY_HIDE, TS_MONKEY_BALL,
  TS_FISH_ATTACK, TS_FISH_OFF, TS_ROTOR, TS_SNAKE_APPEAR, TS_SNAKE_RUN, TS_MBLOCK, TS_BALL, TS_BRICK,
  TS_BALL_STOP,           /* LightBallController.stopAudio, quieter with the player's distance */
  TS_ZONE, TS_ZONE_LAND,  /* WebGL PlayerController New_zone (ChangeZone), New_zone_landing */
  TS_START,               /* the arcade run's GameHud "Start" (TM_START_SOUND) */
  TS_SWITCH,              /* PlayerController StoneStart at pitch 1.8 on a wall switcher */
  TS_TIMER_ON,            /* TimerWallController.ActivateWall: openAudio (Locked_cube_open), the wall goes solid */
  TS_TIMER_OFF,           /* TimerWallController.OnUpdate: closeAudio (Locked_cube), passable again */
  TS_PW_ON,               /* WebGL ActivatePowerup audioClips: TS_PW_ON + PW_SHIELD .. PW_BOOST on, */
  TS_PW_OFF = TS_PW_ON + PW_COUNT,   /* Powerup_Off when one ends */
  TS_PW_NONE              /* the shield key with no shield left */
};
extern void (*tm_sound_hook)(const tm_game *g, int snd, int32_t x, int32_t y);
/* tests: when set and it returns true, it picks the arcade's next section instead of
   GetNextSectionIndex (type SEC_*, index into g->order of that type, mirrored) */
extern bool (*tm_section_hook)(tm_game *g, int *type, int *index, bool *inverted);
#endif
