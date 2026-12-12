/* pak.c -- open a game.pak and expose its sections.
 *
 * The PSP memory stick costs ~17 ms per sceIoOpen, so the whole file is read
 * once, either from the memory stick or straight from the copy embedded in the
 * EBOOT.  After that every lookup is an offset into that one buffer.
 */
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <string.h>
#include <malloc.h>

#include "pak.h"

static void *io_alloc(uint32_t n)
{
    /* 64-byte aligned so the GE can sample the atlas without a copy */
    return memalign(64, (n + 63) & ~63u);
}

int pak_open(Pak *p, const char *path)
{
    SceUID fd;
    SceIoStat st;

    memset(p, 0, sizeof(*p));
    if (sceIoGetstat(path, &st) < 0)
        return -1;
    if (st.st_size < (int)sizeof(PakHeader))
        return -1;

    fd = sceIoOpen(path, PSP_O_RDONLY, 0777);
    if (fd < 0)
        return -2;

    p->size = (uint32_t)st.st_size;
    p->data = (uint8_t *)io_alloc(p->size);
    if (!p->data) {
        sceIoClose(fd);
        return -3;
    }
    if (sceIoRead(fd, p->data, p->size) != (int)p->size) {
        sceIoClose(fd);
        free(p->data);
        p->data = NULL;
        return -4;
    }
    sceIoClose(fd);

    if (pak_open_mem(p, p->data, p->size) != 0) {
        free(p->data);
        p->data = NULL;
        return -1;
    }
    p->owned = 1;
    return 0;
}

int pak_open_mem(Pak *p, void *data, uint32_t size)
{
    PakHeader *h;

    p->data = (uint8_t *)data;
    p->size = size;
    /* Opening a buffer we were handed (the copy embedded in the EBOOT) must not
     * free it: the caller owns it, and the same bytes are opened again when a
     * menu switches titles.  Only pak_open(), which allocates, owns. */
    p->owned = 0;

    if (size < sizeof(PakHeader))
        return -1;
    if (memcmp(data, PAK_MAGIC, PAK_MAGIC_LEN) != 0)
        return -1;

    h = (PakHeader *)data;
    /* The 8-byte magic carries the format tag; the version word is the
     * layout contract, so check that and that every section fits the file. */
    if (h->version != PAK_VERSION)
        return -1;
    if (h->off_atlas + h->atlas_w * h->atlas_h * 4 > size)
        return -1;
    if (h->n_levels && (h->off_index + h->n_levels * sizeof(PakLevel) > size))
        return -1;
    if (h->n_glyphs && (h->off_font + h->n_glyphs * sizeof(PakGlyph) > size))
        return -1;
    if (h->font_w && (h->off_font_atlas + h->font_w * h->font_h * 4 > size))
        return -1;
    if (h->n_ui && (h->off_ui + h->n_ui * sizeof(PakAnim) > size))
        return -1;

    p->hdr    = h;
    p->index  = (PakLevel *)(p->data + h->off_index);
    p->cellmap = p->data + h->off_cellmap;
    p->rects  = (const PakRect *)(p->data + h->off_rects);

    /* The packer stores wall styles back to back, 12 parts each. */
    p->wall    = (const PakAnim *)(p->data + h->off_wall);
    p->spikes  = (const PakAnim *)(p->data + h->off_spikes);
    p->mspikes = (const PakAnim *)(p->data + h->off_mspikes);
    p->objs    = (const PakAnim *)(p->data + h->off_objs);
    p->ui      = (const PakAnim *)(p->data + h->off_ui);
    p->atlas_rgba = p->data + h->off_atlas;
    p->glyphs  = h->n_glyphs ? (const PakGlyph *)(p->data + h->off_font)
                             : NULL;
    p->font_rgba = h->font_w ? p->data + h->off_font_atlas : NULL;
    return 0;
}

int pak_peek(const void *data, uint32_t size, uint32_t *game_id,
             uint32_t *levels, uint32_t *goal)
{
    const PakHeader *h = (const PakHeader *)data;

    if (size < sizeof(PakHeader))
        return -1;
    if (memcmp(data, PAK_MAGIC, PAK_MAGIC_LEN) != 0)
        return -1;
    if (h->version != PAK_VERSION)
        return -1;
    if (game_id) *game_id = h->game_id;
    if (levels)  *levels  = h->n_levels;
    if (goal)    *goal    = h->goal;
    return 0;
}

void pak_close(Pak *p)
{
    if (p->owned)
        free(p->data);
    memset(p, 0, sizeof(*p));
}

/* Unpack one level's RLE stream into a fresh Grid. */
int grid_load(const Pak *p, int level, Grid *g)
{
    const PakLevel *e;
    const uint8_t *s;
    uint32_t left, out;
    int n;

    if (!p->index || level < 0 || (uint32_t)level >= p->hdr->n_levels)
        return -1;

    e = &p->index[level];
    n = e->w * e->h;
    if (n <= 0)
        return -1;

    g->cells = (uint8_t *)malloc((size_t)n);
    if (!g->cells)
        return -2;
    g->w = e->w;
    g->h = e->h;

    s = p->data + e->offset;
    left = e->size;
    out = 0;
    while (out < (uint32_t)n && left >= 2) {
        uint32_t run = s[0], val = s[1];
        if (run > (uint32_t)n - out)
            run = (uint32_t)n - out;
        memset(g->cells + out, (int)val, run);
        out += run;
        s += 2;
        left -= 2;
    }
    /* A truncated stream leaves the rest empty rather than drawing garbage. */
    while (out < (uint32_t)n)
        g->cells[out++] = 0;
    return 0;
}

void grid_free(Grid *g)
{
    free(g->cells);
    g->cells = NULL;
    g->w = g->h = 0;
}
