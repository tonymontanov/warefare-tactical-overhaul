/* ActiveMgrFacet::update, logic.dll +D5F20. Keep dispatch order and dt.
 * The engine updates its own counters, lists and references as usual. */
typedef void (__attribute__((fastcall)) *ActiveFlush)(void *);
static perf_phase_fn active_timer;
static ActiveFlush active_flush;
static unsigned active_sequence;
static volatile LONG active_sampling;
static int active_pending;
typedef struct {
    unsigned method, table, count;
    LONGLONG ticks;
} ActiveGroup;
static struct {
    ActiveGroup groups[64];
    ActiveGroup parts[5];
    ActiveGroup states[32];
    unsigned state_count;
    int used, invalid;
    unsigned calls, initial, heal_checks;
    void *mgr;
    LARGE_INTEGER after_timer, before_flush;
} active_probe;

static void active_begin(void)
{
    active_sampling = 0;
    if (active_sequence++ % 13) return;
    memset(&active_probe,0,sizeof active_probe);
    active_sampling = perf_phase_owner;
}

static void __attribute__((fastcall)) active_timers(void *mgr,int unused,int *dt)
{
    active_timer(mgr,0,dt);
    if (active_sampling && active_sampling == (LONG)GetCurrentThreadId()) {
        if (active_probe.mgr || !QueryPerformanceCounter(&active_probe.after_timer))
            active_probe.invalid = 1;
        active_probe.mgr = mgr;
        active_probe.initial = *(unsigned *)((char *)mgr+0x3C);
    }
}

/* Original ECX = object, EDX = vtable, stack = &dt (ret 4). Save the
 * group before the call, since the object can be destroyed by its update. */
static void __attribute__((fastcall)) active_dispatch(void *obj,void **table,int *dt)
{
    perf_phase_fn fn = (perf_phase_fn)table[9];
    LARGE_INTEGER start, end;
    ActiveGroup *g = NULL;
    if (active_sampling && active_sampling == (LONG)GetCurrentThreadId()) {
        unsigned id = (unsigned)table - (unsigned)logic_addr(0x10000000);
        int i;
        for (i=0; i<active_probe.used; ++i)
            if (active_probe.groups[i].table == id) break;
        if (i == 64 || !QueryPerformanceCounter(&start)) active_probe.invalid = 1;
        else {
            if (i == active_probe.used) ++active_probe.used;
            g = &active_probe.groups[i];
            g->table = id;
            g->method = (unsigned)fn - (unsigned)logic_addr(0x10000000);
        }
    }
    fn(obj,0,dt);
    if (g) {
        if (!QueryPerformanceCounter(&end) || end.QuadPart < start.QuadPart)
            active_probe.invalid = 1;
        else g->ticks += end.QuadPart - start.QuadPart;
        ++g->count;
        ++active_probe.calls;
    }
}

static void __attribute__((fastcall)) active_deferred(void *mgr)
{
    if (active_sampling && active_sampling == (LONG)GetCurrentThreadId()) {
        if (!QueryPerformanceCounter(&active_probe.before_flush) || mgr != active_probe.mgr ||
            *(unsigned *)((char *)mgr+0x3C) - active_probe.initial != active_probe.calls)
            active_probe.invalid = 1;
        active_probe.mgr = NULL;
    }
    active_flush(mgr);
}

/* Four components take dt by value. The fourth slot dispatches via
 * the current vtable and receives &dt, unchanged as a 32-bit word. */
static perf_step_fn active_components[5];
static void active_part(int index,perf_step_fn fn,void *component,int dt)
{
    LARGE_INTEGER start, end;
    int measure = active_sampling && active_sampling == (LONG)GetCurrentThreadId();
    if (measure && !QueryPerformanceCounter(&start)) {
        active_probe.invalid = 1;
        measure = 0;
    }
    fn(component,0,dt);
    if (measure) {
        if (!QueryPerformanceCounter(&end) || end.QuadPart < start.QuadPart)
            active_probe.invalid = 1;
        else active_probe.parts[index].ticks += end.QuadPart - start.QuadPart;
        ++active_probe.parts[index].count;
    }
}

#define ACTIVE_PART(n) static void __attribute__((fastcall)) active_part##n(void *p,int unused,int dt) \
    { active_part(n,active_components[n],p,dt); }
ACTIVE_PART(0)
ACTIVE_PART(1)
ACTIVE_PART(2)
ACTIVE_PART(4)
#undef ACTIVE_PART
static void __attribute__((fastcall)) active_part3(void *p,void **table,int dt)
{
    active_part(3,(perf_step_fn)table[9],p,dt);
}

/* Only inspect the stock machine and only before dispatch. A pending
 * transition can replace the state, so record it in a separate bucket. */
static unsigned entry_state(unsigned *machine,unsigned table)
{
    unsigned *node, *state;
    if (table != 0x324D08) return 0;
    if (machine[4]!=machine[5] || machine[2]) return 1;
    if (machine[7]==machine[8]) return 0;
    node = (unsigned *)((unsigned *)machine[8])[-1];
    if (!node || !(state = (unsigned *)node[2])) return 0;
    return *state - (unsigned)logic_addr(0x10000000);
}

static void measure_ai(void *obj,void **table,int *dt,int slot)
{
    perf_phase_fn fn = (perf_phase_fn)table[slot];
    LARGE_INTEGER start, end;
    ActiveGroup *g = NULL;
    if (active_sampling && active_sampling == (LONG)GetCurrentThreadId()) {
        unsigned vt = (unsigned)table - (unsigned)logic_addr(0x10000000);
        unsigned state = slot==9 ? entry_state(obj,vt) : 2, i;
        for (i=0;i<active_probe.state_count;++i) {
            g = &active_probe.states[i];
            if (g->table==vt && g->method==state) break;
        }
        if (i==32) g = NULL;
        else if (i==active_probe.state_count) {
            g = &active_probe.states[active_probe.state_count++];
            g->table = vt;
            g->method = state;
        }
        if (g && !QueryPerformanceCounter(&start)) g = NULL;
    }
    fn(obj,0,dt);
    if (g && QueryPerformanceCounter(&end) && end.QuadPart>=start.QuadPart) {
        ++g->count;
        g->ticks += end.QuadPart-start.QuadPart;
    }
}

static void __attribute__((fastcall)) active_machine(void *obj,void **table,int *dt)
{
    measure_ai(obj,table,dt,9);
}

static void __attribute__((fastcall)) active_aux(void *obj,void **table,int *dt)
{
    measure_ai(obj,table,dt,5);
}

static int machine_attach(unsigned char *site,int aux)
{
    static const char primary[] = "\x8b\x11\x8b\x52\x24\x8d\x44\x24\x1c\x50\xff\xd2";
    static const char secondary[] = "\x8b\x10\x8b\x52\x14\x8d\x4c\x24\x1c\x51\x8b\xc8\xff\xd2";
    DWORD old;
    unsigned size = aux ? sizeof secondary-1 : sizeof primary-1;
    unsigned delta = (unsigned)(aux ? active_aux : active_machine) - (unsigned)(site+size);
    if (!readable(site,size) || memcmp(site,aux ? secondary : primary,size) ||
        !VirtualProtect(site,size,PAGE_EXECUTE_READWRITE,&old)) return 0;
    /* Drop only the slot load. ECX = object, EDX = vtable, stack = &dt. */
    memmove(site+2,site+5,size-7);
    site[size-5] = 0xe8;
    memcpy(site+size-4,&delta,4);
    VirtualProtect(site,size,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,size);
    return 1;
}

static int active_parts_attach(unsigned char *base)
{
    static const unsigned offsets[] = {0x35,0x4A,0x5F,0xA0,0xB6};
    static const unsigned targets[] = {0x151030,0x14EB90,0x13BD50,0,0xB7000};
    static void *hooks[] = {active_part0,active_part1,active_part2,active_part3,active_part4};
    unsigned delta;
    DWORD old;
    int i;
    if (active_components[0] || !readable(base,0xC0) ||
        memcmp(base+0xA0,"\x8b\x42\x24\x57\xff\xd0",6)) return 0;
    for (i=0;i<5;++i) {
        unsigned char *site = base+offsets[i];
        if (i==3) continue;
        memcpy(&delta,site+1,4);
        if (*site!=0xE8 || 0x124200+offsets[i]+5+delta!=targets[i]) return 0;
    }
    if (!VirtualProtect(base,0xC0,PAGE_EXECUTE_READWRITE,&old)) return 0;
    for (i=0;i<5;++i) {
        unsigned char *site = base+offsets[i];
        if (i==3) { *site++ = 0x57; *site = 0xE8; }
        else active_components[i] = (perf_step_fn)logic_addr(0x10000000+targets[i]);
        delta = (unsigned)hooks[i] - (unsigned)(site+5);
        memcpy(site+1,&delta,4);
    }
    VirtualProtect(base,0xC0,old,&old);
    FlushInstructionCache(GetCurrentProcess(),base,0xC0);
    return 1;
}

static void active_end(LONGLONG finish)
{
    LONGLONG start = perf_phase.ai_end.QuadPart;
    LONGLONG a = active_probe.after_timer.QuadPart, b = active_probe.before_flush.QuadPart;
    double ms = 1000.0 / perf_frequency;
    int i, j;
    active_sampling = 0;
    if (active_probe.invalid || active_probe.mgr || a < start || b < a || finish < b) return;
    wto_logf("active_sample: calls=%u groups=%d timer_ms=%.3f loop_ms=%.3f flush_ms=%.3f",
             active_probe.calls,active_probe.used,(a-start)*ms,(b-a)*ms,(finish-b)*ms);
    if (active_components[0]) {
        ActiveGroup *p = active_probe.parts;
        wto_logf("active_parts: p18_n=%u p18_ms=%.3f p1c_n=%u p1c_ms=%.3f p20_n=%u p20_ms=%.3f p24_n=%u p24_ms=%.3f p28_n=%u p28_ms=%.3f heal_checks=%u",
                 p[0].count,p[0].ticks*ms,p[1].count,p[1].ticks*ms,p[2].count,p[2].ticks*ms,
                 p[3].count,p[3].ticks*ms,p[4].count,p[4].ticks*ms,active_probe.heal_checks);
    }
    for (i=0; i<active_probe.state_count; ++i) {
        ActiveGroup *g = &active_probe.states[i];
        wto_logf("active_state: machine=%08X state=%08X calls=%u ms=%.3f",
                 g->table,g->method,g->count,g->ticks*ms);
    }
    for (i=0; i<active_probe.used && i<5; ++i) {
        ActiveGroup *g = &active_probe.groups[i];
        for (j=i+1; j<active_probe.used; ++j) {
            ActiveGroup *other = &active_probe.groups[j];
            if (other->ticks > g->ticks) {
                ActiveGroup tmp = *g;
                *g = *other;
                *other = tmp;
            }
        }
        wto_logf("active_group: vt=%08X fn=%08X calls=%u ms=%.3f",
                 g->table,g->method,g->count,g->ticks*ms);
    }
}

/* All three sites are on one page, with no relocated operands. */
static int active_attach(unsigned char *site)
{
    static const unsigned char code[] =
        "\xe8\xfd\xf3\xff\xff\x80\x7e\x34\x00\x8b\x6e\x1c\x74\x03\x8d\x6e"
        "\x10\x8b\x7e\x10\x3b\xfd\x0f\x95\xc0\x84\xc0\x74\x1f\xeb\x03\x8d"
        "\x49\x00\x8b\x4f\x08\x8b\x11\x8b\x42\x24\x53\xff\xd0\x83\x46\x3c"
        "\x01\x8b\x3f\x3b\xfd\x0f\x95\xc0\x84\xc0\x75\xe6\x8b\x4e\x18\x89"
        "\x4e\x1c\x8b\xce\xe8\xd9\xfe\xff\xff";
    unsigned delta;
    DWORD old;
    if (active_timer || !readable(site,sizeof code-1) || memcmp(site,code,sizeof code-1) ||
        !VirtualProtect(site,sizeof code-1,PAGE_EXECUTE_READWRITE,&old)) return 0;
    active_timer = (perf_phase_fn)logic_addr(0x100D5370);
    active_flush = (ActiveFlush)logic_addr(0x100D5E90);
    delta = (unsigned)active_timers - (unsigned)(site+5);
    memcpy(site+1,&delta,4);
    site[39] = 0x53; /* push ebx */
    site[40] = 0xE8;
    delta = (unsigned)active_dispatch - (unsigned)(site+45);
    memcpy(site+41,&delta,4);
    delta = (unsigned)active_deferred - (unsigned)(site+73);
    memcpy(site+69,&delta,4);
    VirtualProtect(site,sizeof code-1,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof code-1);
    return 1;
}
