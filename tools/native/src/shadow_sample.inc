/* World2 +43D00. Only benchmark launches instrument the inner loop.
 * The two draw helpers are cdecl (caller pops 24 bytes). The material
 * helper takes this in ECX and pops one argument. All results are ignored. */
typedef void (*ShadowBatch)(void *,void *,void *,void *,void *,int);
typedef void (__attribute__((fastcall)) *ShadowMaterial)(void *,int,void *);
static void *shadow_calls[5];
static unsigned shadow_sequence;
static volatile LONG shadow_sampling;
static int shadow_benchmark(const char *cmd)
{
    /* Ignore quoted paths and accept extra arguments from the launcher. */
    int quoted = 0;
    for (; *cmd; ++cmd) {
        if (*cmd == '"') quoted = !quoted;
        if (!quoted && (*cmd == ' ' || *cmd == '\t') &&
            !strncmp(cmd+1,"--wtobench",10) &&
            (!cmd[11] || cmd[11] == ' ' || cmd[11] == '\t')) return 1;
    }
    return 0;
}
/* Time the release path without replaying sampled work. */
static int benchmark_details(void)
{
    char flag[2];
    return shadow_benchmark(GetCommandLineA()) &&
           !(GetEnvironmentVariableA("WTO_BENCH_LIGHT",flag,sizeof flag)==1 && flag[0]=='1');
}
static struct {
    int calls[5], same, invalid;
    LONGLONG ticks[5];
} shadow_sample;

static int shadow_start(LARGE_INTEGER *start)
{
    if (!shadow_sampling || shadow_sampling != (LONG)GetCurrentThreadId()) return 0;
    if (QueryPerformanceCounter(start)) return 1;
    shadow_sample.invalid = 1;
    return 0;
}

static void shadow_stop(int part, LARGE_INTEGER *start)
{
    LARGE_INTEGER end;
    if (!QueryPerformanceCounter(&end) || end.QuadPart < start->QuadPart) {
        shadow_sample.invalid = 1;
        return;
    }
    shadow_sample.calls[part]++;
    shadow_sample.ticks[part] += end.QuadPart - start->QuadPart;
}

static void shadow_skin(void *a,void *b,void *c,void *d,void *e,int f)
{
    LARGE_INTEGER start;
    int sample = shadow_start(&start);
    ((ShadowBatch)shadow_calls[0])(a,b,c,d,e,f);
    if (sample) shadow_stop(0, &start);
}

static void __attribute__((fastcall)) shadow_material(void *state,int unused,void *material)
{
    LARGE_INTEGER start;
    int sample = shadow_start(&start);
    if (sample && *(void **)state == material) shadow_sample.same++;
    ((ShadowMaterial)shadow_calls[1])(state,0,material);
    if (sample) shadow_stop(1, &start);
}

static void shadow_static(void *a,void *b,void *c,void *d,void *e,int f)
{
    LARGE_INTEGER start;
    int sample = shadow_start(&start);
    ((ShadowBatch)shadow_calls[2])(a,b,c,d,e,f);
    if (sample) shadow_stop(2, &start);
}

#include "shadow_stream.inc"
typedef void (__attribute__((fastcall)) *ShadowTail4)(void *,int,int,int,int,int);
typedef void (__attribute__((fastcall)) *ShadowTail3)(void *,int,int,int,int);
static void __attribute__((fastcall)) shadow_tail4(void *self,int unused,int a,int b,int c,int d)
{
    LARGE_INTEGER start;
    int sample = shadow_start(&start);
    if (sample) stream_owner=shadow_sampling;
    ((ShadowTail4)shadow_calls[3])(self,0,a,b,c,d);
    if (sample) stream_owner=0;
    if (sample) shadow_stop(3, &start);
}

static void __attribute__((fastcall)) shadow_tail3(void *self,int unused,int a,int b,int c)
{
    LARGE_INTEGER start;
    int sample = shadow_start(&start);
    ((ShadowTail3)shadow_calls[4])(self,0,a,b,c);
    if (sample) shadow_stop(4, &start);
}

static void shadow_report(LONGLONG elapsed)
{
    double ms = 1000.0 / perf_frequency;
    if (shadow_sample.invalid) return;
    stream_report("shadow",ms,shadow_sample.ticks[3]);
    wto_logf("shadow_sample: total_ms=%.3f skin_n=%d skin_ms=%.3f material_n=%d material_ms=%.3f same=%d static_n=%d static_ms=%.3f tail552e0_ms=%.3f tail538b0_ms=%.3f",
             elapsed * ms, shadow_sample.calls[0], shadow_sample.ticks[0] * ms,
             shadow_sample.calls[1], shadow_sample.ticks[1] * ms, shadow_sample.same,
             shadow_sample.calls[2], shadow_sample.ticks[2] * ms,
             shadow_sample.ticks[3] * ms, shadow_sample.ticks[4] * ms);
}

/* All five calls occupy one page of the MD5-checked World2. */
static int shadow_sample_attach(char *base)
{
    static const unsigned site[] = {0x43EAF,0x43EC1,0x43EDC,0x43FB7,0x43FC6};
    static const unsigned target[] = {0x3AE30,0x42190,0x3AA90,0x552E0,0x538B0};
    static void *hook[] = {shadow_skin,shadow_material,shadow_static,shadow_tail4,shadow_tail3};
    char *first = base + site[0];
    unsigned size = site[4] + 5 - site[0], delta;
    DWORD old;
    int i;
    if (shadow_calls[0] || !readable(first, size)) return 0;
    for (i=0; i<5; ++i) {
        memcpy(&delta, base + site[i] + 1, 4);
        if ((unsigned char)base[site[i]] != 0xE8 || site[i]+5+delta != target[i]) return 0;
    }
    if (!VirtualProtect(first, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    for (i=0; i<5; ++i) {
        shadow_calls[i] = base + target[i];
        delta = (unsigned)hook[i] - (unsigned)(base + site[i] + 5);
        memcpy(base + site[i] + 1, &delta, 4);
    }
    VirtualProtect(first, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), first, size);
    return 1;
}
