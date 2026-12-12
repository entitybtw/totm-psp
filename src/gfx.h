/* gfx.h -- 2D renderer used by the game (sceGu, through-mode). */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

/* The GE takes vertex colours as 0xAABBGGRR, not RGB.  Writing 0xRRGGBB
 * silently swaps red and blue: a "dark blue" panel comes out brown, and a
 * gold accent comes out cyan. */
#define GFX_RGBA(r, g, b, a) \
    (((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | \
     ((uint32_t)(g) << 8) | (uint32_t)(r))
#define GFX_RGB(r, g, b) GFX_RGBA(r, g, b, 0xff)

void gfx_init(void);
void gfx_begin_frame(void);
void gfx_end_frame(void);
/* Pipelined frame end: gfx_submit starts the GE on the frame and returns;
 * gfx_present waits for it and swaps at a vblank, at least `interval`
 * vblanks after the last swap (gfx_set_interval: 1 = 60 fps, 2 = 30 fps).
 * gfx_begin_frame presents a submitted frame first. */
void gfx_submit(void);
void gfx_present(void);
void gfx_set_interval(int vblanks);
typedef struct {
    unsigned ge_wait_us, vblank_wait_us;   /* the last present's waits */
    unsigned draws, verts;                 /* this frame's draw calls so far */
    unsigned list_bytes;                   /* display list used by the last submit (of 512 KB) */
} GfxPerf;
extern GfxPerf gfx_perf;

/* Upload the level atlas (RGBA8888) into its fixed VRAM slot. */
void gfx_load_tiles(const uint8_t *rgba, int w, int h);
/* Upload the font atlas (RGBA8888, white ink) into its own slot. */
void gfx_load_font(const uint8_t *rgba, int w, int h);

/* Atlas sprites are queued and sent with a single draw call, because one
 * screen of the tomb is ~1000 quads and 1000 sceGuDrawArray calls per frame
 * is the difference between 60 fps and 20.
 *
 * The art is white ink + black outline on transparent; the vertex colour
 * multiplies the texel, so white becomes the tint and black stays black --
 * exactly how the original tints its masks. */
void gfx_sprites_begin(void);
void gfx_sprite(int sx, int sy, int sw, int sh,
                float dx, float dy, float dw, float dh, uint32_t color);
/* `rot` is quarter turns clockwise (0..3), `flip` mirrors horizontally.  The
 * destination box is the un-rotated box; w and h swap for odd turns. */
void gfx_sprite_ex(int sx, int sy, int sw, int sh,
                   float dx, float dy, float dw, float dh,
                   uint32_t color, int rot, int flip);
/* Rotate a textured rectangle about an arbitrary screen-space pivot. */
void gfx_sprite_angle(int sx, int sy, int sw, int sh, float x, float y,
                      float w, float h, float cx, float cy, float angle,
                      uint32_t color);
void gfx_sprites_flush(void);
/* Select a persistent, aligned 512x512 5551 texture in RAM; NULL restores
 * the gameplay atlas. The caller must write back the data cache first. */
void gfx_sprite_texture(const void *pixels);

void gfx_rect(float x, float y, float w, float h, uint32_t color);
void gfx_rect_blend(float x, float y, float w, float h, uint32_t color);

/* The game's own bitmap font, baked into the pak (ASCII + Cyrillic). */
typedef struct {
    uint32_t cp;
    uint16_t x, y, w, h;
    int8_t   ox;
    uint8_t  oy;
    uint8_t  adv;
} GfxGlyph;

void gfx_font_set(const GfxGlyph *glyphs, int n, int ascent, int cap, int line);
int  gfx_font_ascent(void);
int  gfx_font_line(void);

void gfx_text(float x, float y, const char *utf8, uint32_t color, int scale);
int  gfx_text_width(const char *utf8, int scale);
void gfx_text_center(float cx, float y, const char *utf8, uint32_t color,
                     int scale);

#endif
