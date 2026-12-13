/* Native deployment (0.43). The two command menu filters and the AI
 * service state accept the spare parts component as an additional provider.
 * The engine owns order 1A, movement, the supply circle and packing.
 * The resource transfer remains specific to spare parts. */
#define GAME_FN_RECHARGER        0x10069C40u   /* cdecl(entity) -> its facet derived from IRechargerFacet, or 0 */
#define GAME_CALL_RECHARGER_ACT  0x1006A498u   /* E8 rel32 in FUN_1006A420 (press of pack / unpack) */
#define GAME_CALL_RECHARGER_VIS  0x1006B0F1u   /* E8 rel32 in FUN_1006AB30 (buttons of the selection) */
#define GAME_FN_SPARES_FACET     0x10019100u   /* cdecl(entity) -> its ISparesRechargerFacet facet, or 0 */
#define LOGIC_RECHARGER          0x101EB9C0u
#define LOGIC_SERVICE_LOOKUP     0x101EBDDBu
#define LOGIC_SERVICE_STEP       0x101EB0E0u
#define LOGIC_SERVICE_EXIT       0x101EB040u
#define LOGIC_VT_SPARES          0x10323A7Cu   /* methods of SparesRechargerFacet */
#define SPARES_OFF               0x29          /* char: 1 - off (as made), 0 - working */
#define SPARES_VT_OFF            0x30          /* thiscall(facet): +0x29 = 1 */
#define BREM_VT_PROTOTYPE        0x20          /* entity: const std::string *, "table#sysname" */

typedef void *(__cdecl *brem_entity_fn)(void *entity);
typedef void (__attribute__((fastcall)) *brem_facet_fn)(void *facet);
typedef char *(__attribute__((fastcall)) *brem_name_fn)(void *entity);

static brem_entity_fn g_brem_recharger = 0, g_brem_spares = 0;
static brem_entity_fn g_brem_logic;
static int g_brem_hooks, g_brem_ok, g_brem_logged;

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

/* 10146610 is the common ground vehicle update (both motion models).
 * Sample the actual recipient there. This path does not require the unused
 * vanilla spare parts search or the selected unit to have an AI order.
 * Active providers are unregistered before destruction, and their entity,
 * generation and owner checked before using the live weak handles.
 */
#define BREM_UPDATE       0x101BF320u
#define BREM_VEHICLE      0x10146610u
#define BREM_DESTROY      0x101BEEA0u
#define BREM_RADIUS       0x10323A34u
#define BREM_MODULES      0x1006AC10u
#define BREM_MAX_ACTIVE   32
#define BREM_MAX_NEAR     128

typedef void (__attribute__((fastcall)) *brem_tick_fn)(char *, int, const int *);
typedef int (__attribute__((fastcall)) *brem_int_fn)(void *);
typedef void (__attribute__((fastcall)) *brem_change_fn)(void *, int, int);
typedef struct { unsigned key, id; } BremKey;
typedef struct { BremKey unit; float credit; } BremRecipient;
typedef struct {
    unsigned facet, owner, service;
    BremKey source;
    BremRecipient recipients[BREM_MAX_NEAR];
    unsigned next;
    int reported;
} BremArea;
static BremArea g_brem_areas[BREM_MAX_ACTIVE];
static brem_tick_fn g_brem_tick, g_brem_vehicle;
static brem_facet_fn g_brem_destroy;
static int g_brem_transfers;
/* One past the last occupied slot. Keep holes and iteration order intact:
 * moving providers would change which one supplies a recipient first. */
static int g_brem_end;

static BremArea *brem_area(void *facet)
{
    int i;
    for (i = 0; i < g_brem_end; ++i)
        if (g_brem_areas[i].facet == (unsigned)facet) return &g_brem_areas[i];
    if (!facet && i < BREM_MAX_ACTIVE) return &g_brem_areas[i];
    return 0;
}

/* Entity +34 gives the owning player (see 1009B0D4); +40 is the
 * identity used by the engine's entity cache at 10244150. */
static char *brem_get(void *obj, int slot)
{
    void **vt = readable(obj, 4) ? *(void ***)obj : 0;
    if (!readable(vt, slot + 4) || !vt[slot / 4]) return 0;
    return ((entity_get_fn)vt[slot / 4])(obj);
}

static void *brem_ref(char *f, int offset)
{
    char *ref = *(char **)(f + offset);
    return readable(ref, 12) ? *(void **)(ref + 8) : 0;
}

/* Same position as 102393A0 for ground vehicles. Use the horizontal
 * distance so differences in elevation do not shrink the displayed zone. */
static float *brem_position(void *entity)
{
    char *facets = brem_get(entity, 0x4C);
    if (!readable(facets, 4)) return 0;
    return (float *)brem_get(*(void **)facets, 0x24);
}

static void brem_clear(BremArea *a)
{
    if (a && a->facet) {
        memset(a, 0, sizeof *a);
        while (g_brem_end && !g_brem_areas[g_brem_end - 1].facet) --g_brem_end;
    }
}

static void brem_set_area(char *f, void *entity, int on)
{
    BremArea *a = brem_area(f);
    brem_clear(a);
    if (!on || !g_brem_tick || !g_brem_vehicle) return;
    if (!a) a = brem_area(0);
    if (!a) { brem_log(entity, "area limit reached"); return; }
    a->owner = (unsigned)brem_get(entity, 0x34);
    if (!a->owner) return;
    a->source.key = (unsigned)entity;
    a->source.id = (unsigned)brem_get(entity, 0x40);
    a->facet = (unsigned)f;
    if (a >= g_brem_areas + g_brem_end) g_brem_end = (int)(a - g_brem_areas) + 1;
}

static int brem_in_range(BremArea *a, void *target)
{
    char *f = (char *)a->facet;
    void *source;
    float *center, *pos, dx, dy, radius;
    if (!f || a->source.key == (unsigned)target ||
        a->owner != (unsigned)brem_get(target, 0x34)) return 0;
    if (!readable(f, 0x34) || *(void **)f != logic_addr(LOGIC_VT_SPARES) || f[SPARES_OFF]) return 0;
    source = brem_ref(f, 8);
    if (!source || (unsigned)source != a->source.key ||
        (unsigned)brem_get(source, 0x40) != a->source.id ||
        (unsigned)brem_get(source, 0x34) != a->owner) return 0;
    center = brem_position(source);
    pos = brem_position(target);
    if (!readable(center, 8) || !readable(pos, 8)) return 0;
    dx = pos[0] - center[0];
    dy = pos[1] - center[1];
    radius = *(float *)logic_addr(BREM_RADIUS);
    if (!(a->reported & 1)) {
        a->reported |= 1;
        wto_logf("brem: vehicle check at %.1f,%.1f radius %.1f speed %.1f",
                 center[0], center[1], radius, *(float *)(f + 0x2C));
    }
    return dx * dx + dy * dy <= radius * radius;
}

static int brem_supports(void *entity)
{
    int i;
    for (i = 0; i < g_brem_end; ++i)
        if (brem_in_range(&g_brem_areas[i], entity)) return 1;
    return 0;
}

/* Fractional parts belong to the recipient, not to the render frame.
 * The ring only stores identities and fractions, never live references. */
static int brem_rate(BremArea *a, void *target, int dt)
{
    unsigned i, id = (unsigned)brem_get(target, 0x40);
    BremRecipient *r;
    float speed = *(float *)((char *)a->facet + 0x2C);
    int n;
    if (!(speed > 0 && speed <= 100000)) return 0;
    for (i = 0; i < BREM_MAX_NEAR; ++i) {
        r = &a->recipients[i];
        if (!r->unit.key || (r->unit.key == (unsigned)target && r->unit.id == id)) break;
    }
    if (i == BREM_MAX_NEAR) {
        r = &a->recipients[a->next++ % BREM_MAX_NEAR];
        r->credit = 0;
    }
    r->unit.key = (unsigned)target;
    r->unit.id = id;
    r->credit += speed * (dt > 1000 ? 1000 : dt) / 1000.0f;
    n = (int)r->credit;
    r->credit -= n;
    return n;
}

static int brem_amount(int available, int current, int capacity, int rate)
{
    int n;
    if (available <= 0 || current < 0 || capacity <= current || rate <= 0) return 0;
    n = capacity - current;
    if (n > rate) n = rate;
    return n > available ? available : n;
}

static void brem_supply(BremArea *a, void *target, int dt)
{
    char *facets;
    void *to;
    void **src, **dst;
    int i, cap, have, stock, n, spent;
    void *from = brem_ref((char *)a->facet, 0x24);
    if (!readable(from, 4) || !readable(*(void ***)from, 0x68)) return;
    facets = brem_get(target, 0x4C);
    if (!readable(facets, 0x10) || !*(void **)(facets + 0xC)) return;
    to = ((brem_entity_fn)logic_addr(BREM_MODULES))(*(void **)(facets + 0xC));
    if (to == from || !readable(to, 4) || !readable(*(void ***)to, 0x68)) return;
    src = *(void ***)from;
    dst = *(void ***)to;
    cap = ((brem_int_fn)dst[0x5C/4])(to);
    if (cap <= 0) return;
    /* Two deployed providers must not drain each other every tick. */
    for (i = 0; i < g_brem_end; ++i)
        if (g_brem_areas[i].source.key == (unsigned)target) return;
    have = ((brem_int_fn)dst[0x58/4])(to);
    stock = ((brem_int_fn)src[0x58/4])(from);
    if (!(a->reported & 2)) {
        a->reported |= 2;
        wto_logf("brem: in range, stock %d recipient %d/%d dt %d", stock, have, cap, dt);
    }
    if (stock <= 0 || have >= cap) return;
    n = brem_amount(stock, have, cap, brem_rate(a, target, dt));
    if (n == 0) return;
    ((brem_change_fn)src[0x60/4])(from, 0, n);
    spent = stock - ((brem_int_fn)src[0x58/4])(from);
    if (spent <= 0 || spent > n) return;
    ((brem_change_fn)dst[0x64/4])(to, 0, spent);
    if (g_brem_transfers < 20) {
        ++g_brem_transfers;
        wto_logf("brem: area spent %d, recipient %d -> %d", spent, have,
                 ((brem_int_fn)dst[0x58/4])(to));
    }
}

static void __attribute__((fastcall)) brem_vehicle_hook(char *vehicle, int unused, const int *dt)
{
    if (g_brem_end && dt && *dt > 0) {
        void *target = brem_ref(vehicle, 8);
        int i;
        if (target) {
            for (i = 0; i < g_brem_end; ++i) {
                BremArea *a = &g_brem_areas[i];
                if (!a->facet) continue;
                if (a->source.key == (unsigned)target) {
                    char *f = (char *)a->facet;
                    if ((unsigned)brem_get(target, 0x40) != a->source.id ||
                        (unsigned)brem_get(target, 0x34) != a->owner ||
                        !readable(f, 0x34) || *(void **)f != logic_addr(LOGIC_VT_SPARES) ||
                        brem_ref(f, 8) != target || f[SPARES_OFF]) brem_clear(a);
                } else if (brem_in_range(a, target)) {
                    brem_supply(a, target, *dt);
                }
            }
        }
    }
    g_brem_vehicle(vehicle, 0, dt);
}

static void __attribute__((fastcall)) brem_tick_hook(char *f, int unused, const int *dt)
{
    if (!brem_area(f)) g_brem_tick(f, 0, dt);
}

static void __attribute__((fastcall)) brem_destroy_hook(void *facet)
{
    BremArea *a = brem_area(facet);
    brem_clear(a);
    g_brem_destroy(facet);
}

static void brem_install_area(void)
{
    static const unsigned char tick[] = {0x56,0x8B,0xF1,0x80,0x7E,0x29,0};
    static const unsigned char vehicle[] = {0x80,0xB9,0x88,0x03,0,0,0};
    unsigned char destroy[] = {0x6A,0xFF,0x68,0,0,0,0};
    void *handler = logic_addr(0x102DD318u);
    void *update = logic_addr(BREM_UPDATE), *release = logic_addr(BREM_DESTROY);
    memcpy(destroy + 3, &handler, 4); /* relocated exception handler */
    if (memcmp(logic_addr(BREM_VEHICLE), vehicle, sizeof vehicle)) return;
    if (memcmp(update, tick, sizeof tick) || memcmp(release, destroy, sizeof destroy)) return;
    g_brem_destroy = (brem_facet_fn)dyn_detour_n(release, (void *)brem_destroy_hook, destroy, sizeof destroy);
    if (g_brem_destroy)
        g_brem_vehicle = (brem_tick_fn)dyn_detour_n(logic_addr(BREM_VEHICLE), (void *)brem_vehicle_hook, vehicle, sizeof vehicle);
    if (g_brem_vehicle)
        g_brem_tick = (brem_tick_fn)dyn_detour_n(update, (void *)brem_tick_hook, tick, sizeof tick);
}

/* An interrupted move may still have a speed request. Do not block a
 * recipient, a direct supply order or a different instance of this model. */
static int brem_stationary(void *entity)
{
    int i;
    if (!entity || !g_brem_end) return 0;
    for (i = 0; i < g_brem_end; ++i) {
        BremArea *a = &g_brem_areas[i];
        char *f = (char *)a->facet;
        if (a->source.key == (unsigned)entity && a->service &&
            readable(f, 0x34) && *(void **)f == logic_addr(LOGIC_VT_SPARES) &&
            !f[SPARES_OFF] && brem_ref(f, 8) == entity &&
            a->source.id == (unsigned)brem_get(entity, 0x40) &&
            a->owner == (unsigned)brem_get(entity, 0x34)) return 1;
    }
    return 0;
}

/* Native callers only test the result in the command menu. In logic,
 * AiDoRechargeState uses the shared facet lifetime interface and virtual
 * slots 2C/30/34 (active/pack/deploy), all implemented by SparesRecharger.
 * Limit the fallback to that state. Another caller destroys providers. */
static void *__cdecl brem_menu_provider(void *entity)
{
    void *provider = g_brem_recharger(entity);
    char *f, *facets;
    if (provider) return provider;
    f = brem_facet(entity);
    if (!f) return 0;
    /* The native unpack state needs a frame controller, even on models
     * with no special deployment clip. See 101D12F0 and 101D1450. */
    facets = brem_get(entity, 0x4C);
    if (!readable(facets, 0x30) ||
        !((brem_entity_fn)logic_addr(0x101D1450u))(*(void **)(facets + 0x2C))) return 0;
    return f;
}

static void *__cdecl brem_state_provider(void *entity)
{
    void *provider = g_brem_logic(entity);
    return provider ? provider : brem_facet(entity);
}

typedef void *(__attribute__((fastcall)) *brem_exit_fn)(char *, int, unsigned);
static brem_tick_fn g_brem_step;
static brem_exit_fn g_brem_exit;

/* Let the native state activate its provider first. This also covers a
 * restored state. A direct order uses AiSparesRechargeState instead. */
static void __attribute__((fastcall)) brem_step_hook(char *state, int unused, const int *dt)
{
    char *f;
    void *entity;
    BremArea *a;
    g_brem_step(state, 0, dt);
    if (!g_brem_ok) return;
    f = brem_ref(state, 0x10);
    if (!readable(f, 0x34) || *(void **)f != logic_addr(LOGIC_VT_SPARES) || f[SPARES_OFF]) return;
    a = brem_area(f);
    if (a && a->service == (unsigned)state) return;
    entity = brem_ref(f, 8);
    if (!entity) return;
    brem_set_area(f, entity, 1);
    a = brem_area(f);
    if (a) {
        a->service = (unsigned)state;
        brem_log(entity, "native service active");
    }
}

/* Normal packing turns the provider off before state destruction. If
 * interrupted, also close the area and prevent an unattended native tick. */
static void *__attribute__((fastcall)) brem_exit_hook(char *state, int unused, unsigned flags)
{
    if (g_brem_end) {
        char *f = brem_ref(state, 0x10);
        BremArea *a = f ? brem_area(f) : 0;
        if (a && a->service == (unsigned)state) {
            brem_clear(a);
            if (readable(f, 0x34) && *(void **)f == logic_addr(LOGIC_VT_SPARES) && !f[SPARES_OFF]) {
                void **vt = *(void ***)f;
                ((brem_facet_fn)vt[SPARES_VT_OFF / 4])(f);
            }
            wto_logf("brem: native service ended");
        }
    }
    return g_brem_exit(state, 0, flags);
}

static void install_brem_hooks(void)
{
    static const unsigned char step[] = {0x56,0x8B,0xF1,0x8B,0x46,0x10};
    unsigned char release[] = {0x6A,0xFF,0x68,0,0,0,0};
    void *handler, *end, *update;
    if (g_brem_hooks || !g_engine_ok) return;
    g_brem_hooks = 1;
    g_brem_recharger = (brem_entity_fn)game_addr(GAME_FN_RECHARGER);
    g_brem_spares = (brem_entity_fn)game_addr(GAME_FN_SPARES_FACET);
    g_brem_logic = (brem_entity_fn)logic_addr(LOGIC_RECHARGER);
    handler = logic_addr(0x102E0568u);
    memcpy(release + 3, &handler, 4);
    end = logic_addr(LOGIC_SERVICE_EXIT);
    update = logic_addr(LOGIC_SERVICE_STEP);
    if (!memcmp(end, release, sizeof release) && !memcmp(update, step, sizeof step)) {
        brem_install_area();
        if (g_brem_tick)
            g_brem_exit = (brem_exit_fn)dyn_detour_n(end, (void *)brem_exit_hook, release, sizeof release);
        if (g_brem_exit)
            g_brem_step = (brem_tick_fn)dyn_detour_n(update, (void *)brem_step_hook, step, sizeof step);
    }
    /* A partial installation leaves every lookup on the original path. */
    g_brem_ok = g_brem_step &&
        fix_call(LOGIC_SERVICE_LOOKUP, LOGIC_RECHARGER, (void *)brem_state_provider) &&
        brem_fix_call(GAME_CALL_RECHARGER_ACT, GAME_FN_RECHARGER, (void *)brem_menu_provider) &&
        brem_fix_call(GAME_CALL_RECHARGER_VIS, GAME_FN_RECHARGER, (void *)brem_menu_provider);
    wto_logf("brem: native supply order %s", g_brem_ok ? "installed" : "NOT installed");
}
