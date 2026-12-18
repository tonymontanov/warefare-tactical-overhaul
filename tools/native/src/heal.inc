/* ---- medkit: faster healing of the wounded (W6, decision of the user, 2026-11-29) ------------------------------
 *
 * Included by wto.c after fixes.inc (uses fix_call from there).
 *
 * Healing of a wounded fighter is logic.dll FUN_101D9BC0, thiscall(heal, float dt) "ret 4" (R6 4.34). The heal
 * object lives at +0xA0 of a part of the human that HumanActiveFacet keeps at +0x28; its update FUN_100B7000 is the
 * only caller (call at 0x100B702B, dt in seconds). The heal object counts the time the fighter stands (heal+0x0C)
 * and, once it is longer than stayBeforeHealTime of scripts\invs.xml (10 s), adds humanHealSpeed (1 hp/s) * dt to
 * the health (the fraction is kept in heal+0x10); moving or fighting resets the count.
 *
 * A fighter whose prototype name has the tag x<N> (N percent; x200 = twice as fast) gets dt * N / 100 in this
 * function: the wait before the healing and the healing itself both run N/100 times faster. Nothing else uses dt
 * there (an animation timer only). The name: heal+0 is the entity of the fighter; its virtual method +0x4C gives
 * the table of its facets (+0x3C HumanActiveFacet), +0x20 the prototype id "scripts/species/humans.txt#<name>" (as
 * in game.getPrototypeName, game.dll FUN_10033F20). The name is asked only if the entity really owns this heal object.
 * The tag comes from the squad name: dyn.inc gives every member the tags of its squad, and ignores 'x' itself.
 */
#define LOGIC_FN_HEAL         0x101D9BC0u   /* thiscall(heal, float dt) "ret 4" */
#define LOGIC_CALL_HEAL       0x100B702Bu   /* E8 rel32 in FUN_100B7000 */
#define HEAL_IN_PART          0xA0          /* the heal object in the part of the human */
#define ENTITY_VT_FACETS      0x4C          /* entity: table of facets */
#define ENTITY_VT_PROTOTYPE   0x20          /* entity: const std::string *, "table#sysname" */
#define FACETS_HUMAN_ACTIVE   0x3C          /* table of facets: HumanActiveFacet */
#define ACTIVE_HEAL_PART      0x28          /* HumanActiveFacet: the part with the heal object */

/* the float argument is passed as its bits: the same 4 bytes on the stack, no floating point conventions involved */
typedef void (__attribute__((fastcall)) *heal_fn)(void *heal, int unused, unsigned dt_bits);
typedef char *(__attribute__((fastcall)) *entity_get_fn)(void *entity);

static heal_fn g_heal = 0;
static int g_heal_hooks = 0, g_heal_logged = 0, g_heal_mismatch = 0;

/* Строка STLport, как в read_string. В обычном имени нет метки аптечки.
 * Проверяем только байты до finish, даже если в конце нет нулевого байта.
 * Имена не кешируем: при загрузке сохранения адреса могут использоваться заново. */
#ifdef WTO_CPP
#include "heal_percent.h"
#endif
static int heal_name_percent(const char *s)
{
    const char *start, *finish, *x;
    unsigned len;
    int pct;
    char digits[DYN_NAME_MAX + 64];
    if (!readable(s, 0x18)) return 100;
    finish = *(const char **)(s + 0x10);
    start = (*(const char **)(s + 0x14) == s + 16) ? s : *(const char **)s;
    len = (unsigned)finish - (unsigned)start;
    if (len < 4 || len >= sizeof digits || !readable(start, len)) return 100;
#ifdef WTO_CPP
    pct = heal_tag_cpp(start,len);
    if (!pct) return 100;
    if (pct > 0) goto valid_tag;
#endif
    x = start + 2;
    while (x < finish && (x = memchr(x, 'x', finish - x)) != NULL) {
        if (x[-1] == '_' && x[-2] == '_') {
            /* Как strstr и atoi: только первая метка до встроенного нуля. */
            if (x + 1 == finish || x[1] < '0' || x[1] > '9' || memchr(start, 0, x-start))
                return 100;
            memcpy(digits, x + 1, finish - (x + 1));
            digits[finish - (x + 1)] = 0;
            pct = atoi(digits);
            if (pct <= 0 || pct > 1000) return 100;
            goto valid_tag;
        }
        ++x;
    }
    return 100;
valid_tag:
    if (g_heal_logged < 5) {
        ++g_heal_logged;
        wto_logf("heal: %.*s heals at %d%%", (int)len, start, pct);
    }
    return pct;
}

/* Percent of the healing speed of the fighter behind heal. */
static int heal_percent(char *heal)
{
    char *entity, *facets, *active, *part;
    void **vt;
    entity = readable(heal, 4) ? *(char **)heal : 0;
    vt = readable(entity, 4) ? *(void ***)entity : 0;
    if (!readable(vt, ENTITY_VT_FACETS + 4)) return 100;
    /* the entity must own this heal object: entity -> facets -> HumanActiveFacet -> part + 0xA0 */
    facets = ((entity_get_fn)vt[ENTITY_VT_FACETS / 4])(entity);
    active = readable(facets, FACETS_HUMAN_ACTIVE + 4) ? *(char **)(facets + FACETS_HUMAN_ACTIVE) : 0;
    part = readable(active, ACTIVE_HEAL_PART + 4) ? *(char **)(active + ACTIVE_HEAL_PART) : 0;
    if (!part || part + HEAL_IN_PART != heal) {
        if (g_heal_mismatch++ < 3) wto_logf("heal: %p is not the heal object of its entity, left as it is", heal);
        return 100;
    }
    return heal_name_percent(((entity_get_fn)vt[ENTITY_VT_PROTOTYPE / 4])(entity));
}

static float heal_elapsed(char *heal, float dt)
{
    int pct = heal_percent(heal);
#ifdef WTO_HEAL_SAMPLE
    WTO_HEAL_SAMPLE();
#endif
    return pct == 100 ? dt : dt * (float)pct / 100.0f;
}

static void __attribute__((fastcall)) heal_hook(char *heal, int unused, unsigned dt_bits)
{
    float dt;
    memcpy(&dt, &dt_bits, 4);
    dt = heal_elapsed(heal,dt);
    memcpy(&dt_bits, &dt, 4);
    g_heal(heal, 0, dt_bits);
}

/* Full health returns before the first use of dt. For wounded humans
 * adjust the same stack argument as before, then perform the original
 * float addition. The rest of the engine sees the scaled value too. */
static void __attribute__((fastcall)) heal_wounded(float *dt, int unused, char *heal)
{
    *dt = heal_elapsed(heal,*dt);
    *(float *)(heal+0x0C) += *dt;
}

static int heal_attach_wounded(unsigned char *branch)
{
    static const unsigned char expected[] =
        "\x3b\xc7\x0f\x94\xc0\x33\xdb\x3a\xc3\x88\x46\x15\x74\x1b"
        "\x38\x5e\x14\x0f\x84\x51\x01\x00\x00\xd9\xee\x5f\xd9\x56\x0c"
        "\x88\x5e\x14\xd9\x5e\x10\x5e\x5d\x5b\xc2\x04\x00"
        "\xd9\x46\x0c\xd8\x44\x24\x14\xd9\x5e\x0c\xe8\xd0\x8c\x05\x00";
    /* ESI = heal. After pushing ESI, dt moves from ESP+14h to ESP+18h.
     * The fastcall callee pops ESI's copy. ECX, EDX and EAX are dead. */
    unsigned char call[] = {0x56,0x8D,0x4C,0x24,0x18,0xE8,0,0,0,0};
    unsigned char *site;
    unsigned delta;
    DWORD old;
    if (!readable(branch,sizeof expected-1) || memcmp(branch,expected,sizeof expected-1)) return 0;
    site = branch + 0x29;
    delta = (unsigned)heal_wounded - (unsigned)(site+sizeof call);
    memcpy(call+6,&delta,4);
    if (!VirtualProtect(site,sizeof call,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(site,call,sizeof call);
    VirtualProtect(site,sizeof call,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof call);
    return 1;
}

static void install_heal_hooks(int baseline)
{
    if (g_heal_hooks || !g_engine_ok) return;
    g_heal_hooks = 1;
    if (!baseline && heal_attach_wounded(logic_addr(0x101D9BE8))) {
        wto_logf("heal: medkit hook installed (wounded only)");
        return;
    }
    g_heal = (heal_fn)logic_addr(LOGIC_FN_HEAL);
    wto_logf("heal: medkit hook %s (%s)",
             fix_call(LOGIC_CALL_HEAL, LOGIC_FN_HEAL, (void *)heal_hook) ? "installed" : "NOT installed (code does not match)",
             baseline ? "benchmark baseline" : "fallback");
}
