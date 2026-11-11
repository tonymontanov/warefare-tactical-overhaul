/* ---- shop menu (stage D) -------------------------------------------------------------------- */
/*
 * Included into wto.c. The global shop menu (class with virtual table 0x100F5EF8 in game.dll)
 * is hooked in memory: three slots of that table are replaced with the functions below.
 * No code of the game is patched.
 *   slot 7  - show():              remember the menu -> Lua WTO.onShopShown()
 *   slot 19 - onClick(widget,..):  a button subscribed by us -> Lua WTO.onClick(name)
 *   slot 2  - onBoxResult(box,r):  answer to our yes/no box -> Lua WTO.onConfirm(yes)
 * Layout of the menu object and of widgets: R6_engine_notes.md, sections 4.6 - 4.8.
 *
 * Calling conventions were checked against the "ret N" instructions of every function used here.
 */

#define GAME_VT_SHOP         0x100F5EF8u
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
#define GAME_FN_REBUILD      0x100ACA60u   /* thiscall(menu, char qualified) */
#define GAME_FN_UPDATE       0x100AC170u   /* fastcall(menu) */
#define GAME_FN_BOX_ASK      0x10075B40u   /* thiscall(box, std::string *text, listener) */

#define MENU_APP             0x10
#define MENU_DIALOG          0x1C
#define MENU_LB_GARRISON     0x24
#define MENU_LB_VANGUARD     0x28
#define MENU_BTN_QUALIFIED   0x38
#define MENU_WORK_LISTS      0xC0          /* vector of 3 lists: the working copy the screen shows */
#define MENU_POINTS          0xCC          /* command points shown on the screen */
#define MENU_SIZE            0xEC
#define APP_MSGBOX           0x90
#define LISTBOX_SELECTED     0x1E8
#define WIDGET_VISIBLE       0x2E

#define MAX_BUTTONS          64

/* step-by-step trace into the log; set to 0 when the menu is stable */
#define WTO_TRACE 0
#define TRACE(...) do { if (WTO_TRACE) wto_logf(__VA_ARGS__); } while (0)

static lua_State *g_L = 0;
static int   g_hooks_installed = 0;
static void *g_orig_show = 0, *g_orig_click = 0, *g_orig_box = 0;
static char *g_menu = 0;            /* last shown shop menu */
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

/* The remembered menu, if it still is a shop menu and its dialog is on the screen. */
static char *shop_menu(void)
{
    char *dialog;
    if (!g_engine_ok || !readable(g_menu, MENU_SIZE)) return 0;
    if (*(void **)g_menu != game_addr(GAME_VT_SHOP)) return 0;
    dialog = *(char **)(g_menu + MENU_DIALOG);
    if (!readable(dialog, 0x30) || !dialog[WIDGET_VISIBLE]) return 0;
    return g_menu;
}

static char *lists_owner(lua_State *L)
{
    if (g_shop_mode) { char *m = shop_menu(); return m ? m + MENU_WORK_LISTS : 0; }
    return get_pool_data(L);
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
        if (delta != 0 && pid == GetCurrentProcessId() && g_menu && readable(g_menu, MENU_SIZE))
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

static void __attribute__((fastcall)) hook_show(void *self)
{
    char *menu = (char *)self;
    ((show_fn)g_orig_show)(self);
    if (!g_engine_ok || !readable(menu, MENU_SIZE)) return;
    if (menu != g_menu) {               /* a new menu object: its buttons are not subscribed yet */
        g_menu = menu;
        g_button_count = 0;
        wto_logf("shop: menu %p", menu);
    }
    call_lua("onShopShown", 0, 0, 0);
}

static int __attribute__((fastcall)) hook_click(void *self, int unused, void *widget, int a2, int a3)
{
    int i;
    if (widget && (char *)self == g_menu) {
        for (i = 0; i < g_button_count; i++) {
            if (g_buttons[i].button == widget) {
                TRACE("click: %s", g_buttons[i].name);
                call_lua("onClick", 1, g_buttons[i].name, 0);
                return 0;
            }
        }
    }
    return ((click_fn)g_orig_click)(self, 0, widget, a2, a3);
}

static void __attribute__((fastcall)) hook_box(void *self, int unused, void *box, int result)
{
    if (g_box_pending && (char *)self == g_menu) {
        g_box_pending = 0;
        call_lua("onConfirm", 2, 0, result == 1);
        return;
    }
    ((box_fn)g_orig_box)(self, 0, box, result);
}

static void install_shop_hooks(void)
{
    void **vt = (void **)game_addr(GAME_VT_SHOP);
    DWORD old;
    if (g_hooks_installed || !g_engine_ok) return;
    if (!readable(vt, SHOP_VT_SLOTS * 4)) return;
    /* the table must look exactly as in the analysed build */
    if (vt[7] != game_addr(0x100AC970u) || vt[19] != game_addr(0x100ACAD0u) || vt[2] != game_addr(0x100AB950u)) {
        wto_logf("shop: virtual table does not match, hooks are not installed");
        return;
    }
    if (!VirtualProtect(vt, SHOP_VT_SLOTS * 4, PAGE_READWRITE, &old)) return;
    g_orig_box = vt[2];    vt[2]  = (void *)hook_box;
    g_orig_show = vt[7];   vt[7]  = (void *)hook_show;
    g_orig_click = vt[19]; vt[19] = (void *)hook_click;
    VirtualProtect(vt, SHOP_VT_SLOTS * 4, old, &old);
    g_hooks_installed = 1;
    wto_logf("shop: hooks installed");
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
    ((subscribe_fn)game_addr(GAME_FN_SUBSCRIBE))(button, g_menu);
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
    lists = *(char **)(menu + MENU_WORK_LISTS);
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
        *(int *)(menu + MENU_POINTS) += delta;
        wto_logf("shop points: %+d -> %d", delta, *(int *)(menu + MENU_POINTS));
    }
    lua_pushnumber(L, *(int *)(menu + MENU_POINTS));
    return 1;
}

/* wto.shopRefresh() -> rebuilds the lists and counters of the shop screen from the working copy */
static int l_shop_refresh(lua_State *L)
{
    char *menu = shop_menu(), *q;
    int qualified = 0;
    if (!menu) { lua_pushnil(L); return 1; }
    q = *(char **)(menu + MENU_BTN_QUALIFIED);
    if (readable(q, 0x164)) qualified = (unsigned char)q[0x160];
    ((rebuild_fn)game_addr(GAME_FN_REBUILD))(menu, 0, qualified);
    ((update_fn)game_addr(GAME_FN_UPDATE))(menu);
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
