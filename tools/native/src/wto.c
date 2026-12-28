/*
 * wto.dll - native helper of Warfare Tactical Overhaul (workstream W6).
 *
 * Loaded from game Lua:   local open = loadlib("bin/outrelease/wto.dll", "wto_open");  open()
 * Registers the global table `wto`.
 *
 * Safety rule: on start the DLL checks the MD5 of game.dll and logic.dll against the builds the
 * addresses in this file were taken from. On any mismatch every engine-touching function is
 * disabled and returns nil; only wto.log / wto.status keep working. The game must never crash
 * because of this DLL.
 *
 * Addresses and layouts: docs/research/R6_engine_notes.md.
 * Build: tools/native/build.ps1 (TinyCC, 32-bit).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lua50.h"
#include "md5.h"

#define WTO_VERSION "0.104"
#define LOG_FILE    "wto_log.txt"

static const char GAME_MD5[]  = "ac10071cf5416439402f69bdd1993b55";
static const char LOGIC_MD5[] = "0ac6ea684ff82e5d31ebb45b7550466d";

/* Preferred image base of both DLLs; real base is taken from the loaded module. */
#define IMAGE_BASE 0x10000000u

static int   g_engine_ok = 0;          /* 1 when both hashes match */
static char  g_reason[256] = "not initialised";
static char *g_game_base  = 0;
static char *g_logic_base = 0;

/* ---- logging ------------------------------------------------------------------------------ */

static void wto_write_line(FILE *f,const char *fmt,va_list ap)
{
    time_t t = time(0);
    struct tm *tm = localtime(&t);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", tm);
    fprintf(f, "%s [wto.dll] ", stamp);
    vfprintf(f, fmt, ap);
    fputc('\n', f);
}

static void wto_log_line(FILE *f,const char *fmt,...)
{
    va_list ap;
    va_start(ap,fmt);
    wto_write_line(f,fmt,ap);
    va_end(ap);
}

static void wto_logf(const char *fmt, ...)
{
    FILE *f = fopen(LOG_FILE, "a");
    va_list ap;
    if (!f) return;
    va_start(ap,fmt);
    wto_write_line(f,fmt,ap);
    va_end(ap);
    fclose(f);
}

/* ---- module verification ------------------------------------------------------------------ */

static int file_md5(const char *path, char out[33])
{
    unsigned char buf[65536], digest[16];
    md5_ctx ctx;
    size_t n;
    int i;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    md5_init(&ctx);
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) md5_update(&ctx, buf, (unsigned)n);
    fclose(f);
    md5_final(&ctx, digest);
    for (i = 0; i < 16; i++) sprintf(out + 2 * i, "%02x", digest[i]);
    return 1;
}

static char *check_module(const char *name, const char *expected)
{
    char path[MAX_PATH], md5[33];
    HMODULE h = GetModuleHandleA(name);
    if (!h) { sprintf(g_reason, "%s is not loaded", name); return 0; }
    if (!GetModuleFileNameA(h, path, sizeof path)) { sprintf(g_reason, "no path for %s", name); return 0; }
    if (!file_md5(path, md5)) { sprintf(g_reason, "cannot read %s", name); return 0; }
    if (strcmp(md5, expected) != 0) { sprintf(g_reason, "%s md5 %s differs from the known build", name, md5); return 0; }
    return (char *)h;
}

static void verify_engine(void)
{
    g_engine_ok = 0;
    g_game_base = check_module("game.dll", GAME_MD5);
    if (!g_game_base) return;
    g_logic_base = check_module("logic.dll", LOGIC_MD5);
    if (!g_logic_base) return;
    g_engine_ok = 1;
    strcpy(g_reason, "ok");
}

/* ---- engine access ------------------------------------------------------------------------ */
/*
 * Everything below reads engine memory. Layouts come from R6_engine_notes.md, section 4.
 * Every pointer is checked with IsBadReadPtr before use, and the pool object is accepted only
 * if its virtual table is the UnitPoolFacet one. Any failed check makes the function return nil.
 */

#define GAME_FN_STATE_CAST   0x10031340u   /* cdecl: returns its argument if it is the global map state, else 0 */
#define GAME_FN_GET_POOL     0x100C23E0u   /* thiscall(this = state->facets + 0x5C): IUnitPoolFacet* */
#define LOGIC_VT_UNITPOOL    0x10318AD8u   /* virtual table of Leonardo::UnitPoolFacet */

#define POOL_DATA            0x14          /* UnitPoolFacet: pointer to the pool data */
#define DATA_LISTS           0x00          /* pool data: vector of 3 lists (begin, end, capacity) */
#define DATA_POINTS          0x54          /* pool data: int, believed to be command points */
#define LIST_SIZE            12            /* each list: vector of {unit*, refcount*} */
#define UNIT_TYPE            0x18
#define UNIT_INTS            0x1C          /* 8 ints: experience and counters */
#define UNIT_FIRSTNAME       0x3C
#define UNIT_SURNAME         0x54
#define UNIT_CALLSIGN        0xB4
#define UNIT_CREW            0xCC          /* {unit*, refcount*} */
#define UNIT_PASSENGERS      0xD4          /* vector of {unit*, refcount*} */
#define UNIT_SIZE            0xE4

static int readable(const void *p, unsigned n) { return p && !IsBadReadPtr(p, n); }

static void *game_addr(unsigned va)  { return g_game_base  + (va - IMAGE_BASE); }
static void *logic_addr(unsigned va) { return g_logic_base + (va - IMAGE_BASE); }

/* STLport string as built into the game (checked on live data):
 *   +0x00  union { char *dynamic_start; char static_buf[16]; }
 *   +0x10  char *finish
 *   +0x14  char *end_of_storage   (== this + 16 while the static buffer is in use) */
static int read_string(const char *s, char *out, int cap)
{
    const char *start, *finish;
    int len;
    out[0] = 0;
    if (!readable(s, 0x18)) return 0;
    finish = *(const char **)(s + 0x10);
    start  = (*(const char **)(s + 0x14) == s + 16) ? s : *(const char **)s;
    len = (int)(finish - start);
    if (len < 0 || len >= cap) return 0;
    if (len > 0 && !readable(start, len)) return 0;
    memcpy(out, start, len);
    out[len] = 0;
    return 1;
}

static char *lists_owner(lua_State *L);   /* live pool data or the working copy of the shop */

typedef void *(__cdecl *state_cast_fn)(void *);
typedef void *(__attribute__((fastcall)) *get_pool_fn)(void *);

/* Returns the UnitPoolFacet object or 0. Mirrors what game.addSquadReserve does. */
static char *get_pool(lua_State *L)
{
    char *app, *p, *state, *pool;
    if (!g_engine_ok) return 0;
    lua_pushstring(L, "gameapp.instance");
    lua_gettable(L, LUA_REGISTRYINDEX);
    app = (char *)lua_touserdata(L, -1);
    lua_pop(L, 1);
    if (!readable(app, 8)) return 0;
    p = *(char **)(app + 4);
    if (!readable(p, 0x80)) return 0;
    p = *(char **)(p + 0x7C);
    if (!readable(p, 8) || !readable(*(void **)p, 8)) return 0;
    state = (char *)((state_cast_fn)game_addr(GAME_FN_STATE_CAST))(p);
    if (!readable(state, 8)) return 0;
    p = *(char **)(state + 4);
    if (!readable(p, 0x70)) return 0;
    pool = (char *)((get_pool_fn)game_addr(GAME_FN_GET_POOL))(p + 0x5C);
    if (!readable(pool, 0x1C)) return 0;
    if (*(void **)pool != logic_addr(LOGIC_VT_UNITPOOL)) return 0;
    return pool;
}

static char *get_pool_data(lua_State *L)
{
    char *pool = get_pool(L), *data;
    if (!pool) return 0;
    data = *(char **)(pool + POOL_DATA);
    return readable(data, 0x5C) ? data : 0;
}

static void set_str(lua_State *L, const char *key, const char *value)
{
    lua_pushstring(L, key); lua_pushstring(L, value); lua_settable(L, -3);
}

static void set_num(lua_State *L, const char *key, double value)
{
    lua_pushstring(L, key); lua_pushnumber(L, value); lua_settable(L, -3);
}

static void push_unit_vector(lua_State *L, const char *vec, int depth);

/* Pushes a table describing one unit record, or nil. */
static void push_unit(lua_State *L, const char *u, int depth)
{
    char buf[256];
    int i;
    if (!readable(u, UNIT_SIZE) || !read_string(u, buf, sizeof buf)) { lua_pushnil(L); return; }
    lua_newtable(L);
    set_str(L, "sysname", buf);
    set_num(L, "type", *(int *)(u + UNIT_TYPE));
    set_num(L, "exp", *(int *)(u + UNIT_INTS));
    lua_pushstring(L, "ints");
    lua_newtable(L);
    for (i = 0; i < 8; i++) { lua_pushnumber(L, *(int *)(u + UNIT_INTS + 4 * i)); lua_rawseti(L, -2, i + 1); }
    lua_settable(L, -3);
    if (read_string(u + UNIT_FIRSTNAME, buf, sizeof buf)) set_str(L, "firstname", buf);
    if (read_string(u + UNIT_SURNAME, buf, sizeof buf))   set_str(L, "surname", buf);
    if (read_string(u + UNIT_CALLSIGN, buf, sizeof buf))  set_str(L, "callsign", buf);
    if (depth < 2) {
        const char *crew = *(const char **)(u + UNIT_CREW);
        if (crew) { lua_pushstring(L, "crew"); push_unit(L, crew, depth + 1); lua_settable(L, -3); }
        lua_pushstring(L, "passengers");
        push_unit_vector(L, u + UNIT_PASSENGERS, depth + 1);
        lua_settable(L, -3);
    }
}

/* Pushes an array table built from a vector of {unit*, refcount*}. */
static void push_unit_vector(lua_State *L, const char *vec, int depth)
{
    const char *begin, *end;
    int n, i;
    lua_newtable(L);
    if (!readable(vec, 8)) return;
    begin = *(const char **)vec;
    end   = *(const char **)(vec + 4);
    n = (int)(end - begin) / 8;
    if (n <= 0 || n > 4096 || !readable(begin, n * 8)) return;
    for (i = 0; i < n; i++) {
        push_unit(L, *(const char **)(begin + 8 * i), depth);
        lua_rawseti(L, -2, i + 1);
    }
}

/* wto.getPool() -> { reserve = {...}, garrison = {...}, vanguard = {...} } or nil */
static int l_get_pool(lua_State *L)
{
    static const char *names[3] = { "reserve", "garrison", "vanguard" };
    char *data = lists_owner(L), *begin, *end;
    int i;
    if (!data) { lua_pushnil(L); return 1; }
    begin = *(char **)(data + DATA_LISTS);
    end   = *(char **)(data + DATA_LISTS + 4);
    if ((end - begin) != 3 * LIST_SIZE || !readable(begin, 3 * LIST_SIZE)) { lua_pushnil(L); return 1; }
    lua_newtable(L);
    for (i = 0; i < 3; i++) {
        lua_pushstring(L, names[i]);
        push_unit_vector(L, begin + i * LIST_SIZE, 0);
        lua_settable(L, -3);
    }
    return 1;
}

/* ---- writing (stage C) ---------------------------------------------------------------------- */

#define STLPORT_ASSIGN "??4?$basic_string@DV?$char_traits@D@stlpmtx_std@@V?$allocator@D@2@@stlpmtx_std@@QAEAAV01@PBD@Z"

/* basic_string::operator=(const char *) is thiscall with one stack argument; fastcall with a
   dummy second register argument has exactly the same shape. */
typedef void *(__attribute__((fastcall)) *str_assign_fn)(void *self, int unused, const char *text);

/* Returns the address of list `name` (12-byte vector header) or 0. */
static char *find_list(lua_State *L, const char *name)
{
    static const char *names[3] = { "reserve", "garrison", "vanguard" };
    char *data = lists_owner(L), *begin, *end;
    int i;
    if (!data || !name) return 0;
    begin = *(char **)(data + DATA_LISTS);
    end   = *(char **)(data + DATA_LISTS + 4);
    if ((end - begin) != 3 * LIST_SIZE || !readable(begin, 3 * LIST_SIZE)) return 0;
    for (i = 0; i < 3; i++) if (strcmp(name, names[i]) == 0) return begin + i * LIST_SIZE;
    return 0;
}

/* Returns the slot (8 bytes: unit*, refcount*) of the 1-based element `index` of a list, or 0. */
static char *find_slot(char *list, int index, int *count)
{
    char *begin, *end;
    int n;
    if (!list) return 0;
    begin = *(char **)list;
    end   = *(char **)(list + 4);
    n = (int)(end - begin) / 8;
    if (count) *count = n;
    if (index < 1 || index > n || !readable(begin, n * 8)) return 0;
    return begin + 8 * (index - 1);
}

static int valid_sysname(const char *s)
{
    int n = 0;
    if (!s) return 0;
    for (; *s; s++, n++)
        if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_')) return 0;
    return n > 0 && n < 250;
}

/* wto.setPrototype(list, index, sysname [, sub]) -> true, or nil and a reason.
   sub = -1 for crew, 1..n for passengers, 0 for the unit itself.
   Replaces the prototype name of an existing unit record; everything else in the record stays.
   The caller must make sure that `sysname` is a real prototype of the same unit type. */
static int l_set_prototype(lua_State *L)
{
    const char *list_name = lua_tostring(L, 1);
    int index = (int)lua_tonumber(L, 2);
    const char *sysname = lua_tostring(L, 3);
    int sub = lua_gettop(L) >= 4 ? (int)lua_tonumber(L, 4) : 0;
    char *slot, *unit, old[256];
    HMODULE stl;
    str_assign_fn assign;

    if (!valid_sysname(sysname)) { lua_pushnil(L); lua_pushstring(L, "bad sysname"); return 2; }
    slot = find_slot(find_list(L, list_name), index, 0);
    if (!slot) { lua_pushnil(L); lua_pushstring(L, "no such unit"); return 2; }
    unit = *(char **)slot;
    if (sub) {
        if (!readable(unit, UNIT_SIZE) || *(int *)(unit + UNIT_TYPE) == 3 || sub < -1) {
            lua_pushnil(L); lua_pushstring(L, "not a vehicle"); return 2;
        }
        slot = sub == -1 ? unit + UNIT_CREW : find_slot(unit + UNIT_PASSENGERS, sub, 0);
        unit = slot ? *(char **)slot : NULL;
        if (!readable(unit, UNIT_SIZE) || *(int *)(unit + UNIT_TYPE) != 3) {
            lua_pushnil(L); lua_pushstring(L, "no such occupant"); return 2;
        }
    }
    if (!readable(unit, UNIT_SIZE) || !read_string(unit, old, sizeof old) || !valid_sysname(old)) {
        lua_pushnil(L); lua_pushstring(L, "unit record is not readable"); return 2;
    }
    stl = GetModuleHandleA("stlport.dll");
    assign = stl ? (str_assign_fn)GetProcAddress(stl, STLPORT_ASSIGN) : 0;
    if (!assign) { lua_pushnil(L); lua_pushstring(L, "stlport string assignment not found"); return 2; }

    assign(unit, 0, sysname);
    wto_logf("setPrototype: %s[%d] %s -> %s", list_name, index, old, sysname);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.removeUnit(list, index) -> true, or nil and a reason.
   Takes the element out of the list. The record itself is not freed (its reference is leaked on
   purpose: releasing it would need the engine allocator). */
static int l_remove_unit(lua_State *L)
{
    const char *list_name = lua_tostring(L, 1);
    int index = (int)lua_tonumber(L, 2), count = 0;
    char *list = find_list(L, list_name), *slot, *end, name[256];

    slot = find_slot(list, index, &count);
    if (!slot) { lua_pushnil(L); lua_pushstring(L, "no such unit"); return 2; }
    if (IsBadWritePtr(*(char **)list, count * 8)) { lua_pushnil(L); lua_pushstring(L, "list is not writable"); return 2; }
    name[0] = 0;
    read_string(*(char **)slot, name, sizeof name);
    end = *(char **)(list + 4);
    memmove(slot, slot + 8, (size_t)(end - (slot + 8)));
    *(char **)(list + 4) = end - 8;
    wto_logf("removeUnit: %s[%d] %s", list_name, index, name);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.addCommandPoints(delta) -> new value, or nil.
   Adds to the banked command points (plain int in the pool data). */
static int l_add_points(lua_State *L)
{
    char *data = get_pool_data(L);
    int delta = (int)lua_tonumber(L, 1), value;
    if (!data || IsBadWritePtr(data + DATA_POINTS, 4)) { lua_pushnil(L); return 1; }
    value = *(int *)(data + DATA_POINTS) + delta;
    if (value < 0) value = 0;
    *(int *)(data + DATA_POINTS) = value;
    wto_logf("addCommandPoints: %+d -> %d", delta, value);
    lua_pushnumber(L, value);
    return 1;
}

/* wto.debugAddUnit(list, sysname, type) -> true or nil. Test helper: creates a unit record in
   any list through the engine (virtual slot 21 of UnitPoolFacet), like game.addXReserve does. */
typedef void (__attribute__((fastcall)) *pool_add_fn)(void *self, int unused, int list, void *name, int type);

#ifdef WTO_CPP
/* UnitPoolFacet::add calls these two routines in logic.dll for shared_ptr<Unit>. */
typedef void (__attribute__((fastcall)) *unit_push_fn)(void *, int, void *);
typedef void (__attribute__((fastcall)) *unit_drop_fn)(void *);
static void trophy_add(void *pool, char *name, int type)
{
    ((pool_add_fn)(*(void ***)pool)[21])(pool, 0, 0, name, type);
}
static void trophy_push(void *list, void *ref)
{
    ((unit_push_fn)logic_addr(0x10065810u))(list, 0, ref);
}
static void trophy_drop(void *ref)
{
    ((unit_drop_fn)logic_addr(0x1016E6F0u))(ref);
}
extern int unload_trophy(void *, void *, void *, int, int (*)(const void *, unsigned),
                         void (*)(void *, char *, int), void (*)(void *, void *), void (*)(void *),
                         int (*)(const char *, char *, int), int);
static int transfer_trophy(lua_State *L, int from_home)
{
    static const unsigned char push[] = {0x8B,0x41,4,0x3B,0x41,8,0x74,0x2B};
    static const unsigned char drop[] = {0x56,0x8B,0x71,4,0x85,0xF6,0x74,0x2B};
    int index = (int)lua_tonumber(L, 1), result;
    char *pool = get_pool(L), *stock = find_list(L, "reserve"), *home = find_list(L, "garrison");
    if (!pool || !stock || !home || lists_owner(L) != *(char **)(pool + POOL_DATA) ||
        (*(void ***)pool)[21] != logic_addr(0x100667C0u) ||
        memcmp(logic_addr(0x10065810u), push, sizeof push) ||
        memcmp(logic_addr(0x1016E6F0u), drop, sizeof drop)) {
        lua_pushnil(L); lua_pushstring(L,"unsupported unit pool"); return 2;
    }
    result = unload_trophy(pool, stock, home, index, readable, trophy_add, trophy_push, trophy_drop,
                            !from_home && lua_gettop(L) >= 2 && lua_toboolean(L, 2) ? read_string : NULL, from_home);
    wto_logf("unloadTrophy: %s[%d] result=%d", from_home ? "garrison" : "reserve", index, result);
    if (result < 0) { lua_pushnil(L); lua_pushnumber(L,result); return 2; }
    lua_pushnumber(L,result); return 1;
}
static int l_unload_trophy(lua_State *L) { return transfer_trophy(L, 0); }
static int l_recover_trophy(lua_State *L) { return transfer_trophy(L, 1); }
#endif

static int l_debug_add_unit(lua_State *L)
{
    static const char *names[3] = { "reserve", "garrison", "vanguard" };
    const char *list_name = lua_tostring(L, 1), *sysname = lua_tostring(L, 2);
    int type = (int)lua_tonumber(L, 3), list = -1, i;
    char *pool = get_pool(L), str[0x18];
    HMODULE stl = GetModuleHandleA("stlport.dll");
    str_assign_fn assign = stl ? (str_assign_fn)GetProcAddress(stl, STLPORT_ASSIGN) : 0;
    void **vt;

    for (i = 0; i < 3; i++) if (list_name && strcmp(list_name, names[i]) == 0) list = i;
    if (!pool || !assign || list < 0 || type < 0 || type > 3 || !valid_sysname(sysname)) { lua_pushnil(L); return 1; }
    memset(str, 0, sizeof str);                 /* empty STLport string on the stack */
    *(char **)(str + 0x10) = str;
    *(char **)(str + 0x14) = str + 16;
    assign(str, 0, sysname);                    /* its buffer is leaked: test helper only */
    vt = *(void ***)pool;
    ((pool_add_fn)vt[21])(pool, 0, list, str, type);
    lua_pushboolean(L, 1);
    return 1;
}

/* Describes a code address as module+preferred VA, e.g. "logic.dll:10063510". */
static void describe_addr(void *p, char *out)
{
    MEMORY_BASIC_INFORMATION mbi;
    char path[MAX_PATH], *name;
    if (!p || !VirtualQuery(p, &mbi, sizeof mbi) || !mbi.AllocationBase ||
        !GetModuleFileNameA((HMODULE)mbi.AllocationBase, path, sizeof path)) { sprintf(out, "%p", p); return; }
    name = strrchr(path, 92);   /* 92 is the backslash */
    sprintf(out, "%s:%08X", name ? name + 1 : path, (unsigned)((char *)p - (char *)mbi.AllocationBase) + IMAGE_BASE);
}

/* wto.debugRepo() -> string: where the prototype ("script info") lookup of the engine lives.
   Research helper for dynamic prototypes; reads only. The same call chain is used by the engine
   when it creates a unit record: owner = pool+0x10, repo = owner->vtbl[9](), repo->vtbl[0] = lookup. */
typedef void *(__attribute__((fastcall)) *get_repo_fn)(void *owner);

static int l_debug_repo(lua_State *L)
{
    char out[1024], a[300];
    char *pool = get_pool(L), *owner, *repo;
    void **vt;
    int n = 0, i;
    if (!pool) { lua_pushstring(L, "repo: pool is not available"); return 1; }
    owner = *(char **)(pool + 0x10);
    if (!readable(owner, 4) || !readable(*(void **)owner, 0x28)) { lua_pushstring(L, "repo: owner is not readable"); return 1; }
    vt = *(void ***)owner;
    describe_addr(vt, a);       n += sprintf(out + n, "owner=%p vt=%s", owner, a);
    describe_addr(vt[9], a);    n += sprintf(out + n, " getRepo=%s", a);
    repo = (char *)((get_repo_fn)vt[9])(owner);
    if (!readable(repo, 4) || !readable(*(void **)repo, 0x20)) { n += sprintf(out + n, " repo=%p (not readable)", repo); lua_pushstring(L, out); return 1; }
    vt = *(void ***)repo;
    describe_addr(vt, a);       n += sprintf(out + n, " repo=%p vt=%s slots:", repo, a);
    for (i = 0; i < 8; i++) { describe_addr(vt[i], a); n += sprintf(out + n, " [%d]%s", i, a); }
    lua_pushstring(L, out);
    return 1;
}

static int make_string(char *str, const char *text);   /* defined in shop.inc */

/* ---- script info repository (research for dynamic prototypes) ---------------------------------- */
/*
 * repo = owner->vtbl[9](), owner = *(pool + 0x10).
 * repo + 8 is the header of an STLport red-black tree: table path -> handler.
 *   header: +4 root, +8 leftmost, +0xC rightmost
 *   node:   +4 parent, +8 left, +0xC right, +0x10 key (string, 0x18 bytes), +0x28 handler
 * repo->vtbl[0](type, &"table#name") looks an object up (thiscall, "ret 8").
 */
typedef void *(__attribute__((fastcall)) *repo_lookup_fn)(void *repo, int unused, void *type, void *id);

static char *get_repo(lua_State *L)
{
    char *pool = get_pool(L), *owner, *repo;
    if (!pool) return 0;
    owner = *(char **)(pool + 0x10);
    if (!readable(owner, 4) || !readable(*(void **)owner, 0x28)) return 0;
    repo = (char *)((get_repo_fn)(*(void ***)owner)[9])(owner);
    if (!readable(repo, 0x20) || !readable(*(void **)repo, 0x20)) return 0;
    return repo;
}

/* Finds the tree node of table `path`; returns the node or 0. */
static char *repo_table_node(char *repo, const char *path)
{
    char *header = repo + 8, *node = *(char **)(header + 4), key[160];
    int guard = 0;
    while (readable(node, 0x2C) && node != header && guard++ < 64) {
        int c;
        if (!read_string(node + 0x10, key, sizeof key)) return 0;
        c = strcmp(path, key);
        if (c == 0) return node;
        node = *(char **)(node + (c < 0 ? 8 : 0xC));
    }
    return 0;
}

/* wto.debugTables() -> string: handlers of the unit tables */
static int l_debug_tables(lua_State *L)
{
    static const char *tables[] = { "scripts/species/squads.txt", "scripts/species/humans.txt",
                                    "scripts/species/guns.txt", "scripts/species/gun_mounts.txt", "scripts/species/tanks.txt" };
    char out[1024], a[300], *repo = get_repo(L);
    int n = 0, i;
    if (!repo) { lua_pushstring(L, "tables: repository is not available"); return 1; }
    n += sprintf(out + n, "repo=%p", repo);
    for (i = 0; i < 5; i++) {
        char *node = repo_table_node(repo, tables[i]);
        if (!node) { n += sprintf(out + n, " | %s: no node", tables[i]); continue; }
        describe_addr(*(void **)(node + 0x28), a);
        n += sprintf(out + n, " | %s: node=%p handler=%s", tables[i], node, a);
    }
    lua_pushstring(L, out);
    return 1;
}

/* wto.debugInfo(id, size) -> writes a hex dump of the script info object `id`
   ("scripts/species/squads.txt#us_infantry_01") to the log; returns the object address as a string. */
static int l_debug_info(lua_State *L)
{
    const char *id = lua_tostring(L, 1);
    int size = (int)lua_tonumber(L, 2), i, j;
    char *repo = get_repo(L), idstr[0x18], empty[0x18], line[400], a[300];
    unsigned char *obj;
    if (!repo || !id || !make_string(idstr, id) || !make_string(empty, "")) { lua_pushnil(L); return 1; }
    if (size <= 0 || size > 0x400) size = 0x140;
    obj = (unsigned char *)((repo_lookup_fn)(*(void ***)repo)[0])(repo, 0, empty, idstr);
    if (!readable(obj, size)) { wto_logf("info %s: %p (not readable)", id, obj); lua_pushnil(L); return 1; }
    wto_logf("info %s: object at %p, %d bytes", id, obj, size);
    for (i = 0; i < size; i += 16) {
        int n = sprintf(line, "  +%03X ", i);
        for (j = 0; j < 16 && i + j < size; j += 4) {
            unsigned v = *(unsigned *)(obj + i + j);
            n += sprintf(line + n, " %08X", v);
        }
        n += sprintf(line + n, "  ");
        for (j = 0; j < 16 && i + j < size; j++) {
            unsigned char c = obj[i + j];
            line[n++] = (c >= 32 && c < 127) ? c : '.';
        }
        line[n] = 0;
        /* annotate pointers into modules (virtual tables) and readable strings */
        for (j = 0; j < 16 && i + j < size; j += 4) {
            void *p = *(void **)(obj + i + j);
            MEMORY_BASIC_INFORMATION mbi;
            if (p && VirtualQuery(p, &mbi, sizeof mbi) && mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE) {
                describe_addr(p, a);
                n += sprintf(line + n, " [+%X -> %s]", i + j, a);
            }
        }
        wto_logf("%s", line);
    }
    sprintf(a, "%p", obj);
    lua_pushstring(L, a);
    return 1;
}

/* Hex dump of `size` bytes at `p` into the log (research helper). */
static void log_dump(const char *title, const unsigned char *p, int size)
{
    char line[400], a[300];
    int i, j;
    if (!readable(p, size)) { wto_logf("%s: %p (not readable)", title, p); return; }
    wto_logf("%s: %p, %d bytes", title, p, size);
    for (i = 0; i < size; i += 16) {
        int n = sprintf(line, "  +%03X ", i);
        for (j = 0; j < 16 && i + j < size; j += 4) n += sprintf(line + n, " %08X", *(unsigned *)(p + i + j));
        n += sprintf(line + n, "  ");
        for (j = 0; j < 16 && i + j < size; j++) { unsigned char c = p[i + j]; line[n++] = (c >= 32 && c < 127) ? c : '.'; }
        line[n] = 0;
        for (j = 0; j < 16 && i + j < size; j += 4) {
            void *q = *(void **)(p + i + j);
            MEMORY_BASIC_INFORMATION mbi;
            if (q && VirtualQuery(q, &mbi, sizeof mbi) && mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE) {
                describe_addr(q, a);
                n += sprintf(line + n, " [+%X -> %s]", i + j, a);
            }
        }
        wto_logf("%s", line);
    }
}

/* wto.debugVec(id, offset) -> dumps the buffer of the vector at object+offset (begin, end) */
static int l_debug_vec(lua_State *L)
{
    const char *id = lua_tostring(L, 1);
    int offset = (int)lua_tonumber(L, 2), size;
    char *repo = get_repo(L), idstr[0x18], empty[0x18], title[200];
    unsigned char *obj, *begin, *end;
    if (!repo || !id || !make_string(idstr, id) || !make_string(empty, "")) { lua_pushnil(L); return 1; }
    obj = (unsigned char *)((repo_lookup_fn)(*(void ***)repo)[0])(repo, 0, empty, idstr);
    if (!readable(obj, offset + 8)) { lua_pushnil(L); return 1; }
    begin = *(unsigned char **)(obj + offset);
    end   = *(unsigned char **)(obj + offset + 4);
    size = (int)(end - begin);
    if (size < 0 || size > 0x300) size = 0x40;
    sprintf(title, "vec %s +0x%X", id, offset);
    log_dump(title, begin, size);
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.debugPool() -> string with raw pointers of the pool, for the log */
static int l_debug_pool(lua_State *L)
{
    char out[1024], s[128];
    char *pool = get_pool(L), *data, *begin, *end;
    int n = 0, i;
    if (!pool) { lua_pushstring(L, "pool: not available"); return 1; }
    data = *(char **)(pool + POOL_DATA);
    n += sprintf(out + n, "pool=%p owner=%p data=%p", pool, *(void **)(pool + 0x10), data);
    if (readable(data, 0x5C)) {
        begin = *(char **)(data + DATA_LISTS);
        end   = *(char **)(data + DATA_LISTS + 4);
        n += sprintf(out + n, " lists=%p..%p", begin, end);
        if ((end - begin) > 0 && (end - begin) <= 10 * LIST_SIZE && readable(begin, end - begin))
            for (i = 0; i < (end - begin) / LIST_SIZE; i++)
                n += sprintf(out + n, " [%d]=%p..%p", i, *(void **)(begin + i * LIST_SIZE), *(void **)(begin + i * LIST_SIZE + 4));
        for (i = 0; i < 3; i++)
            if (read_string(data + 0x0C + 0x18 * i, s, sizeof s)) n += sprintf(out + n, " str%d=\"%s\"", i, s);
        begin = *(char **)(data + DATA_LISTS);
        if (readable(begin, 8) && readable(*(char **)begin, 8)) {
            unsigned char *u = *(unsigned char **)*(char **)begin;
            if (readable(u, 0x20)) {
                n += sprintf(out + n, " unit0=%p:", u);
                for (i = 0; i < 0x20; i++) n += sprintf(out + n, "%s%02X", (i % 4) ? "" : " ", u[i]);
            }
        }
        n += sprintf(out + n, " +54=%d +58=%d", *(int *)(data + 0x54), *(unsigned char *)(data + 0x58));
    }
    lua_pushstring(L, out);
    return 1;
}

/* wto.getCommandPoints() -> number or nil */
static int l_get_points(lua_State *L)
{
    char *data = get_pool_data(L);
    if (!data) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, *(int *)(data + DATA_POINTS));
    return 1;
}

#include "shop.inc"
#include "dyn.inc"
#include "active_units.inc"
#include "resources.inc"
#include "battle_perf.inc"
#include "renderer_lifetime.inc"
#include "air.inc"     /* air support (session "Air support", 2026-11-27) */
#include "path_blocker.inc"
#include "release_trace.inc"
#include "fixes.inc"   /* W0: fixes of engine crashes (mines without a visual facet, 2026-11-29) */
#define WTO_HEAL_SAMPLE() do { if (active_sampling && active_sampling == (LONG)GetCurrentThreadId()) ++active_probe.heal_checks; } while (0)
#include "heal.inc"    /* W6: medkit - faster healing of the fighters with the tag x<N> (2026-11-29) */
#undef WTO_HEAL_SAMPLE
#include "brem.inc"    /* W6: BREM - native supply order with spare parts */
#include "crew.inc"
#include "brem_ui.inc"
#include "repair.inc"
#include "difficulty.inc"
#include "pickup.inc"

/* ---- Lua functions ------------------------------------------------------------------------ */

/* wto.log(text) */
static int l_log(lua_State *L)
{
    const char *s = lua_tostring(L, 1);
    wto_logf("%s", s ? s : "(nil)");
    return 0;
}

/* game.dll checks the post-load prompt here, then clears its own +AB.
 * Preserve the original poll (ECX, ret 12) and acknowledge only armed loads. */
typedef int (__attribute__((fastcall)) *BenchmarkPoll)(void *,int,int,void *,int);
static BenchmarkPoll benchmark_poll;
static LONG benchmark_pending;
static int __attribute__((fastcall)) benchmark_confirm(void *self,int unused,int a,void *b,int c)
{
    int result = benchmark_poll(self,0,a,b,c);
    if (!InterlockedExchange(&benchmark_pending,0)) return result;
    wto_logf("benchmark prompt: original=%d confirmed", result & 255);
    return 1;
}

static int l_benchmark_load(lua_State *L)
{
    static const unsigned char code[] = {
        0xE8,0x79,0x56,0xFB,0xFF,0x84,0xC0,0x74,7,0xC6,0x86,0xAB,0,0,0,0
    };
    char *site;
    DWORD old;
    unsigned delta;
    static int rearmed;
    if (!g_engine_ok || !shadow_benchmark(GetCommandLineA())) return 0;
    if (benchmark_poll) {
        /* One repeat after the first prompt was consumed on the first map. */
        if (rearmed || g_air_map != 1 || InterlockedCompareExchange(&benchmark_pending,1,0)) return 0;
        rearmed = 1;
        lua_pushboolean(L,1);
        return 1;
    }
    site = g_game_base + 0x4C5F2;
    if (!readable(site,sizeof code) || memcmp(site,code,sizeof code) ||
        !VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)) return 0;
    benchmark_poll = (BenchmarkPoll)(g_game_base + 0x1C70);
    delta = (unsigned)benchmark_confirm - (unsigned)(site+5);
    memcpy(site+1,&delta,4);
    VirtualProtect(site,5,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    InterlockedExchange(&benchmark_pending,1);
    lua_pushboolean(L,1);
    return 1;
}

/* wto.status() -> ok(boolean), reason(string), version(string) */
static int l_status(lua_State *L)
{
    lua_pushboolean(L, g_engine_ok);
    lua_pushstring(L, g_reason);
    lua_pushstring(L, WTO_VERSION);
    return 3;
}

static void reg(lua_State *L, const char *name, lua_CFunction f)
{
    lua_pushstring(L, name);
    lua_pushcclosure(L, f, 0);
    lua_settable(L, -3);
}

__declspec(dllexport) int wto_open(lua_State *L)
{
    verify_engine();
    if (g_engine_ok) restore_affinity();
#ifdef WTO_CPP
    wto_logf("geometry: C++17");
#else
    wto_logf("geometry: C");
#endif
    /* Scripts of the game run as coroutines, so L may be a short-lived thread. Callbacks from the
       interface use a thread of our own, anchored in the registry so that it is never collected. */
    lua_pushstring(L, "wto.thread");
    lua_gettable(L, LUA_REGISTRYINDEX);
    if (lua_type(L, -1) == LUA_TTHREAD) {
        g_L = lua_tothread(L, -1);
        lua_pop(L, 1);
    } else {
        lua_pop(L, 1);
        lua_pushstring(L, "wto.thread");
        g_L = lua_newthread(L);
        lua_settable(L, LUA_REGISTRYINDEX);
    }
    install_shop_hooks();
    install_dyn_hooks();
    install_air_hooks();   /* air support */
    install_path_blocker_fix();
    install_release_trace();
    install_fix_hooks();   /* W0: engine crash fixes */
    {
        char flag[2];
        install_heal_hooks(shadow_benchmark(GetCommandLineA()) &&
            GetEnvironmentVariableA("WTO_TEST_OLD_HEAL",flag,sizeof flag)==1 && flag[0]=='1');
    }
    install_crew_hooks();
    install_brem_hooks();  /* W6: BREM deploy button */
    install_brem_ui();
    install_difficulty_hooks();
    install_pickup();
    install_repair_hook();
    install_battle_perf();
    retain_battle_renderer();
    /* Galileo unloads game.dll before process shutdown, triggering
       a failing OLE cleanup on Windows 10. Keep the verified image. */
    if (g_engine_ok) {
        static HMODULE game;
        if (!game && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                       (LPCSTR)g_game_base,&game))
            wto_logf("release: retained game.dll");
    }
    wto_logf("version %s loaded; engine access: %s (game.dll at %p, logic.dll at %p)",
             WTO_VERSION, g_reason, g_game_base, g_logic_base);

    lua_pushstring(L, "wto");
    lua_newtable(L);
    reg(L, "log", l_log);
    reg(L, "status", l_status);
    if (shadow_benchmark(GetCommandLineA())) {
        reg(L, "benchmarkLoad", l_benchmark_load);
        reg(L, "benchmarkOptions", l_benchmark_options);
    }
    reg(L, "getPool", l_get_pool);
    reg(L, "getCommandPoints", l_get_points);
    reg(L, "debugRepo", l_debug_repo);
    reg(L, "debugTables", l_debug_tables);
    reg(L, "debugInfo", l_debug_info);
    reg(L, "debugVec", l_debug_vec);
    reg(L, "debugPool", l_debug_pool);
    reg(L, "setPrototype", l_set_prototype);
    reg(L, "removeUnit", l_remove_unit);
    reg(L, "addCommandPoints", l_add_points);
    reg(L, "debugAddUnit", l_debug_add_unit);
#ifdef WTO_CPP
    reg(L, "unloadTrophy", l_unload_trophy);
    reg(L, "recoverTrophy", l_recover_trophy);
#endif
    reg(L, "squadInfo", l_squad_info);
    reg(L, "vehicleInfo", l_vehicle_info);
    reg(L, "debugUnitSet", l_debug_unit_set);
    reg(L, "uiButton", l_ui_button);
    reg(L, "uiShow", l_ui_show);
    reg(L, "uiWheel", l_ui_wheel);
    reg(L, "uiText", l_ui_text);
    reg(L, "uiDisable", l_ui_disable);
    reg(L, "uiCheck", l_ui_check);
    reg(L, "uiVisible", l_ui_visible);
    reg(L, "shopOpen", l_shop_open);
    reg(L, "shopKind", l_shop_kind);
    reg(L, "shopPool", l_shop_pool);
    reg(L, "shopSetPrototype", l_shop_set_prototype);
    reg(L, "shopSelected", l_shop_selected);
    reg(L, "shopPoints", l_shop_points);
    reg(L, "shopRefresh", l_shop_refresh);
    reg(L, "shopConfirm", l_shop_confirm);
    reg(L, "airStrike", l_air_strike);            /* air support */
    reg(L, "airEngineStrike", l_air_engine_strike);
    reg(L, "airStatus", l_air_status);
    reg(L, "airClock", l_air_clock);
    reg(L, "airProbe", l_air_probe);
    reg(L, "airGunConfig", l_air_gun_config);
    reg(L, "airGunRuns", l_air_gun_runs);
    lua_settable(L, LUA_GLOBALSINDEX);
    return 0;
}
