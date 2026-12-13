/* TinyCC 32-bit. Synthetic clock, no engine files or system traces needed. */
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_engine_ok, g_perf_squads = 12, g_perf_vehicles = 8;
static int samples, forwards, warnings, reports;
static int steps, present_delay, step_delay, step_map;
static void *logic_addr(unsigned addr) { return 0; }
static int fix_call(unsigned site, unsigned target, void *hook) { return 0; }
static LONGLONG now;
static char last[1024], gap_line[512];
static int baselines, resources, gap_reports, missing_ai;
static LONGLONG resource_reset;
static void profile_baseline(void) { ++baselines; }
static void profile_camera(int map, double seconds) {}
static void profile_resources(int map, double seconds, LONGLONG reset)
{
    assert(map && seconds >= 0 && reports == resources + 1);
    ++resources;
    resource_reset = reset;
}
static int readable(void *p, int n) { return p && n > 0; }
static int file_md5(const char *p, char *out) { return 0; }
static int active_unit_count(void) { ++samples; return 20; }
static int fake_clock(LARGE_INTEGER *t) { t->QuadPart = now; return 1; }
#define QueryPerformanceCounter fake_clock
static void wto_logf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (!strncmp(fmt, "gaps:", 5)) {
        assert(resources == gap_reports + 1);
        ++gap_reports;
        vsprintf(gap_line, fmt, ap);
        va_end(ap);
        return;
    }
    vsprintf(last, fmt, ap);
    va_end(ap);
    if (strstr(last, "thread differs")) ++warnings;
    if (strstr(last, "perf: map=")) ++reports;
}
/* The mock image stays non-executable even when simulating attachment. */
static int deny_write;
static int fake_protect(void *p, DWORD bytes, DWORD mode, DWORD *old)
{
    if (deny_write) return 0;
    return VirtualProtect(p, bytes, mode == PAGE_EXECUTE_READWRITE ? PAGE_READWRITE : mode, old);
}
#define VirtualProtect fake_protect
#include "battle_perf.inc"

static int __attribute__((fastcall)) fake_present(void *p)
{
    assert(p == last);
    ++forwards;
    now += present_delay;
    return -77;
}

static int *expected_dt;
static int frame_arg;
static void __attribute__((fastcall)) fake_main(void *p) { assert(p == gap_line); now += 3; }
static void __attribute__((fastcall)) fake_layer(void *p) { assert(p == last); ++now; }
static void __attribute__((fastcall)) fake_scene(void *world, int unused, int *frame)
{
    assert(world == gap_line && !unused && frame == &frame_arg);
    if (!*frame) return;
    ++now;
    scene_main(world);
    if (*frame != 2) scene_layers(last);
    if (*frame == 3) scene_layers(last);
    scene_finish(last);
    now += 2;
    assert(perf_present(last) == -77);
}

static void __attribute__((fastcall)) fake_ai(void *p, int unused, int *dt)
{
    assert(p == last && !unused && dt == expected_dt && *dt == 20);
    now += 2;
}

static void __attribute__((fastcall)) fake_visibility(void *p, int unused, int *dt)
{
    assert(p == gap_line && !unused && dt == expected_dt && *dt == 20);
    now += 4;
}

static void __attribute__((fastcall)) fake_step(void *p, int unused, int dt)
{
    assert(p == last && !unused && (dt == 20 || dt == 0));
    ++steps;
    if (dt) {
        expected_dt = &dt;
        if (!missing_ai) perf_ai(p, 0, &dt);
        now += 3;
        perf_visibility(gap_line, 0, &dt);
        now += step_delay - (missing_ai ? 7 : 9);
    }
    if (step_map) battle_perf_tick(step_map, dt, 3.0);
}

static void check_durations(void)
{
    int i;
    PerfWindow *w;
    now += 10000;
    perf_lua_thread = GetCurrentThreadId();
    perf_step_original = fake_step;
    perf_ai_original = fake_ai;
    perf_visibility_original = fake_visibility;
    perf_scene_original = fake_scene;
    scene_original[0] = fake_main;
    scene_original[1] = scene_original[2] = fake_layer;
    battle_perf_tick(3, 20, 0);
    perf_scene(gap_line, 0, &frame_arg);
    assert(!perf_scene_owner);
    frame_arg = 1;
    perf_step(last, 0, 0);
    assert(steps == 1 && !perf_windows[perf_index].step.calls);
    present_delay = 7;
    for (i = 0; i < 20; ++i) {
        step_delay = 11;
        perf_step(last, 0, 20);
        step_delay = 13;
        perf_step(last, 0, 20);
        now += 5;
        perf_scene(gap_line, 0, &frame_arg);
        now += 456;
        battle_perf_tick(3, 20, 0);
    }
    assert(steps == 41);
    assert(strstr(last, "frames=19 avg_ms=500.000"));
    assert(strstr(last, "sim_ticks=40 sim_total_ms=480.000 sim_avg_ms=12.000 sim_max_ms=13.000"));
    assert(strstr(last, "present_calls=20 present_total_ms=140.000 present_avg_ms=7.000 present_max_ms=7.000"));
    assert(strstr(last, "ai_calls=40 ai_total_ms=80.000 active_calls=40 active_total_ms=120.000 visibility_calls=40 visibility_total_ms=160.000"));
    assert(strstr(gap_line, "to_present_n=20") && strstr(gap_line, "between_steps_n=20"));
    assert(strstr(gap_line, "scene_n=20 pre_scene_ms=100.000 scene_to_present_ms=160.000"));
    assert(strstr(gap_line, "scene_parts_n=20 scene_start_ms=20.000 scene_main_ms=60.000 scene_layers_ms=40.000 scene_end_ms=40.000"));
    assert(resource_reset == perf_reset && reports == resources && resources == gap_reports);
    /* A heartbeat inside a step may rotate the window. Only its new buffer
       gets the completed step, unless the map changed during that step. */
    for (i=0;i<9;++i) {
        now += 1000;
        battle_perf_tick(3, 20, 0);
    }
    now += 990;
    step_map = 3;
    perf_step(last, 0, 20);
    assert(strstr(last, "sim_ticks=0 sim_total_ms=0.000 sim_avg_ms=-1.000"));
    w = &perf_windows[perf_index];
    assert(w->step.calls == 1 && w->step.total == 13 && !w->present.calls);
    assert(w->ai.total == 2 && w->active.total == 3 && w->visibility.total == 4);
    step_map = 4;
    perf_step(last, 0, 20);
    assert(!w->step.calls && !w->present.calls && !w->count);
    assert(!w->ai.calls && !w->active.calls && !w->visibility.calls);
    step_map = 0;
    missing_ai = 1;
    perf_step(last, 0, 20);
    assert(w->step.calls == 1 && !w->visibility.calls);
    missing_ai = 0;
    perf_phase_owner = GetCurrentThreadId() + 1;
    perf_step(last, 0, 20);
    assert(w->step.calls == 2 && !w->ai.calls && perf_phase_owner);
    perf_phase_owner = 0;
    for (frame_arg = 2; frame_arg <= 3; ++frame_arg) {
        perf_step(last, 0, 20);
        perf_scene(gap_line, 0, &frame_arg);
    }
    assert(w->gaps.scene_n == 2 && !w->gaps.scene_parts_n);
    frame_arg = 1;
    perf_step(last, 0, 20);
    perf_scene(gap_line, 0, &frame_arg);
    assert(w->gaps.scene_n == 3 && w->gaps.scene_parts_n == 1);
    perf_step(last, 0, 20);
    battle_perf_tick(4, 0, 0);
    assert(!w->step.calls && !perf_map);
}

static void check_step_signature(const char *dir)
{
    char path[512];
    unsigned char target[16], call[16];
    unsigned char ai[0xFA], vis[0x399], sites[0x60];
    FILE *f;
    assert(strlen(dir) + 12 < sizeof path);
    sprintf(path, "%s/logic.dll", dir);
    f = fopen(path, "rb");
    assert(f && !fseek(f, PERF_STEP_FN - 0x10000000u, SEEK_SET));
    assert(fread(target, 1, sizeof target, f) == sizeof target);
    assert(!fseek(f, PERF_STEP_CALL - 0x10000000u - 2, SEEK_SET));
    assert(fread(call, 1, sizeof call, f) == sizeof call);
    assert(!fseek(f, PERF_AI_FN - 0x10000000u, SEEK_SET));
    assert(fread(ai, 1, sizeof ai, f) == sizeof ai);
    assert(!fseek(f, PERF_VIS_FN - 0x10000000u, SEEK_SET));
    assert(fread(vis, 1, sizeof vis, f) == sizeof vis);
    assert(!fseek(f, PERF_AI_CALL - 0x10000000u - 7, SEEK_SET));
    assert(fread(sites, 1, sizeof sites, f) == sizeof sites);
    fclose(f);
    assert(perf_phase_signature(ai, vis, sites+7));
    ai[3] ^= 1;
    vis[5] ^= 1;
    assert(perf_phase_signature(ai, vis, sites+7));
    sites[7] ^= 1;
    assert(!perf_phase_signature(ai, vis, sites+7));
    sites[7] ^= 1;
    sites[7 + PERF_VIS_CALL - PERF_AI_CALL] ^= 1;
    assert(!perf_phase_signature(ai, vis, sites+7));
    sites[7 + PERF_VIS_CALL - PERF_AI_CALL] ^= 1;
    vis[0x397] ^= 1;
    assert(!perf_phase_signature(ai, vis, sites+7));
    assert(perf_step_signature(target, call+2));
    call[3] ^= 1;
    assert(!perf_step_signature(target, call+2));
    call[3] ^= 1;
    target[0] ^= 1;
    assert(!perf_step_signature(target, call+2));
    puts("logic.dll simulation step signature OK");
}

static void run_window(int map)
{
    int i;
    for (i = 1; i <= 20; ++i) {
        now += 500;
        assert(perf_present(last) == -77);
        battle_perf_tick(map, 20, 2.0);
    }
}

static void check_scene_parts(FILE *f, char *mock)
{
    int i;
    unsigned offset;
    unsigned char before[0x587];
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        assert(!fseek(f, p->target, SEEK_SET));
        assert(fread(mock + p->target, 1, 8, f) == 8);
        assert(!fseek(f, p->ret, SEEK_SET));
        assert(fread(mock + p->ret, 1, 1, f) == 1);
    }
    assert(scene_points_match(mock));
    memcpy(before, mock + PERF_SCENE_METHOD, sizeof before);
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        mock[p->site+1] ^= 1;
        assert(!scene_attach_parts(mock));
        mock[p->site+1] ^= 1;
        mock[p->ret] ^= 1;
        assert(!scene_attach_parts(mock));
        mock[p->ret] ^= 1;
        assert(!memcmp(before, mock + PERF_SCENE_METHOD, sizeof before));
        assert(!scene_original[0] && !scene_original[1] && !scene_original[2]);
    }
    deny_write = 1;
    assert(!scene_attach_parts(mock) && scene_points_match(mock));
    deny_write = 0;
    assert(scene_attach_parts(mock) && !scene_attach_parts(mock));
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        assert(scene_original[i] == (scene_part_fn)(mock + p->target));
        memcpy(&offset, mock + p->site + 1, 4);
        assert((unsigned)(mock + p->site + 5) + offset == (unsigned)p->hook);
    }
    memset(scene_original, 0, sizeof scene_original);
    puts("World2 scene parts OK");
}

/* Never call any copied game code. */
static void check_scene(FILE *f)
{
    unsigned address;
    char *mock = VirtualAlloc(0, PERF_SCENE_SLOT + 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    void **slot;
    unsigned char *code;
    assert(mock);
    slot = (void **)(mock + PERF_SCENE_SLOT);
    code = (unsigned char *)mock + PERF_SCENE_METHOD;
    assert(!fseek(f, PERF_SCENE_SLOT, SEEK_SET));
    assert(fread(&address, 4, 1, f) == 1 && address == 0x10000000u + PERF_SCENE_METHOD);
    assert(!fseek(f, PERF_SCENE_METHOD, SEEK_SET));
    assert(fread(code, 1, 0x587, f) == 0x587);
    assert(perf_scene_signature(code));
    code[3] ^= 0x40;
    assert(perf_scene_signature(code));
    perf_original = fake_present;
    assert(!perf_attach_scene(mock) && !perf_scene_original && !*slot);
    *slot = code;
    code[0x55C + 7] ^= 1;
    assert(!perf_attach_scene(mock) && !perf_scene_original && *slot == code);
    assert(perf_original == fake_present);
    code[0x55C + 7] ^= 1;
    assert(perf_attach_scene(mock) && *slot == (void *)perf_scene);
    assert(!perf_attach_scene(mock) && perf_scene_original == (perf_phase_fn)code);
    check_scene_parts(f, mock);
    assert(perf_original == fake_present);
    perf_scene_original = 0;
    assert(VirtualFree(mock, 0, MEM_RELEASE));
    puts("world2.dll scene signature and optional slot OK");
}

/* Optional argv[1] points to the game directory bin/outrelease. These two
 * builds have file offsets equal to RVAs in .text and .rdata. Read the
 * bytes as data, never load the renderer or call its methods. */
static void check_renderer(const char *dir, const PerfBackend *backend)
{
    FILE *f;
    char path[512], code[320];
    unsigned slot;
    assert(strlen(dir) + strlen(backend->module) + 2 < sizeof path);
    sprintf(path, "%s/%s", dir, backend->module);
    f = fopen(path, "rb");
    assert(f && !fseek(f, backend->slot, SEEK_SET));
    assert(fread(&slot, sizeof slot, 1, f) == 1 && slot == 0x10000000u + backend->method);
    assert(!fseek(f, backend->method, SEEK_SET));
    assert(fread(code, 1, sizeof code, f) == sizeof code);
    if (backend == &perf_backends[0]) check_scene(f);
    fclose(f);
    assert(perf_signature(code, backend));
    if (backend == &perf_backends[0]) {
        code[10] ^= 0x40; /* relocated SEH handler */
        assert(perf_signature(code, backend));
        code[0xFF + 16] ^= 1;
    } else code[16] ^= 1;
    assert(!perf_signature(code, backend));
    printf("%s Present signature OK\n", backend->module);
}

int main(int argc, char **argv)
{
    int i;
    assert(sizeof(void *) == 4);
    assert(!strcmp(perf_backends[0].module, "world2.dll"));
    if (argc > 1) {
        check_step_signature(argv[1]);
        check_renderer(argv[1], &perf_backends[0]);
        check_renderer(argv[1], &perf_backends[1]);
    }
    perf_frequency = 1000;
    perf_lua_thread = GetCurrentThreadId();
    perf_original = fake_present;
    now = 100;
    battle_perf_tick(1, 20, 0);
    assert(!perf_map);
    g_engine_ok = 1;
    battle_perf_tick(1, 20, 0);
    assert(perf_present(last) == -77);
    run_window(1);
    assert(samples == 1 && reports == 1 && forwards == 21);
    assert(baselines == 1 && resources == 1 && gap_reports == 1 && resource_reset == 100);
    assert(strstr(last, "units=20 squads=12 vehicles=8 frames=20"));
    assert(strstr(last, "avg_ms=500.000 p95_ms=500.000 max_ms=500.000 truncated=0"));
    /* A map transition and a pause discard both partial data and the baseline. */
    now += 42;
    perf_record(now);
    assert(perf_windows[perf_index].count == 1);
    battle_perf_tick(2, 20, 0);
    assert(!perf_windows[perf_index].count && !perf_last);
    perf_record(now);
    battle_perf_tick(2, 0, 0);
    assert(!perf_map && !perf_last);
    now += 60000;
    perf_record(now);
    battle_perf_tick(2, 20, 0);
    assert(!perf_last && reports == 1);
    perf_record(now);
    now += 3000;
    battle_perf_tick(2, 20, 0);
    assert(!perf_last);
    /* 18 x 490 ms, one 500 ms interval and one 680 ms outlier. */
    perf_record(now);
    for (i=1; i<=20; ++i) {
        now += i==1 ? 680 : i==2 ? 500 : 490;
        perf_record(now);
        battle_perf_tick(2, 20, 0);
    }
    assert(strstr(last, "avg_ms=500.000 p95_ms=500.000 max_ms=680.000"));
    perf_lua_thread = 0;
    run_window(2);
    run_window(2);
    assert(samples == 2 && warnings == 1 && reports == 4);
    assert(strstr(last, "units=-1 squads=-1 vehicles=-1 frames=20"));
    /* Render never waits on the reader and always forwards the original result. */
    perf_busy = 1;
    assert(perf_present(last) == -77 && perf_busy == 1 && forwards == 62);
    perf_busy = 0;
    for (i=0;i<PERF_MAX_SAMPLES+1;++i) {
        perf_record(++now);
        if (!(i%1000)) battle_perf_tick(2, 20, 0);
    }
    assert(perf_windows[perf_index].overflow &&
           perf_windows[perf_index].count == PERF_MAX_SAMPLES);
    check_durations();
    puts("Battle performance simulation OK");
    return 0;
}
