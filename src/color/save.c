/* Tomb of the Mask: Color -- progress and settings in PROGRESS.TXT (see save.h).
 * Tokens are appended over time; missing ones keep the defaults, so old saves
 * still load. */
#include "color/save.h"
#include "color/game.h"
#include "color/hud.h"
#include "common/lang.h"
#include "platform/data.h"
#include <psputility.h>
#include <stdio.h>
#include <string.h>

#define SAVE_GAME "TOMBOFTHEMASKCOLOR"   /* the save folder, on ms0 or ef0 */
#ifdef COLOR_BOOT_TEST
#define SAVE_NAME "PROGRESS_TEST.TXT"
#else
#define SAVE_NAME "PROGRESS.TXT"
#endif
#define SAVE_BUF 192

ColorSave color_save = {
    .music = 1, .sound = 1, .fps60 = 1, .level_scale = COLOR_SCALE_X2, .popup_scale = 1,
};

void color_save_write(void)
{
    char b[SAVE_BUF];
    int n = snprintf(b, sizeof b, "level %d\nstage %d\ncoins %u\nmusic %d\nsound %d\nfps60 %d\nlang %s\n"
                     "levelscale %d\npopupscale %d\n",
                     color_save.level, color_save.stage, (unsigned)color_save.coins,
                     color_save.music, color_save.sound, color_save.fps60, lang_code(lang_current()),
                     color_save.level_scale, color_save.popup_scale);
    data_save_write(SAVE_GAME, SAVE_NAME, b, n);
}

int color_system_lang(void)
{
    static const char *const codes[] = {"ja", "en", "fr", "es", "de", "it", "nl", "pt", "ru", "ko", "zh-CHT", "zh-CHS"};
    int v = PSP_SYSTEMPARAM_LANGUAGE_ENGLISH, i;
    if (sceUtilityGetSystemParamInt(PSP_SYSTEMPARAM_ID_INT_LANGUAGE, &v) < 0) return 0;
    i = lang_find(v >= 0 && v < (int)(sizeof codes / sizeof *codes) ? codes[v] : "en");
    return i < 0 ? 0 : i;
}

void color_save_remove(void) { data_save_remove(SAVE_GAME, SAVE_NAME); }

int color_save_read(int settings)
{
    char b[SAVE_BUF], lang[16] = "";
    int n, l = 0, s = 0, m = 1, f = 1, h = 1, ls = 2, ps = 1, got;
    unsigned c = 0;
    n = data_save_read(SAVE_GAME, SAVE_NAME, b, sizeof b - 1);
    if (n <= 0) return 0;
    b[n] = 0;
    /* music / sound / fps60 / lang / scales are absent in older saves: defaults */
    got = sscanf(b, "level %d stage %d coins %u music %d sound %d fps60 %d lang %15s levelscale %d popupscale %d",
                 &l, &s, &c, &m, &f, &h, lang, &ls, &ps);
    if (got < 3 || l < 0 || l >= color_level_count() || s < 0 || s >= 3) return 0;
    color_save.level = l;
    color_save.stage = s;
    color_save.coins = c;
    if (settings) {
        int li;
        color_save.music = m != 0;
        color_save.sound = f != 0;
        color_save.fps60 = h != 0;
        li = got >= 7 ? lang_find(lang) : -1;
        lang_set(li >= 0 ? li : color_system_lang());
        color_save.level_scale = COLOR_SCALE_X2;   /* missing token: x2 */
        if (got >= 8 && ls >= COLOR_SCALE_AUTO && ls <= COLOR_SCALE_X3)
            color_save.level_scale = ls;            /* 0 Auto, 1 x1, 2 x2, 3 x3 */
        color_set_scale(color_save.level_scale);
        color_save.popup_scale = got >= 9 && ps == 2 ? 2 : 1;     /* old saves: original x1 */
        hud_set_popup_scale(color_save.popup_scale);
    }
    return 1;
}
