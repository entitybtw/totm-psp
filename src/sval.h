/* reference values and lists for the hand-written C port of the reference's
 * procedures. The engine keeps its map in the reference lists addressed by item
 * position and "x:y:type" keys, so the port keeps the same data shape:
 * values are strings with the reference's number/string rules, lists are arrays
 * of values with 1-based items. This is a data model, not an interpreter. */
#ifndef TOTM_SVAL_H
#define TOTM_SVAL_H

#define SV_LEN 160

typedef struct { char s[SV_LEN]; } SV;

/* ---- values */
SV sv_s(const char *s);
SV sv_n(double n);                     /* JS number formatting */
double sv_num(SV v);                   /* reference toNumber: '' and non-numeric -> 0 */
int sv_is_num(SV v);
int sv_eq(SV a, SV b);                 /* reference '=' (numeric if both numeric, else case-insensitive) */
int sv_lt(SV a, SV b);
int sv_gt(SV a, SV b);
int sv_true(SV v);                     /* reference boolean cast */
SV sv_join(SV a, SV b);
int sv_contains(const char *hay, const char *needle);  /* case-insensitive */
SV sv_letter(SV s, int i);             /* letter_of, 1-based */
double sv_round(double v);             /* reference round (JS Math.round) */
void sv_fmt(char *out, int n, double v);

/* ---- lists */
typedef struct {
    SV *items;
    int n, cap;
    char name[32];
    /* per item: the hash index_of compares first, and the hash of the
     * "x:y" prefix of "x:y:..." keys (0 if none), kept up to date on writes */
    unsigned *kh, *ch;
    double *num;          /* toNumber of each item (cached) */
    unsigned char *isnum; /* the item parses as a number */
} SList;

void sl_init(SList *l, const char *name, int cap);
void sl_clear(SList *l);
int sl_len(const SList *l);
SV sl_item(const SList *l, double index);      /* 1-based; out of range -> '' */
const char *sl_str(const SList *l, double index);
double sl_numat(const SList *l, double index);
/* reference '=' of item index and a C string, without copies */
int sl_eqs(const SList *l, double index, const char *s);
int sv_eqs(const char *a, const char *b);
void sl_append(SList *l, SV v);
void sl_insert(SList *l, double index, SV v);
void sl_delete(SList *l, double index);
void sl_replace(SList *l, double index, SV v);
int sl_index_of(SList *l, SV v);               /* 0 if absent */
int sl_has(SList *l, SV v);                    /* list contains item */
/* The list read as a string (items joined by ' ', or by '' when every item
 * is one character), and the reference's 'contains' on it. */
int sl_text_contains(const SList *l, const char *needle);   /* "x:y" cell precheck */
int sl_text_contains_any(const SList *l, const char *needle);  /* true substring test */
void sl_load(SList *l, const char *const *items, int n);
#endif
