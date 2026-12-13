/* ---- shop menu (stage D) -------------------------------------------------------------------- */
/*
 * Included into wto.c. Two menus of game.dll show the unit pool with the same widgets and the same
 * interface (the same slots of the virtual table):
 *   "global" - the shop of the global map before a mission (virtual table 0x100F5EF8, GlobalShop.txt);
 *   "battle" - the call of reinforcements in a battle (virtual table 0x100F3DF8, ReinforcementShop.txt).
 * Both are hooked in memory: four slots of each table are replaced with the functions below.
 * No code of the game is patched.
 *   slot 7  - show():              remember the menu -> Lua WTO.onShopShown()
 *   slot 3  - hide():              Lua WTO.onShopHidden() while the dialog is still on the screen
 *   slot 19 - onClick(widget,..):  a button subscribed by us -> Lua WTO.onClick(name)
 *   slot 2  - onBoxResult(box,r):  answer to our yes/no box -> Lua WTO.onConfirm(yes)
 * Layout of the menu objects and of widgets: R6_engine_notes.md, sections 4.6 - 4.8 and 4.33.
 *
 * Calling conventions were checked against the "ret N" instructions of every function used here.
 */

#define SHOP_VT_SLOTS        24
#define GAME_FN_FIND_WIDGET  0x10098440u   /* thiscall(dialog, std::string *name) -> widget or 0 */
#define GAME_FN_AS_BUTTON    0x1004DF60u   /* cdecl(widget) -> button or 0 */
#define GAME_FN_AS_TEXT      0x1004DFB0u   /* cdecl(widget) -> text widget or 0 */
#define GAME_FN_SUBSCRIBE    0x100A1460u   /* cdecl(button, listener) */
#define GAME_FN_SHOW         0x100A14C0u   /* cdecl(widget) */
#define GAME_FN_HIDE         0x100A14A0u   /* cdecl(widget) */
#define GAME_FN_SET_TEXT     0x100977B0u   /* thiscall(widget, std::string *text) */
#define GAME_FN_BTN_DISABLE  0x100905B0u   /* thiscall(button, char disabled) */
#define GAME_FN_BTN_CHECK    0x10090590u   /* thiscall(button, char checked) */
#define GAME_FN_LIST_COUNT   0x10060240u   /* fastcall(listbox) -> number of items */
#define GAME_FN_LIST_ITEM    0x10093D50u   /* thiscall(listbox, index) -> unit id */
#define GAME_FN_FIND_BY_ID   0x100B4D60u   /* cdecl(vector *list, id) -> index or -1 */
#define GAME_FN_BOX_ASK      0x10075B40u   /* thiscall(box, std::string *text, listener) */

/* the same in both menus */
#define MENU_APP             0x10
#define MENU_DIALOG          0x1C
#define MENU_LB_GARRISON     0x24
#define MENU_LB_VANGUARD     0x28
#define MENU_BTN_QUALIFIED   0x38
#define APP_MSGBOX           0x90
#define LISTBOX_SELECTED     0x1E8
#define WIDGET_VISIBLE       0x2E
#define WIDGET_LISTENERS     0x6C          /* listeners of a button: vector at +4 (begin), +8 (end) */

#define MAX_BUTTONS          64

/* What differs between the two menus. Both keep a working copy of the pool (a deep copy, pool slot 15)
   and the command points shown on the screen; their "Ok" writes both into the pool, "Cancel" drops them. */
typedef struct {
    const char *name;
    unsigned vt;                        /* virtual table */
    unsigned show, click, box, hide;    /* the methods expected in slots 7, 19, 2, 3 */
    unsigned size;                      /* size of the menu object */
    unsigned work_lists;                /* vector of 3 lists: the working copy the screen shows */
    unsigned points;                    /* command points shown on the screen */
    unsigned fn_rebuild;                /* thiscall(menu, char qualified): the lists from the working copy */
    unsigned fn_update;                 /* fastcall(menu): the buttons under the lists */
    unsigned fn_points_text;            /* fastcall(menu): the text of the command points, or 0 */
    void *orig_show, *orig_click, *orig_box, *orig_hide;
} shop_kind;

static shop_kind g_kinds[2] = {
    { "global", 0x100F5EF8u, 0x100AC970u, 0x100ACAD0u, 0x100AB950u, 0x100AB840u,
      0xEC, 0xC0, 0xCC, 0x100ACA60u, 0x100AC170u, 0 },
    { "battle", 0x100F3DF8u, 0x1007E140u, 0x1007FB90u, 0x1007D3E0u, 0x1007C470u,
      0xDC, 0xA4, 0xB0, 0x1007E260u, 0x1007D420u, 0x1007C330u },
};

/* step-by-step trace into the log; set to 0 when the menu is stable */
#define WTO_TRACE 0
#define TRACE(...) do { if (WTO_TRACE) wto_logf(__VA_ARGS__); } while (0)

static lua_State *g_L = 0;
static int   g_hooks_installed = 0;
static char *g_menu = 0;            /* last shown shop menu */
static shop_kind *g_shop_kind = 0;       /* its kind */
static int   g_box_pending = 0;     /* our yes/no box is on the screen */
static int   g_shop_mode = 0;       /* 1: list functions work on the working copy of the shop */

/* buttons of the shop dialog subscribed for Lua */
static struct { void *button; char name[40]; } g_buttons[MAX_BUTTONS];
static int g_button_count = 0;

typedef void  (__attribute__((fastcall)) *show_fn)(void *self);
/* onClick is thiscall with three stack arguments (it returns with "ret 12"); only the first, the widget, is used here */
typedef int   (__attribute__((fastcall)) *click_fn)(void *self, int unused, void *widget, int a2, int a3);
typedef void  (__attribute__((fastcall)) *box_fn)(void *self, int unused, void *box, int result);
typedef void *(__attribute__((fastcall)) *find_widget_fn)(void *dialog, int unused, void *name);
typedef void *(__cdecl *cast_fn)(void *widget);
typedef void  (__cdecl *subscribe_fn)(void *button, void *listener);
typedef void  (__cdecl *widget_fn)(void *widget);
typedef void  (__attribute__((fastcall)) *set_text_fn)(void *widget, int unused, void *text);
typedef void  (__attribute__((fastcall)) *set_flag_fn)(void *button, int unused, int flag);
typedef int   (__attribute__((fastcall)) *list_count_fn)(void *listbox);
typedef int   (__attribute__((fastcall)) *list_item_fn)(void *listbox, int unused, int index);
typedef int   (__cdecl *find_by_id_fn)(void *list, int id);
typedef void  (__attribute__((fastcall)) *rebuild_fn)(void *menu, int unused, int qualified);
typedef void  (__attribute__((fastcall)) *update_fn)(void *menu);
typedef void  (__attribute__((fastcall)) *box_ask_fn)(void *box, int unused, void *text, void *listener);

/* Empty STLport string in 24 caller-provided bytes, then assigned through stlport.dll.
   A text longer than 15 characters allocates a buffer that is not freed (a few bytes per call). */
static int make_string(char *str, const char *text)
{
    HMODULE stl = GetModuleHandleA("stlport.dll");
    str_assign_fn assign = stl ? (str_assign_fn)GetProcAddress(stl, STLPORT_ASSIGN) : 0;
    if (!assign) return 0;
    memset(str, 0, 0x18);
    *(char **)(str + 0x10) = str;
    *(char **)(str + 0x14) = str + 16;
    assign(str, 0, text);
    return 1;
}

/* The remembered menu, if it still is a shop menu of its kind and its dialog is on the screen. */
static char *shop_menu(void)
{
    char *dialog;
    if (!g_engine_ok || !g_shop_kind || !readable(g_menu, g_shop_kind->size)) return 0;
    if (*(void **)g_menu != game_addr(g_shop_kind->vt)) return 0;
    dialog = *(char **)(g_menu + MENU_DIALOG);
    if (!readable(dialog, 0x30) || !dialog[WIDGET_VISIBLE]) return 0;
    return g_menu;
}

static char *lists_owner(lua_State *L)
{
    if (g_shop_mode) { char *m = shop_menu(); return m ? m + g_shop_kind->work_lists : 0; }
    return get_pool_data(L);
}

/* Is `listener` among the listeners of the button? Subscribing adds it once more every time (the game keeps
   a plain vector), and a dialog may outlive the menu object that subscribed to it. */
static int is_subscribed(char *button, void *listener)
{
    char *c;
    void **p, **end;
    if (!readable(button, WIDGET_LISTENERS + 4)) return 0;
    c = *(char **)(button + WIDGET_LISTENERS);
    if (!readable(c, 0xC)) return 0;
    p = *(void ***)(c + 4);
    end = *(void ***)(c + 8);
    if (end < p || end - p > 256 || (end > p && !readable(p, (unsigned)(end - p) * 4))) return 0;
    for (; p < end; p++) if (*p == listener) return 1;
    return 0;
}

/* A widget of the shop dialog by its name in GlobalShop.txt, or 0. */
static void *shop_widget(const char *name)
{
    char *menu = shop_menu(), str[0x18];
    if (!menu || !name || !make_string(str, name)) return 0;
    return ((find_widget_fn)game_addr(GAME_FN_FIND_WIDGET))(*(char **)(menu + MENU_DIALOG), 0, str);
}

/* Calls WTO.<name>(arg) in Lua; errors go to the log. kind: 0 no argument, 1 string, 2 boolean. */
static void call_lua(const char *name, int kind, const char *sarg, int barg)
{
    lua_State *L = g_L;
    int top;
    if (!L) return;
    top = lua_gettop(L);
    lua_pushstring(L, "WTO");
    lua_gettable(L, LUA_GLOBALSINDEX);
    if (lua_type(L, -1) == LUA_TTABLE) {
        lua_pushstring(L, name);
        lua_gettable(L, -2);
        if (lua_type(L, -1) == LUA_TFUNCTION) {
            if (kind == 1) lua_pushstring(L, sarg);
            if (kind == 2) lua_pushboolean(L, barg);
            if (lua_pcall(L, kind ? 1 : 0, 0, 0) != 0) {
                const char *err = lua_tostring(L, -1);
                wto_logf("error in WTO.%s: %s", name, err ? err : "?");
            }
        }
    }
    lua_settop(L, top);
}

/* ---- mouse wheel ------------------------------------------------------------------------------
 * WM_MOUSEWHEEL does not reach the game window (the game reads the mouse through DirectInput), so
 * the wheel is observed with a low-level mouse hook (WH_MOUSE_LL). The hook exists only while the
 * upgrade panel is open: Lua switches it with wto.uiWheel(on). The hook procedure runs on the game
 * thread inside its message loop, passes every event on untouched and, on a wheel event while the
 * game is the foreground window, calls Lua WTO.onWheel(up). No input is generated or swallowed. */
static HHOOK g_wheel_hook = 0;
static int g_wheel_logged = 0;

typedef struct { POINT pt; DWORD mouseData; DWORD flags; DWORD time; ULONG_PTR extra; } wto_mouse_ll;

static LRESULT CALLBACK wheel_proc(int code, WPARAM wp, LPARAM lp)
{
    if (code == 0 && wp == 0x020A /* WM_MOUSEWHEEL */ && lp) {
        int delta = (short)((((wto_mouse_ll *)lp)->mouseData >> 16) & 0xFFFF);
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (!g_wheel_logged) { g_wheel_logged = 1; wto_logf("wheel: first event, delta %d", delta); }
        if (delta != 0 && pid == GetCurrentProcessId() && shop_menu())
            call_lua("onWheel", 2, 0, delta > 0);
    }
    return CallNextHookEx(g_wheel_hook, code, wp, lp);
}

/* wto.uiWheel(on) - start or stop watching the mouse wheel */
static int l_ui_wheel(lua_State *L)
{
    int on = lua_toboolean(L, 1);
    if (on && !g_wheel_hook) {
        HMODULE self = GetModuleHandleA("wto.dll");
        g_wheel_hook = SetWindowsHookExA(14 /* WH_MOUSE_LL */, wheel_proc, self, 0);
        if (!g_wheel_hook) wto_logf("wheel: hook failed, error %lu", GetLastError());
    } else if (!on && g_wheel_hook) {
        UnhookWindowsHookEx(g_wheel_hook);
        g_wheel_hook = 0;
    }
    lua_pushboolean(L, g_wheel_hook != 0);
    return 1;
}

static void show_common(shop_kind *k, void *self)
{
    char *menu = (char *)self;
    ((show_fn)k->orig_show)(self);
    if (!g_engine_ok || !readable(menu, k->size)) return;
    if (menu != g_menu || k != g_shop_kind) {
        g_menu = menu;
        g_shop_kind = k;
        wto_logf("shop: %s menu %p", k->name, menu);
    }
    if (k == &g_kinds[1]) wto_logf("shop: battle show %p", self);
    /* Lua subscribes its buttons on every show (WTO.onShopShown); a new menu or dialog may get the
       addresses of the old ones, so the table of buttons is always built anew */
    g_button_count = 0;
    call_lua("onShopShown", 0, 0, 0);
}

static void hide_common(shop_kind *k, void *self)
{
    /* before the original: Lua puts back the widgets it hid while they can still be found on the screen */
    if (g_engine_ok && k == &g_kinds[1]) wto_logf("shop: battle hide %p", self);
    if ((char *)self == g_menu && k == g_shop_kind) call_lua("onShopHidden", 0, 0, 0);
    ((show_fn)k->orig_hide)(self);
}

static int click_common(shop_kind *k, void *self, void *widget, int a2, int a3)
{
    int i;
    if (widget && (char *)self == g_menu && k == g_shop_kind) {
        for (i = 0; i < g_button_count; i++) {
            if (g_buttons[i].button == widget) {
                TRACE("click: %s", g_buttons[i].name);
                call_lua("onClick", 1, g_buttons[i].name, 0);
                return 0;
            }
        }
    }
    return ((click_fn)k->orig_click)(self, 0, widget, a2, a3);
}

static void box_common(shop_kind *k, void *self, void *box, int result)
{
    if (g_box_pending && (char *)self == g_menu && k == g_shop_kind) {
        g_box_pending = 0;
        call_lua("onConfirm", 2, 0, result == 1);
        return;
    }
    ((box_fn)k->orig_box)(self, 0, box, result);
}

/* one set of entry points per kind: the original method to call is known without looking at the object */
static void __attribute__((fastcall)) hook_show0(void *self) { show_common(&g_kinds[0], self); }
static void __attribute__((fastcall)) hook_show1(void *self) { show_common(&g_kinds[1], self); }
static void __attribute__((fastcall)) hook_hide0(void *self) { hide_common(&g_kinds[0], self); }
static void __attribute__((fastcall)) hook_hide1(void *self) { hide_common(&g_kinds[1], self); }
static int __attribute__((fastcall)) hook_click0(void *self, int unused, void *widget, int a2, int a3)
    { return click_common(&g_kinds[0], self, widget, a2, a3); }
static int __attribute__((fastcall)) hook_click1(void *self, int unused, void *widget, int a2, int a3)
    { return click_common(&g_kinds[1], self, widget, a2, a3); }
static void __attribute__((fastcall)) hook_box0(void *self, int unused, void *box, int result)
    { box_common(&g_kinds[0], self, box, result); }
static void __attribute__((fastcall)) hook_box1(void *self, int unused, void *box, int result)
    { box_common(&g_kinds[1], self, box, result); }

static void install_shop_hooks(void)
{
    static void *hooks[2][4] = {
        { (void *)hook_show0, (void *)hook_hide0, (void *)hook_click0, (void *)hook_box0 },
        { (void *)hook_show1, (void *)hook_hide1, (void *)hook_click1, (void *)hook_box1 },
    };
    int i;
    if (g_hooks_installed || !g_engine_ok) return;
    g_hooks_installed = 1;
    for (i = 0; i < 2; i++) {
        shop_kind *k = &g_kinds[i];
        void **vt = (void **)game_addr(k->vt);
        DWORD old;
        if (!readable(vt, SHOP_VT_SLOTS * 4)) continue;
        /* the table must look exactly as in the analysed build */
        if (vt[7] != game_addr(k->show) || vt[19] != game_addr(k->click) || vt[2] != game_addr(k->box)
            || vt[3] != game_addr(k->hide)) {
            wto_logf("shop: virtual table of the %s menu does not match, its hooks are not installed", k->name);
            continue;
        }
        if (!VirtualProtect(vt, SHOP_VT_SLOTS * 4, PAGE_READWRITE, &old)) continue;
        k->orig_show = vt[7];   vt[7]  = hooks[i][0];
        k->orig_hide = vt[3];   vt[3]  = hooks[i][1];
        k->orig_click = vt[19]; vt[19] = hooks[i][2];
        k->orig_box = vt[2];    vt[2]  = hooks[i][3];
        VirtualProtect(vt, SHOP_VT_SLOTS * 4, old, &old);
        wto_logf("shop: hooks of the %s menu installed", k->name);
    }
}

/* ---- widgets of the shop dialog -------------------------------------------------------------- */

/* wto.uiButton(name) -> true if the button exists; its clicks then come to WTO.onClick(name) */
static int l_ui_button(lua_State *L)
{
    const char *name = lua_tostring(L, 1);
    void *widget = shop_widget(name), *button;
    int i;
    button = widget ? ((cast_fn)game_addr(GAME_FN_AS_BUTTON))(widget) : 0;
    if (!button || strlen(name) >= sizeof g_buttons[0].name) { lua_pushboolean(L, 0); return 1; }
    for (i = 0; i < g_button_count; i++)
        if (g_buttons[i].button == button) { lua_pushboolean(L, 1); return 1; }
    if (g_button_count >= MAX_BUTTONS) { lua_pushboolean(L, 0); return 1; }
    if (!is_subscribed((char *)button, g_menu)) ((subscribe_fn)game_addr(GAME_FN_SUBSCRIBE))(button, g_menu);
    g_buttons[g_button_count].button = button;
    strcpy(g_buttons[g_button_count].name, name);
    g_button_count++;
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.uiShow(name, visible) -> true if the widget exists */
static int l_ui_show(lua_State *L)
{
    void *widget = shop_widget(lua_tostring(L, 1));
    if (!widget) { lua_pushboolean(L, 0); return 1; }
    ((widget_fn)game_addr(lua_toboolean(L, 2) ? GAME_FN_SHOW : GAME_FN_HIDE))(widget);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.uiVisible(name) -> true or false, nil if the widget does not exist */
static int l_ui_visible(lua_State *L)
{
    char *widget = (char *)shop_widget(lua_tostring(L, 1));
    if (!readable(widget, WIDGET_VISIBLE + 1)) { lua_pushnil(L); return 1; }
    lua_pushboolean(L, widget[WIDGET_VISIBLE] != 0);
    return 1;
}

/* wto.uiText(name, text) -> true if the text widget exists */
static int l_ui_text(lua_State *L)
{
    void *widget = shop_widget(lua_tostring(L, 1)), *text;
    const char *s = lua_tostring(L, 2);
    char str[0x18];
    text = widget ? ((cast_fn)game_addr(GAME_FN_AS_TEXT))(widget) : 0;
    if (!text || !make_string(str, s ? s : "")) { lua_pushboolean(L, 0); return 1; }
    ((set_text_fn)game_addr(GAME_FN_SET_TEXT))(text, 0, str);
    lua_pushboolean(L, 1);
    return 1;
}

static int button_flag(lua_State *L, unsigned fn)
{
    void *widget = shop_widget(lua_tostring(L, 1)), *button;
    button = widget ? ((cast_fn)game_addr(GAME_FN_AS_BUTTON))(widget) : 0;
    if (!button) { lua_pushboolean(L, 0); return 1; }
    ((set_flag_fn)game_addr(fn))(button, 0, lua_toboolean(L, 2) ? 1 : 0);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.uiDisable(name, disabled) */
static int l_ui_disable(lua_State *L) { return button_flag(L, GAME_FN_BTN_DISABLE); }

/* wto.uiCheck(name, checked) - pressed state of a "check" button */
static int l_ui_check(lua_State *L) { return button_flag(L, GAME_FN_BTN_CHECK); }

/* ---- shop state ------------------------------------------------------------------------------ */

/* wto.shopOpen() -> true while the shop screen is shown */
static int l_shop_open(lua_State *L)
{
    lua_pushboolean(L, shop_menu() != 0);
    return 1;
}

/* wto.shopKind() -> "global" (the shop before a mission), "battle" (reinforcements) or nil */
static int l_shop_kind(lua_State *L)
{
    if (shop_menu()) lua_pushstring(L, g_shop_kind->name); else lua_pushnil(L);
    return 1;
}

/* wto.shopPool() -> like wto.getPool(), but the working copy shown by the shop */
static int l_shop_pool(lua_State *L)
{
    int r;
    g_shop_mode = 1; r = l_get_pool(L); g_shop_mode = 0;
    return r;
}

/* wto.shopSetPrototype(list, index, sysname) -> like wto.setPrototype(), on the working copy */
static int l_shop_set_prototype(lua_State *L)
{
    int r;
    g_shop_mode = 1; r = l_set_prototype(L); g_shop_mode = 0;
    return r;
}

/* wto.shopSelected() -> list name, index of the unit selected on the screen, or nil.
   The list of own forces is looked at first, then the battle group. */
static int l_shop_selected(lua_State *L)
{
    static const int   boxes[2] = { MENU_LB_GARRISON, MENU_LB_VANGUARD };
    static const char *names[2] = { "garrison", "vanguard" };
    char *menu = shop_menu(), *lists;
    int i;
    if (!menu) { lua_pushnil(L); return 1; }
    lists = *(char **)(menu + g_shop_kind->work_lists);
    if (!readable(lists, 3 * LIST_SIZE)) { lua_pushnil(L); return 1; }
    for (i = 0; i < 2; i++) {
        char *lb = *(char **)(menu + boxes[i]);
        int sel, count, id, index;
        if (!readable(lb, LISTBOX_SELECTED + 4)) continue;
        sel = *(int *)(lb + LISTBOX_SELECTED);
        count = ((list_count_fn)game_addr(GAME_FN_LIST_COUNT))(lb);
        TRACE("selected: box %d sel=%d count=%d", i, sel, count);
        if (sel < 0 || sel >= count) continue;
        id = ((list_item_fn)game_addr(GAME_FN_LIST_ITEM))(lb, 0, sel);
        index = ((find_by_id_fn)game_addr(GAME_FN_FIND_BY_ID))(lists + (i + 1) * LIST_SIZE, id);
        TRACE("selected: id=%d index=%d", id, index);
        if (index < 0) continue;
        lua_pushstring(L, names[i]);
        lua_pushnumber(L, index + 1);
        return 2;
    }
    lua_pushnil(L);
    return 1;
}

/* wto.shopPoints([delta]) -> command points shown by the shop, after adding delta */
static int l_shop_points(lua_State *L)
{
    char *menu = shop_menu();
    int delta = (int)lua_tonumber(L, 1);
    if (!menu) { lua_pushnil(L); return 1; }
    if (delta) {
        *(int *)(menu + g_shop_kind->points) += delta;
        wto_logf("shop points (%s): %+d -> %d", g_shop_kind->name, delta, *(int *)(menu + g_shop_kind->points));
    }
    lua_pushnumber(L, *(int *)(menu + g_shop_kind->points));
    return 1;
}

/* wto.shopRefresh() -> rebuilds the lists and counters of the shop screen from the working copy
   (as the game does after the buttons "all units" / "qualified") */
static int l_shop_refresh(lua_State *L)
{
    char *menu = shop_menu(), *q;
    int qualified = 0;
    if (!menu) { lua_pushnil(L); return 1; }
    q = *(char **)(menu + MENU_BTN_QUALIFIED);
    if (readable(q, 0x164)) qualified = (unsigned char)q[0x160];
    ((rebuild_fn)game_addr(g_shop_kind->fn_rebuild))(menu, 0, qualified);
    ((update_fn)game_addr(g_shop_kind->fn_update))(menu);
    if (g_shop_kind->fn_points_text) ((update_fn)game_addr(g_shop_kind->fn_points_text))(menu);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.shopConfirm(text) -> shows the yes/no box of the game; the answer comes to WTO.onConfirm(yes) */
static int l_shop_confirm(lua_State *L)
{
    char *menu = shop_menu(), *app, *box, text[0x18];
    const char *s = lua_tostring(L, 1);
    if (!menu || !s) { lua_pushnil(L); return 1; }
    app = *(char **)(menu + MENU_APP);
    box = readable(app, APP_MSGBOX + 4) ? *(char **)(app + APP_MSGBOX) : 0;
    if (!readable(box, 0x30) || !make_string(text, s)) { lua_pushnil(L); return 1; }
    g_box_pending = 1;
    ((box_ask_fn)game_addr(GAME_FN_BOX_ASK))(box, 0, text, menu);
    lua_pushboolean(L, 1);
    return 1;
}
