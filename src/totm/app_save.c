/* TotM progress and settings: the save file and the TotM Settings list
 * (app_save.c). */
#include "app_save.h"
#include "app.h"
#include "app_popup.h"
#include "host.h"
#include "common/lang.h"
#include "common/mask.h"
#include "arcade/game.h"
#include "platform/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static SV S(const char *s) { return sv_s(s); }

/* ------------------------------------------------------------ settings (TotM Settings) */
int app_setting(const char *name)
{
    int i = sl_index_of(&A.settings, S(name));
    return i && sv_true(sl_item(&A.settings, i + 1));
}

void app_set_setting(const char *name, int on)
{
    int i = sl_index_of(&A.settings, S(name));
    if (i) sl_replace(&A.settings, i + 1, S(on ? "true" : "false"));
    else { sl_append(&A.settings, S(name)); sl_append(&A.settings, S(on ? "true" : "false")); }
    if (!strcmp(name, "effects")) audio_enable(on);
}

/* ------------------------------------------------------------ save data
 * The reference exports its progress as text (GameProgress | Export); the PSP keeps
 * the same values in a small key=value file. */
void save_progress(void)
{
    static char buf[8192];
    int n = 0, i;
    if (!host.save_write) return;
    n += snprintf(buf + n, sizeof buf - n, "coins=%g\nunlocked=%g\ncurrent=%g\nzoom=%g\npopupscale=%d\n",
                  Stage.Coins, A.UnlockedLevels, A.CurrentLevel, Stage.MapZoom, popup_get_scale());
    n += mask_save(buf + n, sizeof buf - n);
    n += snprintf(buf + n, sizeof buf - n, "lang=%s\n", lang_code(lang_current()));
    n += snprintf(buf + n, sizeof buf - n, "music=%d\neffects=%d\nfps60=%d\nwelcome=%d\ntime=%g\n",
                  app_setting("music"), app_setting("effects"), app_setting("60 fps"), A.Welcome,
                  Stage.GameTimeSpent);
    n += snprintf(buf + n, sizeof buf - n, "cheststamp=%lld\nchestfree=%d\nwheelplays=%d\n", chest_stamp, chest_free,
                  A.wheel_plays);
    n += snprintf(buf + n, sizeof buf - n, "stats=");
    for (i = 1; i <= sl_len(&A.level_stats) && n < (int)sizeof buf - 4; ++i) {
        const char *s = sl_str(&A.level_stats, i);
        buf[n++] = s[0] ? s[0] : '0';
        buf[n++] = s[0] && s[1] ? s[1] : '0';
    }
    n += snprintf(buf + n, sizeof buf - n, "\n");
    host.save_write(buf, n);
}

void progress_defaults(void)
{
    int i;
    Stage.Coins = 0; A.UnlockedLevels = 1; A.CurrentLevel = 1; Stage.MapZoom = 2;
    popup_set_scale(1);
    chest_free = 1; chest_stamp = 0; A.wheel_plays = 0;
    mask_reset();
    A.Welcome = 1; Stage.GameTimeSpent = 0;
    sl_clear(&A.level_stats);
    for (i = 0; i < A.level_count; ++i) sl_append(&A.level_stats, S("00"));
    sl_clear(&A.settings);
    app_set_setting("music", 1);
    app_set_setting("effects", 1);
    /* PSP addition: the frame rate, 60 fps by default; "60 fps" off (Settings and
     * the pause) gives 30 fps, 2 vblanks a frame (main.c paces the frames) */
    app_set_setting("60 fps", 1);
}

int app_load_progress(void)
{
    static char buf[8192];
    char *line;
    int n;
    if (!host.save_read) return 0;
    n = host.save_read(buf, sizeof buf - 1);
    if (n <= 0) return 0;
    buf[n] = 0;
    progress_defaults();          /* a field the save lacks gets its default, not the old value */
    for (line = strtok(buf, "\n"); line; line = strtok(0, "\n")) {
        char *v = strchr(line, '=');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(line, "coins")) Stage.Coins = atof(v);
        else if (!strcmp(line, "unlocked")) A.UnlockedLevels = atof(v);
        else if (!strcmp(line, "current")) A.CurrentLevel = atof(v);
        else if (mask_load(line, v)) {}
        else if (!strcmp(line, "zoom")) Stage.MapZoom = atof(v);
        else if (!strcmp(line, "popupscale")) popup_set_scale(atoi(v) == 2 ? 2 : 1);
        else if (!strcmp(line, "music")) app_set_setting("music", atoi(v));
        else if (!strcmp(line, "effects")) app_set_setting("effects", atoi(v));
        else if (!strcmp(line, "fps60")) app_set_setting("60 fps", atoi(v));
        else if (!strcmp(line, "lang")) lang_set(lang_find(v));
        else if (!strcmp(line, "welcome")) A.Welcome = atoi(v);
        else if (!strcmp(line, "time")) Stage.GameTimeSpent = atof(v);
        else if (!strcmp(line, "chestwait")) {     /* older saves: seconds of play left */
            long long w = (long long)atof(v);
            if (w > 0) { chest_free = 0; chest_stamp = (long long)time(NULL) - (TM_CHEST_WAIT - w); }
            else { chest_free = 1; chest_stamp = 0; }
        }
        else if (!strcmp(line, "cheststamp")) chest_stamp = atoll(v);
        else if (!strcmp(line, "chestfree")) chest_free = atoi(v) ? 1 : 0;
        else if (!strcmp(line, "wheelplays")) A.wheel_plays = atoi(v);
        else if (!strcmp(line, "stats")) {
            int i;
            for (i = 0; v[2 * i] && v[2 * i + 1] && i < sl_len(&A.level_stats); ++i) {
                char s[3] = {v[2 * i], v[2 * i + 1], 0};
                sl_replace(&A.level_stats, i + 1, S(s));
            }
        }
    }
    if (Stage.MapZoom < 1) Stage.MapZoom = 1;
    if (Stage.MapZoom > 3) Stage.MapZoom = 3;
    Stage.MapZoom = (int)(Stage.MapZoom + 0.5);
    if (chest_free != 0) chest_free = 1;
    if (!chest_free && chest_stamp <= 0) chest_stamp = (long long)time(NULL);
    if (A.UnlockedLevels < 1) A.UnlockedLevels = 1;
    if (A.CurrentLevel < 1 || A.CurrentLevel > A.level_count) A.CurrentLevel = 1;
    return 1;
}
