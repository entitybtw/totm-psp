#include "game.h"
#include "physics.h"
#include <math.h>
#include "fastmath.h"
#include <string.h>

static int at(const TotmGame *g, int x, int y)
{
    if (x < 0 || y < 0 || x >= g->width || y >= g->height) return 3;
    return g->cells[y * g->width + x];
}

/* Deliberately limited to confirmed static walls; dynamic objects require
 * their own reference TickMap implementations and must not be treated as walls. */
static int wall(int tile)
{
    return tile == 3 || tile == 5 || tile == 200 || tile == 114;
}

/* Hazards that kill the player on contact. */
static int is_hazard(int tile)
{
    return tile == 8 || tile == 98;  /* SPIKES, MSPIKES */
}

/* Android tile 7 is treated as the reference "ice" item: a block the player
 * passes through once (Engine / TickMap | Item, CheckBlock | Special). */
static int is_ice(int tile)
{
    return tile == 7;
}

/* CheckPlayerCollisions: ice collides with the player only in state 3. */
static int solid(const TotmGame *g, int x, int y)
{
    int tile = at(g, x, y);
    if (wall(tile)) return 1;
    return is_ice(tile) && g->ice_state[y * g->width + x] == 3;
}

/* TickMap | Item, type "ice". Runs before the player moves, with the player
 * position rounded, for every ice item on the map. */
static void tick_ice(TotmGame *g)
{
    int i, n = g->width * g->height;
    int px = (int)floorf(g->x + 0.5f), py = (int)floorf(g->y + 0.5f);
    for (i = 0; i < n; ++i) {
        int here;
        if (!is_ice(g->cells[i])) continue;
        here = i == py * g->width + px;
        if (g->ice_state[i] == 0) {
            if (here) { g->ice_state[i] = 1; ++g->ice_breaks; }
        } else if (g->ice_state[i] == 1 && !here) {
            g->ice_state[i] = (uint8_t)g->ice_setting;
        }
    }
}

/* Map trampoline tiles to their bounce type (1-4).
 * Tiles 56, 57, 68, 69 correspond to types 1, 2, 3, 4 respectively. */
static int trampoline_type(int tile)
{
    if (tile == 56) return 1;
    if (tile == 57) return 2;
    if (tile == 68) return 3;
    if (tile == 69) return 4;
    return 0;
}

/* Portal pair lookup: returns pair ID (0-6) and direction (0=H, 1=V).
 * Portal H: 49-50 (pair 0), 51-52 (pair 1), 53-54 (pair 2), 55 (unpaired?)
 * Portal V: 61-62 (pair 0), 63-64 (pair 1), 65-66 (pair 2), 67 (unpaired?)
 * Returns 0 if not a portal. */
static int portal_pair_id(int tile)
{
    if (tile >= 49 && tile <= 54) return (tile - 49) / 2;  /* H pairs 0-2 */
    if (tile >= 61 && tile <= 66) return (tile - 61) / 2;  /* V pairs 0-2 */
    return -1;
}

static int portal_direction(int tile)
{
    if (tile >= 49 && tile <= 55) return 0;  /* H */
    if (tile >= 61 && tile <= 67) return 1;  /* V */
    return -1;
}

/* Unverified Android portal pairing; not yet used by the tick. */
int totm_portal_lookup(int tile, int *pair_id, int *direction)
{
    int pair = portal_pair_id(tile), dir = portal_direction(tile);
    if (pair < 0 || dir < 0) return 0;
    if (pair_id) *pair_id = pair;
    if (direction) *direction = dir;
    return 1;
}

int totm_game_init(TotmGame *g, const uint8_t *cells, int w, int h)
{
    int x, y, found = 0;
    if (!g || !cells || w <= 0 || w > 64 || h <= 0 || h > 128) return 0;
    memset(g, 0, sizeof(*g));
    g->width = w; g->height = h;
    memcpy(g->cells, cells, (size_t)w * h);
    for (y = 0; y < h; ++y) for (x = 0; x < w; ++x)
        if (at(g, x, y) == 1) { g->x = (float)x; g->y = (float)y; ++found; }
    if (found != 1) return 0;
    /* Engine/setup player: Xforce=0, Yforce=-1 in the reference coordinates. */
    g->dy = -1;
    g->ice_setting = 3;
    g->state = TOTM_PLAY;
    return 1;
}

void totm_game_tick(TotmGame *g, int held_x, int held_y)
{
    int x, y, next, tile;
    float axis, target;
    if (!g || g->state != TOTM_PLAY) return;
    tick_ice(g);
    x = (int)floorf(g->x + 0.5f); y = (int)floorf(g->y + 0.5f);
    next = solid(g, x + g->dx, y + g->dy);
    axis = g->dx ? g->x : g->y;
    target = axis + 0.4f * (float)(g->dx ? g->dx : g->dy);

    /* Stop at the centre adjacent to a wall, not as soon as rounding makes
     * that wall the next neighbour. */
    if (next && (g->dx ? (target - x) * g->dx : (target - y) * g->dy) >= 0.0f) {
        g->stopped = 1;
        if (g->dx) g->x = (float)x;
        if (g->dy) g->y = (float)y;

        /* Engine / Tick reads the arrow keys only while colliding. */
        if ((held_x == 0) != (held_y == 0) && held_x >= -1 && held_x <= 1 &&
            held_y >= -1 && held_y <= 1) {
            g->dx = held_x; g->dy = held_y;
            g->face = held_x > 0 ? 1 : held_x < 0 ? 3 : held_y > 0 ? 0 : 2;
        }
        return;
    }

    g->stopped = 0;
    /* Engine/Tick: round((force / Tick/s * 40) * 100) / 100.
     * At the project's Tick/s=100 this is 0.4 cells per tick. */
    if (g->dx) g->x = target; else g->y = target;
    x = (int)floorf(g->x + 0.5f); y = (int)floorf(g->y + 0.5f);
    if (x < 0 || y < 0 || x >= g->width || y >= g->height) return;
    tile = at(g, x, y);

    /* Check hazards first (spikes, moving spikes). */
    if (is_hazard(tile)) {
        g->state = TOTM_DEAD;
        return;
    }

    /* Check win condition. */
    if (tile == 2) {
        g->state = TOTM_WIN;
        return;
    }

    /* Collect pickups (dots, coins, stars). */
    if (tile == 31) {
        ++g->dots;
        g->cells[y * g->width + x] = 0;
    } else if (tile == 19) {
        ++g->coins;
        g->cells[y * g->width + x] = 0;
    } else if (tile == 4) {
        ++g->stars;
        g->cells[y * g->width + x] = 0;
    }

    /* Check for trampoline bounce. */
    int ttype = trampoline_type(tile);
    if (ttype > 0) {
        totm_trampoline_bounce(ttype, &g->dx, &g->dy);
        g->face = g->dx > 0 ? 1 : g->dx < 0 ? 3 : g->dy > 0 ? 0 : 2;
    }
}
