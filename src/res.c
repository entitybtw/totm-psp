#include "res.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "sfx.h"

static const uint8_t *base;
static const ResSprite *sprites;
static const uint8_t *pages;
static const uint32_t *palette;
static uint32_t n_sprites, n_pages;

/* A small open-addressed hash of name -> sprite index. */
#define HASH_SIZE 16384   /* > 2x the sprites */
static int16_t hash_tab[HASH_SIZE];

static uint32_t hash_name(const char *name)
{
    uint32_t h = 2166136261u;
    while (*name) h = (h ^ (uint8_t)*name++) * 16777619u;
    return h;
}

/* res_glyph's memo: the text paths draw every character every frame, and a name built
 * with snprintf plus a hash probe per glyph was a large part of a menu frame. Codepoints
 * below GLYPH_DIRECT are a table (index + 1, 0 = no glyph); the rest a direct-mapped cache. */
#define GLYPH_DIRECT 0x3000u
#define GLYPH_CACHE 512u
static int16_t glyph_direct[GLYPH_DIRECT];
static uint32_t glyph_ch[GLYPH_CACHE];
static int16_t glyph_ix[GLYPH_CACHE];

int res_open(const void *pak, uint32_t size)
{
    uint32_t i, off;
    base = pak;
    if (size < 16 || memcmp(base, "RESPAK3", 8)) return 0;
    memcpy(&n_sprites, base + 8, 4);
    memcpy(&n_pages, base + 12, 4);
    if (n_sprites >= HASH_SIZE / 2 || n_pages > size / RES_PAGE_BYTES) return 0;
    sprites = (const ResSprite *)(base + 16);
    off = 16 + n_sprites * sizeof(ResSprite);
    off = (off + 63) & ~63u;
    palette = (const uint32_t *)(base + off);
    off += 64;
    off = (off + 63) & ~63u;
    pages = base + off;
    if (off > size || n_pages * RES_PAGE_BYTES > size - off) return 0;
    memset(hash_tab, 0xff, sizeof hash_tab);
    memset(glyph_direct, 0xff, sizeof glyph_direct);   /* -1: not looked up yet */
    memset(glyph_ch, 0, sizeof glyph_ch);
    for (i = 0; i < n_sprites; ++i) {
        uint32_t h = hash_name(sprites[i].name) & (HASH_SIZE - 1);
        while (hash_tab[h] >= 0) {
            if (!strcmp(sprites[hash_tab[h]].name, sprites[i].name)) break;
            h = (h + 1) & (HASH_SIZE - 1);
        }
        if (hash_tab[h] < 0) hash_tab[h] = (int16_t)i;   /* the first of a name wins */
    }
    return 1;
}

#ifdef TOTM_USAGE
static char missed[256][40];
static int n_missed;
static void note_miss(const char *name)
{
    int i;
    for (i = 0; i < n_missed; ++i)
        if (!strcmp(missed[i], name)) return;
    if (n_missed < 256) {
        strncpy(missed[n_missed], name, sizeof missed[0] - 1);
        n_missed++;
    }
}
#endif

int res_sprite(const char *name)
{
    uint32_t h;
    if (!name) return -1;
    h = hash_name(name) & (HASH_SIZE - 1);
    while (hash_tab[h] >= 0) {
        if (!strcmp(sprites[hash_tab[h]].name, name)) return hash_tab[h];
        h = (h + 1) & (HASH_SIZE - 1);
    }
#ifdef TOTM_USAGE
    note_miss(name);
#endif
    return -1;
}

static int glyph_lookup(unsigned ch)
{
    char name[16];
    snprintf(name, sizeof name, "hm_%u", ch);
    return res_sprite(name);
}

int res_glyph(unsigned ch)
{
    unsigned slot;
    if (ch < GLYPH_DIRECT) {
        if (glyph_direct[ch] < 0) glyph_direct[ch] = (int16_t)(glyph_lookup(ch) + 1);
        return glyph_direct[ch] - 1;
    }
    slot = (ch * 2654435761u) >> 23 & (GLYPH_CACHE - 1);
    if (glyph_ch[slot] != ch) { glyph_ch[slot] = ch; glyph_ix[slot] = (int16_t)glyph_lookup(ch); }
    return glyph_ix[slot];
}

#ifdef TOTM_USAGE
static uint8_t used_c[8192];
#endif
const ResSprite *res_sprite_at(int i)
{
#ifdef TOTM_USAGE
    if (i >= 0 && i < 8192) used_c[i] = 1;
#endif
    return i >= 0 && (uint32_t)i < n_sprites ? &sprites[i] : 0;
}

const void *res_page(int p) { return p >= 0 && (uint32_t)p < n_pages ? pages + (uint32_t)p * RES_PAGE_BYTES : 0; }
const uint32_t *res_palette(void) { return palette; }
int res_page_count(void) { return (int)n_pages; }

#ifdef TOTM_USAGE
#include <stdio.h>
#include <pspiofilemgr.h>
void res_usage_dump(void)
{
    uint32_t i;
    char b[96];
    for (i = 0; i < n_sprites && i < 8192; ++i)
        if (used_c[i]) {
            int n = snprintf(b, sizeof b, "USE C %s\n", sprites[i].name);
            sceIoDevctl("emulator:", 2, b, n, 0, 0);
        }
    for (i = 0; i < (uint32_t)n_missed; ++i) {
        int n = snprintf(b, sizeof b, "MISS C %s\n", missed[i]);
        sceIoDevctl("emulator:", 2, b, n, 0, 0);
    }
}
#endif

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* the reference runtime's shader: hue += color/200 (on HSV), then rgb += brightness/100,
 * alpha *= 1 - ghost/100. Art stored white takes the tint. */
static uint32_t fx_tint(ResFx fx, int tintable);

/* the stamps run of a few looks: the last one is kept */
uint32_t res_fx_tint(ResFx fx, int tintable)
{
    static ResFx last_fx;
    static int last_t = -1;
    static uint32_t last;
    tintable = !!tintable;
    if (tintable != last_t || fx.color != last_fx.color || fx.brightness != last_fx.brightness ||
        fx.ghost != last_fx.ghost) {
        last = fx_tint(fx, tintable);
        last_fx = fx; last_t = tintable;
    }
    return last;
}

static uint32_t fx_tint(ResFx fx, int tintable)
{
    float r = 1, g = 1, b = 1, a, br = fx.brightness / 100.0f;
    if (tintable) {
        float h = fmodf(fx.color / 200.0f, 1.0f), f;
        int i;
        if (h < 0) h += 1.0f;
        h *= 6.0f; i = (int)h; f = h - i;
        switch (i % 6) {
        case 0: r = 1; g = f; b = 0; break;
        case 1: r = 1 - f; g = 1; b = 0; break;
        case 2: r = 0; g = 1; b = f; break;
        case 3: r = 0; g = 1 - f; b = 1; break;
        case 4: r = f; g = 0; b = 1; break;
        default: r = 1; g = 0; b = 1 - f; break;
        }
        r = clamp01(r + br); g = clamp01(g + br); b = clamp01(b + br);
    } else if (br < 0) {
        r = g = b = clamp01(1 + br);
    }
    a = clamp01(1.0f - fx.ghost / 100.0f);
    return ((uint32_t)(a * 255) << 24) | ((uint32_t)(b * 255) << 16) |
           ((uint32_t)(g * 255) << 8) | (uint32_t)(r * 255);
}

uint32_t res_pen_rgba(uint32_t rgb, float transparency)
{
    float a = clamp01(1.0f - transparency / 100.0f);
    return ((uint32_t)(a * 255) << 24) | ((rgb & 0xff) << 16) | (rgb & 0xff00) | ((rgb >> 16) & 0xff);
}

/* ---- the "tables" and "sfx" data entries (builder/totm_builder/assets.py):
 * u32 counts, strings as u32 length + bytes + NUL padded to 4 (length
 * 0xffffffff = NULL), pixel and sample data at 16-aligned offsets */

const ResGlyph *res_glyphs; int res_glyph_count;
const char *const *res_lang_codes; int res_lang_count;
const char *const *res_str_keys; int res_str_count;
const char *const *res_strs;
const ResImage *res_images; int res_image_count;
const SfxClip *sfx_clips; int sfx_count;

typedef struct { const uint8_t *p, *start, *end; int bad; } Reader;

static uint32_t rd_u32(Reader *r)
{
    uint32_t v = 0;
    if (r->bad || r->end - r->p < 4) { r->bad = 1; return 0; }
    memcpy(&v, r->p, 4);
    r->p += 4;
    return v;
}

static const char *rd_str(Reader *r)
{
    uint32_t n = rd_u32(r);
    const char *s;
    if (n == 0xffffffffu || r->bad) return 0;
    if ((uint32_t)(r->end - r->p) < n + 1 || r->p[n]) { r->bad = 1; return 0; }
    s = (const char *)r->p;
    r->p += (n + 4) & ~3u;
    if (r->p > r->end) r->bad = 1;
    return s;
}

/* count items of size bytes each, or 0 (and bad) when count is absurd */
static void *rd_array(Reader *r, uint32_t count, size_t size)
{
    if (r->bad || count > (uint32_t)(r->end - r->start)) { r->bad = 1; return 0; }
    return calloc(count ? count : 1, size);
}

static const void *rd_at(Reader *r, uint32_t offset, uint32_t bytes)
{
    if (offset > (uint32_t)(r->end - r->start) || bytes > (uint32_t)(r->end - r->start) - offset || (offset & 15)) {
        r->bad = 1;
        return 0;
    }
    return r->start + offset;
}

int res_open_tables(const void *blob, uint32_t size)
{
    Reader r = {blob, blob, (const uint8_t *)blob + size, 0};
    ResGlyph *glyphs; const char **codes, **keys, **strs; ResImage *images;
    uint32_t i, j, n;
    if (size < 4 || memcmp(blob, "TBL2", 4)) return 0;
    r.p += 4;
    n = rd_u32(&r);
    glyphs = rd_array(&r, n, sizeof *glyphs);
    for (i = 0; glyphs && i < n && !r.bad; ++i) {
        glyphs[i].code = (unsigned short)rd_u32(&r);
        glyphs[i].adv = (unsigned char)rd_u32(&r);
    }
    res_glyphs = glyphs; res_glyph_count = (int)n;
    n = rd_u32(&r);
    codes = rd_array(&r, n, sizeof *codes);
    for (i = 0; codes && i < n && !r.bad; ++i) codes[i] = rd_str(&r);
    res_lang_codes = codes; res_lang_count = (int)n;
    n = rd_u32(&r);
    keys = rd_array(&r, n, sizeof *keys);
    for (i = 0; keys && i < n && !r.bad; ++i) keys[i] = rd_str(&r);
    res_str_keys = keys; res_str_count = (int)n;
    n = (uint32_t)res_lang_count * (uint32_t)res_str_count;
    strs = rd_array(&r, n, sizeof *strs);
    for (i = 0; strs && i < n && !r.bad; ++i) strs[i] = rd_str(&r);
    res_strs = strs;
    n = rd_u32(&r);
    images = rd_array(&r, n, sizeof *images);
    for (i = 0; images && i < n && !r.bad; ++i) {
        images[i].name = rd_str(&r);
        images[i].w = (int)rd_u32(&r); images[i].h = (int)rd_u32(&r);
        images[i].tw = (int)rd_u32(&r); images[i].th = (int)rd_u32(&r);
        j = rd_u32(&r);
        images[i].px = rd_at(&r, j, (uint32_t)images[i].tw * (uint32_t)images[i].th * 4u);
    }
    res_images = images; res_image_count = (int)n;
    return !r.bad && res_lang_count > 0;
}

int sfx_open(const void *blob, unsigned size)
{
    Reader r = {blob, blob, (const uint8_t *)blob + size, 0};
    SfxClip *clips;
    uint32_t i, n, off;
    if (size < 4 || memcmp(blob, "SFX1", 4)) return 0;
    r.p += 4;
    n = rd_u32(&r);
    clips = rd_array(&r, n, sizeof *clips);
    for (i = 0; clips && i < n && !r.bad; ++i) {
        clips[i].name = rd_str(&r);
        clips[i].samples = rd_u32(&r);
        off = rd_u32(&r);
        clips[i].pcm = rd_at(&r, off, clips[i].samples * 2u);
    }
    sfx_clips = clips; sfx_count = (int)n;
    return !r.bad;
}

