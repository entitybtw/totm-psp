/* The original game's UI strings in every language its APK ships, and the
 * glyphs to draw them (builder/totm_builder/lang_art.py -> the "tables" data entry). Index 0 is English,
 * the fallback for any string a language lacks or a font cannot draw. */
#ifndef TOTM_LANG_H
#define TOTM_LANG_H

int lang_count(void);
int lang_current(void);
void lang_set(int lang);                 /* out of range: English */
const char *lang_code(int lang);         /* "en", "de", ... "zh-CHT" */
int lang_find(const char *code);         /* -1 if none */

/* "str.<key>" in the current language (else English; else the key itself) */
const char *tr(const char *key);
const char *tr_lang(int lang, const char *key);
/* tr(key); english only if the package lacks the key */
const char *tr_or(const char *key, const char *english);
/* line i (0-based) of tr_or(key, english), into out */
const char *tr_line(char *out, int n, const char *key, const char *english, int i);
/* tr(key) with "{0}" replaced by a0 (or the number v) into out */
const char *tr_str(char *out, int n, const char *key, const char *a0);
const char *tr_int(char *out, int n, const char *key, long v);
/* the translation of the key under prefix whose English text is english
 * (case ignored), e.g. ("str.char.name.", "KITTY"); NULL if none */
const char *tr_english(const char *prefix, const char *english);
/* a language's name in itself (the Settings button) */
const char *lang_name(int lang);

/* the next UTF-8 character of *s (advanced past it); 0 at the end */
unsigned lang_next_char(const char **s);
/* a character's advance in font pixels, 0 if the fonts lack it */
int lang_glyph_adv(unsigned code);

#endif
