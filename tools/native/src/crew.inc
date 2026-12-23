/* W6. Included after heal.inc. No changes to the campaign pool, a shared
 * prototype or a saved unit. Resolve the crew again after every seat change.
 * logic.dll 101AD6C0 compares driving_classes against driving_class, whose
 * values come from 10024410. This is independent of the shop category. */
#define CREW_LIGHT 4
#define CREW_HEAVY 8
#define CREW_SAUDI_PERCENT 85
#define CREW_AI_VT 0x1031C0F0u
#define CREW_CTRL_VT 0x10327BC8u
#define CREW_VIS_VT 0x1031D048u
#define CREW_PERSON_SQUAD 0x101ACC70u
#define CREW_SPEED_LIMIT 0x10154810u
#define CREW_VIS_RADIUS 0x100C2920u
#define CREW_PERIOD_A 0x100EB860u
#define CREW_PERIOD_B 0x100EB970u
#define CREW_DEVIATION 0x100EBA80u

static int crew_percent(const char *id, int kind)
{
    const char *tag, *base;
    int len;
    if (!id || (kind != CREW_LIGHT && kind != CREW_HEAVY)) return 100;
    base = strrchr(id, '#');
    base = base ? base + 1 : id;
    tag = strstr(base, "__");
    len = tag ? (int)(tag - base) : (int)strlen(base);
    if (len == 14 && !strncmp(base, "us_btr_crew_01", 14)) return 100;
    if (len == 18 && !strncmp(base, "saudi_tank_crew_01", 18)) return CREW_SAUDI_PERCENT;
    if (len == 15 && !strncmp(base, "us_tank_crew_01", 15))
        return kind == CREW_LIGHT ? 80 : 100;
    if ((len > 3 && !strncmp(base, "us_", 3)) ||
        (len == 16 && !strncmp(base, "wto_fire_support", 16))) return 60;
    return 100;
}

/* Vehicle AI +D4 (100B2140) resolves its controller via a weak handle.
 * 10223520 stores entity, vehicle definition and default crew in this controller.
 * 101D2C60 (leave) reads +68..6C via 1021D6E0; the passenger list is separate.
 * 1021EE00 updates the physical roster. Never fall back to the default ID
 * during a transition where the squad reference is already gone. */
static char *crew_ref(char *holder, int offset)
{
    char *handle = *(char **)(holder + offset);
    return readable(handle, 12) ? *(char **)(handle + 8) : 0;
}

typedef char *(__cdecl *crew_squad_fn)(void *);
static int crew_for_entity(char *entity)
{
    char *facets, *ai, *ctrl, *proto, *squad, *source;
    char **first, **last;
    void **vt;
    static unsigned seen;
    unsigned bit;
    int kind, pct;
    char name[DYN_NAME_MAX + 64];
    if (!readable(entity, 4)) return 100;
    vt = *(void ***)entity;
    if (!readable(vt, ENTITY_VT_FACETS + 4)) return 100;
    facets = ((entity_get_fn)vt[ENTITY_VT_FACETS / 4])(entity);
    if (!readable(facets, 0x18)) return 100;
    ai = *(char **)(facets + 0x14);
    if (!readable(ai, 0x1C) || *(void **)ai != logic_addr(CREW_AI_VT)) return 100;
    ctrl = crew_ref(ai, 0x18);
    if (!readable(ctrl, 0x128) || *(void **)ctrl != logic_addr(CREW_CTRL_VT) ||
        *(char **)(ctrl + 0x18) != entity) return 100;
    proto = *(char **)(ctrl + 0x1C);
    if (!readable(proto, 0x29C)) return 100;
    kind = *(int *)(proto + 0x298);
    if (kind != CREW_LIGHT && kind != CREW_HEAVY) return 100;
    first = *(char ***)(ctrl + 0x68);
    last = *(char ***)(ctrl + 0x6C);
    if (first == last) {
        if (!*(unsigned *)(ctrl + 0x34)) return 100;
        source = ctrl + 0x10C;
    } else {
        if ((unsigned)last < (unsigned)first || (unsigned)last - (unsigned)first > 48 ||
            !readable(first, 4) || !readable(*first, 4)) return 100;
        squad = ((crew_squad_fn)logic_addr(CREW_PERSON_SQUAD))(*first);
        if (!readable(squad, 4)) return 100;
        vt = *(void ***)squad;
        if (!readable(vt, ENTITY_VT_PROTOTYPE + 4)) return 100;
        source = ((entity_get_fn)vt[ENTITY_VT_PROTOTYPE / 4])(squad);
    }
    if (!read_string(source, name, sizeof name) || !name[0]) return 100;
    pct = crew_percent(name, kind);
    bit = pct == 60 ? 1u : pct == 80 ? 2u : pct == CREW_SAUDI_PERCENT ? 8u : 4u;
    if (!(seen & bit)) {
        const char *id = strrchr(name, '#');
        id = id ? id + 1 : name;
        if (pct == CREW_SAUDI_PERCENT || !strncmp(id, "us_", 3) || !strncmp(id, "wto_fire_support", 16)) {
            seen |= bit;
            wto_logf("crew: %d%% class=%s squad=%s", pct,
                     kind == CREW_LIGHT ? "vehicle" : "tank", id);
        }
    }
    return pct;
}

static float crew_scale(float normal, int percent)
{
    return percent == 100 ? normal : normal * ((float)percent / 100.0f);
}

/* 100C2740 reads radius from the definition and stores it in the visibility
 * component +48. 100C2920 returns that radius times the existing factor +44. */
static float __attribute__((fastcall)) crew_radius(char *vis)
{
    float normal = *(float *)(vis + 0x48) * *(float *)(vis + 0x44);
    if (*(void **)vis != logic_addr(CREW_VIS_VT)) return normal;
    int pct = crew_for_entity(crew_ref(vis, 8));
    return pct == CREW_SAUDI_PERCENT ? normal : crew_scale(normal, pct);
}

/* The experience component copies calculated ranges into the caller's local
 * buffer. Read the current crew here, as the experience transfer precedes
 * roster insertion and unloading may leave the old experience cache intact.
 * A rate of 80% means periods / 0.8. Deviation is an inverse proxy for
 * accuracy, not the game's final hit probability. Preserve missing-key values. */
typedef float *(__attribute__((fastcall)) *crew_range_fn)(char *, int, float *, void *);
static float *crew_ranges(char *xp, float *out, void *key, unsigned fn, int count)
{
    float *result = ((crew_range_fn)logic_addr(fn))(xp, 0, out, key);
    int i, pct;
    if (result != out || !out) return result;
    if (count == 6) {
        for (i = 0; i < count && out[i] == 1.0f; i++) {}
        if (i == count) return result;
    }
    pct = crew_for_entity(crew_ref(xp, 8));
    if (pct != 100) {
        for (i = 0; i < count; i++)
            if (out[i] > 0) out[i] = out[i] * 100.0f / (float)pct;
    }
    return result;
}

static float *__attribute__((fastcall)) crew_period_a(char *xp, int unused, float *out, void *key)
{
    return crew_ranges(xp, out, key, CREW_PERIOD_A, 2);
}
static float *__attribute__((fastcall)) crew_period_b(char *xp, int unused, float *out, void *key)
{
    return crew_ranges(xp, out, key, CREW_PERIOD_B, 2);
}
static float *__attribute__((fastcall)) crew_deviation(char *xp, int unused, float *out, void *key)
{
    return crew_ranges(xp, out, key, CREW_DEVIATION, 6);
}

/* 10154810 maintains the normal smoothed speed cap. Apply the adjustment
 * only to the local result in the two movement paths, never to its state. */
typedef float (__attribute__((fastcall)) *crew_limit_fn)(char *);
static float __attribute__((fastcall)) crew_limit(char *motion)
{
    float normal = ((crew_limit_fn)logic_addr(CREW_SPEED_LIMIT))(motion);
    char *state = *(char **)(motion + 4);
    if (!readable(state, 0x40)) return normal;
    if (brem_stationary(*(void **)(state + 0x3C))) return 0.0f;
    return crew_scale(normal, crew_for_entity(*(char **)(state + 0x3C)));
}

#ifndef WTO_CREW_TEST
static void install_crew_hooks(void)
{
    static int installed;
    static const unsigned char expected[] = {0xD9,0x41,0x48,0xD8,0x49,0x44,0xC3};
    unsigned char *radius;
    int view, speed1, speed2, a, b, d1, d2;
    if (installed || !g_engine_ok) return;
    installed = 1;
    radius = logic_addr(CREW_VIS_RADIUS);
    view = readable(radius, sizeof expected) && !memcmp(radius, expected, sizeof expected) &&
           dyn_detour_n(radius, (void *)crew_radius, expected, 6) != 0;
    speed1 = fix_call(0x101549E7u, CREW_SPEED_LIMIT, (void *)crew_limit);
    speed2 = fix_call(0x10154EF0u, CREW_SPEED_LIMIT, (void *)crew_limit);
    a = fix_call(0x102078D1u, CREW_PERIOD_A, (void *)crew_period_a);
    b = fix_call(0x102079D1u, CREW_PERIOD_B, (void *)crew_period_b);
    d1 = fix_call(0x1009A649u, CREW_DEVIATION, (void *)crew_deviation);
    d2 = fix_call(0x100A281Eu, CREW_DEVIATION, (void *)crew_deviation);
    wto_logf("crew: vision %d speed %d/%d periods %d/%d deviation %d/%d",
             view, speed1, speed2, a, b, d1, d2);
}
#endif
