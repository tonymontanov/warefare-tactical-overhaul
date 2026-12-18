/* World2's regular scene path. The engine polls the previous event before
 * the main pass and again after EndScene. Leave these loops untouched.
 * The three outer markers take only this in ECX, no stack arguments. */
typedef void (__attribute__((fastcall)) *scene_part_fn)(void *);
static scene_part_fn scene_original[3];
typedef void (__attribute__((fastcall)) *scene_draw_fn)(void *, int, void *, void *);
static scene_draw_fn scene_draw_original;
static void *pass_original[3];
#include "shadow_parts.inc"

static void scene_mark(int index, LONGLONG *stamp)
{
    LARGE_INTEGER now;
    if (perf_scene_owner != (LONG)GetCurrentThreadId() || !perf_timeline.start) return;
    if (perf_timeline.marks != index || !QueryPerformanceCounter(&now)) {
        perf_timeline.marks = -1;
        return;
    }
    *stamp = now.QuadPart;
    ++perf_timeline.marks;
}

/* Keep the optional Main breakdown independent of the outer markers. */
static void main_mark(int index, LONGLONG *stamp)
{
    LARGE_INTEGER now;
    if (perf_scene_owner != (LONG)GetCurrentThreadId() || !perf_timeline.start) return;
    if (perf_timeline.marks != 1 || (index && perf_timeline.main_marks != index) ||
        !QueryPerformanceCounter(&now)) {
        perf_timeline.main_marks = -1;
        return;
    }
    *stamp = now.QuadPart;
    perf_timeline.main_marks = index + 1;
    if (!index) perf_timeline.pass_mask = pass_original[0] ? 0 : -1;
}

/* Each optional branch has one call site and no loop. Only the owner
 * writes the timeline. Duplicate or reversed calls invalidate this subset. */
static void pass_mark(int index, int end)
{
    LARGE_INTEGER now;
    int bit = 1 << index;
    SceneTimeline *t = &perf_timeline;
    if (perf_scene_owner != (LONG)GetCurrentThreadId() || !t->start || t->pass_mask < 0) return;
    if (t->marks != 1 || t->main_marks != 1 || (!end && t->pass_mask >= bit) ||
        !QueryPerformanceCounter(&now)) {
        t->pass_mask = -1;
        return;
    }
    if (end) t->pass_end[index] = now.QuadPart;
    else {
        t->pass_mask |= bit;
        t->pass_start[index] = now.QuadPart;
    }
}

/* ECX = self, ret 4 for 43840 and ret 8 for both other passes.
 * The callers do not use return values at these three sites. */
static void __attribute__((fastcall)) pass43840(void *self, int unused, int *list)
{
    pass_mark(0, 0);
    ((perf_phase_fn)pass_original[0])(self, 0, list);
    pass_mark(0, 1);
}

static void __attribute__((fastcall)) pass48400(void *self, int unused, void *first, void *list)
{
    SceneTimeline *t = &perf_timeline;
    int measure;
    pass_mark(1, 0);
    if (clip_emit && GetCurrentThreadId()==clip_owner) clip_first=1;
    measure = perf_scene_owner == (LONG)GetCurrentThreadId() && t->start && t->pass_mask >= 0;
    if (measure) {
        t->shadow_valid = 0;
        t->shadow_owner = shadow_original ? self : 0;
        if (shadow_original) t->shadow_input = shadow_count(self, list, 0x278);
        if (prep_fn[1] && !(shadow_sequence%17)) {
            memset(&prep,0,sizeof prep);
            prep.start=prep_clock();
            prep_owner=perf_scene_owner;
        }
    }
    ((scene_draw_fn)pass_original[1])(self, 0, first, list);
    if (measure) { prep_owner=0; t->shadow_owner = 0; }
    pass_mark(1, 1);
}

static void __attribute__((fastcall)) pass44fc0(void *self, int unused, void *first, void *list)
{
    pass_mark(2, 0);
    ((scene_draw_fn)pass_original[2])(self, 0, first, list);
    pass_mark(2, 1);
}

static void __attribute__((fastcall)) scene_main(void *self)
{
    scene_mark(0, &perf_timeline.main_pass);
    scene_original[0](self);
    main_mark(0, &perf_timeline.prepared);
}

/* 4AD30 consumes the lists prepared by 4B350. The first argument can be
 * null; always forward both raw arguments, including on the early return. */
static void __attribute__((fastcall)) scene_draw(void *self, int unused, void *first, void *second)
{
    static unsigned sequence;
    SceneTimeline *t=&perf_timeline;
    int sample=0;
    main_mark(1, &t->draw_begin);
    /* Only the detailed benchmark installs the +552E0 stream probes.
     * MainDraw calls it at +4ADF0, +4AE31, +4AE9A and +4AEAC. */
    if (stream_copy_fn && perf_scene_owner==(LONG)GetCurrentThreadId()) {
        if (stream_active()) stream.invalid=1;
        else if (!shadow_sampling && t->start && t->main_marks==2 && !(sequence++ % 17)) {
            memset(&stream,0,sizeof stream);
            stream_owner=perf_scene_owner;
            if (main_objects_fn) {
                memset(main_elapsed,0,sizeof main_elapsed);
                main_owner=perf_scene_owner;
            }
            sample=1;
        }
    }
    scene_draw_original(self, 0, first, second);
    if (sample) main_owner=stream_owner=0;
    main_mark(2, &t->draw_end);
    if (sample && perf_frequency && t->main_marks==3 && t->draw_end>t->draw_begin) {
        double ms=1000.0/perf_frequency;
        LONGLONG total=t->draw_end-t->draw_begin;
        LONGLONG other=total-main_elapsed[0]-main_elapsed[1]-main_elapsed[2];
        stream_report("main",ms,total);
        if (main_objects_fn && !stream.invalid && other>=0)
            wto_logf("main_parts: total_ms=%.4f objects_ms=%.4f batches_ms=%.4f aux_ms=%.4f other_ms=%.4f",
                     total*ms, main_elapsed[0]*ms, main_elapsed[1]*ms, main_elapsed[2]*ms, other*ms);
    }
}

static void __attribute__((fastcall)) scene_layers(void *self)
{
    scene_mark(1, &perf_timeline.layers);
    scene_original[1](self);
}

static void __attribute__((fastcall)) scene_finish(void *self)
{
    scene_original[2](self);
    scene_mark(2, &perf_timeline.finish);
}

typedef struct {
    unsigned site, target, ret;
    scene_part_fn hook;
    unsigned char before[6], entry[8];
} ScenePoint;
static const ScenePoint scene_points[] = {
    {0x4CE32,0x4B350,0x4BE4F,scene_main,
     {0xF8,1,0x74,0xE4,0x8B,0xCE}, {0x55,0x8B,0xEC,0x83,0xE4,0xF8,0x81,0xEC}},
    {0x4D175,0x5F520,0x5F7D3,scene_layers,
     {0x8B,0x8E,0xCC,1,0,0}, {0x81,0xEC,0x88,0,0,0,0x56,0x8B}},
    /* Only the last call using [esi+1CC], not the earlier [esi+1D0] calls. */
    {0x4D20B,0x5FBB0,0x5FE3B,scene_finish,
     {0x8B,0x8E,0xCC,1,0,0}, {0x83,0xEC,8,0x53,0x56,0x57,0x8B,0xF1}}
};

static int scene_points_match(char *base)
{
    int i;
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        unsigned char *site = (unsigned char *)base + p->site;
        unsigned offset;
        if (scene_original[i] || !readable(site - 6, 11) ||
            memcmp(site - 6, p->before, 6) || *site != 0xE8 ||
            !readable(base + p->target, 8) || memcmp(base + p->target, p->entry, 8) ||
            !readable(base + p->ret, 1) || (unsigned char)base[p->ret] != 0xC3) return 0;
        memcpy(&offset, site + 1, 4);
        if (p->site + 5 + offset != p->target) return 0;
    }
    return 1;
}

/* The inner call uses ECX and two stack arguments (ret 8). Verify its
 * caller, target and cleanup separately. Older markers still work alone. */
#define SCENE_DRAW_SITE 0x4D0D2u
#define SCENE_DRAW_TARGET 0x4AD30u
static int scene_draw_matches(char *base)
{
    static const unsigned char call[] = {
        0x8B,0x4C,0x24,0x2C,0x8B,0x54,0x24,0x10,0x51,0x52,0x8B,0xCE,
        0xE8,0x59,0xDC,0xFF,0xFF,0x83,0xBE,0xE0,2,0,0,0
    };
    static const unsigned char entry[] = {0x81,0xEC,0x84,0,0,0,0x56,0x57,0x8B,0xBC,0x24,0x90};
    static const unsigned char ret[] = {0x5F,0x5E,0x81,0xC4,0x84,0,0,0,0xC2,8,0};
    return !scene_draw_original && readable(base + SCENE_DRAW_SITE - 12, sizeof call) &&
           !memcmp(base + SCENE_DRAW_SITE - 12, call, sizeof call) &&
           readable(base + SCENE_DRAW_TARGET, sizeof entry) &&
           !memcmp(base + SCENE_DRAW_TARGET, entry, sizeof entry) &&
           readable(base + 0x4AF57, sizeof ret) && !memcmp(base + 0x4AF57, ret, sizeof ret);
}

typedef struct {
    unsigned site, target, tail;
    void *hook;
    unsigned char call[22], entry[10], ret[9];
} PassPoint;
static const PassPoint pass_points[] = {
    {0x4CEEA,0x43840,0x43A30,(void *)pass43840,
     {0xD2,0x8D,0x86,0x78,2,0,0,0x50,0x8B,0xCE,0xE8,0x51,0x69,0xFF,0xFF,0x8B,0xCE,0xE8,0x2A,0x55,0xFF,0xFF},
     {0x83,0xEC,0x54,0x55,0x56,0x57,0x8B,0xF9,0x8B,0x87}, {0x5F,0x5E,0x5D,0x83,0xC4,0x54,0xC2,4,0}},
    {0x4CF78,0x48400,0x48816,(void *)pass48400,
     {0x8D,0x96,0x78,2,0,0,0x52,0x57,0x8B,0xCE,0xE8,0x83,0xB4,0xFF,0xFF,0x83,0xBE,0xDC,2,0,0,0},
     {0x83,0xEC,0x30,0x53,0x55,0x8B,0xE9,0x8B,0x85,0xD8}, {0x5E,0x5D,0x5B,0x83,0xC4,0x30,0xC2,8,0}},
    {0x4D039,0x44FC0,0x4537B,(void *)pass44fc0,
     {0x8D,0x86,0xC0,2,0,0,0x50,0x57,0x8B,0xCE,0xE8,0x82,0x7F,0xFF,0xFF,0x8B,0xCE,0xE8,0xDB,0x53,0xFF,0xFF},
     {0x81,0xEC,8,1,0,0,0x53,0x8B,0x9C,0x24}, {0x81,0xC4,8,1,0,0,0xC2,8,0}}
};

static int pass_points_match(char *base)
{
    int i;
    for (i = 0; i < 3; ++i) {
        const PassPoint *p = &pass_points[i];
        if (pass_original[i] || !readable(base + p->site - 10, sizeof p->call) ||
            memcmp(base + p->site - 10, p->call, sizeof p->call) ||
            !readable(base + p->target, sizeof p->entry) ||
            memcmp(base + p->target, p->entry, sizeof p->entry) ||
            !readable(base + p->tail, sizeof p->ret) ||
            memcmp(base + p->tail, p->ret, sizeof p->ret)) return 0;
    }
    return 1;
}

/* Install during module setup, after verifying the file and scene slot.
 * One contiguous protection change covers the outer calls. Verify
 * everything before the first write and publish all original calls first. */
static int scene_attach_parts(char *base)
{
    char *start = base + scene_points[0].site;
    unsigned size = scene_points[2].site + 5 - scene_points[0].site;
    MEMORY_BASIC_INFORMATION region;
    DWORD old;
    int i, draw = scene_draw_matches(base);
    int passes = draw && pass_points_match(base);
    if (perf_scene_original != (perf_phase_fn)(base + PERF_SCENE_METHOD) ||
        !scene_points_match(base) ||
        !VirtualQuery(start, &region, sizeof region) ||
        start + size > (char *)region.BaseAddress + region.RegionSize ||
        !VirtualProtect(start, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    for (i = 0; i < 3; ++i)
        scene_original[i] = (scene_part_fn)(base + scene_points[i].target);
    if (passes) {
        for (i = 0; i < 3; ++i) pass_original[i] = base + pass_points[i].target;
        for (i = 0; i < 3; ++i) {
            char *site = base + pass_points[i].site;
            unsigned offset = (unsigned)pass_points[i].hook - (unsigned)(site + 5);
            memcpy(site + 1, &offset, 4);
        }
    }
    if (draw) {
        char *site = base + SCENE_DRAW_SITE;
        unsigned offset = (unsigned)scene_draw - (unsigned)(site + 5);
        scene_draw_original = (scene_draw_fn)(base + SCENE_DRAW_TARGET);
        memcpy(site + 1, &offset, 4);
    }
    for (i = 0; i < 3; ++i) {
        char *site = base + scene_points[i].site;
        unsigned offset = (unsigned)scene_points[i].hook - (unsigned)(site + 5);
        memcpy(site + 1, &offset, 4);
    }
    VirtualProtect(start, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), start, size);
    wto_logf("perf: World2 Main %s", draw ? "installed" : "unavailable");
    if (draw) {
        char flag[2];
        if (GetEnvironmentVariableA("WTO_KEEP_OBJECT_LOAD",flag,sizeof flag)==1 && flag[0]=='1')
            wto_logf("perf: original World2 object getter requested");
        else wto_logf("perf: object load %s",main_owner_load(base) ? "inlined" : "unavailable");
    }
    wto_logf("perf: World2 BeforeDraw %s", passes ? "installed" : "unavailable");
    wto_logf("perf: World2 shadow parts %s", passes && shadow_attach(base) ? "installed" : "unavailable");
    return 1;
}
