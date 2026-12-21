/* gfx.c -- sceGu 2D renderer: batched atlas sprites, solid rects and the
 * game's own bitmap font.
 *
 * Everything is drawn in through-mode (GU_TRANSFORM_2D): screen pixels, no
 * matrices, no depth.  Culling stays disabled globally; a stale CULL_FACE
 * silently eats 2D quads [psp-developer: references/rendering.md].
 *
 * VRAM is a fixed layout, not a heap:
 *   5551 colour buffers   2 x 512*272*2 = 544 KB
 *   depth (allocated, unused)            272 KB
 *   sprite atlas 512x512 5551            512 KB
 *   font atlas   256x256 5551            128 KB
 *                                      = 1.46 MB of 2 MB
 *
 * Sprites are queued because a screen of the tomb is ~1000 quads: 1000
 * sceGuDrawArray calls per frame is the difference between 60 fps and 20.
 */
#include <pspkernel.h>
#include <pspgu.h>
#include <pspdisplay.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

#include "gfx.h"

/* `rot` is quarter turns clockwise (0..3), `flip` mirrors horizontally.  The
 * destination box is the un-rotated box; w and h swap for odd turns. */
static void gfx_sprite_ex(int sx, int sy, int sw, int sh,
                          float dx, float dy, float dw, float dh,
                          uint32_t color, int rot, int flip);

#ifdef GFX_DUMP
#ifndef DUMP_PATH
#define DUMP_PATH  "host0:/shot.raw"
#endif
#ifndef DUMP_DELAY
#define DUMP_DELAY 30
#endif
#ifndef DUMP_EVERY
#define DUMP_EVERY 0      /* >0: dump every Nth frame as host0:/shot_NNNN.raw */
#endif
#endif

#define BUF_WIDTH 512
#define SCR_W     480
#define SCR_H     272
#define FRAME_PX  (BUF_WIDTH * SCR_H)
#define FRAME_B   (FRAME_PX * 2)

#define TEX_W     512
#define TEX_H     512
#define FONT_W    256
#define FONT_H    256

#define VRAM_DRAW0  0
#define VRAM_DRAW1  (FRAME_B)
#define VRAM_DEPTH  (FRAME_B * 2)
#define VRAM_TILES  (FRAME_B * 3)
#define VRAM_FONT   (VRAM_TILES + TEX_W * TEX_H * 2)

/* Headroom for the biggest stage (64x81 cells all in view is not possible on
 * a 480x272 screen, but ~2000 quads is a safe ceiling). */
#define SPRITE_MAX 6144

/* Two display lists (vertices live in them too, sceGuGetMemory): the CPU
 * fills one while the GE may still draw the other (gfx_submit). */
static unsigned int __attribute__((aligned(16))) lists[2][131072];
static int list_i;
#define list (lists[list_i])
static void *draw_cur = (void *)VRAM_DRAW0;
static void *last_shown = (void *)VRAM_DRAW0;

static int  tiles_stride;
static int  font_stride;

static const GfxGlyph *font_glyphs;
static int font_nglyphs, font_ascent, font_cap, font_line;

/* The GE reads vertex fields in one fixed memory order: [uv][color][xyz].
 * A struct whose position comes first makes every primitive read garbage --
 * the frame then shows only the clear colour.  (Same trap written up in
 * MinionRush docs/PITFALLS.md: "Порядок вершин GE layout".)  All-float
 * positions: the GE packs attributes with no padding, so a struct with shorts
 * would have sizeof() larger than the packed vertex.
 *
 * The colour is NOT optional: GU_TFX_MODULATE multiplies the texel by the
 * vertex colour, and with no GU_COLOR attribute the GE uses its colour
 * register, which is zero -- every textured quad comes out solid black. */
typedef struct { float u, v; uint32_t c; float x, y, z; } TexVert;
typedef struct { uint32_t c; float x, y, z; } ColVert;

static TexVert sprite_buf[SPRITE_MAX];
static int     sprite_n;
static int     sprite_open;
static const void *sprite_texture;

/* ------------------------------------------------------------------ init */
void gfx_init(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_5551, (void *)VRAM_DRAW0, BUF_WIDTH);
    draw_cur = (void *)VRAM_DRAW0;
    sceGuDispBuffer(SCR_W, SCR_H, (void *)VRAM_DRAW1, BUF_WIDTH);
    sceGuDepthBuffer((void *)VRAM_DEPTH, BUF_WIDTH);
    sceGuOffset(2048 - SCR_W / 2, 2048 - SCR_H / 2);
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_FOG);
    sceGuDisable(GU_TEXTURE_2D);
    /* The art is transparent outside its shape (the corridor rim is a ring,
     * the coin is a ring, glyphs are cut out of their cells).  Without alpha
     * blending those render as solid coloured squares.  Blend is on for the
     * whole frame: opaque rects have alpha 255 and are unaffected. */
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuClearColor(0xff12121a);
    /* VRAM keeps whatever the previous program left there: clear BOTH colour
     * buffers before the display is switched on, or the first frames show
     * that leftover as coloured noise (real hardware only; PPSSPP zeroes it) */
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDrawBufferList(GU_PSM_5551, (void *)VRAM_DRAW1, BUF_WIDTH);
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDrawBufferList(GU_PSM_5551, (void *)VRAM_DRAW0, BUF_WIDTH);
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

#ifdef GFX_DUMP
/* Write the frame that was just shown as a raw 480x272 5551 file.  It is read
 * through the uncached mirror 0x04000000 because a CPU read of VRAM is stale;
 * this is the only honest way to see what the GE produced. */
static void gfx_dump_last(void)
{
    static int frames = 0;
    const uint16_t *src;
    FILE *f;
    int y;

    frames++;
    if (DUMP_EVERY) {
        char path[64];

        if (frames % DUMP_EVERY != 0)
            return;
        snprintf(path, sizeof(path), "host0:/shot_%04d.raw", frames);
        src = (const uint16_t *)(0x04000000 | (unsigned int)last_shown);
        f = fopen(path, "wb");
        if (!f)
            return;
        for (y = 0; y < SCR_H; y++)
            fwrite(src + (size_t)y * BUF_WIDTH, 2, SCR_W, f);
        fclose(f);
        return;
    }
    if (frames != DUMP_DELAY)
        return;
    src = (const uint16_t *)(0x04000000 | (unsigned int)last_shown);
    f = fopen(DUMP_PATH, "wb");
    if (!f)
        return;
    for (y = 0; y < SCR_H; y++)
        fwrite(src + (size_t)y * BUF_WIDTH, 2, SCR_W, f);
    fclose(f);
}
#endif

/* ---- split frame end (the reference build): gfx_submit kicks the list and
 * returns, so the CPU runs the next frame's logic while the GE draws;
 * gfx_present (called by the next gfx_begin_frame at the latest) waits for
 * the GE and shows the frame no sooner than `interval` vblanks after the
 * previous one (1 = 60 fps, 2 = 30 fps). */
static int submitted, present_interval = 1;
static unsigned int last_vcount;
GfxPerf gfx_perf;

void gfx_set_interval(int vblanks) { present_interval = vblanks < 1 ? 1 : vblanks; }

void gfx_submit(void)
{
    gfx_sprites_flush();
    gfx_perf.list_bytes = (unsigned)sceGuCheckList();
    sceGuFinish();
    submitted = 1;
}

void gfx_present(void)
{
    unsigned int t0, t1;
    if (!submitted) return;
    submitted = 0;
    t0 = sceKernelGetSystemTimeLow();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    t1 = sceKernelGetSystemTimeLow();
    /* a swap right at a vblank start: the buffer drawn next is no longer
     * being scanned out */
    do sceDisplayWaitVblankStart();
    while ((int)(sceDisplayGetVcount() - last_vcount) < present_interval);
    last_vcount = sceDisplayGetVcount();
    gfx_perf.ge_wait_us = t1 - t0;
    gfx_perf.vblank_wait_us = sceKernelGetSystemTimeLow() - t1;
    last_shown = draw_cur;
    draw_cur = sceGuSwapBuffers();
#ifdef GFX_DUMP
    gfx_dump_last();
#endif
}

void gfx_begin_frame(void)
{
    gfx_present();
    gfx_perf.draws = gfx_perf.verts = 0;
    list_i ^= 1;
    sceGuStart(GU_DIRECT, list);
    sceGuClear(GU_COLOR_BUFFER_BIT);
}

void gfx_end_frame(void)
{
    void *next;

    gfx_sprites_flush();
    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
    sceDisplayWaitVblankStart();
    last_shown = draw_cur;
    next = sceGuSwapBuffers();       /* returns the new DRAW buffer */
    draw_cur = next;

#ifdef GFX_DUMP
    gfx_dump_last();
#endif
}

/* ------------------------------------------------------------- textures */
static void upload(uint16_t *dst, int stride, const uint8_t *rgba, int w, int h)
{
    int x, y;

    for (y = 0; y < h; y++) {
        const uint8_t *s = rgba + (size_t)y * w * 4;
        uint16_t *d = dst + (size_t)y * stride;
        for (x = 0; x < w; x++, s += 4) {
            /* 5551: bits 0-4 R, 5-9 G, 10-14 B, 15 A */
            d[x] = (uint16_t)((s[0] >> 3) | ((s[1] >> 3) << 5) |
                              ((s[2] >> 3) << 10) |
                              ((s[3] >= 128 ? 1u : 0u) << 15));
        }
        for (x = w; x < stride; x++)
            d[x] = 0;
    }
}

void gfx_load_tiles(const uint8_t *rgba, int w, int h)
{
    tiles_stride = (w + 15) & ~15;
    upload((uint16_t *)(0x04000000 | VRAM_TILES), tiles_stride, rgba, w, h);
    sceKernelDcacheWritebackAll();
}

void gfx_load_font(const uint8_t *rgba, int w, int h)
{
    font_stride = (w + 15) & ~15;
    upload((uint16_t *)(0x04000000 | VRAM_FONT), font_stride, rgba, w, h);
    sceKernelDcacheWritebackAll();
}

/* ---------------------------------------------------------------- draw */
static void tex_state(unsigned int vram, int stride, int h)
{
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5551, 0, 0, GU_FALSE);
    sceGuTexImage(0, stride, h, stride, (void *)(0x04000000 | vram));
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    /* UVs are TEXEL coordinates, not normalised: the GE computes
     *     texel = uv * TexScale + TexOffset
     * so TexScale must be 1/size.  sceGuInit() also leaves the scale at
     * zero, which collapses every uv onto texel 0 (a flat colour block) --
     * the trap written up as B38 in MinionRush docs/PITFALLS.md. */
    sceGuTexScale(1.0f / (float)stride, 1.0f / (float)h);
    sceGuTexOffset(0.0f, 0.0f);
    /* The GE caches texels by address; after another texture was bound the
     * real hardware can sample stale data (PPSSPP does not show this). */
    sceGuTexFlush();
}

/* Corners are queued in the source order TL, TR, BL, BR: a triangle strip of
 * those four is the quad, and a rotation or a flip just moves which source
 * corner each destination corner samples. */
static void push_corner(float u, float v, float x, float y, uint32_t c)
{
    if (sprite_n >= SPRITE_MAX)
        return;
    sprite_buf[sprite_n].u = u;
    sprite_buf[sprite_n].v = v;
    sprite_buf[sprite_n].c = c;
    sprite_buf[sprite_n].x = x;
    sprite_buf[sprite_n].y = y;
    sprite_buf[sprite_n].z = 0.0f;
    sprite_n++;
}

void gfx_sprites_begin(void)
{
    /* The queue is already drained by gfx_end_frame; just make sure the
     * caller's first sprite lands in an empty buffer. */
    if (!sprite_open) {
        sprite_n = 0;
        sprite_open = 1;
    }
}

void gfx_sprite_texture(const void *pixels)
{
    if (sprite_texture == pixels) return;
    gfx_sprites_flush();
    sprite_texture = pixels;
}

void gfx_sprite(int sx, int sy, int sw, int sh,
                float dx, float dy, float dw, float dh, uint32_t color)
{
    gfx_sprite_ex(sx, sy, sw, sh, dx, dy, dw, dh, color, 0, 0);
}

void gfx_sprite_angle(int sx, int sy, int sw, int sh, float x, float y,
                      float w, float h, float cx, float cy, float angle,
                      uint32_t color)
{
    float c = cosf(angle), s = sinf(angle);
    float xx[4] = {x, x + w, x, x + w};
    float yy[4] = {y, y, y + h, y + h};
    float u[4] = {sx, sx + sw, sx, sx + sw};
    float v[4] = {sy, sy, sy + sh, sy + sh};
    static const int order[6] = {0, 1, 2, 2, 1, 3};
    int i;
    if (sw <= 0 || sh <= 0) return;
    if (!sprite_open) { sprite_n = 0; sprite_open = 1; }
    if (sprite_n + 6 > SPRITE_MAX) gfx_sprites_flush();
    sprite_open = 1;
    for (i = 0; i < 6; i++) {
        int j = order[i];
        float dx = xx[j] - cx, dy = yy[j] - cy;
        push_corner(u[j], v[j], cx + dx * c - dy * s,
                    cy + dx * s + dy * c, color);
    }
}

static void gfx_sprite_ex(int sx, int sy, int sw, int sh,
                          float dx, float dy, float dw, float dh,
                          uint32_t color, int rot, int flip)
{
    float u0, v0, u1, v1;
    float uu[4], vv[4], xs[4], ys[4];
    float t;

    if (sw <= 0 || sh <= 0)
        return;
    if (!sprite_open) {
        sprite_n = 0;
        sprite_open = 1;
    }
    if (sprite_n + 6 > SPRITE_MAX)
        gfx_sprites_flush();
    sprite_open = 1;

    u0 = (float)sx; v0 = (float)sy;
    u1 = (float)(sx + sw); v1 = (float)(sy + sh);

    rot &= 3;
    if (rot & 1) {                      /* a quarter turn swaps the box sides */
        dx += (dw - dh) * 0.5f;
        dy += (dh - dw) * 0.5f;
        t = dw; dw = dh; dh = t;
    }

    xs[0] = dx;      ys[0] = dy;        /* TL */
    xs[1] = dx + dw; ys[1] = dy;        /* TR */
    xs[2] = dx;      ys[2] = dy + dh;   /* BL */
    xs[3] = dx + dw; ys[3] = dy + dh;   /* BR */

    uu[0] = u0; vv[0] = v0;             /* TL */
    uu[1] = u1; vv[1] = v0;             /* TR */
    uu[2] = u0; vv[2] = v1;             /* BL */
    uu[3] = u1; vv[3] = v1;             /* BR */

    if (flip) {
        t = uu[0]; uu[0] = uu[1]; uu[1] = t;
        t = uu[2]; uu[2] = uu[3]; uu[3] = t;
    }
    /* Rotating the picture clockwise by k quarter turns: the corner that
     * lands top-left is the source corner k steps counter-clockwise round. */
    if (rot == 1) {                     /* TL<-BL  TR<-TL  BR<-TR  BL<-BR */
        u0 = uu[0]; v0 = vv[0];
        uu[0] = uu[2]; vv[0] = vv[2];
        uu[2] = uu[3]; vv[2] = vv[3];
        uu[3] = uu[1]; vv[3] = vv[1];
        uu[1] = u0;    vv[1] = v0;
    } else if (rot == 2) {              /* TL<-BR  TR<-BL  BR<-TL  BL<-TR */
        u0 = uu[0]; v0 = vv[0];
        uu[0] = uu[3]; vv[0] = vv[3];
        uu[3] = u0;    vv[3] = v0;
        u0 = uu[1]; v0 = vv[1];
        uu[1] = uu[2]; vv[1] = vv[2];
        uu[2] = u0;    vv[2] = v0;
    } else if (rot == 3) {              /* TL<-TR  TR<-BR  BR<-BL  BL<-TL */
        u0 = uu[0]; v0 = vv[0];
        uu[0] = uu[1]; vv[0] = vv[1];
        uu[1] = uu[3]; vv[1] = vv[3];
        uu[3] = uu[2]; vv[3] = vv[2];
        uu[2] = u0;    vv[2] = v0;
    }

    push_corner(uu[0], vv[0], xs[0], ys[0], color);
    push_corner(uu[1], vv[1], xs[1], ys[1], color);
    push_corner(uu[2], vv[2], xs[2], ys[2], color);
    push_corner(uu[2], vv[2], xs[2], ys[2], color);
    push_corner(uu[1], vv[1], xs[1], ys[1], color);
    push_corner(uu[3], vv[3], xs[3], ys[3], color);
}

void gfx_sprites_flush(void)
{
    TexVert *v;

    if (!sprite_open || sprite_n == 0) {
        sprite_open = 0;
        sprite_n = 0;
        return;
    }
    if (sprite_texture) {
        sceGuEnable(GU_TEXTURE_2D);
        sceGuTexMode(GU_PSM_5551, 0, 0, GU_FALSE);
        sceGuTexImage(0, 512, 512, 512, sprite_texture);
        sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
        sceGuTexFilter(GU_NEAREST, GU_NEAREST);
        sceGuTexWrap(GU_CLAMP, GU_CLAMP);
        sceGuTexScale(1.0f / 512.0f, 1.0f / 512.0f);
        sceGuTexOffset(0.0f, 0.0f);
        sceGuTexFlush();
    } else {
        tex_state(VRAM_TILES, tiles_stride, TEX_H);
    }
    v = (TexVert *)sceGuGetMemory(sprite_n * sizeof(TexVert));
    memcpy(v, sprite_buf, sprite_n * sizeof(TexVert));
    sceGuDrawArray(GU_TRIANGLES,
                   GU_TEXTURE_32BITF | GU_COLOR_8888 |
                   GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   sprite_n, NULL, v);
    gfx_perf.draws++; gfx_perf.verts += sprite_n;
    sprite_n = 0;
    sprite_open = 0;
}

void gfx_rect(float x, float y, float w, float h, uint32_t color)
{
    ColVert *v;

    gfx_sprites_flush();
    sceGuDisable(GU_TEXTURE_2D);
    v = (ColVert *)sceGuGetMemory(2 * sizeof(ColVert));
    v[0].c = color;
    v[0].x = x;       v[0].y = y;       v[0].z = 0;
    v[1].c = color;
    v[1].x = x + w;   v[1].y = y + h;   v[1].z = 0;
    sceGuDrawArray(GU_SPRITES,
                   GU_VERTEX_32BITF | GU_COLOR_8888 | GU_TRANSFORM_2D,
                   2, NULL, v);
    gfx_perf.draws++; gfx_perf.verts += 2;
}


/* ----------------------------------------------------------------- font */
void gfx_font_set(const GfxGlyph *glyphs, int n, int ascent, int cap, int line)
{
    font_glyphs = glyphs;
    font_nglyphs = n;
    font_ascent = ascent > 0 ? ascent : 16;
    font_cap = cap > 0 ? cap : font_ascent;
    font_line = line > 0 ? line : font_ascent + 6;
}

int gfx_font_ascent(void) { return font_ascent; }

static const GfxGlyph *glyph_of(uint32_t cp)
{
    int lo = 0, hi = font_nglyphs - 1;

    /* The packer writes glyphs sorted by code point. */
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (font_glyphs[mid].cp == cp)
            return &font_glyphs[mid];
        if (font_glyphs[mid].cp < cp)
            lo = mid + 1;
        else
            hi = mid - 1;
    }
    return NULL;
}

/* UTF-8: only enough to read the 1-2 byte forms the UI needs (Cyrillic is
 * two bytes), plus three-byte forms for safety. */
static uint32_t utf8_next(const char **ps)
{
    const unsigned char *s = (const unsigned char *)*ps;
    uint32_t cp;
    int extra;

    if (s[0] < 0x80) {
        (*ps)++;
        return s[0];
    }
    if ((s[0] & 0xe0) == 0xc0) { cp = s[0] & 0x1fu; extra = 1; }
    else if ((s[0] & 0xf0) == 0xe0) { cp = s[0] & 0x0fu; extra = 2; }
    else if ((s[0] & 0xf8) == 0xf0) { cp = s[0] & 0x07u; extra = 3; }
    else { (*ps)++; return '?'; }

    (*ps)++;
    while (extra-- > 0) {
        if ((s[1] & 0xc0) != 0x80)
            return '?';
        cp = (cp << 6) | (s[1] & 0x3fu);
        s++;
        (*ps)++;
    }
    return cp;
}

/* CJK glyphs are baked at twice the Latin scale (builder/totm_builder/color/
 * extract.py) so they stay readable at 1 px a font pixel; at scale 2+ they go
 * back to half, as TotM's ui.c cjk_k, so a line keeps its height */
static float text_scale_k(uint32_t cp, int scale)
{
    return cp >= 0x1100u && scale >= 2 ? 0.5f : 1.0f;
}

void gfx_text_zoom(float x, float y, const char *utf8, uint32_t color, int scale,
                   float zoom, float cx, float cy)
{
    const char *s = utf8;

    if (scale < 1) scale = 1;
    if (!font_glyphs) return;
    gfx_sprites_flush();
    tex_state(VRAM_FONT, font_stride, FONT_H);

    for (;;) {
        uint32_t cp = utf8_next(&s);
        const GfxGlyph *g;
        float k, sx;

        if (cp == 0)
            break;
        if (cp == '\n') {
            y += (float)(font_line * scale);
            continue;
        }
        k = text_scale_k(cp, scale);
        sx = (float)scale * k;
        g = glyph_of(cp);
        if (!g) {
            x += (float)(font_ascent * scale) * k / 2;   /* keep words apart */
            continue;
        }
        if (g->w && g->h) {
            /* Font quads go through the same queue, but the atlas differs.
             * Flush first so each draw call uses one texture. */
            {
                TexVert *v = (TexVert *)sceGuGetMemory(4 * sizeof(TexVert));
                float gx = x + (float)g->ox * sx;
                float gy = y + (float)(font_ascent * scale) - (float)g->oy * sx;
                float gw = (float)g->w * sx;
                float gh = (float)g->h * sx;
                if (zoom != 1.0f) {
                    float x0 = floorf(240.0f + (gx - cx) * zoom + 0.5f);
                    float y0 = floorf(136.0f + (gy - cy) * zoom + 0.5f);
                    float x1 = floorf(240.0f + (gx + gw - cx) * zoom + 0.5f);
                    float y1 = floorf(136.0f + (gy + gh - cy) * zoom + 0.5f);
                    if (x1 <= x0) x1 = x0 + 1;
                    if (y1 <= y0) y1 = y0 + 1;
                    gx = x0; gy = y0; gw = x1 - x0; gh = y1 - y0;
                }
                v[0].u = (float)g->x;             v[0].v = (float)g->y;
                v[1].u = (float)(g->x + g->w);     v[1].v = (float)g->y;
                v[2].u = (float)g->x;             v[2].v = (float)(g->y + g->h);
                v[3].u = (float)(g->x + g->w);     v[3].v = (float)(g->y + g->h);
                v[0].x = gx;      v[0].y = gy;      v[0].z = 0;
                v[1].x = gx + gw; v[1].y = gy;      v[1].z = 0;
                v[2].x = gx;      v[2].y = gy + gh; v[2].z = 0;
                v[3].x = gx + gw; v[3].y = gy + gh; v[3].z = 0;
                v[0].c = v[1].c = v[2].c = v[3].c = color;
                sceGuDrawArray(GU_TRIANGLE_STRIP,
                               GU_TEXTURE_32BITF | GU_COLOR_8888 |
                               GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                               4, NULL, v);
            }
        }
        x += (float)g->adv * sx;
    }
}

void gfx_text(float x, float y, const char *utf8, uint32_t color, int scale)
{
    gfx_text_zoom(x, y, utf8, color, scale, 1.0f, 240.0f, 136.0f);
}

int gfx_text_width(const char *utf8, int scale)
{
    const char *s = utf8;
    float w = 0, best = 0;

    if (scale < 1) scale = 1;
    if (!font_glyphs)
        return 0;
    for (;;) {
        uint32_t cp = utf8_next(&s);
        if (cp == 0)
            break;
        if (cp == '\n') {
            if (w > best) best = w;
            w = 0;
            continue;
        }
        {
            const GfxGlyph *g = glyph_of(cp);
            float k = text_scale_k(cp, scale);
            w += (float)(g ? g->adv : font_ascent / 2) * scale * k;
        }
    }
    return (int)(w > best ? w : best);
}

#if defined TOTM_BOOT_TEST || defined COLOR_BOOT_TEST
void gfx_shot(const char *name)
{
    void *top; int width, format, y;
    SceUID fd;
    char path[64];
    gfx_present();               /* the frame just drawn, not the one before */
    sceDisplayGetFrameBuf(&top, &width, &format, PSP_DISPLAY_SETBUF_IMMEDIATE);
    if (!top) return;
    snprintf(path, sizeof path, "host0:/%s.raw", name);
    fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0) return;
    sceIoWrite(fd, &format, 4);
    for (y = 0; y < 272; ++y)
        sceIoWrite(fd, (char *)((uintptr_t)top | 0x40000000u) + (size_t)y * width * (format == 3 ? 4 : 2),
                   480 * (format == 3 ? 4 : 2));
    sceIoClose(fd);
}
#endif
