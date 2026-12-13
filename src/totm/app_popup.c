/* The PSP's list popups (Settings, Credits, save/load) and the popup view
 * (the box centred on the screen, the glitch mask), rewritten in C. */
#include "app_popup.h"
#include "app.h"
#include "host.h"
#include "common/res.h"
#include "common/lang.h"
#include "common/draw.h"
#include "common/ui.h"
#include <pspdisplay.h>
#include <stdio.h>
#include <string.h>

static SV S(const char *s) { return sv_s(s); }
static int ieq(const char *a, const char *b) { return sv_eq(S(a), S(b)); }

/* ------------------------------------------------------------ popups */
/* the PSP's list popups (A.popup rows: width, height, title, "-", then rows;
 * buttons are name/kind/label/action). Settings: no benchmark, no hd
 * graphics, no map size (fixed x2); credits name the PSP port's author (full
 * credits are in README.md); the progress save is a PSP save file. */
static const char *const pp_settings[] = {
    "420", "294", "settings", "-", "Ingame progress",
    "Button13", "Text", "Load", "LoadGameProgress", "Button23", "Text", "Save", "SaveGameProgress",
    "Button33", "Text", "Reset", "ResetGame", "-", "Game",
    "SetButton13", "Picture", "Music", "ToogleMusic", "SetButton23", "Picture", "Effects", "ToogleEffects",
    "SetButton33", "Text", "60 fps", "Toogle60fps",
    "-", "button12", "text", "credits", "ViewCredits", "button22", "text", "%language", "NextLanguage"};
static const char *const pp_credits[] = {
    "480", "250", "credits", "-", "original game & sounds", "playgendary limited", "-",
    "psp version", "this project is made by entitybtw", "-", "full credits in README.md"};
static const char *const pp_saved[] = {
    "400", "130", "save your game progress", "-", "your game progress has been saved!"};
static const char *const pp_load[] = {
    "400", "180", "load game progress?", "-",
    "progress made since the last save will be lost.",
    "button12", "text", "cancel", "ClosePopUp", "button22", "text", "load", "GameProgress : Load"};
static const struct { const char *id; const char *const *items; int n; } popups[] = {
#define PP(id, a) {id, a, (int)(sizeof a / sizeof *a)}
    PP("#Settings", pp_settings), PP("#Credits", pp_credits),
    PP("#SaveGameProgress", pp_saved), PP("#LoadGameProgress", pp_load)
#undef PP
};

void PopUp_Load(const char *id)
{
    unsigned i;
    for (i = 0; i < sizeof popups / sizeof *popups; ++i)
        if (!strcmp(popups[i].id, id)) { sl_load(&A.popup, popups[i].items, popups[i].n); return; }
}

static const char *P(int i) { return sl_str(&A.popup, i); }
static double PN(int i) { return sl_numat(&A.popup, i); }

static int clickable_popup(void) { return A.PopUp == 1; }

/* a popup text as shown: "%language" is the current language's own name;
 * other languages translate the titles the APK has (str.*) and the PSP
 * popups' own rows (port.*, data/port_strings.json); English stays as is */
static const char *popup_label(const char *t)
{
    static const char *const keys[][2] = {
        {"settings", "str.settings"}, {"credits", "str.credits"}, {"pause", "str.pause"},
        {"Ingame progress", "port.progress"}, {"Load", "port.load"}, {"Save", "port.save"},
        {"Reset", "port.reset"}, {"Game", "port.game"}, {"60 fps", "port.fps60"},
        {"save your game progress", "port.saveTitle"}, {"your game progress has been saved!", "port.saved"},
        {"original game & sounds", "port.credits.original"}, {"psp version", "port.credits.psp"},
        {"full credits in README.md", "port.credits.full"}};
    static const char by[] = "this project is made by ";
    static char made[96];
    unsigned i;
    if (!strcmp(t, "%language")) return lang_name(lang_current());
    if (!lang_current()) return t;
    if (!strncmp(t, by, sizeof by - 1)) return tr_str(made, sizeof made, "port.credits.madeBy", t + sizeof by - 1);
    for (i = 0; i < sizeof keys / sizeof *keys; ++i)
        if (ieq(t, keys[i][0])) return tr(keys[i][1]);
    return t;
}

static void PopUp_Content(int list_pos, double y)
{
    double W = PN(1);
    char buf[96];
    while (list_pos <= sl_len(&A.popup) && P(list_pos)[0]) {
        const char *row = P(list_pos);
        if (!strcmp(row, "-")) {
            static const int dl[6] = {40, 36, 32, 28, 22, 16};
            int k;
            ui_line((float)(W / -2 + 44), (float)(y - 5), (float)(W / 2 - 44), (float)(y - 5));
            for (k = 0; k < 6; ++k) {
                ui_dot((float)(W / -2 + dl[k]), (float)(y - 5), 0, 2);
                ui_dot((float)(W / 2 - dl[k]), (float)(y - 5), 0, 2);
            }
            list_pos += 1; y -= 20;
        } else if (sv_contains(row, "SetButton")) {
            double nx = sv_num(sv_letter(S(row), 10)), ny = sv_num(sv_letter(S(row), 11));
            double cw = (W - 60) / ny, x = W / -2 + 30 + cw / 2 + cw * (nx - 1);
            ui_toggle_button((float)x, (float)(y - 20), (float)(cw - 6), 40, 0, 0, 0x000000,
                             P(list_pos + 1), P(list_pos + 2), popup_label(P(list_pos + 2)), app_setting(P(list_pos + 2)),
                             clickable_popup(), P(list_pos + 3));
            list_pos += 4; y -= 46 * (nx == ny);
        } else if (sv_contains(row, "Button")) {
            double nx = sv_num(sv_letter(S(row), 7)), ny = sv_num(sv_letter(S(row), 8));
            double cw = (W - 60) / ny, x = W / -2 + 30 + cw / 2 + cw * (nx - 1);
            ui_action_button((float)x, (float)(y - 20), (float)(cw - 6), 40, 0, 0, 0x000000,
                             P(list_pos + 1), popup_label(P(list_pos + 2)), clickable_popup(), P(list_pos + 3), 0);
            list_pos += 4; y -= 46 * (nx == ny);
        } else if (!strcmp(row, "slider")) {
            char xs[24];
            float *v = 0;
            snprintf(xs, sizeof xs, "%g", W / -2 + 30);
            ui_set_fx(0, -100, 0);
            snprintf(buf, sizeof buf, "%g", y);
            ui_print_ww("", xs, "0", buf, "", 'l', 't', 0, P(list_pos + 1));
            {
                static float tmp;
                const char *src = P(list_pos + 4);
                tmp = (float)(ieq(src, "%wallcolor") ? A.WallColor : A.WallBrightness);
                v = &tmp;
                if (ui_slider((float)(y - 5), (float)(W / -2 + 40 + ui_last_width), (float)(W / 2 - 60),
                              (float)PN(list_pos + 2), (float)PN(list_pos + 3), v, clickable_popup(),
                              P(list_pos + 5))) {
                    if (ieq(src, "%wallcolor")) A.WallColor = sv_round(*v);
                    else A.WallBrightness = sv_round(*v);
                }
            }
            list_pos += 6; y -= 20;
        } else {
            char a[24], b[24], c[24];
            int lines;
            ui_set_fx(0, -100, 0);
            snprintf(a, sizeof a, "%g", W / -2 + 30);
            snprintf(b, sizeof b, "%g", W / 2 - 30);
            snprintf(c, sizeof c, "%g", y);
            lines = ui_print_ww("", a, b, c, "", 'c', 't', 0, popup_label(row));
            list_pos += 1; y = y - 16 * lines - 4;
        }
    }
}

void PopUp_Dimensions(double X, double Y, double dp)
{
    ui_rect(0, 0, (float)(X * (1 / dp)), (float)(Y * dp), 1, 0xfbff00, 0, 0, 1, "100100100");
    ui_pen_color(0xfaff00);
    ui_set_fx(0, -100, (float)(100 * (1 - dp)));
    {
        char ys[8];
        (void)ys;
        ui_print("", "", 3, 'c', popup_label(P(3)), "", (float)(Y / 2 - 25));
    }
    ui_pen_color(0x000000);
    if (!strcmp(P(4), "victory") || !strcmp(P(4), "defeat") ||
        (!strcmp(A.backdrop, "Game") && sl_has(&A.popup, S("starsX"))))
        ui_icon_button((float)(X / 2 - 25), (float)(Y / 2 - 25), 20, 20, "100100100", A.PopUp == 1,
                       "LeaveEditor", "close", 4);
    else
        ui_icon_button((float)(X / 2 - 25), (float)(Y / 2 - 25), 20, 20, "100100100", A.PopUp == 1,
                       "ClosePopUp", "close", 4);
    PopUp_Content(4, Y / 2 - 45);
}

/* PSP: popups are drawn at the 1x canvas scale (maintainer: every popup the
 * size of the stage info window, not zoomed); popup_view only moves the box
 * centre (canvas units, y up) to the middle of the screen, the click zones
 * follow. popup_view(1, 0) turns it off. */
float popup_k = 1, popup_cy;

void popup_view(float k, float cy)
{
    popup_k = k; popup_cy = cy;
    dr_scene_zoom(k, 240, 136 - cy);
    ui_zone_zoom(k, 0, cy / RES_SCALE);
}

/* PSP addition: the WebGL build's AnimatedMask (OverlayLoading and every
 * popup): a black layer at alpha 0.784 under a tiled 16x16 mask whose rows
 * are 2 clear / 2 black, shifted by half a period (ScreenMask <->
 * ScreenMaskInvert, shader AnimatedMask: fract(_Time.y * 5) > 0.5) every
 * 0.1 s. 2 px stripes on the PSP screen. 'dim' and 'stripes' are 0..1.
 * The phase follows the display's vblank count (6 vblanks = 0.1 s), not the
 * frame-time sum A.TIMER: on a real PSP a slow frame made the flips uneven
 * (maintainer: it "lags" and reads as plain blinking there), and A.TIMER
 * stands still over the arcade overlays. */
void glitch_mask(float dim, float stripes)
{
    /* WebGL inverts all stripes every 0.1 s; on the PSP LCD that whole-screen
     * flip reads as blinking (G1), so the stripes scroll 1 px every 3 vblanks
     * instead: the same 4 px / 0.2 s cycle, a quarter of the rows changing */
#ifdef TOTM_BOOT_TEST
    int y, off = 0;                    /* vblanks shift when PPSSPP misses one: pinned for frame compares */
#else
    int y, off = (int)(sceDisplayGetVcount() / 3) & 3;
#endif
    float k = popup_k, cy = popup_cy;
    if (dim > 1) dim = 1;
    if (stripes > 1) stripes = 1;
    ui_flush();
    popup_view(1, 0);                                  /* the mask is screen-sized, never zoomed */
    if (dim > 0.004f) dr_rect(0, 0, 480, 272, (uint32_t)(dim * 255) << 24);
    if (stripes > 0.004f && dim < 0.996f)
        for (y = off - 4; y < 272; y += 4)
            dr_rect(0, (float)(y < 0 ? 0 : y), 480, (float)(y < 0 ? 2 + y : 2), (uint32_t)(stripes * 255) << 24);
    popup_view(k, cy);
}
