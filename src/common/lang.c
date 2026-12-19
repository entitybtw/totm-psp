#include "lang.h"
#include "res.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>

static int cur;

int lang_count(void) { return res_lang_count; }
int lang_current(void) { return cur; }
void lang_set(int lang) { cur = lang >= 0 && lang < res_lang_count ? lang : 0; }
const char *lang_code(int lang) { return lang >= 0 && lang < res_lang_count ? res_lang_codes[lang] : res_lang_codes[0]; }

int lang_find(const char *code)
{
    int i;
    for (i = 0; code && i < res_lang_count; ++i)
        if (!strcmp(res_lang_codes[i], code)) return i;
    return -1;
}

/* the UI asks for the same keys every frame: a direct-mapped memo by the key's address, checked
 * with one strcmp (a key may live in a reused buffer), saves the binary search's dozen strcmps */
#define KEY_MEMO 256u
static const char *memo_key[KEY_MEMO];
static int memo_ix[KEY_MEMO];
static int key_search(const char *key);
static int key_index(const char *key)
{
    unsigned slot = ((uintptr_t)key >> 2) * 2654435761u >> 24;
    int k;
    if (memo_key[slot] && !strcmp(memo_key[slot], key)) return memo_ix[slot];
    k = key_search(key);
    if (k >= 0) { memo_key[slot] = res_str_keys[k]; memo_ix[slot] = k; }
    return k;
}
static int key_search(const char *key)
{
    int lo = 0, hi = res_str_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(res_str_keys[mid], key);
        if (!c) return mid;
        if (c < 0) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

static const char *tr_lang(int lang, const char *key)
{
    int k = key_index(key);
    const char *s;
    if (k < 0) return key;
    if (lang < 0 || lang >= res_lang_count) lang = 0;
    s = res_strs[lang * res_str_count + k];
    return s ? s : res_strs[k] ? res_strs[k] : key;
}

const char *tr(const char *key) { return tr_lang(cur, key); }

const char *tr_or(const char *key, const char *english)
{
    return key_index(key) >= 0 ? tr(key) : english;
}


const char *tr_line(char *out, int n, const char *key, const char *english, int i)
{
    const char *s = tr_or(key, english), *e;
    while (i-- > 0 && (s = strchr(s, '\n')) != 0) ++s;
    if (!s) s = "";
    e = strchr(s, '\n');
    snprintf(out, (size_t)n, "%.*s", e ? (int)(e - s) : (int)strlen(s), s);
    return out;
}

static const char *format_arg(char *out, int n, const char *s, const char *a0)
{
    int o = 0;
    if (n <= 0) return out;
    while (*s && o < n - 1) {
        if (s[0] == '{' && s[1] == '0' && s[2] == '}') {
            int w = snprintf(out + o, (size_t)(n - o), "%s", a0);
            o += w > n - 1 - o ? n - 1 - o : w;
            s += 3;
        } else {
            out[o++] = *s++;
        }
    }
    out[o] = 0;
    return out;
}

const char *tr_str(char *out, int n, const char *key, const char *a0)
{
    return format_arg(out, n, tr(key), a0);
}

const char *tr_str_or(char *out, int n, const char *key, const char *english, const char *a0)
{
    return format_arg(out, n, tr_or(key, english), a0);
}

const char *tr_int(char *out, int n, const char *key, long v)
{
    char a[24];
    snprintf(a, sizeof a, "%ld", v);
    return tr_str(out, n, key, a);
}


const char *lang_name(int lang)
{
    static const char *const code[] = {"en", "de", "es", "fr", "it", "pt", "ru", "ja", "ko", "zh-CHT", "uk"};
    static const char *const key[] = {"english", "german", "spanish", "french", "italian", "portuguese",
                                      "russian", "japanese", "korean", "chinese", "ukrainian"};
    char k[40];
    unsigned i;
    for (i = 0; i < sizeof code / sizeof *code; ++i)
        if (!strcmp(code[i], lang_code(lang))) {
            snprintf(k, sizeof k, "str.language.%s", key[i]);
            return tr_lang(0, k);          /* the English table holds each name in itself */
        }
    return lang_code(lang);
}

unsigned lang_next_char(const char **s)
{
    const unsigned char *p = (const unsigned char *)*s;
    unsigned c = *p, n, i;
    if (!c) return 0;
    if (c < 0x80) n = 0;
    else if ((c & 0xe0) == 0xc0) { c &= 0x1f; n = 1; }
    else if ((c & 0xf0) == 0xe0) { c &= 0x0f; n = 2; }
    else if ((c & 0xf8) == 0xf0) { c &= 0x07; n = 3; }
    else { *s += 1; return '?'; }                       /* a stray continuation byte */
    for (i = 1; i <= n; ++i) {
        if ((p[i] & 0xc0) != 0x80) { *s += i; return '?'; }   /* truncated */
        c = (c << 6) | (p[i] & 0x3f);
    }
    *s += n + 1;
    return c;
}

int lang_glyph_adv(unsigned code)
{
    int lo = 0, hi = res_glyph_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (res_glyphs[mid].code == code) return res_glyphs[mid].adv;
        if (res_glyphs[mid].code < code) lo = mid + 1;
        else hi = mid - 1;
    }
    return 0;
}
