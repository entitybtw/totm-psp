#include "physics.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    static const int expected[4][4][2] = {
        {{0,1}, {0,1}, {-1,0}, {-1,0}},
        {{1,0}, {0,1}, {0,1}, {1,0}},
        {{1,0}, {1,0}, {0,-1}, {0,-1}},
        {{0,-1}, {-1,0}, {-1,0}, {0,-1}}
    };
    static const int directions[4][2] = {{1,0}, {0,1}, {-1,0}, {0,-1}};
    int type, d;
    for (type = 1; type <= 4; ++type) for (d = 0; d < 4; ++d) {
        int x = directions[d][0], y = directions[d][1];
        int changed = totm_trampoline_bounce(type, &x, &y);
        assert(x == expected[type-1][d][0] && y == expected[type-1][d][1]);
        assert(changed == (x != directions[d][0] || y != directions[d][1]));
    }
    assert(!totm_trampoline_bounce(1, 0, 0));
    puts("reference trampoline tests passed");
    return 0;
}
