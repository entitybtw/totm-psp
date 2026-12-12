/* pak.h -- format of game.pak, produced by builder/totm_builder/totm_extract.py.
 *
 * Keep this in sync with the packer: the header is a flat array of uint32
 * after an 8-byte magic, and both sides index it by position.
 */
#ifndef PAK_H
#define PAK_H

#include <stdint.h>

#define PAK_MAGIC      "TOTMPK2"
#define PAK_MAGIC_LEN  8
#define PAK_VERSION    5

enum {
    GAME_TOM   = 1,
    GAME_COLOR = 2,
};

/* What a level cell means to the runner. */
enum {
    COLL_WALK  = 0,
    COLL_SOLID = 1,   /* stops a dash */
    COLL_STAR  = 2,
    COLL_ENT   = 3,
    COLL_EXIT  = 4,
    COLL_COIN  = 5,   /* dot or coin pickup */
    COLL_ICE   = 6,   /* breaks, the dash goes on */
    COLL_SPIKE = 7,   /* kills */
};

/* Object families, in pak order. */
enum {
    OBJ_DOT = 0, OBJ_COIN, OBJ_STAR, OBJ_EXIT, OBJ_PORTAL, OBJ_TRAMP,
    OBJ_CANNON, OBJ_ICE, OBJ_ROTOR, OBJ_FISH, OBJ_BAT, OBJ_WHEEL,
    OBJ_TEETH, OBJ_TIMER, OBJ_PLATFORM, OBJ_ADDICT, OBJ_FREEZE,
    OBJ_MAGNET, OBJ_BOOST, OBJ_SNAKE, OBJ_TRAP_SPIKES, OBJ_BULLET,
    OBJ_COUNT
};

/* Player animation blocks, in pak order. */
enum {
    PANIM_IDLE = 0, PANIM_RUN, PANIM_FLIGHT, PANIM_ARRIVE, PANIM_LONG,
    PANIM_COUNT
};

/* The menus' chrome, in pak order.  These are the game's own sprites (its
 * logo, its stars, its lock, its buttons), extracted like the rest of the
 * art -- the menus are made of what the title ships, not a look-alike. */
enum {
    UI_LOGO = 0, UI_PLATE, UI_STAR_BIG, UI_STAR_OFF, UI_STAR_SMALL, UI_LOCK,
    UI_COIN, UI_PLAY, UI_PAUSE, UI_RESTART, UI_BACK, UI_CLOSE, UI_ARROW,
    UI_MAP_SEL, UI_LEVEL_BACK, UI_LEVEL_BAR, UI_EXP_BACK, UI_EXP_FILL,
    UI_SETTINGS, UI_MUSIC_ON, UI_MUSIC_OFF, UI_SOUND_ON, UI_SOUND_OFF,
    UI_LANGUAGE, UI_SETTINGS_LINE,
    UI_BACKGROUND, UI_BUTTON, UI_BUTTON_HIGHLIGHTED,
    UI_MISSION_MAP, UI_MISSION_ARCADE, UI_MISSION_DOTS, UI_MISSION_STARS,
    UI_MISSION_NO_REVIVE, UI_MISSION_ALL_DOTS, UI_MISSION_SCORE, UI_MISSION_WHEEL,
    UI_HUB_MISSIONS, UI_HUB_CHEST,
    /* Original shop preview art: the first sixteen Char skins are the
     * purchasable masks, kept as separate pak UI roles. */
    UI_MASK_0, UI_MASK_1, UI_MASK_2, UI_MASK_3,
    UI_MASK_4, UI_MASK_5, UI_MASK_6, UI_MASK_7,
    UI_MASK_8, UI_MASK_9, UI_MASK_10, UI_MASK_11,
    UI_MASK_12, UI_MASK_13, UI_MASK_14, UI_MASK_15,
    UI_COUNT
};

/* Goal of a title: reach the exit, or paint every reachable cell. */
enum { GOAL_EXIT = 0, GOAL_PAINT = 1 };

#define PAK_MAX_WALL_STYLES 8

typedef struct {
    uint32_t offset;   /* absolute file offset of the RLE stream */
    uint32_t size;     /* RLE byte count                     */
    uint16_t w, h;
    uint8_t  flag;
} PakLevel;

/* One atlas rectangle, in atlas texels. */
typedef struct { uint16_t x, y, w, h; } PakRect;

/* An animation family: `count` consecutive rects starting at `first`. */
typedef struct { uint16_t first, count; } PakAnim;

/* One font glyph.  `oy` is the height of the glyph's top above the baseline
 * in output pixels; `adv` is its advance. */
typedef struct {
    uint32_t cp;
    uint16_t x, y, w, h;
    int8_t   ox;
    uint8_t  oy;
    uint8_t  adv;
    uint8_t  pad;
} PakGlyph;

/* Header layout, byte for byte as the packer writes it.  Every field is a
 * uint32 after the 8-byte magic, so the struct has no padding. */
typedef struct {
    char     magic[8];                 /* "TOTMPK2\0" */
    uint32_t version;
    uint32_t game_id;
    uint32_t tile_px;
    uint32_t atlas_w, atlas_h;
    uint32_t off_cellmap, off_rects, n_rects;
    uint32_t off_wall, n_wall_styles, off_spikes, off_mspikes;
    uint32_t off_objs, n_objs;
    uint32_t off_atlas;
    uint32_t p_first, p_idle, p_run, p_flight, p_arrive, p_long;
    uint32_t p_fw, p_fh;
    uint32_t off_index, n_levels, off_levels;
    uint32_t goal;
    uint32_t off_font, n_glyphs, off_font_atlas, font_w, font_h;
    uint32_t font_ascent, font_cap, font_line;
    uint32_t off_ui, n_ui;
} PakHeader;

typedef struct {
    uint8_t *data;
    uint32_t size;
    int      owned;    /* data was allocated here: pak_close() frees it   */
    PakHeader *hdr;
    PakLevel *index;
    const uint8_t *cellmap;
    const PakRect  *rects;
    const PakAnim  *wall;      /* [style][12] */
    const PakAnim  *spikes;    /* [8]  corners UL UR DL DR, edges U L R D */
    const PakAnim  *mspikes;   /* [8] */
    const PakAnim  *objs;      /* [OBJ_COUNT] */
    const PakAnim  *ui;        /* [UI_COUNT] */
    const uint8_t  *atlas_rgba;
    const PakGlyph *glyphs;
    const uint8_t  *font_rgba;
} Pak;

typedef struct {
    int w, h;
    uint8_t *cells;
} Grid;

int  pak_open(Pak *p, const char *path);
int  pak_open_mem(Pak *p, void *data, uint32_t size);
void pak_close(Pak *p);
int  grid_load(const Pak *p, int level, Grid *g);
void grid_free(Grid *g);

#endif
