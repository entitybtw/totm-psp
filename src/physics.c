#include "physics.h"

/* Engine / TickMap | Special calls to Trampoline in the reference project.
 * Each type accepts exactly two incoming directions; other approaches do not
 * bounce. Keep this separate from the unverified WebGL tile-type mapping. */
int totm_trampoline_bounce(int type, int *x_force, int *y_force)
{
    static const signed char rules[][5] = {
        {1,  1,  0,  0,  1}, {1,  0, -1, -1,  0},
        {2,  0, -1,  1,  0}, {2, -1,  0,  0,  1},
        {3, -1,  0,  0, -1}, {3,  0,  1,  1,  0},
        {4,  1,  0,  0, -1}, {4,  0,  1, -1,  0}
    };
    unsigned i;
    if (!x_force || !y_force) return 0;
    for (i = 0; i < sizeof(rules) / sizeof(rules[0]); ++i) {
        if (rules[i][0] == type && rules[i][1] == *x_force &&
            rules[i][2] == *y_force) {
            *x_force = rules[i][3];
            *y_force = rules[i][4];
            return 1;
        }
    }
    return 0;
}
