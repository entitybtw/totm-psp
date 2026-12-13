/* Every story stage of the package must stay clearable on the real rules (death on).
 *
 * A best-first route search per stage: nodes are standing players (test/arcade_bot.h bot_move: a dash or a
 * wait), ranked by moves so far + w x a static distance to the exit (dash_dist: dashes with the wall switch,
 * portals, tramplins, timer walls open or closed; or flood_dist: cell steps). Two seen keys: NumPlay's coarse
 * bot_key, and story_key, which holds no global time phase and adds the actors, the light balls, the switch
 * state and the rotor/cannon/fish timers so states that differ are not merged. A list of strategies is tried
 * until one finds a route; the route is replayed from the start and must win.
 *
 * 2026-12-08, 1.15.1 package: all 550 stages clear (531 on the first strategy). A stage that stops clearing
 * is an engine regression or a search limit - replay it (PATHS=1 prints the routes; ONLY=" 489 " and
 * STRAT="fine flood w nodes" narrow a run). Known misses go in known_misses. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/pak.h"
#include "arcade/inner.h"
#include "arcade_bot.h"

#define MAX_WAITS 30          /* waits in a row at one place */
#define MAX_MOVES 4096

/* a search: the seen key (coarse: NumPlay's bot_key; fine: story_key), the distance to the exit that ranks
 * the nodes (dashes or cell steps), its weight and the node budget */
typedef struct { bool fine, flood; int w, nodes; } strategy;

/* tried in this order until one clears the stage (memory: nodes x ~17 KB) */
static const strategy strategies[] = {
  {false, false, 2, 40000},
  {true, true, 1, 150000},
  {true, false, 2, 150000},
  {false, false, 2, 150000},
};
#define NSTRAT (int)(sizeof strategies / sizeof *strategies)

static const int16_t known_misses[] = {0};   /* 1-based stage numbers; 0 = none */

static uint64_t story_key(const tm_game *g) {
  uint64_t h = 0xCBF29CE484222325ull;
  h = bot_mix(h, (uint64_t)(tm_cell(g->x) & 0xFFFF) << 24 | (uint64_t)(tm_cell(g->y) & 0xFFFF) << 4 | g->face);
  for (int i = 0; i < TM_ACTORS; i++)
    if (g->a[i].type)
      h = bot_mix(h, (uint64_t)g->a[i].type << 40 | (uint64_t)(uint16_t)(g->a[i].x / (TT / 2)) << 24 |
                         (uint64_t)(uint16_t)(g->a[i].y / (TT / 2)) << 8 |
                         (uint8_t)(g->a[i].dx * 3 + g->a[i].dy + 4) << 4 | g->a[i].state);
  for (int i = 0; i < TM_TIMER_WALLS; i++)
    if (g->tw[i].left > 0) h = bot_mix(h, (uint64_t)(g->tw[i].x * 977 + g->tw[i].y) << 8 | (unsigned)(g->tw[i].left / BOT_WAIT));
  for (int i = 0; i < TM_PLATFORMS; i++)
    if (g->plat[i].active)
      h = bot_mix(h, (uint64_t)(tm_cell(g->plat[i].x) * 977 + tm_cell(g->plat[i].y)) << 4 |
                         (unsigned)(g->plat[i].dx + 2) << 2 | (unsigned)(g->plat[i].dy + 2));
  for (int i = 0; i < TM_ROTORS; i++)
    if (g->rotor[i].active) h = bot_mix(h, (uint64_t)(uint8_t)g->rotor[i].px[0] << 8 | (uint8_t)g->rotor[i].py[0]);
  for (int i = 0; i < TM_SNAKES; i++) h = bot_mix(h, g->snake[i].active);
  for (int i = 0; i < TM_BALLS; i++)
    h = bot_mix(h, g->ball[i].awake | (uint64_t)g->ball[i].active << 1 | (uint64_t)(uint16_t)(g->ball[i].x / (TT / 2)) << 8 |
                       (uint64_t)(uint16_t)(g->ball[i].y / (TT / 2)) << 24 | (uint64_t)g->ball[i].next << 40);
  h = bot_mix(h, g->ride);
  h = bot_mix(h, g->sw_on);
  h = bot_mix(h, (uint64_t)(g->t_rotor / BOT_WAIT) << 32 | (uint64_t)(uint16_t)(g->t_cannon / BOT_WAIT) << 16 |
                     (uint16_t)(g->t_fish / BOT_WAIT));
  return h ? h : 1;
}

/* the static distance to the exit; unreachable cells get a large constant so the search still ranks them */
static int *dist;

/* cell steps to the exit through every cell but plain walls (hazards, ice and the like count as open), the
 * same for both switch states (dist index cell * 2 + flipped, as dash_dist) */
static void flood_dist(const tm_game *g) {
  int w = g->w, h = g->h, n = w * h, qh = 0, qt = 0, *q = malloc(sizeof(int) * (size_t)n);
  static const int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  dist = realloc(dist, sizeof(int) * (size_t)n * 2);
  for (int c = 0; c < n; c++) {
    dist[c] = tm_tile(g, c % w, c / w) == T_EXIT ? 0 : -1;
    if (!dist[c]) q[qt++] = c;
  }
  while (qh < qt) {
    int c = q[qh++];
    for (int k = 0; k < 4; k++) {
      int x = c % w + d4[k][0], y = c / w + d4[k][1];
      if (x < 0 || y < 0 || x >= w || y >= h || dist[y * w + x] >= 0 ||
          tm_tile(g, x, y) == T_WALL || tm_tile(g, x, y) == T_INNER)
        continue;
      dist[y * w + x] = dist[c] + 1, q[qt++] = y * w + x;
    }
  }
  for (int c = n - 1; c >= 0; c--) dist[c * 2] = dist[c * 2 + 1] = dist[c] < 0 ? 999 : dist[c];
  free(q);
}

/* the Wall layer as the dash graph sees it: with the wall switch flipped, the switch walls on and off swap;
 * timer walls open or closed as asked */
static bool dash_solid(const tm_game *g, int x, int y, int flipped, bool timer_closed) {
  uint8_t t = tm_tile(g, x, y);
  if (t == T_SW_ON || t == T_SW_OFF) return (t == T_SW_ON) != flipped;
  if (t == T_TIMER_WALL) return timer_closed;
  return tm_solid_tile(t);
}

/* the other portal of the pair (as player.c partner: the nearest tile of the same pair) */
static bool portal_partner(const tm_game *g, int x, int y, int *ox, int *oy) {
  uint8_t t = tm_tile(g, x, y);
  int pair = t >= T_PORTAL_V ? t - T_PORTAL_V : t - T_PORTAL_H, best = 1 << 30;
  for (int j = 0; j < g->h; j++)
    for (int i = 0; i < g->w; i++) {
      uint8_t u = tm_tile(g, i, j);
      int d = (i - x) * (i - x) + (j - y) * (j - y);
      if ((i != x || j != y) && tm_is_portal(u) && (u >= T_PORTAL_V ? u - T_PORTAL_V : u - T_PORTAL_H) == pair &&
          d < best)
        best = d, *ox = i, *oy = j;
    }
  return best < 1 << 30;
}

/* dashes to the exit, per cell and switch state (index cell * 2 + flipped), over the Wall layer with timer
 * walls open or closed (both edges). A dash that passes the exit counts as 1, one that passes a switcher flips
 * the state (the walls change at once - a simplification), one that enters a portal goes on from the other
 * one, a tramplin turns it. A reverse BFS over the dash edges. */
static void dash_dist(const tm_game *g) {
  int w = g->w, h = g->h, n = w * h * 2, qh = 0, qt = 0;
  static const int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  int *to = malloc(sizeof(int) * (size_t)n * 8), *first = calloc((size_t)n + 1, sizeof(int));
  int *from = malloc(sizeof(int) * (size_t)n * 8), *q = malloc(sizeof(int) * (size_t)n);
  dist = realloc(dist, sizeof(int) * (size_t)n);
  for (int v = 0; v < n; v++) {
    int x = v / 2 % w, y = v / 2 / w;
    dist[v] = -1;
    for (int e = 0; e < 8; e++) {
      int dx = d4[e % 4][0], dy = d4[e % 4][1], qx = x, qy = y, f = v & 1, win = 0, hops = 0;
      bool tc = e >= 4;
      to[v * 8 + e] = -1;
      if (dash_solid(g, x, y, f, tc)) continue;
      while (!dash_solid(g, qx + dx, qy + dy, f, tc)) {
        qx += dx, qy += dy;
        uint8_t t = tm_tile(g, qx, qy);
        if (t == T_EXIT) { win = 1; break; }
        if (t == T_SWITCHER) f = !f;
        if (++hops > 64) break;   /* a portal or tramplin loop */
        if (tm_is_tramplin(t)) {   /* player.c: a horizontal dash turns vertical and the other way round */
          int tx = t == T_TRAMP_UR || t == T_TRAMP_DR ? 1 : -1, ty = t == T_TRAMP_UR || t == T_TRAMP_UL ? 1 : -1;
          if (dx) dx = 0, dy = ty;
          else dx = tx, dy = 0;
        }
        if (tm_is_portal(t) && portal_partner(g, qx, qy, &qx, &qy)) {
          if (dash_solid(g, qx + dx, qy + dy, f, tc)) break;   /* stops on the other portal */
          qx += dx, qy += dy;
          if (tm_tile(g, qx, qy) == T_EXIT) { win = 1; break; }
        }
      }
      if (win) { if (dist[v] < 0) dist[v] = 1, q[qt++] = v; continue; }
      to[v * 8 + e] = (qy * w + qx) * 2 + f;
      first[to[v * 8 + e] + 1]++;
    }
  }
  for (int v = 0; v < n; v++) first[v + 1] += first[v];
  for (int v = 0; v < n * 8; v++)   /* the reverse edges, grouped by target */
    if (to[v] >= 0) from[first[to[v]]++] = v / 8;
  for (int v = n; v > 0; v--) first[v] = first[v - 1];   /* the fill moved each start to the next one's */
  first[0] = 0;
  while (qh < qt) {
    int v = q[qh++];
    for (int i = first[v]; i < first[v + 1]; i++)
      if (dist[from[i]] < 0) dist[from[i]] = dist[v] + 1, q[qt++] = from[i];
  }
  for (int v = 0; v < n; v++) if (dist[v] < 0) dist[v] = 200;
  free(to), free(first), free(from), free(q);
}

static int *heap, heap_n, *prio, *depth;
static void heap_push(int i) {
  int k = heap_n++;
  heap[k] = i;
  while (k > 0) {
    int p = (k - 1) / 2, t;
    if (prio[heap[p]] <= prio[heap[k]]) break;
    t = heap[p], heap[p] = heap[k], heap[k] = t, k = p;
  }
}
static int heap_pop(void) {
  int r = heap[0], k = 0;
  heap[0] = heap[--heap_n];
  for (;;) {
    int l = 2 * k + 1, m = k, t;
    if (l < heap_n && prio[heap[l]] < prio[heap[m]]) m = l;
    if (l + 1 < heap_n && prio[heap[l + 1]] < prio[heap[m]]) m = l + 1;
    if (m == k) break;
    t = heap[m], heap[m] = heap[k], heap[k] = t, k = m;
  }
  return r;
}

/* the route to the exit (moves written, count returned) or -1 */
static int story_route(const tm_game *g0, const strategy *st, int *moves) {
  int tail = 1, found = -1;
  uint64_t (*key)(const tm_game *) = st->fine ? story_key : bot_key;
  bot_seen_clear();
  heap_n = 0;
  bot_q[0].g = *g0, bot_q[0].parent = -1, bot_q[0].move = -1, bot_q[0].waits = 0;
  depth[0] = 0, prio[0] = 0;
  heap_push(0);
  bot_seen_add(key(g0));
  while (heap_n && found < 0 && tail < st->nodes) {
    int at = heap_pop();
    for (int m = 0; m < 5 && tail < st->nodes; m++) {
      bot_node *c = &bot_q[tail];
      int cx, cy;
      if (m == 4 && bot_q[at].waits >= MAX_WAITS) continue;
      c->g = bot_q[at].g;
      if (!bot_move(&c->g, m)) continue;
      c->parent = at, c->move = m, c->waits = m == 4 ? bot_q[at].waits + 1 : 0;
      if (c->g.ev_won) { found = tail; break; }
      if (!bot_seen_add(key(&c->g))) continue;
      cx = tm_cell(c->g.x), cy = tm_cell(c->g.y);
      depth[tail] = depth[at] + 1;
      prio[tail] = depth[tail] + st->w * (tm_index(&c->g, cx, cy) < 0 ? 999 : dist[(cy * c->g.w + cx) * 2 + !c->g.sw_on]);
      heap_push(tail++);
    }
  }
  if (found < 0) return -1;
  int n = depth[bot_q[found].parent] + 1, i = n;
  if (n > MAX_MOVES) return -1;
  for (int k = found; bot_q[k].parent >= 0; k = bot_q[k].parent) moves[--i] = bot_q[k].move;
  return n;
}

/* a route found by one of the strategies and replayed from a fresh start: the strategy number or -1 */
static int clear_stage(tm_game *g, int s, const strategy *list, int count, int *moves, int *len) {
  for (int k = 0; k < count; k++) {
    tm_new_progress(&g->p);
    tm_start(g, s, 1000 + (uint32_t)s);
    (list[k].flood ? flood_dist : dash_dist)(g);
    if ((*len = story_route(g, &list[k], moves)) < 0) continue;
    tm_new_progress(&g->p);
    tm_start(g, s, 1000 + (uint32_t)s);
    bot_play(g, moves, *len);
    if (g->ev_won) return k;
  }
  return -1;
}

static tm_game B;

int main(int argc, char **argv) {
  static int moves[MAX_MOVES];
  Pak pak;
  int n, cleared = 0, unexpected = 0, missed = 0, used[NSTRAT] = {0}, max_nodes = 0, count = NSTRAT, len;
  const char *only = getenv("ONLY");   /* e.g. ONLY=" 24 265 " */
  const strategy *list = strategies;
  strategy one;
  if (getenv("STRAT")) {               /* one strategy only, "fine flood w nodes", e.g. STRAT="1 0 2 40000" */
    int f, fl;
    if (sscanf(getenv("STRAT"), "%d %d %d %d", &f, &fl, &one.w, &one.nodes) != 4) return 2;
    one.fine = f, one.flood = fl, list = &one, count = 1;
  }
  if (pak_open(&pak, argc > 1 ? argv[1] : "build/TombOfTheMask/game.pak") != 0) return 1;
  n = (int)pak.hdr->n_levels;
  for (int k = 0; k < count; k++) if (list[k].nodes > max_nodes) max_nodes = list[k].nodes;
  bot_room(max_nodes);
  heap = malloc(sizeof(int) * (size_t)max_nodes), prio = malloc(sizeof(int) * (size_t)max_nodes);
  depth = malloc(sizeof(int) * (size_t)max_nodes);
  for (int s = 0; s < n; ++s) {
    Grid gr = {0};
    char tag[16];
    int k, known = 0;
    snprintf(tag, sizeof tag, " %d ", s + 1);
    if (only && !strstr(only, tag)) continue;
    if (grid_load(&pak, s, &gr) != 0) { printf("stage %d: no grid\n", s + 1); return 1; }
    tm_set_stage_source(gr.cells, gr.w, gr.h, pak.index[s].flag);
    k = clear_stage(&B, s, list, count, moves, &len);
    for (size_t i = 0; i < sizeof known_misses / sizeof *known_misses; ++i) known |= known_misses[i] == s + 1;
    if (k >= 0) {
      ++cleared, ++used[k];
      if (known) printf("stage %d: cleared now (remove it from known_misses)\n", s + 1);
      if (getenv("PATHS")) {
        printf("stage %d (strategy %d): ", s + 1, k);
        for (int i = 0; i < len; i++) putchar("LRUDW"[moves[i]]);
        putchar('\n');
      }
    } else {
      ++missed;
      if (!known) ++unexpected;
      printf("stage %d: not cleared%s\n", s + 1, known ? " (known)" : "");
    }
    fflush(stdout);
    grid_free(&gr);
  }
  printf("story bot: cleared %d, missed %d (%d unexpected) of %d stages; by strategy:", cleared, missed, unexpected, n);
  for (int k = 0; k < count; k++) printf(" %d", used[k]);
  printf("\n");
  return unexpected ? 1 : 0;
}
