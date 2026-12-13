/* Any-level robustness check (next.md item D): the story code must load
 * whatever level data an extractor hands it - another game version, Tomb of
 * the Mask: Color, tile values it has never seen - without crashing.
 *
 *   reference-anylevel-test game.pak [more.pak ...]   (the first also supplies the art)
 *
 * Every level of every pak given is loaded through the NumPlay stage rules and
 * played 10 s (a fixed move cycle), and then 2000 random grids are: sizes from
 * 1x1 up past TM_CELLS, cells uniform 0..255 or a plausible mix with random
 * entities, zero, one or many entrances.  The real arcade_view.c draw runs
 * every few ticks with stubbed ui/gfx calls.  Built with ASan + UBSan by
 * `make test-anylevel`; any memory error aborts the run.  Prints, per
 * pak, the tile values left in the world that arcade_view.c has no art for. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/pak.h"
#include "arcade/inner.h"
#include "common/arcade_view.h"
#include "common/res.h"
/* the WebGL sprites (gates) go through the reference pak and draw.c: not drawn here */
int res_sprite(const char *n) { (void)n; return -1; }
const ResSprite *res_sprite_at(int i) { (void)i; return 0; }
uint32_t res_pen_rgba(uint32_t rgb, float tr) { (void)tr; return rgb; }
void dr_page(int page) { (void)page; }
void dr_silhouette(int on) { (void)on; }
void dr_rect(float x, float y, float w, float h, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void dr_scene_rotation(float d) { (void)d; }
void dr_sprite(int u, int v, int w, int h, float x, float y, float dw, float dh, uint32_t c)
{ (void)u; (void)v; (void)w; (void)h; (void)x; (void)y; (void)dw; (void)dh; (void)c; }

void dr_sprite_rot(int u, int v, int w, int h, float x, float y, float dw, float dh, float cx, float cy, float a, uint32_t c)
{ (void)u; (void)v; (void)w; (void)h; (void)x; (void)y; (void)dw; (void)dh; (void)cx; (void)cy; (void)a; (void)c; }
/* ---- stubs of ui.h / gfx.h used by arcade_view.c */
/* mask.c: the worn APK mask's art is res.pak sprites, checked by the builder */
int mask_worn(void) { return 0; }
int mask_frames(int i, int anim) { (void)i; (void)anim; return 6; }
void mask_stamp(int i, int anim, int frame, float x, float y, float size, float direction, uint32_t rgb)
{ (void)i; (void)anim; (void)frame; (void)x; (void)y; (void)size; (void)direction; (void)rgb; }
int ui_sprite_index(int i) { return i >= 0; }
void ui_set_fx(float c, float b, float g) { (void)c; (void)b; (void)g; }
void ui_set_size(float p) { (void)p; }
void ui_pen_color(uint32_t rgb) { (void)rgb; }
void ui_pen_transparency(float t) { (void)t; }
void ui_pen_size(float s) { (void)s; }
void ui_line(float a, float b, float c, float d) { (void)a; (void)b; (void)c; (void)d; }
void ui_rect(float x, float y, float w, float h, int fill, uint32_t f, int o, uint32_t orgb, int pc, const char *code)
{ (void)x; (void)y; (void)w; (void)h; (void)fill; (void)f; (void)o; (void)orgb; (void)pc; (void)code; }
void ui_flush(void) {}
void ui_set_tint(uint32_t c) { (void)c; }
void ui_invalidate_texture(void) {}
void ui_direction(float d) { (void)d; }
void ui_stamp_cur(float x, float y) { (void)x; (void)y; }
void ui_square(float x, float y, float s) { (void)x; (void)y; (void)s; }
void ui_print(const char *a, const char *b, float s, char al, const char *t, const char *xs, float ys)
{ (void)a; (void)b; (void)s; (void)al; (void)t; (void)xs; (void)ys; }
void ui_frame_begin(void) {}
void gfx_sprites_begin(void) {}
void gfx_sprites_flush(void) {}
void gfx_sprite_texture(const void *p) { (void)p; }
void gfx_sprite(int a, int b, int c, int d, float e, float f, float g, float h, uint32_t col)
{ (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h; (void)col; }

static tm_game G;
static Pak art_pak;                 /* the first pak: arcade_view.c draws Android art from it */
static uint32_t rng = 12345;
static uint32_t rnd(void) { rng = rng * 1664525u + 1013904223u; return rng >> 8; }

/* the values a version's LevelTileType may use (1.15.1 numbering) */
static const uint8_t known[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 13, 14, 15, 19, 20, 23, 24, 25, 26, 27, 31, 32,
    35, 36, 43, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 71, 72,
    73, 74, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 88, 89, 90, 91, 92, 93, 94, 97, 98, 102, 104, 105, 106,
    109, 110, 113, 114, 115, 116, 117, 118, 121, 128, 129, 130, 140, 141, 142, 145, 146, 147, 148};

static int has_art(int t)
{
    static const int art[] = {T_EMPTY, T_WALL, T_INNER, T_BONUS_WALL, T_BRICK, T_TIMER_WALL, T_CLOSE, T_SPIKES,
        T_TEETH_R, T_TEETH_L, T_MSPIKES, T_DOT, T_COIN, T_STAR, T_EXIT, T_ZONE_EXIT, T_ICE, T_ROTOR_CW, T_ROTOR_CCW,
        T_FISH, T_DOOR, T_ADDICT, T_FREEZE, T_MAGNET, T_BOOST, T_TRAMP_DR, T_TRAMP_DL, T_TRAMP_UR, T_TRAMP_UL,
        T_CANNON_L, T_CANNON_R, T_CANNON_U, T_CANNON_D, T_TRIGGER, T_ENTER, T_SWITCHER, T_SW_ON, T_SW_OFF,
        23, 35, 47, 59, 71, 83};
    for (unsigned i = 0; i < sizeof art / sizeof *art; ++i) if (art[i] == t) return 1;
    return (t >= 49 && t <= 55) || (t >= 61 && t <= 67);
}

/* every rotor and rotor part of a stage is made: the parts joined to each centre (world.c make_rotors' flood)
 * against the rotors tm_start made; a cap too small leaves parts standing still */
static int rotor_parts_lost(const uint8_t *cells, int w, int h)
{
    static uint8_t mark[96 * 96];
    static int qx[96 * 96], qy[96 * 96];
    int want = 0, rotors = 0, got = 0;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            if (cells[y * w + x] != T_ROTOR_CW && cells[y * w + x] != T_ROTOR_CCW) continue;
            int head = 0, tail = 0;
            ++rotors;
            memset(mark, 0, (size_t)(w * h));
            mark[y * w + x] = 1, qx[tail] = x, qy[tail++] = y;
            while (head < tail) {
                static const int d4[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
                int cx = qx[head], cy = qy[head++];
                for (int k = 0; k < 4; ++k) {
                    int nx = cx + d4[k][0], ny = cy + d4[k][1];
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h || mark[ny * w + nx]) continue;
                    if (!tm_is_rotor_part(cells[ny * w + nx])) continue;
                    mark[ny * w + nx] = 1, qx[tail] = nx, qy[tail++] = ny, ++want;
                }
            }
        }
    if (rotors > TM_ROTORS) return want;   /* reported as lost: TM_ROTORS too small */
    for (int i = 0; i < TM_ROTORS; ++i)
        if (G.rotor[i].active) got += G.rotor[i].count;
    return want - got;
}

static int run(const uint8_t *cells, int w, int h, int lava, int index, int ticks, int random_moves,
               int *seen)
{
    int t;
    tm_set_stage_source(cells, w, h, lava);
    tm_new_progress(&G.p);
    G.p.shields = (uint8_t)(index & 3);
    tm_start(&G, index, 7 + (uint32_t)index);
    for (t = 0; t < ticks && G.alive && !G.ev_won; ++t) {
        int dir = random_moves ? (int)(rnd() % 5) - 1 : (t / 30) % 4;
        tm_step(&G, dir, random_moves && rnd() % 97 == 0);
        if (t % 3 == 0) arcade_view_draw_zoom(&G, &art_pak, (t / 3) % 2 ? 1.0 : 2.0);
    }
    if (seen && G.w > 0)
        for (int y = 0; y < G.h; ++y)
            for (int x = 0; x < G.w; ++x) seen[tm_tile(&G, x, y)]++;
    return t;
}

int main(int argc, char **argv)
{
    static uint8_t cells[96 * 96];
    long ticks = 0;
    int bad = 0, broken = 0;
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc < 2) { printf("usage: %s game.pak [more.pak ...]\n", argv[0]); return 2; }
    if (pak_open(&art_pak, argv[1]) != 0) { printf("%s: cannot open\n", argv[1]); return 1; }
    for (int a = 1; a < argc; ++a) {
        Pak pak;
        static int seen[256];
        int n, nmiss = 0;
        memset(seen, 0, sizeof seen);
        if (pak_open(&pak, argv[a]) != 0) { printf("%s: cannot open\n", argv[a]); return 1; }
        n = (int)pak.hdr->n_levels;
        for (int s = 0; s < n; ++s) {
            Grid g = {0};
            if (grid_load(&pak, s, &g) != 0) { printf("%s: level %d has no grid\n", argv[a], s + 1); return 1; }
            tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
            tm_new_progress(&G.p);
            tm_start(&G, s, 7);
            int lost = rotor_parts_lost(g.cells, g.w, g.h);
            if (lost) { printf("%s: level %d: %d rotor parts not in a rotor (TM_ROTORS/TM_ROTOR_PARTS)\n", argv[a], s + 1, lost); ++broken; }
            ticks += run(g.cells, g.w, g.h, pak.index[s].flag, s, 60 * 10, 0, seen);
            grid_free(&g);
        }
        printf("%s: %d levels ran\n", argv[a], n);
        for (int t = 0; t < 256; ++t)
            if (seen[t] && !has_art(t)) { printf("    tile %3d: %d cells, no art (drawn as nothing)\n", t, seen[t]); ++nmiss; }
        if (nmiss) ++bad;
    }
    for (int i = 0; i < 2000; ++i) {
        int w = 1 + (int)(rnd() % 80), h = 1 + (int)(rnd() % 80), mode = (int)(rnd() % 3), enters;
        if (i % 50 == 0) w = 96, h = 96;            /* past TM_CELLS: must be refused, not overrun */
        for (int k = 0; k < w * h; ++k) {
            if (mode == 0) cells[k] = (uint8_t)rnd();
            else {
                uint32_t r = rnd() % 100;
                cells[k] = r < 35 ? 3 : r < 70 ? 0 : r < 85 ? 19 : known[rnd() % sizeof known];
                if (mode == 2 && r == 99) cells[k] = (uint8_t)rnd();
            }
        }
        enters = (int)(rnd() % 4);
        for (int e = 0; e < enters; ++e) cells[rnd() % (unsigned)(w * h)] = T_ENTER;
        ticks += run(cells, w, h, (int)(rnd() % 3) * 8, i % 600, 400, 1, 0);
    }
    printf("2000 random grids ran; %ld ticks in all, no crash\n", ticks);
    if (broken) return 1;
    return bad && getenv("STRICT") ? 1 : 0;
}
