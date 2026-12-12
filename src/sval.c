#include "sval.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ------------------------------------------------------------ values */
void sv_fmt(char *out, int n, double v)
{
    int p;
    if (v != v) { snprintf(out, n, "NaN"); return; }
    if (isinf(v)) { snprintf(out, n, v > 0 ? "Infinity" : "-Infinity"); return; }
    if (v == 0) { snprintf(out, n, "0"); return; }
    if (v == floor(v) && fabs(v) < 1e9) {
        /* integers: the common case (cells, ticks, item positions) */
        char tmp[16];
        int k = 0, neg = v < 0;
        long long iv = (long long)(neg ? -v : v);
        do { tmp[k++] = (char)('0' + iv % 10); iv /= 10; } while (iv && k < 15);
        if (neg && k < 15) tmp[k++] = '-';
        {
            int j = 0;
            while (k && j < n - 1) out[j++] = tmp[--k];
            out[j] = 0;
        }
        return;
    }
    if (v == floor(v) && fabs(v) < 1e15) { snprintf(out, n, "%.0f", v); return; }
    /* JS: the shortest decimal that reads back as the same double */
    for (p = 1; p <= 17; ++p) {
        snprintf(out, n, "%.*g", p, v);
        if (strtod(out, 0) == v) break;
    }
}

SV sv_s(const char *s)
{
    SV v;
    size_t n = s ? strlen(s) : 0;
    if (n >= sizeof v.s) n = sizeof v.s - 1;
    if (n) memcpy(v.s, s, n);
    v.s[n] = 0;
    return v;
}

SV sv_n(double n)
{
    SV v;
    sv_fmt(v.s, sizeof v.s, n);
    return v;
}

static int parse_num(const char *s, double *out)
{
    char *end;
    double d;
    while (*s == ' ' || *s == '\t' || *s == '\n') ++s;
    if (!*s) return 0;
    if (!strcmp(s, "Infinity")) { *out = INFINITY; return 1; }
    if (!strcmp(s, "-Infinity")) { *out = -INFINITY; return 1; }
    d = strtod(s, &end);
    if (end == s) return 0;
    while (*end == ' ' || *end == '\t' || *end == '\n') ++end;
    if (*end) return 0;
    /* strtod accepts "inf"/"nan"/hex; JS Number() does not accept inf/nan words */
    if (isalpha((unsigned char)s[0]) || (s[0] == '-' && isalpha((unsigned char)s[1]))) return 0;
    *out = d;
    return 1;
}

double sv_num(SV v)
{
    double d;
    return parse_num(v.s, &d) && d == d ? d : 0.0;
}

int sv_is_num(SV v)
{
    double d;
    return parse_num(v.s, &d);
}

static int ci_cmp(const char *a, const char *b)
{
    for (;; ++a, ++b) {
        int x = tolower((unsigned char)*a), y = tolower((unsigned char)*b);
        if (x != y || !x) return x - y;
    }
}

/* the reference runtime compare: numbers if both are numbers (and not whitespace-only), else
 * case-insensitive strings. */
static int cmp(SV a, SV b)
{
    double x, y;
    if (parse_num(a.s, &x) && parse_num(b.s, &y)) return x < y ? -1 : x > y ? 1 : 0;
    return ci_cmp(a.s, b.s);
}

int sv_eq(SV a, SV b) { return cmp(a, b) == 0; }
int sv_lt(SV a, SV b) { return cmp(a, b) < 0; }
int sv_gt(SV a, SV b) { return cmp(a, b) > 0; }

int sv_true(SV v)
{
    if (!v.s[0] || !strcmp(v.s, "0") || !ci_cmp(v.s, "false")) return 0;
    return 1;
}

SV sv_join(SV a, SV b)
{
    SV v;
    snprintf(v.s, sizeof v.s, "%s%s", a.s, b.s);
    return v;
}

int sv_contains(const char *hay, const char *needle)
{
    size_t n = strlen(needle), i;
    if (!n) return 1;
    for (; *hay; ++hay) {
        for (i = 0; i < n; ++i)
            if (tolower((unsigned char)hay[i]) != tolower((unsigned char)needle[i])) break;
        if (i == n) return 1;
    }
    return 0;
}

SV sv_letter(SV s, int i)
{
    SV v = sv_s("");
    if (i >= 1 && i <= (int)strlen(s.s)) { v.s[0] = s.s[i - 1]; v.s[1] = 0; }
    return v;
}

double sv_round(double v) { return floor(v + 0.5); }

/* ------------------------------------------------------------ lists */
void sl_init(SList *l, const char *name, int cap)
{
    memset(l, 0, sizeof *l);
    snprintf(l->name, sizeof l->name, "%s", name);
    l->cap = cap > 0 ? cap : 16;
    l->items = malloc(sizeof(SV) * (size_t)l->cap);
    l->kh = malloc(sizeof(unsigned) * (size_t)l->cap);
    l->ch = malloc(sizeof(unsigned) * (size_t)l->cap);
    l->num = malloc(sizeof(double) * (size_t)l->cap);
    l->isnum = malloc((size_t)l->cap);
    
}

void sl_clear(SList *l) { l->n = 0; }
int sl_len(const SList *l) { return l->n; }

static int idx(const SList *l, double index)
{
    int i = (int)floor(index);
    return (i >= 1 && i <= l->n) ? i - 1 : -1;
}

SV sl_item(const SList *l, double index)
{
    int i = idx(l, index);
    return i < 0 ? sv_s("") : l->items[i];
}

const char *sl_str(const SList *l, double index)
{
    int i = idx(l, index);
    return i < 0 ? "" : l->items[i].s;
}

double sl_numat(const SList *l, double index)
{
    int i = idx(l, index);
    return i < 0 ? 0.0 : l->num[i];
}

int sv_eqs(const char *a, const char *b)
{
    double x, y;
    if (parse_num(a, &x) && parse_num(b, &y)) return x == y;
    return ci_cmp(a, b) == 0;
}

int sl_eqs(const SList *l, double index, const char *s)
{
    int i = idx(l, index);
    double y;
    if (i < 0) return sv_eqs("", s);
    if (l->isnum[i] && parse_num(s, &y)) return l->num[i] == y;
    return ci_cmp(l->items[i].s, s) == 0;
}

static void grow(SList *l)
{
    if (l->n < l->cap && l->items) return;
    l->cap = l->cap > 0 ? l->cap * 2 : 16;
    l->items = realloc(l->items, sizeof(SV) * (size_t)l->cap);
    l->kh = realloc(l->kh, sizeof(unsigned) * (size_t)l->cap);
    l->ch = realloc(l->ch, sizeof(unsigned) * (size_t)l->cap);
    l->num = realloc(l->num, sizeof(double) * (size_t)l->cap);
    l->isnum = realloc(l->isnum, (size_t)l->cap);
}

static unsigned hkey(const char *s);
static unsigned hcell_of(const char *s);
static void set_at(SList *l, int i, SV v)
{
    double d;
    l->items[i] = v;
    l->kh[i] = hkey(v.s);
    l->ch[i] = hcell_of(v.s);
    l->isnum[i] = (unsigned char)parse_num(v.s, &d);
    l->num[i] = l->isnum[i] && d == d ? d : 0.0;
}

void sl_append(SList *l, SV v)
{
    grow(l);
    set_at(l, l->n++, v);
    
}

void sl_insert(SList *l, double index, SV v)
{
    int i = (int)floor(index) - 1;
    if (i < 0 || i > l->n) return;
    grow(l);
    memmove(l->items + i + 1, l->items + i, sizeof(SV) * (size_t)(l->n - i));
    memmove(l->kh + i + 1, l->kh + i, sizeof(unsigned) * (size_t)(l->n - i));
    memmove(l->ch + i + 1, l->ch + i, sizeof(unsigned) * (size_t)(l->n - i));
    memmove(l->num + i + 1, l->num + i, sizeof(double) * (size_t)(l->n - i));
    memmove(l->isnum + i + 1, l->isnum + i, (size_t)(l->n - i));
    l->n++;
    set_at(l, i, v);
    
}

void sl_delete(SList *l, double index)
{
    int i = idx(l, index);
    if (i < 0) return;
    memmove(l->items + i, l->items + i + 1, sizeof(SV) * (size_t)(l->n - i - 1));
    memmove(l->kh + i, l->kh + i + 1, sizeof(unsigned) * (size_t)(l->n - i - 1));
    memmove(l->ch + i, l->ch + i + 1, sizeof(unsigned) * (size_t)(l->n - i - 1));
    memmove(l->num + i, l->num + i + 1, sizeof(double) * (size_t)(l->n - i - 1));
    memmove(l->isnum + i, l->isnum + i + 1, (size_t)(l->n - i - 1));
    l->n--;
    
}

void sl_replace(SList *l, double index, SV v)
{
    int i = idx(l, index);
    if (i < 0) return;
    set_at(l, i, v);
    
}

/* index_of: reference compares items with its '=' (numbers numerically, text
 * case-insensitively). The hash narrows the search: numeric items are keyed
 * by their canonical number, others by their lower-cased text; a candidate
 * is confirmed with sv_eq and the first match in list order wins. */
static unsigned hkey(const char *s)
{
    double d;
    unsigned h = 2166136261u;
    if (parse_num(s, &d)) {
        char c[32];
        sv_fmt(c, sizeof c, d);
        h ^= 1u;
        for (s = c; *s; ++s) h = (h ^ (unsigned char)*s) * 16777619u;
        return h;
    }
    while (*s) h = (h ^ (unsigned)tolower((unsigned char)*s++)) * 16777619u;
    return h;
}

int sl_index_of(SList *l, SV v)
{
    unsigned h = hkey(v.s);
    int i;
    for (i = 0; i < l->n; ++i)
        if (l->kh[i] == h && sv_eq(l->items[i], v)) return i + 1;
    return 0;
}

int sl_has(SList *l, SV v) { return sl_index_of(l, v) > 0; }

/* The engine asks contains($MapIndex | X, "x:y") before its exact
 * CheckBlock lookups. Those lookups change nothing when no item of the cell
 * exists, so answering "is there a key starting with x:y:" gives the same
 * results as the reference's substring test of the joined list, much faster. */
static unsigned hcell(const char *s, size_t n)
{
    unsigned h = 2166136261u;
    size_t i;
    for (i = 0; i < n; ++i) h = (h ^ (unsigned char)s[i]) * 16777619u;
    return h | 1u;
}

static size_t cell_prefix(const char *s)
{
    const char *a = strchr(s, ':'), *b;
    if (!a) return 0;
    b = strchr(a + 1, ':');
    return b ? (size_t)(b - s) : 0;
}

static unsigned hcell_of(const char *s)
{
    size_t n = cell_prefix(s);
    return n ? hcell(s, n) : 0;
}

int sl_text_contains(const SList *l, const char *needle)
{
    unsigned h = hcell(needle, strlen(needle));
    int i;
    for (i = 0; i < l->n; ++i)
        if (l->ch[i] == h && !strncmp(l->items[i].s, needle, strlen(needle)) &&
            l->items[i].s[strlen(needle)] == ':')
            return 1;
    return 0;
}

int sl_text_contains_any(const SList *l, const char *needle)
{
    int i;
    for (i = 0; i < l->n; ++i) if (sv_contains(l->items[i].s, needle)) return 1;
    return 0;
}

void sl_load(SList *l, const char *const *items, int n)
{
    int i;
    sl_clear(l);
    for (i = 0; i < n; ++i) sl_append(l, sv_s(items[i]));
}
