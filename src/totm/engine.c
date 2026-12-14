/* The "Engine" sprite of the reference project, rewritten in C procedure by
 * procedure (names kept). The map lives in the same reference lists as in the
 * project (Map | Fixed / Special / Collectables / Effects and their
 * MapIndex lists), see src/totm/sval.h.
 * Reference Engine port, not used by the game (stages run on src/arcade/);
 * exercised by make test-engine. */
#include "engine.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static void CheckBlock_Special(SV x, SV y, const char *tool, const char *source, SV pos);
static void CheckBlock_Fixed(SV x, SV y, const char *tool, const char *source, SV pos);
static void CreateEffect(SV x, SV y, const char *type, SV orientation, int pics_trap);

TotmEngine E;

#define TPS (E.tick_per_s)

/* ------------------------------------------------------------ helpers */
static SV S(const char *s) { return sv_s(s); }
static SV N(double n) { return sv_n(n); }
static double R(double v) { return sv_round(v); }
static int streq(SV a, const char *b) { return sv_eq(a, sv_s(b)); }

/* join(join(join(join(a, ':'), b), ':'), t) */
static SV key3(SV a, SV b, const char *t)
{
    SV k;
    snprintf(k.s, sizeof k.s, "%s:%s:%s", a.s, b.s, t);
    return k;
}

static SV key2(SV a, SV b)
{
    SV k;
    snprintf(k.s, sizeof k.s, "%s:%s", a.s, b.s);
    return k;
}

static int is_collectable(const char *tool) { return sv_contains("coindotstar", tool); }
static int is_fixed(const char *tool) { return sv_contains("wallpicstraplimitmblock temp", tool); }

static SList *map_of(const char *tool)
{
    return is_collectable(tool) ? &E.map_coll : is_fixed(tool) ? &E.map_fixed : &E.map_special;
}

static SList *index_of_map(const char *tool)
{
    return is_collectable(tool) ? &E.mapi_coll : is_fixed(tool) ? &E.mapi_fixed : &E.mapi_special;
}

#define SP(i) sl_item(&E.map_special, (i))
#define SPN(i) sl_numat(&E.map_special, (i))
#define SPSET(i, v) sl_replace(&E.map_special, (i), (v))

void engine_init_lists(void)
{
    static int done;
    if (done) return;
    done = 1;
    sl_init(&E.map_fixed, "Map | Fixed", 4096);
    sl_init(&E.mapi_fixed, "MapIndex | Fixed", 2048);
    sl_init(&E.map_special, "Map | Special", 2048);
    sl_init(&E.mapi_special, "MapIndex | Special", 512);
    sl_init(&E.map_coll, "Map | Collectables", 4096);
    sl_init(&E.mapi_coll, "MapIndex | Collectables", 2048);
    sl_init(&E.map_effects, "Map | Effects", 512);
    sl_init(&E.mapi_effects, "MapIndex | Effects", 256);
    sl_init(&E.checked, "Map | CheckedCollisions", 32);
    sl_init(&E.history, "Player Move History", 256);
    sl_init(&E.tool_list_length, "ToolListLength", 128);
    {
        /* each map tool's record length in the Map lists (QuickAdd: 6 = a
         * record that carries a direction) */
        static const struct { const char *tool; const char *len; } tools[] = {
            {"wall", "5"}, {"exit", "4"}, {"limit", "4"}, {"teleporter", "6"}, {"trampoline", "7"},
            {"ice", "6"}, {"moving block", "12"}, {"pics", "5"}, {"trap", "5"}, {"cannon", "8"},
            {"buzzsaw", "13"}, {"bat", "10"}, {"monkey", "9"}, {"fish", "6"}, {"trap zone", "6"},
            {"arrow", "8"}, {"ball", "6"}, {"fish zone", "5"}, {"mblock temp", "5"}, {"dot", "5"},
            {"star", "5"}, {"coin", "5"}, {"snake1", "7"}, {"snake2", "5"}, {"snake3", "5"},
            {"lava", "2"}, {"style", "4"}, {"snake", "8"}, {"bounce", "6"}, {"breakice", "5"},
            {"pickdot", "6"}, {"pickstar", "5"}, {"pickcoin", "6"}, {"buzzdie", "5"},
            {"teleport", "5"}, {"wallsnake", "6"}};
        unsigned i;
        for (i = 0; i < sizeof tools / sizeof *tools; ++i) {
            sl_append(&E.tool_list_length, S(tools[i].tool));
            sl_append(&E.tool_list_length, S(tools[i].len));
        }
    }
    E.tick_per_s = 100;
    E.temp_collision = S("false");
    E.previous_temp_collision = S("false");
}

/* ------------------------------------------------------------ RemoveFromMap | Fix Index */
static void RemoveFromMap_FixIndex(double progress, double offset, const char *tool, int effect)
{
    SList *l;
    if (!effect) l = index_of_map(tool);
    else l = &E.mapi_effects;
    /* iterative form of the tail recursion */
    while (progress < sl_len(l)) {
        sl_replace(l, progress + 1, N(sl_numat(l, progress + 1) - offset));
        progress += 2;
    }
}


/* ------------------------------------------------------------ QuickDelete / QuickAdd */
static void QuickDelete(double pos, double length, const char *tool)
{
    SList *m, *mi;
    int i;
    if (!(pos > 0)) return;
    m = map_of(tool); mi = index_of_map(tool);
    E.temp_index = sl_index_of(mi, sl_item(m, pos));
    for (i = 0; i < (int)R(length); ++i) sl_delete(m, pos);
    sl_delete(mi, E.temp_index + 1);
    sl_delete(mi, E.temp_index);
    RemoveFromMap_FixIndex(E.temp_index, length, tool, 0);
}

static void QuickAdd(SV x, SV y, const char *type, SV s1, SV s2, SV s3, SV s4, SV s5, SV s6, SV xf,
                     SV yf)
{
    SList *m = map_of(type), *mi = index_of_map(type);
    SV k = key3(N(R(sv_num(x))), N(R(sv_num(y))), type);
    (void)s5; (void)s6;
    sl_append(m, k);
    sl_append(mi, k);
    sl_append(mi, N(sl_len(m)));
    sl_append(m, S(type));
    sl_append(m, x);
    sl_append(m, y);
    if (s1.s[0]) sl_append(m, s1);
    if (s2.s[0]) sl_append(m, s2);
    if (s3.s[0]) sl_append(m, s3);
    if (s4.s[0]) sl_append(m, s4);
    if (m == &E.map_fixed && !strcmp(type, "mblock temp") && sv_join(xf, yf).s[0]) {
        double X = sv_num(x), Y = sv_num(y), Xf = sv_num(xf), Yf = sv_num(yf);
        /* the moving block pushes the player */
        if (!(fabs(E.Px - X) > 0.5) && !(fabs(E.Py - Y) > 1.4)) {
            if (sv_eq(xf, S("0")) && E.Xforce == 0) {
                if (E.Yforce * (Y - E.Py) > 0) E.Py = Y - E.Yforce;
            } else if (!sv_eq(xf, S("0")) && E.Xforce == 0) {
                if (E.Yforce * (Y - E.Py) > 0) { E.Py = Y - E.Yforce; E.Px = X; }
            } else if (E.Xforce != 0 && sv_eq(xf, S("0"))) {
                if (!(fabs(E.Py - Y) > 1) && (E.Py - Y) * Yf > 0)
                    E.Py = Y + ((E.Py > Y) - 0.5) * 2;
            }
        }
        if (!(fabs(E.Px - X) > 1.4) && !(fabs(E.Py - Y) > 0.5)) {
            if (sv_eq(yf, S("0")) && E.Yforce == 0) {
                if (E.Xforce * (X - E.Px) > 0) E.Px = X - E.Xforce;
            } else if (!sv_eq(yf, S("0")) && E.Yforce == 0) {
                if (E.Xforce * (X - E.Px) > 0) { E.Px = X - E.Xforce; E.Py = Y; }
            } else if (E.Yforce != 0 && sv_eq(yf, S("0"))) {
                if (!(fabs(E.Px - X) > 1) && (E.Px - X) * Xf > 0)
                    E.Px = X + ((E.Px > X) - 0.5) * 2;
            }
        }
    }
}

static SV E0(void) { return S(""); }

/* ------------------------------------------------------------ CheckEnemiesCollisions */
static void CheckEnemiesCollisions(SV x, SV y, SV pos, const char *source, int no_reset)
{
    SV k = key2(x, y);
    SV p = pos, none = S("");
    if (!no_reset) E.temp_collision = S("false");
    if (sl_text_contains(&E.mapi_fixed, k.s)) {
        CheckBlock_Fixed(x, y, "wall", "", none);
        CheckBlock_Fixed(x, y, "trap", "", none);
        CheckBlock_Fixed(x, y, "pics", "", none);
        CheckBlock_Fixed(x, y, "mblock temp", "", none);
        CheckBlock_Fixed(x, y, "limit", "", none);
    }
    if (streq(E.temp_collision, "false") && sl_text_contains(&E.mapi_special, k.s)) {
        CheckBlock_Special(x, y, "exit", "", none);
        CheckBlock_Special(x, y, "cannon", "", none);
        if (!(!strcmp(source, "bat") || !strcmp(source, "buzzsaw") || !strcmp(source, "arrow")))
            CheckBlock_Special(x, y, "bat", "", p);
        CheckBlock_Special(x, y, "ice", "", none);
        CheckBlock_Special(x, y, "fish", "", none);
        CheckBlock_Special(x, y, "teleporter", "", none);
        if (!strcmp(source, "buzzsaw")) CheckBlock_Special(x, y, "buzzsaw", "", p);
    }
}

/* ------------------------------------------------------------ Teleport Me Bro */
static void Teleport_Me_Bro(double pos_used, SV id)
{
    if (!sl_eqs(&E.map_special, pos_used + 5, "1")) return;
    if (pos_used + 4 == sl_index_of(&E.map_special, id)) {
        double t = pos_used + 5;
        while (!(t > sl_len(&E.map_special) || sv_eq(SP(t), id))) t += 1;
        if (t > sl_len(&E.map_special)) t = 0;
        E.temp_collision = N(t);
    } else {
        E.temp_collision = N(sl_index_of(&E.map_special, id));
    }
    if (sv_num(E.temp_collision) > 0) {
        double t = sv_num(E.temp_collision);
        engine_sound("Teleporter");
        E.Px = SPN(t - 2);
        E.Py = SPN(t - 1);
        CreateEffect(SP(t - 2), SP(t - 1), "teleport", E0(), 0);
        CreateEffect(SP(pos_used + 2), SP(pos_used + 3), "teleport", E0(), 0);
        SPSET(pos_used + 5, S("0"));
        SPSET(t + 1, S("0"));
    }
}

/* ------------------------------------------------------------ Trampoline */
static void TickMap_Advanced(double item_pos, SV is_value, int condition, SV new_value,
                             double time, double type);

static void Trampoline(const char *type, int xf, int yf, int nxf, int nyf, double bounce)
{
    char a[16], b[24];
    if (!sv_eq(SP(bounce + 4), S(type))) return;
    snprintf(a, sizeof a, "%d%d", xf, yf);
    {
        char fx[16], fy[16];
        sv_fmt(fx, sizeof fx, E.Xforce);
        sv_fmt(fy, sizeof fy, E.Yforce);
        snprintf(b, sizeof b, "%s%s", fx, fy);
    }
    if (!sv_eq(S(a), S(b))) return;
    TickMap_Advanced(bounce + 5, S("0"), 1, S("1"), 0.1, bounce);
    engine_sound("TrampolineBounce");
    E.Xforce = nxf;
    E.Yforce = nyf;
    E.Px = R(E.Px);
    E.Py = R(E.Py);
}

/* ------------------------------------------------------------ TickMap | Move */
static void MovingBlock_CheckCollisions(double progress, double x, double y, double xf, double yf,
                                        int same_align, double length);

static void TickMap_Move(double status, SV value, SV new_value, double timer, double X, double Y,
                         double progress, double speed)
{
    int snake = sl_eqs(&E.map_special, progress + 1, "snake");
    if (!(sv_eq(SP(status), value) || snake)) return;
    E.temp_x = R((SPN(progress + 2) + (X / 2 + (X / TPS) * speed)) * 100) / 100;
    E.temp_y = R((SPN(progress + 3) + (Y / 2 + (Y / TPS) * speed)) * 100) / 100;
    if (sl_eqs(&E.map_special, progress + 1, "moving block") && sl_eqs(&E.map_special, progress + 8, "1")) {
        E.temp_x += (SPN(progress + 9) - 1) * X * (X > 0);
        E.temp_y += (SPN(progress + 9) - 1) * Y * (Y > 0);
    }
    if (sl_eqs(&E.map_special, progress + 1, "moving block")) {
        MovingBlock_CheckCollisions(progress, E.temp_x, E.temp_y, X, Y,
                                    sl_eqs(&E.map_special, progress + 8, "1"), SPN(progress + 9));
    } else if (!snake) {
        CheckEnemiesCollisions(N(R(E.temp_x)), N(R(E.temp_y)), N(progress), SP(progress + 1).s, 0);
    }
    if (!streq(E.temp_collision, "false") && !snake) {
        SPSET(status, new_value);
        if (timer > 0) SPSET(status + 1, N(E.TickNb + TPS * timer));
        else SPSET(status + 1, S("0"));
        SPSET(progress + 2, N(R(SPN(progress + 2))));
        SPSET(progress + 3, N(R(SPN(progress + 3))));
        if (sl_eqs(&E.map_special, progress + 1, "bat")) engine_sound("BatBounce");
        if (sl_eqs(&E.map_special, progress + 1, "moving block")) engine_sound("MBlockBounce");
    } else {
        SPSET(progress + 2, N(R((SPN(progress + 2) + (X / TPS) * speed) * 100) / 100));
        SPSET(progress + 3, N(R((SPN(progress + 3) + (Y / TPS) * speed) * 100) / 100));
    }
    {
        SV k = key3(N(R(SPN(progress + 2))), N(R(SPN(progress + 3))), SP(progress + 1).s);
        SPSET(progress, k);
        sl_replace(&E.mapi_special, sl_index_of(&E.mapi_special, N(progress)) - 1, k);
    }
}

/* ------------------------------------------------------------ TickMap | Advanced */
static void fish_zone(double type, double dx, double dy, double time)
{
    QuickAdd(N(SPN(type + 2) + dx), N(dy + SPN(type + 3)), "fish zone", N(E.TickNb + TPS * time),
             E0(), E0(), E0(), E0(), E0(), E0(), E0());
}

static void TickMap_Advanced(double item_pos, SV is_value, int condition, SV new_value,
                             double time, double type)
{
    if (sl_eqs(&E.map_special, item_pos, is_value.s) && !(SPN(item_pos + 1) > E.TickNb) && condition) {
        double nv = sv_num(new_value);
        SPSET(item_pos, new_value);
        if (time > 0) SPSET(item_pos + 1, N(E.TickNb + TPS * time));
        else SPSET(item_pos + 1, S("0"));
        if (sl_eqs(&E.map_special, type + 1, "snake1")) {
            if (nv > 1) {
                if (nv == 2) { engine_sound("SnakeAppear"); E.temp_collision = S("1"); }
                else if (nv == 3) E.temp_collision = S("2");
                else if (nv == 31) E.temp_collision = S("end");
                else E.temp_collision = S("x");
                if (sv_eq(SP(type + 9), SP(type + 14)))
                    QuickAdd(SP(type + 9), SP(type + 10), "snake", S("0"),
                             N(((SPN(type + 15) > SPN(type + 10)) - 0.5) * 2), SP(type + 4),
                             E.temp_collision, E0(), E0(), E0(), E0());
                else
                    QuickAdd(SP(type + 9), SP(type + 10), "snake",
                             N(((SPN(type + 14) > SPN(type + 9)) - 0.5) * 2), S("0"), SP(type + 4),
                             E.temp_collision, E0(), E0(), E0(), E0());
            } else {
                engine_sound("SnakeRun");
            }
        }
        if (sl_eqs(&E.map_special, type + 1, "monkey")) {
            if (nv == 3) {
                engine_sound("MonkeyBall");
                QuickAdd(SP(type + 2), SP(type + 3), "ball", S("120"), N(E.TickNb + TPS * time),
                         E0(), E0(), E0(), E0(), E0(), E0());
            }
            if (nv == 4) engine_sound("MonkeyHide");
        }
        if (sl_eqs(&E.map_special, type + 1, "trap zone")) {
            if (nv == 2) engine_sound("TrapON");
            if (nv == 4) engine_sound("TrapOFF");
        }
        if (sl_eqs(&E.map_special, type + 1, "cannon") && nv == 1) {
            engine_sound("Arrow");
            QuickAdd(N(SPN(type + 2) + SPN(type + 4) / 2), N(SPN(type + 3) + SPN(type + 5) / 2),
                     "arrow", SP(type + 4), SP(type + 5), S("0"), S("0"), E0(), E0(), E0(), E0());
        }
        if (sl_eqs(&E.map_special, type + 1, "fish")) {
            if (nv == 5) engine_sound("FishSmall");
            if (nv == 1) engine_sound("FishBig");
            if (nv == 4) {
                fish_zone(type, 1, 1, time); fish_zone(type, 1, 0, time);
                fish_zone(type, 1, -1, time); fish_zone(type, -1, 1, time);
                fish_zone(type, -1, 0, time); fish_zone(type, -1, -1, time);
                fish_zone(type, 0, 1, time); fish_zone(type, 0, -1, time);
            }
        }
        if (sl_eqs(&E.map_special, type + 1, "fish zone")) { QuickDelete(type, 5, "fish zone"); E.temp_tick = 0; }
        if (sl_eqs(&E.map_special, type + 1, "arrow")) { QuickDelete(type, 8, "arrow"); E.temp_tick = 0; }
    } else if (sl_eqs(&E.map_special, type + 1, "monkey") && sl_eqs(&E.map_special, item_pos, is_value.s)) {
        double iv = sv_num(is_value), c = cos(3.14159265358979 / 180.0 * 180 *
                                              ((SPN(type + 8) - E.TickNb) / TPS));
        if (iv == 1) SPSET(type + 6, N(200 - 80 * c));
        if (iv == 2) SPSET(type + 6, S("120"));
        if (iv == 4) SPSET(type + 6, N(120 + 80 * c));
    }
}

/* ------------------------------------------------------------ AddCollision, CheckBlock | * */
static void AddCollision(SV x, SV y, SV type)
{
    E.temp_collision_pos = sl_len(&E.checked) + 1;
    sl_append(&E.checked, key3(N(R(sv_num(x))), N(R(sv_num(y))), type.s));
    sl_append(&E.checked, type);
    sl_append(&E.checked, x);
    sl_append(&E.checked, y);
}

static SV tool_key(SV x, SV y, const char *tool)
{
    return key3(x, y, tool);    /* join(join(X, ':'), join(Y, join(':', Tool))) */
}

static void CheckBlock_Special(SV x, SV y, const char *tool, const char *source, SV pos)
{
    SV k;
    if (!streq(E.temp_collision, "false")) return;
    k = tool_key(x, y, tool);
    E.temp_checkblock = sl_numat(&E.mapi_special, sl_index_of(&E.mapi_special, k) + 1);
    E.temp_collision_pos = 0;
    if (!(E.temp_checkblock > 0)) return;
    if (!strcmp(tool, "trap zone")) {
        if (sv_contains("23", SP(E.temp_checkblock + 4).s) && SP(E.temp_checkblock + 4).s[0]) {
            E.temp_collision = S(tool);
            E.temp_collision_pos = E.temp_checkblock;
            if (!strcmp(source, "Player"))
                AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                             SP(E.temp_collision_pos + 1));
        }
    } else if (!strcmp(tool, "ice")) {
        SV st = SP(E.temp_checkblock + 5);
        if (!strcmp(source, "Player") || !strcmp(source, "snake")) {
            if (st.s[0] && sv_contains("3", st.s)) {
                E.temp_collision = S(tool);
                E.temp_collision_pos = E.temp_checkblock;
                AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                             SP(E.temp_collision_pos + 1));
            }
        } else if (st.s[0] && sv_contains("013", st.s)) {
            E.temp_collision = S(tool);
            E.temp_collision_pos = E.temp_checkblock;
        }
    } else if (!strcmp(tool, "bat") || !strcmp(tool, "buzzsaw")) {
        if (sv_eq(pos, N(E.temp_checkblock))) {
            /* hide this item's own key to find another one on the same cell */
            int own = sl_index_of(&E.mapi_special, N(E.temp_checkblock));
            sl_replace(&E.mapi_special, own - 1, S(":temp:"));
            {
                double other = sl_numat(&E.mapi_special, sl_index_of(&E.mapi_special, k) + 1);
                if (other > 0) E.temp_checkblock = other;
            }
            sl_replace(&E.mapi_special, sl_index_of(&E.mapi_special, N(E.temp_checkblock)) - 1, k);
        }
        if (!sv_eq(pos, N(E.temp_checkblock))) {
            if (!strcmp(source, "Player") && !strcmp(tool, "buzzsaw")) {
                if (SPN(E.temp_checkblock + 8) < 4) {
                    E.temp_collision = S(tool);
                    E.temp_collision_pos = E.temp_checkblock;
                    AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                                 SP(E.temp_collision_pos + 1));
                }
            } else {
                E.temp_collision = S(tool);
                E.temp_collision_pos = E.temp_checkblock;
                if (!strcmp(source, "Player"))
                    AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                                 SP(E.temp_collision_pos + 1));
            }
        }
    } else if (!strcmp(tool, "arrow")) {
        if (!strcmp(source, "Player") && sl_eqs(&E.map_special, E.temp_checkblock + 6, "0")) {
            E.temp_collision = S(tool);
            E.temp_collision_pos = E.temp_checkblock;
            AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                         SP(E.temp_collision_pos + 1));
        }
    } else {
        E.temp_collision = S(tool);
        E.temp_collision_pos = E.temp_checkblock;
        if (!strcmp(source, "Player"))
            AddCollision(SP(E.temp_collision_pos + 2), SP(E.temp_collision_pos + 3),
                         SP(E.temp_collision_pos + 1));
    }
}

static void CheckBlock_Fixed(SV x, SV y, const char *tool, const char *source, SV pos)
{
    (void)pos;
    if (!streq(E.temp_collision, "false")) return;
    E.temp_checkblock = sl_numat(&E.mapi_fixed, sl_index_of(&E.mapi_fixed, tool_key(x, y, tool)) + 1);
    E.temp_collision_pos = 0;
    if (E.temp_checkblock > 0) {
        E.temp_collision = S(tool);
        E.temp_collision_pos = E.temp_checkblock;
        if (!strcmp(source, "Player"))
            AddCollision(sl_item(&E.map_fixed, E.temp_collision_pos + 2),
                         sl_item(&E.map_fixed, E.temp_collision_pos + 3),
                         sl_item(&E.map_fixed, E.temp_collision_pos + 1));
    }
}

static void CheckBlock_Collectables(SV x, SV y, const char *tool)
{
    if (!streq(E.temp_collision, "false")) return;
    E.temp_checkblock = sl_numat(&E.mapi_coll, sl_index_of(&E.mapi_coll, tool_key(x, y, tool)) + 1);
    E.temp_collision_pos = 0;
    if (E.temp_checkblock > 0) {
        E.temp_collision = S(tool);
        E.temp_collision_pos = E.temp_checkblock;
    }
}

/* ------------------------------------------------------------ TickMap | Collectables */
static void TickMap_Collectables(SV x, SV y)
{
    if (!sl_text_contains(&E.mapi_coll, key2(x, y).s)) return;
    E.temp_collision = S("false");
    CheckBlock_Collectables(x, y, "dot");
    CheckBlock_Collectables(x, y, "coin");
    CheckBlock_Collectables(x, y, "star");
    if (streq(E.temp_collision, "false")) return;
    if (streq(sl_item(&E.map_coll, E.temp_collision_pos + 4), "0")) {
        char pick[32];
        sl_replace(&E.map_coll, E.temp_collision_pos + 4, S("1"));
        snprintf(pick, sizeof pick, "pick%s", E.temp_collision.s);
        CreateEffect(x, y, pick, E0(), 0);
        if (streq(E.temp_collision, "coin")) { engine_sound("Coin"); Stage.Coins += 1; }
        else if (streq(E.temp_collision, "dot")) engine_sound("Dot");
        else if (streq(E.temp_collision, "star")) { engine_sound("Star"); Stage.CollectedStars += 1; }
    }
}

/* ------------------------------------------------------------ CheckDie */
static void CheckDie(SV x, SV y)
{
    SV k = key2(x, y), none = S("");
    E.temp_collision = S("false");
    if (sl_text_contains(&E.map_fixed, k.s)) CheckBlock_Fixed(x, y, "pics", "Player", none);
    if (streq(E.temp_collision, "false") && sl_text_contains(&E.mapi_special, k.s)) {
        CheckBlock_Special(x, y, "exit", "Player", none);
        CheckBlock_Special(x, y, "snake", "Player", none);
        CheckBlock_Special(x, y, "buzzsaw", "Player", none);
        CheckBlock_Special(x, y, "trap zone", "Player", none);
        CheckBlock_Special(x, y, "fish zone", "Player", none);
        CheckBlock_Special(x, y, "arrow", "Player", none);
        CheckBlock_Special(x, y, "bat", "Player", none);
        CheckBlock_Special(x, y, "ball", "Player", none);
    }
    if (E.Lava > 0 && !(R(-10 + E.Lava * Stage.GameTIMER) < R(E.Py))) E.temp_collision = S("lava");
}

/* ------------------------------------------------------------ PlayerInteractions */
static void CheckPlayerCollisions(double X, double Y)
{
    SV x = N(X), y = N(Y), k = key2(x, y), none = S("");
    E.temp_collision = S("false");
    E.temp_collision_pos = 0;
    if (sl_text_contains(&E.mapi_fixed, k.s)) {
        CheckBlock_Fixed(x, y, "wall", "Player", none);
        CheckBlock_Fixed(x, y, "trap", "Player", none);
        CheckBlock_Fixed(x, y, "limit", "Player", none);
        CheckBlock_Fixed(x, y, "mblock temp", "Player", none);
    }
    if (streq(E.temp_collision, "false") && sl_text_contains(&E.mapi_special, k.s)) {
        CheckBlock_Special(x, y, "cannon", "Player", none);
        CheckBlock_Special(x, y, "ice", "Player", none);
        CheckBlock_Special(x, y, "fish", "Player", none);
    }
}

#define CC(i) sl_numat(&E.checked, (i))

static void PlayerInteractions(int vertical)
{
    sl_clear(&E.checked);
    if (vertical) {
        CheckPlayerCollisions(R(E.Px - 0.99), R(E.Py));
        if (streq(E.temp_collision, "false")) CheckPlayerCollisions(R(E.Px - 1), R(E.Py));
        E.temp_collision_side1 = E.temp_collision; E.temp_collision_pos1 = E.temp_collision_pos;
        CheckPlayerCollisions(R(E.Px + 0.99), R(E.Py));
        if (streq(E.temp_collision, "false")) CheckPlayerCollisions(R(E.Px + 1), R(E.Py));
        E.temp_collision_side2 = E.temp_collision; E.temp_collision_pos2 = E.temp_collision_pos;
    } else {
        CheckPlayerCollisions(R(E.Px), R(E.Py - 0.99));
        if (streq(E.temp_collision, "false")) CheckPlayerCollisions(R(E.Px), R(E.Py - 1));
        E.temp_collision_side1 = E.temp_collision; E.temp_collision_pos1 = E.temp_collision_pos;
        CheckPlayerCollisions(R(E.Px), R(E.Py + 0.99));
        if (streq(E.temp_collision, "false")) CheckPlayerCollisions(R(E.Px), R(E.Py + 1));
        E.temp_collision_side2 = E.temp_collision; E.temp_collision_pos2 = E.temp_collision_pos;
    }
    CheckPlayerCollisions(R(E.Px + E.Xforce), R(E.Py + E.Yforce));
    {
        int hit = !streq(E.temp_collision, "false");
        int s1 = !streq(E.temp_collision_side1, "false"), s2 = !streq(E.temp_collision_side2, "false");
        if (vertical) {
            if (hit) E.Py = CC(E.temp_collision_pos + 3) - E.Yforce;
            if (s1 && fabs(E.Px - CC(E.temp_collision_pos1 + 2)) < 1.01) E.Px = CC(E.temp_collision_pos1 + 2) + 1;
            else if (s2 && fabs(E.Px - CC(E.temp_collision_pos2 + 2)) < 1.01) E.Px = CC(E.temp_collision_pos2 + 2) - 1;
            else E.Px = hit ? CC(E.temp_collision_pos + 2) : R(E.Px);
        } else {
            if (hit) E.Px = CC(E.temp_collision_pos + 2) - E.Xforce;
            if (s1 && fabs(E.Py - CC(E.temp_collision_pos1 + 3)) < 1.01) E.Py = CC(E.temp_collision_pos1 + 3) + 1;
            else if (s2 && fabs(E.Py - CC(E.temp_collision_pos2 + 3)) < 1.01) E.Py = CC(E.temp_collision_pos2 + 3) - 1;
            else E.Py = hit ? CC(E.temp_collision_pos + 3) : R(E.Py);
        }
    }
}

/* ------------------------------------------------------------ cam pos */
static void cam_pos(void)
{
    E.MapX += (E.Px - E.MapX) / 8;
    E.MapY += (E.Py - E.MapY) / 8;
}

/* ------------------------------------------------------------ CheckTouchControls
 * The PSP has no touch drag; the arrow keys are read in Tick as in the reference. */
static void CheckTouchControls(int in_game, int set) { (void)in_game; (void)set; }

/* ------------------------------------------------------------ Tick */
static void Add_Position_to_History(double x, double y);
static void Add_Force_to_History(double x, double y);
static void TrailUpdate(void);

static void Tick(double px, double py)
{
    CheckDie(N(px), N(py));
    if (!streq(E.temp_collision, "false")) {
        sl_clear(&E.history);
        sl_clear(&E.map_effects);
        sl_clear(&E.mapi_effects);
        if (streq(E.temp_collision, "exit")) {
            engine_broadcast("GameWin");
            E.Px = R(E.Px);
            E.Py = R(E.Py);
        } else {
            engine_broadcast("GameDie");
        }
        Add_Position_to_History(E.Px, E.Py);
        return;
    }
    PlayerInteractions(E.Xforce == 0);
    if (!streq(E.temp_collision, "false")) {
        E.is_player_on_a_wall = 1;
        if (streq(E.previous_temp_collision, "false")) {
            engine_sound("PlayerStop");
            CreateEffect(N(R(E.Px)), N(R(E.Py)), "bounce", E0(), 0);
        }
        CheckTouchControls(1, 1);
        if (Stage.key_up) { E.Xforce = 0; E.Yforce = 1; }
        if (Stage.key_down) { E.Xforce = 0; E.Yforce = -1; }
        if (Stage.key_right) { E.Xforce = 1; E.Yforce = 0; }
        if (Stage.key_left) { E.Xforce = -1; E.Yforce = 0; }
    } else {
        E.is_player_on_a_wall = 0;
        CheckTouchControls(1, 0);
        if (!streq(E.previous_temp_collision, "false")) engine_sound("PlayerMove");
        E.Px += R(E.Xforce / TPS * 40 * 100) / 100;
        E.Py += R(E.Yforce / TPS * 40 * 100) / 100;
    }
    E.previous_temp_collision = E.temp_collision;
    if (E.Px == E.previous_Px && E.Py == E.previous_Py) Add_Position_to_History(E.Px, E.Py);
    else Add_Force_to_History(E.Px - E.previous_Px, E.Py - E.previous_Py);
    E.previous_Px = E.Px;
    E.previous_Py = E.Py;
    TrailUpdate();
}

/* ------------------------------------------------------------ TickMap | Special, TickLoop */
static void TickMap_Item(SV x, SV y, SV type, double progress, SV item_x, SV item_y, int effects);

static void TickMap_Special(double progress)
{
    while (progress < sl_len(&E.mapi_special)) {
        SV x = N(R(E.Px)), y = N(R(E.Py));
        if (sv_contains(sl_str(&E.mapi_special, progress), ":")) {
            double p = sl_numat(&E.mapi_special, progress + 1);
            E.temp_tick = 1;
            TickMap_Item(x, y, SP(p + 1), p, SP(p + 2), SP(p + 3), 0);
            progress += E.temp_tick * 2;
        } else {
            progress += 1;
        }
    }
}

static void TickMap_Effects(double progress);

void TickLoop(void)
{
    while (E.TickNb < Stage.GameTIMER * TPS) {
        E.TickNb += 1;
        if (E.EditorMode) {
            E.Px = 0; E.Py = 0; E.Xforce = 0; E.Yforce = -1;
        } else if (Stage.GameStatus == 1 || Stage.GameStatus == 0) {
            if (Stage.GameStatus == 1 && Stage.in_game_backdrop) {
                Stage.GameTimeSpent += 1.0 / TPS;
                E.CurrentGameTimeSpent += 1.0 / TPS;
            }
            TickMap_Special(1);
            TickMap_Collectables(N(R(E.Px)), N(R(E.Py)));
            if (E.hd_graphics) TickMap_Effects(1);
            else { sl_clear(&E.map_effects); sl_clear(&E.mapi_effects); }
            Tick(R(E.Px), R(E.Py));
            cam_pos();
        }
    }
}

/* ------------------------------------------------------------ TickMap | Item */
static void BuzzsawCheckStart(double x, double y, double dirx, double diry, double length,
                              double progress);
static void BuzzSaw_Update(double progress, double x, double y, double xf, double yf, double step);
static void Buzzsaw_Move(double progress, double x, double y, double xf, double yf, double step);
static void DeleteWallsnake(SV x, SV y, double pos);
static void DeleteEffect(double pos, double length, const char *tool);
static void GenerateWallsnake(SV x, SV y);

static double engine_tool_length(const char *tool)
{
    /* a small memo of ToolListLength lookups (the list never changes) */
    static char names[48][24];
    static double vals[48];
    static int n;
    int i;
    SList *l = &E.tool_list_length;
    for (i = 0; i < n; ++i) if (!strcmp(names[i], tool)) return vals[i];
    if (n < 48 && strlen(tool) < 24) {
        snprintf(names[n], sizeof names[n], "%s", tool);
        vals[n] = sl_numat(l, sl_index_of(l, S(tool)) + 1);
        return vals[n++];
    }
    return sl_numat(l, sl_index_of(l, S(tool)) + 1);
}

static int at_item(double progress, SV x, SV y, const char *type)
{
    return sv_eq(SP(progress), key3(x, y, type));
}

static void TickMap_Item(SV x, SV y, SV type, double progress, SV item_x, SV item_y, int effects)
{
    const char *t = type.s;
    double X = sv_num(x), Y = sv_num(y), IX = sv_num(item_x), IY = sv_num(item_y);
    if (effects) {
        if (sv_eq(type, S("wallsnake"))) {
            DeleteWallsnake(item_x, item_y, progress);
        } else {
            double len = engine_tool_length(t);
            if (!(sl_numat(&E.map_effects, progress + len - 1) > E.TickNb)) {
                E.temp_tick = 0;
                DeleteEffect(progress, len, t);
            }
        }
        return;
    }
    if (sv_eq(type, S("teleporter"))) {
        if (at_item(progress, x, y, "teleporter")) Teleport_Me_Bro(progress, SP(progress + 4));
        else SPSET(progress + 5, S("1"));
    } else if (sv_eq(type, S("trampoline"))) {
        if (at_item(progress, x, y, "trampoline")) {
            Trampoline("1", 1, 0, 0, 1, progress);
            Trampoline("1", 0, -1, -1, 0, progress);
            Trampoline("2", 0, -1, 1, 0, progress);
            Trampoline("2", -1, 0, 0, 1, progress);
            Trampoline("3", -1, 0, 0, -1, progress);
            Trampoline("3", 0, 1, 1, 0, progress);
            Trampoline("4", 1, 0, 0, -1, progress);
            Trampoline("4", 0, 1, -1, 0, progress);
        }
        TickMap_Advanced(progress + 5, S("1"), 1, S("2"), 0.1, -1);
        TickMap_Advanced(progress + 5, S("2"), 1, S("0"), 0, -1);
    } else if (sv_eq(type, S("ice"))) {
        if (sl_eqs(&E.map_special, progress + 5, "0")) {
            if (at_item(progress, x, y, "ice")) {
                engine_sound("Ice");
                CreateEffect(x, y, "breakice", E0(), 0);
                SPSET(progress + 5, S("1"));
            }
        } else if (sl_eqs(&E.map_special, progress + 5, "1") && !at_item(progress, x, y, "ice")) {
            SPSET(progress + 5, SP(progress + 4));
        }
    } else if (sv_eq(type, S("moving block"))) {
        int i, n;
        if (sl_eqs(&E.map_special, progress + 8, "1")) { E.temp_xf = fabs(SPN(progress + 6)); E.temp_yf = fabs(SPN(progress + 7)); }
        else { E.temp_xf = fabs(SPN(progress + 7)); E.temp_yf = fabs(SPN(progress + 6)); }
        n = (int)R(SPN(progress + 9));
        for (i = 0; i < n; ++i) {
            SV k = key3(N(R(IX + i * E.temp_xf)), N(R(IY + i * E.temp_yf)), "mblock temp");
            QuickDelete(sl_index_of(&E.map_fixed, k), 5, "mblock temp");
        }
        TickMap_Move(progress + 10, S("0"), S("1"), 0.5, SPN(progress + 6), SPN(progress + 7), progress, 30);
        TickMap_Advanced(progress + 10, S("1"), 1, S("2"), 0, -1);
        TickMap_Move(progress + 10, S("2"), S("3"), 0.5, -SPN(progress + 6), -SPN(progress + 7), progress, 30);
        TickMap_Advanced(progress + 10, S("3"), 1, S("0"), 0, -1);
        for (i = 0; i < n; ++i) {
            double sgn = (sv_contains("01", SP(progress + 10).s) && SP(progress + 10).s[0] ? 1 : 0) - 0.5;
            QuickAdd(N(SPN(progress + 2) + i * E.temp_xf), N(SPN(progress + 3) + i * E.temp_yf),
                     "mblock temp", S("false"), E0(), E0(), E0(), E0(), E0(),
                     N(SPN(progress + 6) * sgn * 2), N(SPN(progress + 7) * sgn * 2));
        }
    } else if (sv_eq(type, S("trap zone"))) {
        TickMap_Advanced(progress + 4, S("0"), at_item(progress, x, y, "trap zone"), S("1"), 0.5, -1);
        TickMap_Advanced(progress + 4, S("1"), 1, S("2"), 0.05, progress);
        TickMap_Advanced(progress + 4, S("2"), 1, S("3"), 0.95, -1);
        TickMap_Advanced(progress + 4, S("3"), 1, S("4"), 0.05, progress);
        TickMap_Advanced(progress + 4, S("4"), 1, S("0"), 0, -1);
    } else if (sv_eq(type, S("cannon"))) {
        TickMap_Advanced(progress + 6, S("0"), 1, S("1"), 0.05, progress);
        TickMap_Advanced(progress + 6, S("1"), 1, S("2"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("2"), 1, S("3"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("3"), 1, S("4"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("4"), 1, S("0"), 0.9, -1);
    } else if (sv_eq(type, S("buzzsaw"))) {
        if (sl_eqs(&E.map_special, progress + 8, "0")) {
            if ((!(fabs(IX - X) > 10) && Y == IY) || (!(fabs(IY - Y) > 10) && X == IX))
                BuzzsawCheckStart(IX, IY, ((IX < X) - 0.5) * 2 * (Y == IY),
                                  ((IY < Y) - 0.5) * 2 * (X == IX),
                                  fabs((IX - X) + (IY - Y)) - 1, progress);
        } else if (sl_eqs(&E.map_special, progress + 8, "3")) {
            BuzzSaw_Update(progress, IX, IY, SPN(progress + 6), SPN(progress + 7), SPN(progress + 10));
        } else if (sl_eqs(&E.map_special, progress + 8, "2")) {
            Buzzsaw_Move(progress, IX, IY, SPN(progress + 6), SPN(progress + 7), SPN(progress + 10));
        } else {
            TickMap_Advanced(progress + 8, S("1"), 1, S("2"), 0, -1);
        }
    } else if (sv_eq(type, S("arrow"))) {
        TickMap_Move(progress + 6, S("0"), S("1"), 0.05, SPN(progress + 4), SPN(progress + 5), progress, 20);
        TickMap_Advanced(progress + 6, S("1"), 1, S("2"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("2"), 1, S("3"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("3"), 1, S("4"), 0.05, -1);
        TickMap_Advanced(progress + 6, S("4"), 1, S("delete"), 0, progress);
    } else if (sv_eq(type, S("bat"))) {
        TickMap_Move(progress + 8, S("0"), S("1"), 0.5, SPN(progress + 6), SPN(progress + 7), progress, 5);
        TickMap_Advanced(progress + 8, S("1"), 1, S("2"), 0, -1);
        TickMap_Move(progress + 8, S("2"), S("3"), 0.5, -SPN(progress + 6), -SPN(progress + 7), progress, 5);
        TickMap_Advanced(progress + 8, S("3"), 1, S("0"), 0, -1);
    } else if (sv_eq(type, S("monkey"))) {
        if (sl_eqs(&E.map_special, progress + 7, "0")) {
            SPSET(progress + 6, S("200"));
            if (at_item(progress, x, y, "monkey")) {
                engine_sound("MonkeyShow");
                SPSET(progress + 2, N(X + engine_random_int(-4, 4)));
                SPSET(progress + 7, S("1"));
                SPSET(progress + 8, N(E.TickNb + TPS * 0.5));
            }
        }
        TickMap_Advanced(progress + 7, S("1"), 1, S("2"), 1.5, progress);
        TickMap_Advanced(progress + 7, S("2"), 1, S("3"), 1, progress);
        TickMap_Advanced(progress + 7, S("3"), 1, S("4"), 0.5, progress);
        TickMap_Advanced(progress + 7, S("4"), 1, S("5"), 0, progress);
        if (sl_eqs(&E.map_special, progress + 7, "5")) SPSET(progress + 6, S("200"));
        SPSET(progress + 3, N(SPN(progress + 6) / (12 * Stage.MapZoom) + E.MapY));
    } else if (sv_eq(type, S("ball"))) {
        SV k;
        SPSET(progress + 4, N(-200 + 320 * sin(3.14159265358979 / 180.0 * 90 *
                                                ((SPN(progress + 5) - E.TickNb) / TPS))));
        SPSET(progress + 3, N(SPN(progress + 4) / (12 * Stage.MapZoom) + E.MapY));
        k = key3(SP(progress + 2), N(R(SPN(progress + 3))), "ball");
        sl_replace(&E.mapi_special, sl_index_of(&E.mapi_special, SP(progress)), k);
        SPSET(progress, k);
        if (SPN(progress + 5) - E.TickNb == 0) QuickDelete(progress, 6, "ball");
    } else if (sv_eq(type, S("fish"))) {
        TickMap_Advanced(progress + 4, S("0"), 1, S("1"), 0.075, progress);
        TickMap_Advanced(progress + 4, S("1"), 1, S("2"), 0.075, -1);
        TickMap_Advanced(progress + 4, S("2"), 1, S("3"), 0.075, -1);
        TickMap_Advanced(progress + 4, S("3"), 1, S("4"), 0.675, progress);
        TickMap_Advanced(progress + 4, S("4"), 1, S("5"), 0.075, progress);
        TickMap_Advanced(progress + 4, S("5"), 1, S("6"), 0.075, -1);
        TickMap_Advanced(progress + 4, S("6"), 1, S("7"), 0.075, -1);
        TickMap_Advanced(progress + 4, S("7"), 1, S("0"), 1, -1);
    } else if (sv_eq(type, S("snake1"))) {
        TickMap_Advanced(progress + 5, S("0"), X == IX && Y == IY, S("1"), 1, progress);
        TickMap_Advanced(progress + 5, S("1"), 1, S("2"), 0.05, progress);
        if (SPN(progress + 5) < 31 && SPN(progress + 5) > 1)
            TickMap_Advanced(progress + 5, SP(progress + 5), 1, N(SPN(progress + 5) + 1), 0.05, progress);
    } else if (sv_eq(type, S("snake"))) {
        SV k = key3(N(R(IX - SPN(progress + 4) / 4)), N(R(IY - SPN(progress + 5) / 4)), "snake3");
        double tc = sl_index_of(&E.mapi_special, k);
        E.temp_collision = N(tc);
        if (tc > 0 && sv_eq(SP(progress + 6), SP(sl_numat(&E.mapi_special, tc + 1) + 4))) {
            QuickDelete(progress, 8, "snake");
        } else {
            TickMap_Move(progress + 8, S("0"), S("1"), 0, SPN(progress + 4), SPN(progress + 5), progress, 20);
            if (E.hd_graphics) GenerateWallsnake(item_x, item_y);
        }
    } else if (sv_eq(type, S("fish zone"))) {
        TickMap_Advanced(progress + 3, SP(progress + 3), 1, S("delete"), 0, progress);
    }
}

/* ------------------------------------------------------------ buzzsaw start/move, moving block */
static void Trail_ID(SV previous, int buzzsaw);
static void Buzzsaw_Die(double progress, double x, double y, double xf, double yf, double step);

static void BuzzsawCheckStart(double x, double y, double dirx, double diry, double length,
                              double progress)
{
    int i, n = (int)R(length);
    E.temp_count = 0;
    E.temp_collision = S("false");
    for (i = 0; i < n; ++i) {
        E.temp_count += 1;
        if (streq(E.temp_collision, "false"))
            CheckEnemiesCollisions(N(x + E.temp_count * dirx), N(y + E.temp_count * diry), S(""),
                                   "buzzsaw", 0);
    }
    if (!streq(E.temp_collision, "false")) return;
    engine_sound("BuzzsawStart");
    SPSET(progress + 6, N(dirx));
    SPSET(progress + 7, N(diry));
    SPSET(progress + 8, S("1"));
    SPSET(progress + 9, N(E.TickNb + TPS * 0.5));
    Trail_ID(sl_item(&E.history, sl_len(&E.history) - 4), 1);
    SPSET(progress + 10, N(E.temp_count));
    SPSET(progress + 11, N(E.Px));
    SPSET(progress + 12, N(E.Py));
}

static void Buzzsaw_Move(double progress, double x, double y, double xf, double yf, double step)
{
    SV k;
    if (R(x) == R(SPN(progress + 11)) && R(y) == R(SPN(progress + 12))) {
        SPSET(progress + 2, N(R(SPN(progress + 2))));
        SPSET(progress + 3, N(R(SPN(progress + 3))));
        SPSET(progress + 8, S("3"));
    } else {
        SPSET(progress + 2, N(x + xf / TPS * 7.5));
        SPSET(progress + 3, N(y + yf / TPS * 7.5));
        Buzzsaw_Die(progress, x, y, xf, yf, step);
    }
    k = key3(N(R(x + xf / TPS * 7.5)), N(R(y + yf / TPS * 7.5)), "buzzsaw");
    sl_replace(&E.mapi_special, sl_index_of(&E.mapi_special, SP(progress)), k);
    SPSET(progress, k);
}


static void MovingBlock_CheckCollisions(double progress, double x, double y, double xf, double yf,
                                        int same_align, double length)
{
    SV p = N(progress);
    if (same_align) {
        if (!(fabs(E.Px - x) > 0.5) && !(fabs(E.Py - y) > 0.5))
            CheckEnemiesCollisions(N(R(x + xf)), N(R(y + yf)), p, "", 0);
        else
            CheckEnemiesCollisions(N(R(x)), N(R(y)), p, "", 0);
    } else {
        int i, n = (int)R(length);
        E.temp_count = 0;
        E.temp_collision = S("false");
        for (i = 0; i < n; ++i) {
            if (streq(E.temp_collision, "false")) {
                double cx = x + E.temp_count * fabs(yf), cy = y + E.temp_count * fabs(xf);
                if (!(fabs(E.Px - cx) > 0.5) && !(fabs(E.Py - cy) > 0.5))
                    CheckEnemiesCollisions(N(R(cx + xf)), N(R(cy + yf)), p, "", 1);
                else
                    CheckEnemiesCollisions(N(R(cx)), N(R(cy)), p, "", 1);
            }
            E.temp_count += 1;
        }
    }
}

/* ------------------------------------------------------------ effects */
static void TickMap_Effects(double progress)
{
    while (progress < sl_len(&E.mapi_effects)) {
        if (sv_contains(sl_str(&E.mapi_effects, progress), ":")) {
            double p = sl_numat(&E.mapi_effects, progress + 1);
            E.temp_tick = 1;
            TickMap_Item(S(""), S(""), sl_item(&E.map_effects, p + 1), p,
                         sl_item(&E.map_effects, p + 2), sl_item(&E.map_effects, p + 3), 1);
            progress += E.temp_tick * 2;
        } else {
            progress += 1;
        }
    }
}

static void CreateEffect(SV x, SV y, const char *type, SV orientation, int pics_trap)
{
    SList *m = &E.map_effects, *mi = &E.mapi_effects;
    if (!strcmp(type, "wallsnake")) {
        SV k;
        snprintf(k.s, sizeof k.s, "%s:%s:%s:%s", x.s, y.s, type, orientation.s);
        if (!sl_has(mi, k)) {
            char o[24];
            sl_append(m, k);
            sl_append(mi, k);
            sl_append(mi, N(sl_len(m)));
            sl_append(m, S(type));
            sl_append(m, x);
            sl_append(m, y);
            snprintf(o, sizeof o, "%s%d", orientation.s, pics_trap ? 1 : 0);
            sl_append(m, S(o));
            sl_append(m, N(E.TickNb));
        }
        return;
    }
    {
        SV k = key3(N(R(sv_num(x))), N(R(sv_num(y))), type);
        SList *t = &E.tool_list_length;
        int ti = sl_index_of(t, S(type));
        sl_append(m, k);
        sl_append(mi, k);
        sl_append(mi, N(sl_len(m)));
        sl_append(m, S(type));
        sl_append(m, x);
        sl_append(m, y);
        if (streq(sl_item(t, ti + 1), "6")) {
            if (E.Xforce == 0) sl_append(m, S(E.Yforce == 1 ? "3" : "1"));
            else sl_append(m, S(E.Xforce == 1 ? "0" : "2"));
        }
        sl_append(m, N(E.TickNb + sl_numat(t, ti + 2) / 20 * TPS));
    }
}

static void DeleteEffect(double pos, double length, const char *tool)
{
    int i;
    if (!(pos > 0)) return;
    E.temp_index = sl_index_of(&E.mapi_effects, sl_item(&E.map_effects, pos));
    for (i = 0; i < (int)R(length); ++i) sl_delete(&E.map_effects, pos);
    sl_delete(&E.mapi_effects, E.temp_index + 1);
    sl_delete(&E.mapi_effects, E.temp_index);
    RemoveFromMap_FixIndex(E.temp_index, length, tool, 1);
}

static void wallsnake_checks(double X, double Y)
{
    SV x = N(X), y = N(Y), none = S("");
    CheckBlock_Fixed(x, y, "wall", "", none);
    CheckBlock_Fixed(x, y, "pics", "", none);
    CheckBlock_Fixed(x, y, "trap", "", none);
    CheckBlock_Special(x, y, "cannon", "", none);
    CheckBlock_Special(x, y, "ice", "snake", none);
}

static void GenerateWallsnake(SV xs, SV ys)
{
    double X = sv_num(xs), Y = sv_num(ys);
    E.temp_collision = S("false"); E.temp_collision_pos = 0;
    wallsnake_checks(floor(X), floor(Y));
    E.temp_collision_side1 = E.temp_collision; E.temp_collision_pos1 = E.temp_collision_pos;
    E.temp_collision = S("false"); E.temp_collision_pos = 0;
    wallsnake_checks(ceil(X), ceil(Y));
    if (E.temp_collision_pos > 0 && E.temp_collision_pos1 == 0) {
        CreateEffect(N(floor(X)), N(floor(Y)), "wallsnake", S(ceil(X) == floor(X) ? "3" : "0"),
                     sv_contains("picstrap", E.temp_collision.s));
    } else if (E.temp_collision_pos1 > 0 && E.temp_collision_pos == 0) {
        CreateEffect(N(ceil(X)), N(ceil(Y)), "wallsnake", S(ceil(X) == floor(X) ? "1" : "2"),
                     sv_contains("picstrap", E.temp_collision_side1.s));
    }
}

static void DeleteWallsnake(SV x, SV y, double pos)
{
    E.temp_collision = S("false"); E.temp_collision_pos = 0;
    CheckBlock_Special(x, y, "snake", "", S(""));
    if (E.temp_collision_pos == 0) DeleteEffect(pos, 6, "wallsnake");
}

/* ------------------------------------------------------------ move history and trail */
#define H(i) sl_item(&E.history, (i))
#define HL (sl_len(&E.history))

static void DeleteFromHistory(void)
{
    int i;
    if (HL == 2000) for (i = 0; i < 5; ++i) sl_delete(&E.history, 1);
}

static void Trail_ID(SV previous, int buzzsaw)
{
    char t[SV_LEN] = "";
    int n = (int)strlen(previous.s) - 1, i;
    for (i = 0; i < n; ++i) t[i] = previous.s[i + 1];
    t[n > 0 ? n : 0] = 0;
    snprintf(E.temp_count_s, sizeof E.temp_count_s, "%s", t);
    if (!buzzsaw) {
        SV v = N(sv_num(S(t)) + 1);
        snprintf(E.temp_count_s, sizeof E.temp_count_s, "%s", v.s);
        sl_append(&E.history, sv_join(S("#"), v));
    }
}

static void push_history(const char *kind, double a, double b)
{
    DeleteFromHistory();
    Trail_ID(H(HL - 4), 0);
    sl_append(&E.history, S(kind));
    sl_append(&E.history, N(E.TickNb));
    sl_append(&E.history, N(a));
    sl_append(&E.history, N(b));
}

static void Add_Position_to_History(double x, double y)
{
    if (streq(H(HL - 3), "Position")) {
        if (!(sv_eq(N(x), H(HL - 1)) && sv_eq(N(y), H(HL)))) push_history("Position", x, y);
    } else {
        push_history("Position", x, y);
    }
}

static double unit(double v) { return 1 * (v / fabs(v)); }   /* NaN for 0, as in the reference */

static void push_force(double x, double y)
{
    double ux = unit(x), uy = unit(y);
    DeleteFromHistory();
    Trail_ID(H(HL - 4), 0);
    sl_append(&E.history, S("Force"));
    sl_append(&E.history, N(E.TickNb));
    sl_append(&E.history, N(ux));
    sl_append(&E.history, N(uy));
}

static void Add_Force_to_History(double x, double y)
{
    if (streq(H(HL - 3), "Position")) {
        push_force(x, y);
    } else if (fabs(x) + fabs(y) > 1) {
        Add_Position_to_History(E.previous_Px, E.previous_Py);
        Add_Position_to_History(E.Px, E.Py);
    } else if (!(sv_eq(N(unit(x)), H(HL - 1)) && sv_eq(N(unit(y)), H(HL)))) {
        double a = fabs(x / x), b = fabs(y / y);
        if (a + b > 1) {   /* NaN compares false, as in the reference */
            Add_Position_to_History(E.previous_Px, E.previous_Py);
            Add_Position_to_History(E.Px, E.Py);
        } else {
            Add_Position_to_History(E.previous_Px, E.previous_Py);
            push_force(x, y);
        }
    }
}

static int hist_step(double step)
{
    return sl_index_of(&E.history, sv_join(S("#"), N(step)));
}

static void TrailUpdate(void)
{
    for (;;) {
        int i = hist_step(E.trailSTEP), j;
        if (!i) return;
        if (!(E.TickNb - sl_numat(&E.history, i + 2) > 10)) return;
        if (streq(H(i + 1), "Force")) {
            j = hist_step(E.trailSTEP + 1);
            if (j && fabs(sl_numat(&E.history, j + 3) - E.trailX) < 0.5 &&
                fabs(sl_numat(&E.history, j + 4) - E.trailY) < 0.5) {
                E.trailX = sl_numat(&E.history, j + 3);
                E.trailY = sl_numat(&E.history, j + 4);
                E.trailSTEP += 1;
                continue;
            }
            E.trailX += R(sl_numat(&E.history, i + 3) / TPS * 30 * 100) / 100;
            E.trailY += R(sl_numat(&E.history, i + 4) / TPS * 30 * 100) / 100;
            return;
        }
        E.trailX = sl_numat(&E.history, i + 3);
        E.trailY = sl_numat(&E.history, i + 4);
        E.trailSTEP += 1;
    }
}

/* ------------------------------------------------------------ buzzsaw update/die */
static void buzz_key(double progress)
{
    SV k = key3(N(R(SPN(progress + 2))), N(R(SPN(progress + 3))), "buzzsaw");
    sl_replace(&E.mapi_special, sl_index_of(&E.mapi_special, SP(progress)), k);
    SPSET(progress, k);
}

static void BuzzSaw_Update(double progress, double x, double y, double xf, double yf, double step)
{
    (void)xf; (void)yf;
    for (;;) {
        int i = hist_step(step), j;
        if (!i) { buzz_key(progress); return; }
        if (streq(H(i + 1), "Force")) {
            j = hist_step(step + 1);
            if (j && fabs(sl_numat(&E.history, j + 3) - x) < 0.3 &&
                fabs(sl_numat(&E.history, j + 4) - y) < 0.3) {
                SPSET(progress + 2, H(j + 3));
                SPSET(progress + 3, H(j + 4));
                SPSET(progress + 10, N(SPN(progress + 10) + 1));
            } else {
                Buzzsaw_Die(progress, x, y, sl_numat(&E.history, i + 3), sl_numat(&E.history, i + 4), step);
                SPSET(progress + 2, N(R((SPN(progress + 2) + sl_numat(&E.history, i + 3) / TPS * 7.5) * 100) / 100));
                SPSET(progress + 3, N(R((SPN(progress + 3) + sl_numat(&E.history, i + 4) / TPS * 7.5) * 100) / 100));
                buzz_key(progress);
                return;
            }
        } else {
            SPSET(progress + 10, N(SPN(progress + 10) + 1));
            SPSET(progress + 2, H(i + 3));
            SPSET(progress + 3, H(i + 4));
        }
        x = SPN(progress + 2); y = SPN(progress + 3); step = SPN(progress + 10);
    }
}

static void Buzzsaw_Die(double progress, double x, double y, double xf, double yf, double step)
{
    (void)step;
    CheckEnemiesCollisions(N(R(x + xf / 1.9)), N(R(y + yf / 1.9)), N(progress), "buzzsaw", 0);
    if (sv_contains("mblock temp", E.temp_collision.s) || sv_contains("teleporter", E.temp_collision.s) ||
        sv_contains("ice", E.temp_collision.s) || sv_contains("buzzsaw", E.temp_collision.s)) {
        SPSET(progress + 8, S("4"));
        CreateEffect(N(x), N(y), "buzzdie", E0(), 0);
        engine_sound("BuzzsawDie");
    }
}
