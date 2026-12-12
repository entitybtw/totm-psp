/* The tables of the "tables" data entry (builder/totm_builder/assets.py),
 * read by res_open_tables: they point into the loaded data. */
#ifndef TOTM_RESDATA_H
#define TOTM_RESDATA_H

/* hm_pxl_01 (the original game's font) and its CJK companions: the
 * characters with a glyph, by code, and their advance in font pixels;
 * each one's art is the res.pak sprite hm_<code> */
typedef struct { unsigned short code; unsigned char adv; } ResGlyph;
extern const ResGlyph *res_glyphs; extern int res_glyph_count;
/* the APK's Language.<code> strings: keys sorted,
 * res_strs[lang * res_str_count + key], NULL = the English one */
extern const char *const *res_lang_codes; extern int res_lang_count;
extern const char *const *res_str_keys; extern int res_str_count;
extern const char *const *res_strs;
/* full-colour pictures (APK sprites): w x h inside a tw x th ABGR texture */
typedef struct { const char *name; int w, h, tw, th; const unsigned int *px; } ResImage;
extern const ResImage *res_images; extern int res_image_count;

#endif
