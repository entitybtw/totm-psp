#include "draw.h"
#include "res.h"
#include "resdata.h"
#include "platform/gfx.h"
#include <pspgu.h>
#include <pspkernel.h>
#include <math.h>
#include "platform/fastmath.h"
#include <string.h>

typedef struct { float u, v; uint32_t c; float x, y, z; } V;

#define MAX_V 8192
static int linear;
static V verts[MAX_V];
static int nv;
static int prim;                 /* GU_SPRITES or GU_TRIANGLES for the queued vertices */
static int cur_page = -1, bound_page = -1;

#define WHITE_U 509.5f
#define WHITE_V 509.5f

/* the palette with every coloured entry white (black and the alpha kept):
 * art drawn with it takes the vertex colour, like a Unity SpriteRenderer.color
 * on white art (the WebGL player's tints) */
static uint32_t silhouette_pal[16] __attribute__((aligned(16)));
static int silhouette, silhouette_ready;

static void state(void)
{
    sceGuEnable(GU_TEXTURE_2D);
    sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
    sceGuClutLoad(2, silhouette ? silhouette_pal : res_palette());   /* 16 entries = 2 blocks of 8 */
    sceGuTexMode(GU_PSM_T4, 0, 0, GU_FALSE);
    sceGuTexImage(0, 512, 512, 512, res_page(cur_page));
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    /* pixel art: no blur, no bleeding (linear only for art drawn turned) */
    if (linear) sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    else sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f / 512.0f, 1.0f / 512.0f);
    sceGuTexOffset(0.0f, 0.0f);
    /* the GE's texture cache keeps texels of the previous address */
    sceGuTexFlush();
    bound_page = cur_page;
}

/* draw only inside [l, r) x [t, b): PSPSDK's scissor takes x, y, width, height */
void dr_clip(int l, int t, int r, int b)
{
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (r > 480) r = 480;
    if (b > 272) b = 272;
    if (r < l) r = l;
    if (b < t) b = t;
    dr_flush();
    sceGuScissor(l, t, r - l, b - t);
}

void dr_flush(void)
{
    V *v;
    if (!nv) return;
    if (bound_page != cur_page) state();
    v = (V *)sceGuGetMemory(nv * (int)sizeof(V));
    memcpy(v, verts, (size_t)nv * sizeof(V));
    sceGuDrawArray(prim, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                   nv, 0, v);
    gfx_perf.draws++; gfx_perf.verts += (unsigned)nv;
    nv = 0;
}

void dr_invalidate(void) { dr_flush(); bound_page = -1; }

void dr_silhouette(int on)
{
    if (on == silhouette) return;
    dr_flush();
    if (on && !silhouette_ready) {
        const uint32_t *p = res_palette();
        int i;
        for (i = 0; i < 16; ++i)
            silhouette_pal[i] = (p[i] & 0xffffff) ? (p[i] & 0xff000000u) | 0xffffff : p[i];
        sceKernelDcacheWritebackRange(silhouette_pal, sizeof silhouette_pal);
        silhouette_ready = 1;
    }
    silhouette = on;
    bound_page = -1;
}


void dr_page(int page)
{
    if (page == cur_page) return;
    dr_flush();
    cur_page = page;
}

static void need(int p, int n)
{
    if (cur_page < 0) cur_page = 0;
    if (prim != p || nv + n > MAX_V) { dr_flush(); prim = p; }
}

/* the whole scene turned round the screen centre (GameController.ShakeGame
 * turns the game's transform): sprites and rectangles become two triangles */
static int scene_rot;
static float scene_co = 1, scene_si;

void dr_scene_rotation(float deg)
{
    dr_flush();
    scene_rot = deg != 0;
    scene_co = cosf(deg * 3.14159265f / 180);
    scene_si = sinf(deg * 3.14159265f / 180);
}

/* popups drawn larger: the point (zoom_cx, zoom_cy) goes to the screen
 * centre and everything is scaled zoom_k round it, before pixel snapping */
static float zoom_k = 1, zoom_cx = 240, zoom_cy = 136;

void dr_scene_zoom(float k, float cx, float cy) { zoom_k = k; zoom_cx = cx; zoom_cy = cy; }

static float ZX(float x) { return 240 + (x - zoom_cx) * zoom_k; }
static float ZY(float y) { return 136 + (y - zoom_cy) * zoom_k; }

static void put(float u, float v, uint32_t c, float x, float y)
{
    V *p = &verts[nv++];
    if (scene_rot && prim == GU_TRIANGLES) {
        float dx = x - 240, dy = y - 136;
        x = 240 + dx * scene_co - dy * scene_si;
        y = 136 + dx * scene_si + dy * scene_co;
    }
    p->u = u; p->v = v; p->c = c; p->x = x; p->y = y; p->z = 0;
}

/* an axis-aligned textured box as two triangles (turned by put) */
static void box_tris(float u0, float v0, float u1, float v1, uint32_t c, float x0, float y0, float x1, float y1)
{
    need(GU_TRIANGLES, 6);
    put(u0, v0, c, x0, y0); put(u1, v0, c, x1, y0); put(u0, v1, c, x0, y1);
    put(u0, v1, c, x0, y1); put(u1, v0, c, x1, y0); put(u1, v1, c, x1, y1);
}

void dr_sprite(int u, int v, int w, int h, float x, float y, float dw, float dh, uint32_t c)
{
    /* whole pixels: the same art never shimmers between frames */
    float x0 = fm_floorf(ZX(x) + 0.5f), y0 = fm_floorf(ZY(y) + 0.5f);
    float x1 = fm_floorf(ZX(x + dw) + 0.5f), y1 = fm_floorf(ZY(y + dh) + 0.5f);
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    if (scene_rot) { box_tris((float)u, (float)v, (float)(u + w), (float)(v + h), c, x0, y0, x1, y1); return; }
    {
        /* a sprite zoomed far past the screen (the title's 120x zoom): cut it
         * to the screen, the GE's 2D coordinates would overflow */
        float u0 = (float)u, v0 = (float)v, u1 = (float)(u + w), v1 = (float)(v + h);
        if (x1 <= 0 || y1 <= 0 || x0 >= 480 || y0 >= 272) return;
        if (x0 < -64 || x1 > 544 || y0 < -64 || y1 > 336) {
            float cx0 = fmaxf(x0, 0), cx1 = fminf(x1, 480), cy0 = fmaxf(y0, 0), cy1 = fminf(y1, 272);
            float su = (u1 - u0) / (x1 - x0), sv = (v1 - v0) / (y1 - y0);
            u1 = u0 + (cx1 - x0) * su; u0 += (cx0 - x0) * su;
            v1 = v0 + (cy1 - y0) * sv; v0 += (cy0 - y0) * sv;
            x0 = cx0; x1 = cx1; y0 = cy0; y1 = cy1;
        }
        need(GU_SPRITES, 2);
        put(u0, v0, c, x0, y0);
        put(u1, v1, c, x1, y1);
    }
}

void dr_rect(float x, float y, float w, float h, uint32_t c)
{
    if (w <= 0 || h <= 0) return;
    x = ZX(x); y = ZY(y); w *= zoom_k; h *= zoom_k;
    if (zoom_k != 1) {   /* popups: keep scaled solid edges on whole pixels */
        float x0 = fm_floorf(x + 0.5f), y0 = fm_floorf(y + 0.5f);
        float x1 = fm_floorf(x + w + 0.5f), y1 = fm_floorf(y + h + 0.5f);
        if (x1 <= x0) x1 = x0 + 1;
        if (y1 <= y0) y1 = y0 + 1;
        x = x0; y = y0; w = x1 - x0; h = y1 - y0;
    }
    if (scene_rot) { box_tris(WHITE_U, WHITE_V, WHITE_U + 1, WHITE_V + 1, c, x, y, x + w, y + h); return; }
    need(GU_SPRITES, 2);
    put(WHITE_U, WHITE_V, c, x, y);
    put(WHITE_U + 1, WHITE_V + 1, c, x + w, y + h);
}

/* a full-colour picture from its own ABGR texture (res_images), top-left at
 * (x, y), modulated by c; the reference page is bound again by the next draw */
void dr_image(const char *name, float x, float y, uint32_t c)
{
    int i;
    V *v;
    for (i = 0; i < res_image_count; ++i)
        if (!strcmp(res_images[i].name, name)) break;
    if (i == res_image_count) return;
    dr_flush();
    sceKernelDcacheWritebackRange(res_images[i].px, (unsigned)(res_images[i].tw * res_images[i].th * 4));
    sceGuTexMode(GU_PSM_8888, 0, 0, GU_FALSE);
    sceGuTexImage(0, res_images[i].tw, res_images[i].th, res_images[i].tw, res_images[i].px);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuTexFlush();
    x = ZX(x); y = ZY(y);
    v = (V *)sceGuGetMemory(2 * (int)sizeof(V));
    v[0].u = 0; v[0].v = 0; v[0].c = c; v[0].x = x; v[0].y = y; v[0].z = 0;
    v[1].u = (float)res_images[i].w; v[1].v = (float)res_images[i].h; v[1].c = c;
    v[1].x = x + res_images[i].w * zoom_k; v[1].y = y + res_images[i].h * zoom_k; v[1].z = 0;
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, 0, v);
    gfx_perf.draws++; gfx_perf.verts += 2;
    bound_page = -1;
}

void dr_quad(const float xs[4], const float ys[4], uint32_t c)
{
    static const int o[6] = {0, 1, 2, 2, 1, 3};
    int i;
    need(GU_TRIANGLES, 6);
    for (i = 0; i < 6; ++i) put(WHITE_U, WHITE_V, c, ZX(xs[o[i]]), ZY(ys[o[i]]));
}

void dr_sprite_rot(int u, int v, int w, int h, float x, float y, float dw, float dh,
                   float cx, float cy, float angle, uint32_t c)
{
    static const int o[6] = {0, 1, 2, 2, 1, 3};
    float co = cosf(angle), si = sinf(angle);
    x = ZX(x); y = ZY(y); cx = ZX(cx); cy = ZY(cy); dw *= zoom_k; dh *= zoom_k;
    float xx[4] = {x, x + dw, x, x + dw}, yy[4] = {y, y, y + dh, y + dh};
    float uu[4] = {(float)u, (float)(u + w), (float)u, (float)(u + w)};
    float vv[4] = {(float)v, (float)v, (float)(v + h), (float)(v + h)};
    int i;
    need(GU_TRIANGLES, 6);
    for (i = 0; i < 6; ++i) {
        int j = o[i];
        float dx = xx[j] - cx, dy = yy[j] - cy;
        put(uu[j], vv[j], c, cx + dx * co - dy * si, cy + dx * si + dy * co);
    }
}
