/* Invisible things check: arcade_view.c picks reference "Game UI" sprites by name
 * and silently skips a name that does not exist, so a wrong name = an
 * invisible mob or tile. This drives every Android stage (and an arcade run)
 * through the NumPlay rules, calls the real arcade_view.c draw every few
 * ticks with stubbed ui/gfx calls, and lists every sprite name asked for
 * that the reference does not have. Names file: one Game UI sprite name a line
 * (make test-view writes it from the reference). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/pak.h"
#include "arcade/inner.h"
#include "arcade/data.h"
#include "common/arcade_view.h"
#include "common/res.h"
/* the WebGL sprites (gates) go through the reference pak and draw.c: not drawn here */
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
#include "arcade_bot.h"

/* ---- sprite names */
static char **names;
static int n_names;
static char miss[256][48];
static int miss_count[256], miss_stage[256], n_miss, cur_stage;
static int asked;

static int cmp_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static int have(const char *n) { return bsearch(&n, names, (size_t)n_names, sizeof *names, cmp_name) != 0; }

/* quad_init probes the wall styles' variants <n>_Corner_*_<k> / <n>_Wall_*_<k>
 * up to the first one the APK lacks: a missing k > 1 is expected */
static int probed_variant(const char *n)
{
    const char *k = strrchr(n, '_');
    return n[0] >= '1' && n[0] <= '5' && n[1] == '_' && (strstr(n, "_Corner_") || strstr(n, "_Wall_"))
        && k && k[1] > '1' && k[1] <= '9' && !k[2];
}

static void record_miss(const char *n)
{
    if (probed_variant(n)) return;
    for (int i = 0; i < n_miss; ++i) if (!strcmp(miss[i], n)) { ++miss_count[i]; return; }
    if (n_miss < 256) { snprintf(miss[n_miss], 48, "%s", n); miss_count[n_miss] = 1; miss_stage[n_miss++] = cur_stage; }
}

/* ---- stubs of ui.h / gfx.h used by arcade_view.c */
/* mask.c: the worn APK mask's art is res.pak sprites, checked by the builder */
int mask_worn(void) { return 0; }
int mask_frames(int i, int anim) { (void)i; (void)anim; return 6; }
void mask_stamp(int i, int anim, int frame, float x, float y, float size, float direction, uint32_t rgb)
{ (void)i; (void)anim; (void)frame; (void)x; (void)y; (void)size; (void)direction; (void)rgb; }
/* arcade_view.c looks the wall-like sprites up once (look_sprite) */
int res_sprite(const char *n)
{
    char *const *e;
    ++asked;
    e = bsearch(&n, names, (size_t)n_names, sizeof *names, cmp_name);
    if (!e) { record_miss(n); return -1; }
    return (int)(e - names);
}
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
static int kinds[16], drawn_kinds[16];

static void draw(const Pak *pak, double zoom)
{
    for (int i = 0; i < TM_ACTORS; ++i) if (G.a[i].type) ++kinds[G.a[i].type & 15];
    arcade_view_draw_zoom(&G, pak, zoom);
}

static void load_names(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[128];
    if (!f) { perror(path); exit(1); }
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        names = realloc(names, sizeof *names * (size_t)(n_names + 1));
        names[n_names++] = strdup(line);
    }
    fclose(f);
    qsort(names, (size_t)n_names, sizeof *names, cmp_name);
}

int main(int argc, char **argv)
{
    Pak pak;
    int s, n;
    if (argc < 4) { fprintf(stderr, "usage: %s game.pak sections.bin names.txt\n", argv[0]); return 2; }
    if (pak_open(&pak, argv[1]) != 0) return 1;
    load_names(argv[3]);
    (void)drawn_kinds;
    n = (int)pak.hdr->n_levels;
    for (s = 0; s < n; ++s) {
        Grid g = {0};
        if (grid_load(&pak, s, &g) != 0) break;
        cur_stage = s + 1;
        tm_set_stage_source(g.cells, g.w, g.h, pak.index[s].flag);
        tm_new_progress(&G.p);
        tm_start(&G, s, 7);
        arcade_view_set_story(1, 5.0, G.x, G.y, 0);
        /* 25 s: the bot's moves where it finds a route, else a fixed cycle; a
         * draw every 3 ticks at map sizes 1 and 2 (more cells on screen) */
        for (int t = 0; t < 60 * 25 && G.alive && !G.ev_won; ++t) {
            int m = -1;
            if (tm_standing(&G)) m = (t / 20) % 4;
            tm_step(&G, m, false);
            if (t % 3 == 0) draw(&pak, 1 + (t / 3) % 2);
        }
        grid_free(&g);
    }
    /* the arcade: NumPlay's bot on the Android sections */
    {
        FILE *f = fopen(argv[2], "rb");
        static uint8_t blob[1 << 22];
        size_t len;
        if (!f) { perror(argv[2]); return 1; }
        len = fread(blob, 1, sizeof blob, f);
        fclose(f);
        if (!tm_load_sections(blob, (uint32_t)len)) { fprintf(stderr, "sections.bin bad\n"); return 1; }
        cur_stage = 0;
        arcade_view_set_story(0, 0, 0, 0, 0);
        for (uint32_t seed = 1; seed <= 6; ++seed) {
            tm_new_progress(&G.p);
            tm_start(&G, -1, seed);
            for (int t = 0; t < 60 * 120 && G.alive; ++t) {
                int m = -1;
                if (tm_standing(&G)) m = bot_arcade_move(&G, 150);
                tm_step(&G, m, false);
                if (t % 2 == 0) draw(&pak, 2);
            }
        }
    }
    printf("sprite lookups: %d; actor kinds seen (ticks drawn):", asked);
    for (int k = 1; k < 16; ++k) if (kinds[k]) printf(" %d:%d", k, kinds[k]);
    printf("\n");
    for (int i = 0; i < n_miss; ++i)
        printf("MISSING sprite \"%s\": %d lookups, first on stage %d (0 = arcade/mask)\n", miss[i], miss_count[i], miss_stage[i]);
    printf("%d missing sprite names\n", n_miss);
    return n_miss ? 1 : 0;
}
