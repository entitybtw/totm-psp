/* Tomb of the Mask: Color -- the save file (PROGRESS.TXT): stage progress and
 * settings. */
#ifndef COLOR_SAVE_H
#define COLOR_SAVE_H
#include <stdint.h>

typedef struct {
    int level, stage;
    uint32_t coins;
    int music, sound, fps60;   /* music / sound / 60 fps toggles */
    int level_scale;           /* the level scale: 0 Auto, 1..3 x1..x3 (12, 24, 36 px a cell) */
    int popup_scale;           /* popup size: 1 = original x1, 2 = compact x2 */
} ColorSave;

extern ColorSave color_save;

void color_save_write(void);
/* the progress (and with `settings` the toggles, language and scales) from
 * PROGRESS.TXT; 0 if none. An old save without `lang` leaves the language to
 * the caller (color_system_lang). */
int color_save_read(int settings);
/* the PSP system language as a package language (color/extract.py LANGS),
 * English for one the package has no strings for (Dutch, Simplified Chinese) */
int color_system_lang(void);
void color_save_remove(void);   /* the boot test starts fresh */
#endif
