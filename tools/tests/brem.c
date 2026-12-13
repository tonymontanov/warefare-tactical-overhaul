/* Offline simulation, no game DLLs. From repository root:
   tcc -m32 -Wall -I tools/native/src -run tools/tests/brem.c */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#define DYN_NAME_MAX 128
static int probes;
#define readable(p,n) (++probes, (p)!=0)
#define wto_logf(...) ((void)0)
#define game_addr(x) ((void *)0)
#define read_string(a,b,c) 0
#define dyn_detour_n(a,b,c,d) 0
#define fix_call(a,b,c) 0
#define FAST __attribute__((fastcall))
static int g_engine_ok;
typedef char *(FAST *entity_get_fn)(void *);
static void *logic_addr(unsigned);
#include "brem.inc"
#include "repair.inc"

typedef struct { void **vt; int stock, capacity, id; void *owner, *facets[12]; float pos[3]; } Unit;
static int moved, normal, dead;
static float radius = 20, observed;
static void *vt[32];
static Unit u[7];

static void *FAST owner(Unit *x) { return x->owner; }
static int FAST uid(Unit *x) { return x->id; }
static void *FAST info(Unit *x) { return x->facets; }
static int FAST stock(Unit *x) { return x->stock; }
static int FAST mx(Unit *x) { return x->capacity; }
static void FAST dec(Unit *x, int unused, int n) { x->stock -= n; }
static void FAST inc(Unit *x, int unused, int n) { x->stock += n; }
static void *FAST position(Unit *x) { return x->pos; }
static void *cast(void *x) { return x; }
static void *spares;
static void *lookup(void *x) { return x == &u[4] ? x : 0; }
static void *lookup_spares(void *x) { return x == u ? spares : 0; }
static void FAST turn_off(char *f) { f[SPARES_OFF] = 1; }
static void FAST service(char *state, int unused, const int *dt)
{
    char *f = brem_ref(state, 0x10);
    f[SPARES_OFF] = 0;
}
static void *FAST finish(char *state, int unused, unsigned flags)
{
    assert(flags == 1);
    return state;
}
static void FAST original(char *f, int unused, const int *dt) { normal++; }
static void FAST release(void *f) { dead++; }
static void FAST repair(char *s, int unused, unsigned bits) { memcpy(&observed, &bits, 4); }

static void FAST motion(char *v, int unused, const int *dt) { moved++; }
static void advance(Unit *target, int dt)
{
    void *vehicle[3] = {0}, *handle[3] = {0};
    int before = moved;
    vehicle[2] = handle;
    handle[2] = target;
    brem_vehicle_hook((char *)vehicle, 0, &dt);
    assert(moved == before + 1);
}

static void *logic_addr(unsigned x)
{
    switch (x) {
    case 0x101D1450u: case BREM_MODULES: return cast;
    case BREM_RADIUS: return &radius;
    case LOGIC_VT_SPARES: return vt;
    }
    abort();
    return 0;
}

static void check_repair(Unit *target, float factor)
{
    void *state[9] = {0}, *ref[3] = {0}, *modules[3] = {0}, *vehicle[3] = {0};
    float dt = 0.125f;
    unsigned bits;
    state[8] = ref;
    ref[2] = modules;
    modules[2] = vehicle;
    vehicle[2] = target;
    observed = 0;
    memcpy(&bits, &dt, 4);
    repair_hook((char *)state, 0, bits);
    assert(observed == dt * factor);
}

static void make_facet(void **f, void **handle, Unit *u)
{
    float speed = 100;
    f[0] = vt;
    handle[2] = u;
    f[2] = f[8] = f[9] = handle;
    f[4] = u;
    memcpy(f + 11, &speed, 4);
}

int main(void)
{
    void *first[13] = {0}, *second[13] = {0}, *h1[3] = {0}, *h2[3] = {0};
    char *f = (char *)first, *g = (char *)second;
    void *state[5] = {0}, *handle[3] = {0};
    int i, dt = 50;
    assert(sizeof(void *) == 4);
    vt[0x34/4] = owner;
    vt[0x30/4] = turn_off;
    vt[0x40/4] = uid;
    vt[0x4c/4] = info;
    vt[0x58/4] = stock;
    vt[0x5c/4] = mx;
    vt[0x60/4] = dec;
    vt[0x64/4] = inc;
    vt[0x24/4] = vt[0x18/4] = position;
    for (i = 0; i < 7; ++i) {
        u[i].vt = vt;
        u[i].capacity = 100;
        u[i].id = i + 1;
        u[i].owner = u;
        u[i].facets[3] = &u[i];
        u[i].facets[0] = &u[i];
    }
    u[0].stock = 8;
    u[1].stock = 98;
    u[3].owner = &u[3];
    u[4].stock = 100;
    make_facet(first, h1, u);
    make_facet(second, h2, &u[6]);
    g_brem_tick = original;
    g_brem_vehicle = motion;
    g_brem_destroy = release;
    g_brem_step = service;
    g_brem_exit = finish;
    g_brem_logic = g_brem_recharger = lookup;
    g_brem_spares = lookup_spares;
    spares = f;
    assert(!brem_menu_provider(u) && !brem_state_provider(u));
    g_brem_ok = 1;
    assert(!brem_menu_provider(u)); /* missing frame controller */
    u[0].facets[11] = u;
    assert(brem_menu_provider(u) == f && brem_state_provider(u) == f);
    assert(!brem_menu_provider(&u[1]) && !brem_state_provider(&u[1]));
    assert(brem_menu_provider(&u[4]) == &u[4] && brem_state_provider(&u[4]) == &u[4]);
    assert(!brem_stationary(u)); /* lookup or direct order alone */
    state[4] = handle;
    handle[2] = f;
    repair_step = repair;
    brem_tick_hook(f, 0, &dt);
    assert(normal == 1);
    probes = 0;
    for (i = 0; i < 1000; i++) check_repair(&u[2], 1);
    assert(!probes && !g_brem_end && brem_area(0) == g_brem_areas);
    u[1].pos[0] = 12;
    u[1].pos[1] = 16;
    u[1].pos[2] = 4;
    u[5].pos[1] = 20.01f;
    f[SPARES_OFF] = 1;
    brem_step_hook((char *)state, 0, &dt);
    brem_step_hook((char *)state, 0, &dt);
    assert(g_brem_end == 1 && brem_stationary(u));
    assert(!brem_stationary(&u[1]) && !brem_stationary(&u[6]));
    /* Ground ticks alone: no spare component update, manual order or spatial query. */
    for (i = 0; i < 6; ++i) advance(&u[i], 100);
    assert(u[0].stock == 0 && u[1].stock == 100 && u[2].stock == 6);
    assert(u[3].stock == 0 && u[5].stock == 0);
    check_repair(&u[0], 1);
    check_repair(&u[1], 2);
    check_repair(&u[2], 2);
    check_repair(&u[3], 1);
    check_repair(&u[4], 2);
    check_repair(&u[5], 1);
    u[1].pos[1] = 16.1f;
    check_repair(&u[1], 1);
    advance(&u[2], 100);
    assert(u[2].stock == 6);
    u[0].stock = 50;
    advance(&u[2], 0);
    advance(&u[2], 5);
    assert(u[2].stock == 6);
    advance(&u[2], 95);
    assert(u[0].stock == 40 && u[2].stock == 16);
    brem_tick_hook(f, 0, &dt);
    assert(normal == 1);
    ++u[0].id;
    assert(!brem_stationary(u));
    check_repair(&u[2], 1);
    --u[0].id;
    brem_set_area(g, &u[6], 1);
    assert(g_brem_end == 2 && brem_area(g) == &g_brem_areas[1]);
    u[6].stock = 100;
    advance(u, 100);
    advance(&u[2], 100);
    assert(u[0].stock == 30 && u[6].stock == 90 && u[2].stock == 36);
    check_repair(&u[0], 2);
    check_repair(&u[2], 2);
    turn_off(f);
    assert(!brem_stationary(u));
    assert(brem_exit_hook((char *)state, 0, 1) == state);
    assert(g_brem_end == 2 && brem_area(0) == g_brem_areas);
    check_repair(&u[2], 2);
    brem_tick_hook(f, 0, &dt);
    assert(normal == 2);
    brem_destroy_hook(g);
    check_repair(&u[2], 1);
    assert(dead == 1 && g_brem_end == 0);
    brem_step_hook((char *)state, 0, &dt);
    check_repair(&u[2], 2);
    brem_exit_hook((char *)state, 0, 1); /* cancellation without normal pack */
    assert(f[SPARES_OFF] && !brem_stationary(u) && !g_brem_end);
    advance(&u[2], 100);
    assert(u[2].stock == 36);
    check_repair(&u[2], 1);
    /* Full table, holes, reactivation after a gap, and first free slot. */
    {
        char providers[BREM_MAX_ACTIVE];
        for (i = 0; i < BREM_MAX_ACTIVE; i++) brem_set_area(providers+i, u, 1);
        assert(!brem_area(0) && g_brem_end == BREM_MAX_ACTIVE);
        for (i = 1; i < BREM_MAX_ACTIVE - 1; i++) brem_set_area(providers+i, u, 0);
        brem_set_area(providers+BREM_MAX_ACTIVE-1, u, 1);
        assert(g_brem_end == BREM_MAX_ACTIVE && brem_area(0) == &g_brem_areas[1]);
        brem_set_area(providers+1, u, 1);
        assert(brem_area(providers+1) == &g_brem_areas[1]);
        brem_set_area(providers+BREM_MAX_ACTIVE-1, u, 0);
        assert(g_brem_end == 2);
        brem_set_area(providers, u, 0);
        brem_set_area(providers+1, u, 0);
        assert(!g_brem_end);
    }
    puts("BREM and repair simulation OK");
    return 0;
}
