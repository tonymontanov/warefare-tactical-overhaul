/* World2's regular scene path. The engine polls the previous event before
 * the main pass and again after EndScene. Leave these loops untouched.
 * Each original takes only this in ECX, returns with C3, result unused. */
typedef void (__attribute__((fastcall)) *scene_part_fn)(void *);
static scene_part_fn scene_original[3];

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

static void __attribute__((fastcall)) scene_main(void *self)
{
    scene_mark(0, &perf_timeline.main_pass);
    scene_original[0](self);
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

/* Install during module setup, after verifying the file and scene slot.
 * One contiguous protection change covers all three displacements. Verify
 * everything before the first write and publish all original calls first. */
static int scene_attach_parts(char *base)
{
    char *start = base + scene_points[0].site;
    unsigned size = scene_points[2].site + 5 - scene_points[0].site;
    MEMORY_BASIC_INFORMATION region;
    DWORD old;
    int i;
    if (perf_scene_original != (perf_phase_fn)(base + PERF_SCENE_METHOD) ||
        !scene_points_match(base) ||
        !VirtualQuery(start, &region, sizeof region) ||
        start + size > (char *)region.BaseAddress + region.RegionSize ||
        !VirtualProtect(start, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
    for (i = 0; i < 3; ++i)
        scene_original[i] = (scene_part_fn)(base + scene_points[i].target);
    for (i = 0; i < 3; ++i) {
        char *site = base + scene_points[i].site;
        unsigned offset = (unsigned)scene_points[i].hook - (unsigned)(site + 5);
        memcpy(site + 1, &offset, 4);
    }
    VirtualProtect(start, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), start, size);
    return 1;
}
