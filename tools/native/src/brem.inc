/* ---- BREM: the deploy button of the repair vehicles (W6, decision of the user, 2026-11-30) ------------------
 *
 * Included by wto.c after heal.inc. Research: R6 4.35.
 *
 * The BREM (tank_brem88, tank_bremt72, ability "support") carries the engine's SparesRechargerFacet: when it is on,
 * every tick it finds the vehicles around it and hands spare parts from its own stock to those that have fewer than
 * their maximum (logic.dll FUN_101BF320 -> FUN_101BF170 -> FUN_101BEC50). The facet is made switched off, and the
 * engine never switches it on for the player: the buttons "pack"/"unpack" of the command panel are shown only to
 * units with a facet derived from IRechargerFacet (game.dll FUN_10069C40), and ISparesRechargerFacet is not one of
 * them. The deploy order of the engine (AiSwitchSpecialModeOrder -> AiRechargeState) also plays the deploy animation,
 * which the BREM does not have.
 *
 * So the BREM gets the two buttons from here, and they switch the facet itself:
 *  - FUN_1006AB30 (thiscall(menu) "ret") shows the buttons of the selected units. Its call of FUN_10069C40 for every
 *    selected unit goes to brem_vis_filter: a BREM is noted (on or off) and left out of the engine's check; after the
 *    function the hook shows "unpack" for a BREM that is off and "pack" for one that is on.
 *  - FUN_1006A420 (thiscall(menu, char unpack) "ret 4") is the press of the buttons (pack 0, unpack 1). Its call of
 *    FUN_10069C40 goes to brem_act_filter: a BREM switches its facet on or off (methods +0x34 / +0x30, the same code
 *    as the refueler's) and gets no engine order; then the buttons are shown again.
 * Other units keep the engine's own check and order.
 */
#define GAME_FN_RECHARGER        0x10069C40u   /* cdecl(entity) -> its facet derived from IRechargerFacet, or 0 */
#define GAME_CALL_RECHARGER_ACT  0x1006A498u   /* E8 rel32 in FUN_1006A420 (press of pack / unpack) */
#define GAME_CALL_RECHARGER_VIS  0x1006B0F1u   /* E8 rel32 in FUN_1006AB30 (buttons of the selection) */
#define GAME_FN_PACK_PRESS       0x1006A420u   /* thiscall(menu, char unpack) "ret 4", starts 6A FF 68 */
#define GAME_FN_MENU_BUTTONS     0x1006AB30u   /* thiscall(menu) "ret", starts 6A FF 68 */
#define GAME_FN_SPARES_FACET     0x10019100u   /* cdecl(entity) -> its ISparesRechargerFacet facet, or 0 */
#define GAME_FN_SHOW_WIDGET      0x100A14E0u   /* cdecl(widget, char show) */
#define MENU_BUTTON_PACK         0x140         /* widget of Button_pack in the command menu */
#define MENU_BUTTON_UNPACK       0x188         /* widget of Button_unpack */
#define LOGIC_VT_SPARES          0x10323A7Cu   /* methods of SparesRechargerFacet */
#define SPARES_OFF               0x29          /* char: 1 - off (as made), 0 - working */
#define SPARES_VT_ON             0x34          /* thiscall(facet): +0x28 = +0x29 = 0 */
#define SPARES_VT_OFF            0x30          /* thiscall(facet): +0x29 = 1 */
#define BREM_VT_PROTOTYPE        0x20          /* entity: const std::string *, "table#sysname" */

typedef void *(__cdecl *brem_entity_fn)(void *entity);
typedef void (__attribute__((fastcall)) *brem_press_fn)(void *menu, int unused, int unpack);
typedef void (__attribute__((fastcall)) *brem_menu_fn)(void *menu);
typedef void (__cdecl *brem_show_fn)(void *widget, int show);
typedef void (__attribute__((fastcall)) *brem_facet_fn)(void *facet);
typedef char *(__attribute__((fastcall)) *brem_name_fn)(void *entity);

static brem_entity_fn g_brem_recharger = 0, g_brem_spares = 0;
static brem_press_fn  g_brem_press = 0;
static brem_menu_fn   g_brem_buttons = 0;
static brem_show_fn   g_brem_show = 0;
static int g_brem_hooks = 0, g_brem_ok = 0;
static int g_brem_unpack = -1;                 /* inside a press: 1 unpack, 0 pack; -1 otherwise */
static int g_brem_seen = 0, g_brem_on = 0, g_brem_switched = 0, g_brem_logged = 0;

/* Points the call (E8 rel32) at game.dll `site` to `hook` if it calls `target` now. */
static int brem_fix_call(unsigned site, unsigned target, void *hook)
{
    unsigned char *p = (unsigned char *)game_addr(site);
    DWORD old;
    if (!readable(p, 5) || p[0] != 0xE8) return 0;
    if (p + 5 + *(int *)(p + 1) != (unsigned char *)game_addr(target)) return 0;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(int *)(p + 1) = (int)((unsigned char *)hook - (p + 5));
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}

/* The SparesRechargerFacet of the unit, or 0. */
static char *brem_facet(void *entity)
{
    char *f;
    if (!g_brem_ok || !readable(entity, 4)) return 0;
    f = (char *)g_brem_spares(entity);
    if (!readable(f, 0x34) || *(void **)f != logic_addr(LOGIC_VT_SPARES)) return 0;
    return f;
}

static void brem_log(void *entity, const char *what)
{
    char name[DYN_NAME_MAX + 64];
    void **vt = *(void ***)entity;
    if (g_brem_logged >= 40) return;
    g_brem_logged++;
    name[0] = 0;
    if (readable(vt, BREM_VT_PROTOTYPE + 4))
        read_string(((brem_name_fn)vt[BREM_VT_PROTOTYPE / 4])(entity), name, sizeof name);
    wto_logf("brem: %s %s", name[0] ? name : "(unit)", what);
}

/* FUN_1006AB30 asks this for every selected unit. */
static void *__cdecl brem_vis_filter(void *entity)
{
    char *f = brem_facet(entity);
    if (f) {
        if (!g_brem_seen++) g_brem_on = f[SPARES_OFF] == 0;
        return 0;
    }
    return g_brem_recharger(entity);
}

/* FUN_1006A420 asks this for every selected unit when pack / unpack is pressed. */
static void *__cdecl brem_act_filter(void *entity)
{
    char *f = brem_facet(entity);
    if (f && g_brem_unpack >= 0) {
        void **vt = *(void ***)f;
        int was_on = f[SPARES_OFF] == 0;
        if (g_brem_unpack && !was_on) {
            ((brem_facet_fn)vt[SPARES_VT_ON / 4])(f);
            g_brem_switched++;
            brem_log(entity, "deployed: hands out spare parts");
        } else if (!g_brem_unpack && was_on) {
            ((brem_facet_fn)vt[SPARES_VT_OFF / 4])(f);
            g_brem_switched++;
            brem_log(entity, "packed");
        }
        return 0;                                  /* no engine order for it */
    }
    return g_brem_recharger(entity);
}

static void __attribute__((fastcall)) brem_buttons_hook(void *menu)
{
    g_brem_seen = 0;
    g_brem_buttons(menu);
    if (g_brem_seen) {
        g_brem_show(*(void **)((char *)menu + MENU_BUTTON_UNPACK), !g_brem_on);
        g_brem_show(*(void **)((char *)menu + MENU_BUTTON_PACK), g_brem_on);
    }
}

static void __attribute__((fastcall)) brem_press_hook(void *menu, int unused, int unpack)
{
    g_brem_unpack = (unpack & 0xFF) != 0;
    g_brem_switched = 0;
    g_brem_press(menu, 0, unpack);
    g_brem_unpack = -1;
    if (g_brem_switched) brem_buttons_hook(menu);  /* the other button now */
}

static void install_brem_hooks(void)
{
    static const unsigned char prologue[3] = { 0x6A, 0xFF, 0x68 };   /* push -1; push imm32 (7 bytes) */
    int vis, act;
    if (g_brem_hooks || !g_engine_ok) return;
    g_brem_hooks = 1;
    g_brem_recharger = (brem_entity_fn)game_addr(GAME_FN_RECHARGER);
    g_brem_spares = (brem_entity_fn)game_addr(GAME_FN_SPARES_FACET);
    g_brem_show = (brem_show_fn)game_addr(GAME_FN_SHOW_WIDGET);
    g_brem_ok = 1;
    g_brem_buttons = (brem_menu_fn)dyn_detour_n(game_addr(GAME_FN_MENU_BUTTONS), (void *)brem_buttons_hook, prologue, 7);
    g_brem_press = g_brem_buttons ? (brem_press_fn)dyn_detour_n(game_addr(GAME_FN_PACK_PRESS), (void *)brem_press_hook, prologue, 7) : 0;
    vis = g_brem_press && brem_fix_call(GAME_CALL_RECHARGER_VIS, GAME_FN_RECHARGER, (void *)brem_vis_filter);
    act = vis && brem_fix_call(GAME_CALL_RECHARGER_ACT, GAME_FN_RECHARGER, (void *)brem_act_filter);
    wto_logf("brem: deploy buttons %s (buttons %s, press %s, show %s, act %s)",
             act ? "installed" : "NOT installed",
             g_brem_buttons ? "ok" : "no", g_brem_press ? "ok" : "no", vis ? "ok" : "no", act ? "ok" : "no");
}
