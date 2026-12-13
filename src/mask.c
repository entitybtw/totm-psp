/* mask.c -- the player's masks: ownership, the worn one, unlock rules, art and texts (see mask.h). */
#include "mask.h"
#include "lang.h"
#include "res.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>

static uint8_t owned[TM_MASKS_MAX];
static int worn;

static int valid(int i) { return i >= 0 && i < tm_mask_count; }
static int index_of(const tm_mask_info *m) { return m ? (int)(m - tm_masks) : -1; }

void mask_reset(void)
{
    int i;
    memset(owned, 0, sizeof owned);
    worn = -1;
    for (i = 0; i < tm_mask_count; ++i)
        if (tm_masks[i].type == TM_MASK_DEFAULT) {
            owned[i] = 1;
            if (worn < 0) worn = i;
        }
    if (worn < 0 && tm_mask_count > 0) { owned[0] = 1; worn = 0; }   /* an APK without a Default mask */
    if (worn < 0) worn = 0;
}

int mask_worn(void) { return worn; }
const tm_mask_info *mask_worn_info(void) { return valid(worn) ? &tm_masks[worn] : 0; }
static int mask_owned(int i) { return valid(i) && owned[i]; }
void mask_give(int i) { if (valid(i)) owned[i] = 1; }

int mask_wear(int i)
{
    if (!mask_owned(i)) return 0;
    worn = i;
    return 1;
}

int mask_state(int i, unsigned player_level)
{
    const tm_mask_info *m;
    if (!valid(i)) return MASK_CHEST;
    if (owned[i]) return MASK_OWNED;
    m = &tm_masks[i];
    if (m->type == TM_MASK_LEVEL)
        /* an APK without the player levels (TM_FEAT_LEVELS off) sells them from the start */
        return !TM_HAS(TM_FEAT_LEVELS) || (int)player_level >= m->level ? MASK_BUY : MASK_AT_LEVEL;
    return m->type == TM_MASK_DEFAULT ? MASK_OWNED : MASK_CHEST;
}

static int chest_mask(int i) { return !owned[i] && tm_masks[i].type != TM_MASK_LEVEL && tm_masks[i].type != TM_MASK_DEFAULT; }

int mask_chest_count(void)
{
    int i, n = 0;
    for (i = 0; i < tm_mask_count; ++i) n += chest_mask(i);
    return n;
}

int mask_chest_pick(int r)
{
    int i;
    for (i = 0; i < tm_mask_count; ++i)
        if (chest_mask(i) && r-- == 0) return i;
    return -1;
}

int mask_frames(int i, int anim)
{
    if (!valid(i) || anim < 0 || anim >= TM_MASK_ANIMS) return 0;
    return tm_masks[i].frames[anim];
}

int mask_sprite(int i, int anim, int frame)
{
    char name[40];
    int n = mask_frames(i, anim);
    if (!n) { anim = TM_MASK_IDLE; n = mask_frames(i, anim); }
    if (!n) return -1;
    frame %= n;
    if (frame < 0) frame += n;
    snprintf(name, sizeof name, "mask%d_%s%d", i, tm_mask_anim_name[anim], frame + 1);
    return res_sprite(name);
}

void mask_stamp(int i, int anim, int frame, float x, float y, float size, float direction, uint32_t rgb,
                float alpha)
{
    int c = mask_sprite(i, anim, frame);
    if (c < 0) return;
    ui_flush();
    ui_set_tint(res_pen_rgba(rgb, 100 * (1 - alpha)));
    ui_stamp_index(c, x, y, size, direction);
    ui_flush();
    ui_set_tint(0);
}

const char *mask_clip(int i)
{
    return valid(i) && tm_masks[i].jump_audio[0] ? tm_masks[i].jump_audio : "MaskDefault";
}

/* a string table key present in the APK's strings */
static int has(const char *key) { return tr(key) != key; }

const char *mask_title(int i, char *out, int n)
{
    char *c;
    if (!valid(i)) { snprintf(out, (size_t)n, "?"); return out; }
    if (has(tm_masks[i].name_key)) snprintf(out, (size_t)n, "%s", tr(tm_masks[i].name_key));
    else snprintf(out, (size_t)n, "%s", tm_masks[i].name);
    for (c = out; *c; ++c)
        if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 'a' + 'A');
    return out;
}

/* str.char.description.<MaskFeatureType> with the value, a line per feature; .0 ("DEFAULT") without any */
const char *mask_bonus(int i, char *out, int n)
{
    int k, o = 0;
    out[0] = 0;
    if (!valid(i)) return out;
    for (k = 0; k < 3 && tm_masks[i].desc[k][0] && o < n - 1; ++k) {
        char key[40], line[64];
        snprintf(key, sizeof key, "str.char.description.%d", tm_masks[i].desc[k][0]);
        if (!has(key)) continue;
        tr_int(line, sizeof line, key, tm_masks[i].desc[k][1]);
        o += snprintf(out + o, (size_t)(n - o), "%s%s", o ? "\n" : "", line);
    }
    if (!o) snprintf(out, (size_t)n, "%s", has("str.char.description.0") ? tr("str.char.description.0") : "DEFAULT");
    return out;
}

int mask_save(char *buf, int n)
{
    int i, o = 0;
    o += snprintf(buf + o, (size_t)(n - o), "mask=%s\nownedmasks=", valid(worn) ? tm_masks[worn].name : "");
    for (i = 0; i < tm_mask_count && o < n - 1; ++i)
        if (owned[i]) o += snprintf(buf + o, (size_t)(n - o), "%s,", tm_masks[i].name);
    if (o < n - 1) o += snprintf(buf + o, (size_t)(n - o), "\n");
    return o < n ? o : n - 1;
}

int mask_load(const char *key, const char *v)
{
    if (!strcmp(key, "mask")) {
        int i = index_of(tm_mask_find(v));
        if (i >= 0) owned[i] = 1, worn = i;            /* the worn mask is owned (older saves: by name too) */
        return 1;
    }
    if (!strcmp(key, "ownedmasks")) {
        char name[64];
        while (*v) {
            size_t l = strcspn(v, ",");
            if (l && l < sizeof name) {
                memcpy(name, v, l); name[l] = 0;
                mask_give(index_of(tm_mask_find(name)));
            }
            v += l + (v[l] == ',');
        }
        return 1;
    }
    if (!strcmp(key, "masks")) {
        /* 1.0.0 saves: a '0'/'1' flag per mask in this order, kept for the
         * masks the APK has under the same name */
        static const char *const old_masks[] = {
            "travelboy", "anonym", "chef", "creepy", "cyclop", "dog", "eye", "jloau", "king", "kitty",
            "knight", "leopard", "monkey", "pirate", "rabbit", "robot", "screamy", "skull", "viking",
            "voodoo", "zombie"};
        unsigned i;
        for (i = 0; v[i] && i < sizeof old_masks / sizeof *old_masks; ++i)
            if (v[i] == '1') mask_give(index_of(tm_mask_find(old_masks[i])));
        return 1;
    }
    return 0;
}
