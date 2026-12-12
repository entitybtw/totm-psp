#ifndef TOTM_PHYSICS_H
#define TOTM_PHYSICS_H

/* reference Engine's trampoline types and forces, in the reference coordinates (Y up).
 * These type numbers are not WebGL LevelTileType values. */
int totm_trampoline_bounce(int type, int *x_force, int *y_force);

#endif
