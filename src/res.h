/* Runtime access to the APK art and data: the "res.pak" and "tables" data
 * entries (builder/totm_builder/assets.py).
 * Coordinates are reference stage units: x -240..240 right, y -180..180 up. */
#ifndef TOTM_RES_H
#define TOTM_RES_H
#include <stdint.h>

#define RES_FLAG_TINT 1        /* white/black art: colour effects recolour it */

typedef struct {
    char name[40];
    uint8_t pad, page, flags, res;     /* res: texels per stage unit (1 or 2) */
    uint16_t x, y, w, h;
    int16_t left, top;         /* box corner from the rotation centre, 1x, y down */
} ResSprite;

/* reference graphic effects as the project sets them (Set Graphics Effects). */
typedef struct { float color, brightness, ghost; } ResFx;

int res_open(const void *pak, uint32_t size);
/* Sprite by APK sprite name, -1 if none. */
int res_sprite(const char *name);
const ResSprite *res_sprite_at(int index);
/* The font sprite hm_<codepoint> (builder/totm_builder/lang_art.py), -1 if none; memoised. */
int res_glyph(unsigned ch);
#define RES_PAGE_BYTES (512u * 512u / 2u)   /* T4 */
const void *res_page(int page);
const uint32_t *res_palette(void);        /* 16 x RGBA8888, 16-byte aligned */
int res_page_count(void);

/* reference colour/brightness/ghost on art drawn white: the vertex colour. */
uint32_t res_fx_tint(ResFx fx, int tintable);
/* A pen colour (0xRRGGBB) with reference pen transparency 0..100. */
uint32_t res_pen_rgba(uint32_t rgb, float transparency);

/* The font glyphs, the strings and the full-colour pictures (resdata.h)
 * from the "tables" entry; 0 when bad. */
#include "resdata.h"
int res_open_tables(const void *blob, uint32_t size);
/* Stage units to PSP pixels: the 480x360 stage scaled to 272 rows,
 * centred (362 px wide); x beyond +-240 still maps (wide layouts). */
#define RES_SCALE (272.0f / 360.0f)
/* half the visible stage width on the 16:9 PSP screen (reference: 240) */
#define RES_HALF_W (240.0f / RES_SCALE)
static inline float res_sx(float x) { return 240.0f + x * RES_SCALE; }
static inline float res_sy(float y) { return 136.0f - y * RES_SCALE; }
#endif
