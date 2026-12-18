/* TinyCC 32-bit. Synthetic clock, no engine files or system traces needed. */
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_engine_ok, g_perf_squads = 12, g_perf_vehicles = 8;
static int samples, forwards, warnings, reports;
static int steps, present_delay, step_delay, step_map;
static unsigned mock_logic;
static void *logic_addr(unsigned addr) { return (void *)mock_logic; }
static int fix_call(unsigned site, unsigned target, void *hook) { return 0; }
static LONGLONG now;
static char last[1024], gap_line[2048];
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
#define LOG_FILE "NUL"
#define wto_log_line(stream,...) wto_logf(__VA_ARGS__)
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
static void __attribute__((fastcall)) fake_main(void *p) { assert(p == gap_line); ++now; }
static void __attribute__((fastcall)) fake_draw(void *p, int unused, void *first, void *second)
{
    assert(p == gap_line && !unused && first == (frame_arg == 6 ? NULL : last));
    assert(second == &frame_arg);
    ++now;
}
static void __attribute__((fastcall)) fake_layer(void *p) { assert(p == last); ++now; }
static void __attribute__((fastcall)) fake_pass(void *world, int unused, int *list)
{
    assert(world == gap_line && !unused && list == &frame_arg);
    now += 2;
}
static int fake_world[0x300 / 4];
#define INPUT_LIST (fake_world + 0x278 / 4)
#define OUTPUT_LIST (fake_world + 0x2B4 / 4)
static void __attribute__((fastcall)) fake_shadow_draw(void *self, int unused, int *list)
{
    assert(self == fake_world && !unused && list == OUTPUT_LIST);
    now += 3;
}
static void __attribute__((fastcall)) fake_shadow(void *self, int unused, void *first, void *list)
{
    assert(self == fake_world && !unused && first == last && list == INPUT_LIST);
    now += 2;
    if (frame_arg != 11) shadow_draw(self, 0, OUTPUT_LIST);
    if (frame_arg == 12) shadow_draw(self, 0, OUTPUT_LIST);
    ++now;
}
static void __attribute__((fastcall)) fake_scene(void *world, int unused, int *frame)
{
    assert(world == gap_line && !unused && frame == &frame_arg);
    if (!*frame) return;
    ++now;
    scene_main(world);
    if (*frame >= 7) {
        pass43840(world, 0, frame);
        if (*frame == 8) pass43840(world, 0, frame);
        if (*frame >= 10) pass48400(fake_world, 0, last, INPUT_LIST);
        else pass48400(world, 0, last, frame);
        if (*frame != 9) pass44fc0(world, 0, last, frame);
    }
    if (*frame != 4) scene_draw(world, 0, *frame == 6 ? NULL : last, frame);
    if (*frame == 5) scene_draw(world, 0, last, frame);
    ++now;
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

static int list_calls = 1;
static void __attribute__((fastcall)) fake_lists(void *p, int unused, int dt)
{
    assert(p == last && !unused && dt == 20);
    ++now;
}

static void __attribute__((fastcall)) fake_step(void *p, int unused, int dt)
{
    assert(p == last && !unused && (dt == 20 || dt == 0));
    ++steps;
    if (dt) {
        expected_dt = &dt;
        if (!missing_ai) perf_ai(p, 0, &dt);
        now += 3 - list_calls;
        if (list_calls) perf_lists(p, 0, dt);
        if (list_calls == 2) perf_lists(p, 0, dt);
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
    perf_lists_original = fake_lists;
    perf_visibility_original = fake_visibility;
    perf_scene_original = fake_scene;
    scene_original[0] = fake_main;
    scene_draw_original = fake_draw;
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
    assert(strstr(last, "active_parts_n=40 active_manager_ms=80.000 active_lists_ms=40.000"));
    assert(strstr(gap_line, "to_present_n=20") && strstr(gap_line, "between_steps_n=20"));
    assert(strstr(gap_line, "scene_n=20 pre_scene_ms=100.000 scene_to_present_ms=160.000"));
    assert(strstr(gap_line, "scene_parts_n=20 scene_start_ms=20.000 scene_main_ms=60.000 scene_layers_ms=40.000 scene_end_ms=40.000"));
    assert(strstr(gap_line, "main_parts_n=20 main_prepare_ms=20.000 main_before_draw_ms=0.000 main_draw_ms=20.000 main_after_draw_ms=20.000"));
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
    assert(w->manager.total == 2 && w->lists.total == 1);
    step_map = 0;
    for (list_calls = 0; list_calls <= 2; list_calls += 2)
        perf_step(last, 0, 20);
    assert(w->active.calls == 3 && w->manager.calls == 1 && w->lists.calls == 1);
    list_calls = 1;
    step_map = 4;
    perf_step(last, 0, 20);
    assert(!w->step.calls && !w->present.calls && !w->count);
    assert(!w->ai.calls && !w->active.calls && !w->visibility.calls);
    assert(!w->manager.calls && !w->lists.calls);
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
    assert(w->gaps.main_parts_n == 1);
    for (frame_arg = 4; frame_arg <= 6; ++frame_arg) {
        perf_step(last, 0, 20);
        perf_scene(gap_line, 0, &frame_arg);
    }
    assert(w->gaps.scene_parts_n == 4 && w->gaps.main_parts_n == 2);
    assert(!w->gaps.before_parts_n);
    pass_original[0] = (void *)fake_pass;
    pass_original[1] = pass_original[2] = (void *)fake_draw;
    for (frame_arg = 6; frame_arg <= 9; ++frame_arg) {
        perf_step(last, 0, 20);
        perf_scene(gap_line, 0, &frame_arg);
    }
    assert(w->gaps.main_parts_n == 6 && w->gaps.before_parts_n == 3);
    assert(w->gaps.pass_n[0] == 2 && w->gaps.pass_n[1] == 2 && w->gaps.pass_n[2] == 1);
    for (i = 0; i < 10; ++i) {
        now += 1000;
        battle_perf_tick(4, 20, 10);
    }
    w = &perf_windows[perf_index];
    assert(!w->gaps.before_parts_n && !w->gaps.pass_n[0]);
    assert(strstr(gap_line, "before_parts_n=3 pass43840_n=2 pass43840_ms=4.000 pass48400_n=2 pass48400_ms=2.000 pass44fc0_n=1 pass44fc0_ms=1.000"));
    assert(strstr(gap_line, "shadow_parts_n=0"));
    pass_original[1] = (void *)fake_shadow;
    shadow_original = fake_shadow_draw;
    assert(shadow_count(fake_world, INPUT_LIST, 0x278) == 0);
    assert(shadow_count(fake_world, INPUT_LIST, 0x2B4) == -1);
    INPUT_LIST[2] = 128;
    assert(shadow_count(fake_world, INPUT_LIST, 0x278) == -1);
    INPUT_LIST[0] = 100;
    INPUT_LIST[1] = 109;
    assert(shadow_count(fake_world, INPUT_LIST, 0x278) == -1);
    INPUT_LIST[1] = 108;
    OUTPUT_LIST[0] = 200;
    OUTPUT_LIST[1] = OUTPUT_LIST[2] = 216;
    for (frame_arg = 10; frame_arg <= 13; ++frame_arg) {
        if (frame_arg == 13) OUTPUT_LIST[2] = 212;
        perf_step(last, 0, 20);
        perf_scene(gap_line, 0, &frame_arg);
    }
    assert(w->gaps.pass_n[1] == 4 && w->gaps.shadow_parts_n == 2 && w->gaps.shadow_lists_n == 1);
    for (i = 0; i < 10; ++i) {
        now += 1000;
        battle_perf_tick(4, 20, 20);
    }
    assert(strstr(gap_line, "shadow_parts_n=2 shadow_prepare_ms=4.000 shadow_draw_ms=6.000 shadow_finish_ms=2.000"));
    assert(strstr(gap_line, "shadow_lists_n=1 shadow_input=2 shadow_output=4"));
    w = &perf_windows[perf_index];
    assert(!w->gaps.shadow_parts_n && !w->gaps.shadow_lists_n);
    shadow_original = 0;
    memset(pass_original, 0, sizeof pass_original);
    perf_step(last, 0, 20);
    battle_perf_tick(4, 0, 0);
    assert(!w->step.calls && !perf_map);
}

static int probe_dt, probe_mgr[20];
static void __attribute__((fastcall)) probe_tick(void *obj,int unused,int *dt)
{
    assert(obj == probe_mgr && dt == &probe_dt);
    now += 3;
}
static void __attribute__((fastcall)) probe_flush(void *mgr)
{
    assert(mgr == probe_mgr);
    now += 2;
}
static unsigned __attribute__((fastcall)) probe_word(void *obj,int unused,unsigned word)
{
    assert(obj==probe_mgr && word==0x3DCCCCCD);
    now+=2;
    return 17;
}
static int segment_calls;
static unsigned probe_segment(const void *a,const void *b,unsigned c,unsigned d,unsigned e,unsigned f)
{
    assert(a && b && c==1 && d==2 && e==3 && f==4);
    now+=2;
    return ++segment_calls;
}
static unsigned __attribute__((fastcall)) probe_pair(void *obj,int unused,unsigned i,unsigned arg)
{
    assert(obj==probe_mgr && i==19 && arg==0xDEADBEEF);
    now+=4;
    return 32;
}
static unsigned __attribute__((fastcall)) probe_plain(void *obj)
{
    assert(obj==probe_mgr);
    ++now;
    return 23;
}
static void check_active_sample(FILE *f)
{
    unsigned char code[73];
    unsigned char parts[0xC0];
    unsigned char site[14];
    unsigned char aux[0x5A]={0};
    unsigned machine[9]={0}, node[3]={0}, state=0x1234, top=(unsigned)node;
    unsigned offset;
    void *table[10];
    assert(!fseek(f,0xB7120,SEEK_SET) && fread(site,1,12,f)==12);
    site[4] ^= 1;
    assert(!machine_attach(site,0));
    site[4] ^= 1;
    assert(machine_attach(site,0) && !machine_attach(site,0));
    memcpy(&offset,site+8,4);
    assert(site[7]==0xe8 && (unsigned)(site+12)+offset==(unsigned)active_machine);
    assert(!fseek(f,0xB704E,SEEK_SET) && fread(site,1,14,f)==14);
    assert(!machine_attach(site,0) && machine_attach(site,1) && !machine_attach(site,1));
    memcpy(&offset,site+10,4);
    assert(!memcmp(site,"\x8b\x10\x8d\x4c\x24\x1c\x51\x8b\xc8\xe8",10));
    assert((unsigned)(site+14)+offset==(unsigned)active_aux);
    assert(!entry_state(NULL,0x324D68) && !entry_state(machine,0x324D08));
    machine[8]=(unsigned)(&top+1);
    node[2]=(unsigned)&state;
    assert(entry_state(machine,0x324D08)==state);
    machine[4]=1;
    assert(entry_state(machine,0x324D08)==1);
    assert(aux_state(NULL,0x324D08)==2);
    assert(aux_state(aux,0x327900)==0x80000000u);
    aux[12]=4;
    aux[0x58]=9;
    assert(aux_state(aux,0x327900)==0x80000104u);
    aux[0x59]=1;
    aux[13]=1;
    assert(aux_state(aux,0x327900)==0x80000305u);
    aux[0x2F]=1;
    assert(aux_state(aux,0x327900)==0x80000705u);
    assert(!fseek(f,0x124200,SEEK_SET) && fread(parts,1,sizeof parts,f) == sizeof parts);
    parts[0xB7] ^= 1;
    assert(!active_parts_attach(parts));
    parts[0xB7] ^= 1;
    assert(active_parts_attach(parts) && !active_parts_attach(parts));
    assert(parts[0xA0] == 0x57 && parts[0xA1] == 0xE8);
    assert(!fseek(f,0xD5F6E,SEEK_SET) && fread(code,1,sizeof code,f) == sizeof code);
    code[41] ^= 1;
    assert(!active_attach(code));
    code[41] ^= 1;
    deny_write = 1;
    assert(!active_attach(code));
    deny_write = 0;
    assert(active_attach(code) && !active_attach(code));
    memcpy(&offset,code+41,4);
    assert(code[39]==0x53 && code[40]==0xe8 && (unsigned)(code+45)+offset==(unsigned)active_dispatch);
    table[9] = probe_tick;
    active_timer = probe_tick;
    active_flush = probe_flush;
    perf_frequency = 1000;
    perf_phase_owner = GetCurrentThreadId();
    perf_phase.ai_end.QuadPart = now;
    active_begin();
    active_timers(probe_mgr,0,&probe_dt);
    active_machine(probe_mgr,table,&probe_dt);
    assert(active_probe.state_count==1 && active_probe.states[0].ticks==3);
    table[5] = probe_tick;
    active_aux(probe_mgr,table,&probe_dt);
    assert(active_probe.state_count==2 && active_probe.states[1].method==2 && active_probe.states[1].ticks==3);
    ai_original[0]=ai_original[1]=probe_word;
    ai_original[2]=ai_original[3]=probe_plain;
    assert(ai_item(probe_mgr,0,0x3DCCCCCD)==17 && ai_list(probe_mgr,0,0x3DCCCCCD)==17);
    assert(ai_mode0(probe_mgr)==23 && ai_mode4(probe_mgr)==23);
    ai_original[4]=ai_original[6]=probe_pair;
    ai_original[5]=ai_original[7]=probe_word;
    assert(ai_first0(probe_mgr,0,19,0xDEADBEEF)==32 && ai_first4(probe_mgr,0,19,0xDEADBEEF)==32);
    assert(ai_second0(probe_mgr,0,0x3DCCCCCD)==17 && ai_second4(probe_mgr,0,0x3DCCCCCD)==17);
    assert(active_probe.nested[4].ticks==4 && active_probe.nested[7].ticks==2);
    segment_original=probe_segment;
    assert(!active_probe.scope && segment0(machine,node,1,2,3,4)==1);
    active_probe.scope=2;
    assert(segment0(machine,node,1,2,3,4)==2 && segment1(machine,node,1,2,3,4)==3);
    assert(active_probe.segments[1][0].calls==1 && active_probe.segments[1][0].ticks==2);
    assert(active_probe.segments[1][1].repeats==1 && active_probe.segments[1][1].changed==1);
    machine[0]=1;
    assert(segment2(machine,node,1,2,3,4)==4 && !active_probe.segments[1][2].repeats);
    active_probe.scope=0;
    assert(active_probe.nested[1].ticks==2 && active_probe.nested[3].ticks==1);
    active_dispatch(probe_mgr,table,&probe_dt);
    ++probe_mgr[15];
    active_deferred(probe_mgr);
    active_end(now);
    assert(!active_sampling && !active_probe.invalid && active_probe.calls == 1);
    assert(ai_mode4(probe_mgr)==23 && active_probe.nested[3].count==1);
    memset(ai_original,0,sizeof ai_original);
    assert(strstr(last,"calls=1 ms=3.000"));
    active_begin();
    assert(!active_sampling);
    active_sequence = 0;
    active_begin();
    active_timers(probe_mgr,0,&probe_dt);
    active_dispatch(probe_mgr,table,&probe_dt);
    active_deferred(probe_mgr);
    assert(active_probe.invalid);
    active_end(now);
    active_timer = 0;
    active_flush = 0;
    perf_phase_owner = 0;
    perf_frequency = 0;
}

static void check_step_signature(const char *dir)
{
    char path[512];
    unsigned char target[16], call[16];
    unsigned char ai[0xFA], vis[0x399], sites[0x60];
    unsigned char lists[0x4B], *boundary = sites + 7 + PERF_LIST_CALL - PERF_AI_CALL;
    FILE *f;
    assert(strlen(dir) + 12 < sizeof path);
    sprintf(path, "%s/logic.dll", dir);
    f = fopen(path, "rb");
    assert(f);
    check_active_sample(f);
    {
        unsigned char tail[0x19FD9E - 0x19FBC1];
        int i;
        assert(!fseek(f,0x19FBC1,SEEK_SET));
        assert(fread(tail,1,sizeof tail,f)==sizeof tail && tail_signature(tail));
#ifdef WTO_CPP
        {
            extern int check_gap68(unsigned char *);
            assert(check_gap68(tail+(GAP68_BASE-0x1019FBC1u)));
        }
#endif
        for (i=0;i<8;i++) {
            unsigned k=tail_sites[i].site-0x19FBC1;
            tail[k+1]^=1;
            assert(!tail_signature(tail));
            tail[k+1]^=1;
        }
    }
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
    assert(!fseek(f, PERF_LIST_FN - 0x10000000u, SEEK_SET));
    assert(fread(lists, 1, sizeof lists, f) == sizeof lists);
    fclose(f);
    assert(perf_lists_signature(lists, boundary));
    boundary[1] ^= 1;
    assert(!perf_lists_signature(lists, boundary));
    boundary[1] ^= 1;
    lists[0x49] ^= 1;
    assert(!perf_lists_signature(lists, boundary));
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

static void __attribute__((fastcall)) fake_main_three(void *self,int unused,unsigned a,unsigned b,unsigned c)
{
    assert(self==last && a==11 && b==22 && c==33);
    now+=7;
}

static void __attribute__((fastcall)) fake_main_four(void *self,int unused,unsigned a,unsigned b,unsigned c,unsigned d)
{
    assert(d==44);
    fake_main_three(self,0,a,b,c);
    now+=4;
}

static void check_main_calls(void)
{
    LONGLONG saved=now;
    now=100;
    memset(&stream,0,sizeof stream);
    main_objects_fn=main_aux_fn=fake_main_three;
    main_batch_fn=fake_main_four;
    main_owner=GetCurrentThreadId();
    main_objects(last,0,11,22,33);
    main_batches(last,0,11,22,33,44);
    main_aux(last,0,11,22,33);
    main_owner=0;
    main_aux(last,0,11,22,33);
    assert(now==132 && main_elapsed[0]==7 && main_elapsed[1]==11 && main_elapsed[2]==7);
    memset(&stream,0,sizeof stream);
    now=saved;
}

static void check_scene_parts(FILE *f, char *mock)
{
    int i;
    unsigned offset;
    unsigned char before[0x587];
    assert(!fseek(f, SHADOW_SITE - 11, SEEK_SET));
    assert(fread(mock + SHADOW_SITE - 11, 1, 27, f) == 27);
    assert(!fseek(f, SHADOW_TARGET, SEEK_SET));
    assert(fread(mock + SHADOW_TARGET, 1, 0x2D3, f) == 0x2D3);
    assert(shadow_matches(mock));
    assert(!fseek(f, SHADOW_COPY, SEEK_SET));
    assert(fread(mock + SHADOW_COPY, 1, 140, f) == 140);
    mock[SHADOW_COPY+139] ^= 1;
    assert(!shadow_matrix_attach(mock));
    mock[SHADOW_COPY+139] ^= 1;
    deny_write = 1;
    assert(!shadow_matrix_attach(mock));
    deny_write = 0;
    if (IsProcessorFeaturePresent(PF_XMMI_INSTRUCTIONS_AVAILABLE))
        assert(shadow_matrix_attach(mock) && !shadow_matrix_attach(mock));
    assert(!fseek(f, INDEX_SITE, SEEK_SET));
    assert(fread(mock + INDEX_SITE, 1, 48, f) == 48);
    mock[INDEX_SITE+47] ^= 1;
    assert(!scene_indices_attach(mock,0));
    mock[INDEX_SITE+47] ^= 1;
    deny_write = 1;
    assert(!scene_indices_attach(mock,0));
    deny_write = 0;
    if (IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE))
        assert(scene_indices_attach(mock,0) && !scene_indices_attach(mock,0));
    assert(shadow_benchmark("Warfare.exe --wtobench"));
    assert(shadow_benchmark("\"D:\\Games Folder\\Warfare.exe\" --wtobench"));
    assert(!shadow_benchmark("\"D:\\Games --wtobench Folder\\Warfare.exe\""));
    assert(shadow_benchmark("Warfare.exe --wtobench extra"));
    assert(shadow_benchmark("Warfare.exe --wtobench "));
    assert(!shadow_benchmark("Warfare.exe --wtobenchmark"));
    assert(!shadow_benchmark("Warfare.exe"));
    mock[0x43EDD] ^= 1;
    assert(!shadow_sample_attach(mock) && !shadow_calls[0]);
    mock[0x43EDD] ^= 1;
    deny_write = 1;
    assert(!shadow_sample_attach(mock) && !shadow_calls[0]);
    deny_write = 0;
    assert(shadow_sample_attach(mock) && !shadow_sample_attach(mock));
    assert(shadow_calls[0] == mock + 0x3AE30 && shadow_calls[1] == mock + 0x42190 &&
           shadow_calls[2] == mock + 0x3AA90);
    memset(shadow_calls, 0, sizeof shadow_calls);
    assert(!fseek(f,0x552E0,SEEK_SET));
    assert(fread(mock+0x552E0,1,0x770,f)==0x770);
    mock[0x55918]^=1;
    assert(!stream_attach(mock) && (unsigned char)mock[0x555FF]==0x8B);
    mock[0x55918]^=1;
    deny_write=1;
    assert(!stream_attach(mock));
    deny_write=0;
    assert(stream_attach(mock) && !stream_attach(mock));
    assert((unsigned char)mock[0x55697]==0x90 && (unsigned char)mock[0x55690]==0xE8);
    stream_copy_fn=NULL; stream_matrix_fn=NULL; stream_setup_fn=NULL;
    assert(!fseek(f,0x484DC,SEEK_SET) && fread(mock+0x484DC,1,0x16B,f)==0x16B);
    assert(!fseek(f,0x56123,SEEK_SET) && fread(mock+0x56123,1,0x21,f)==0x21);
    mock[0x56140]^=1;
    assert(!prep_attach(mock) && !prep_fn[0]);
    mock[0x56140]^=1;
    deny_write=1;
    assert(!prep_attach(mock));
    deny_write=0;
    assert(prep_attach(mock) && !prep_attach(mock));
    assert(!fseek(f,0x3E025,SEEK_SET) && fread(mock+0x3E025,1,0x616,f)==0x616);
    mock[0x3E637]^=1;
    assert(!clip_attach(mock) && !clip_emit);
    mock[0x3E637]^=1;
    deny_write=1;
    assert(!clip_attach(mock));
    deny_write=0;
    assert(clip_attach(mock) && !clip_attach(mock));
    clip_emit=NULL;
    memset(prep_fn,0,sizeof prep_fn);
    assert(!fseek(f,0x3E025,SEEK_SET) && fread(mock+0x3E025,1,0x616,f)==0x616);
    assert(!fseek(f,0x484DC,SEEK_SET) && fread(mock+0x484DC,1,0x16B,f)==0x16B);
    assert(clip_attach(mock) && prep_fn[0]==mock+0x3DC60 && !prep_fn[1]);
    assert(*(unsigned *)(mock+0x484DD)+(unsigned)(mock+0x484E1)==(unsigned)prep_box);
    assert(*(unsigned *)(mock+0x3E026)+(unsigned)(mock+0x3E02A)==(unsigned)clip_point);
    clip_emit=NULL;
    memset(prep_fn,0,sizeof prep_fn);
    assert(!fseek(f,0x3DBE2,SEEK_SET) && fread(mock+0x3DBE2,1,0x3E3,f)==0x3E3);
    mock[0x3DFB0]^=1;
    assert(!shadow_box_attach(mock,1));
    mock[0x3DFB0]^=1;
    deny_write=1;
    assert(!shadow_box_attach(mock,1));
    deny_write=0;
    assert(shadow_box_attach(mock,0) && !shadow_box_attach(mock,0));
    assert((unsigned char)mock[0x3DBEA]==0x90 && (unsigned char)mock[0x3DBF1]==0x90);
    assert(*(unsigned *)(mock+0x3DE2D+15)+19==408);
    shadow_corner=NULL; shadow_expand=NULL;
    assert(!fseek(f,0x3DBE2,SEEK_SET) && fread(mock+0x3DBE2,1,0x3E3,f)==0x3E3);
    assert(shadow_box_attach(mock,1));
    assert(*(unsigned *)(mock+0x3DBEE)+(unsigned)(mock+0x3DBF2)==(unsigned)check_expand);
    assert(*(unsigned *)(mock+0x3DE37)+(unsigned)(mock+0x3DE3B)==(unsigned)shadow_edges);
    shadow_corner=NULL; shadow_expand=NULL;
    assert(!fseek(f, SHADOW_TARGET, SEEK_SET));
    assert(fread(mock + SHADOW_TARGET, 1, 0x2D3, f) == 0x2D3);
    mock[SHADOW_SITE+1] ^= 1;
    assert(!shadow_attach(mock));
    mock[SHADOW_SITE+1] ^= 1;
    mock[SHADOW_TARGET] ^= 1;
    assert(!shadow_attach(mock));
    mock[SHADOW_TARGET] ^= 1;
    mock[0x43FD1] ^= 1;
    assert(!shadow_attach(mock));
    mock[0x43FD1] ^= 1;
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        assert(!fseek(f, p->target, SEEK_SET));
        assert(fread(mock + p->target, 1, 8, f) == 8);
        assert(!fseek(f, p->ret, SEEK_SET));
        assert(fread(mock + p->ret, 1, 1, f) == 1);
    }
    assert(scene_points_match(mock));
    assert(!fseek(f, SCENE_DRAW_TARGET, SEEK_SET));
    assert(fread(mock + SCENE_DRAW_TARGET, 1, 0x232, f) == 0x232);
    assert(scene_draw_matches(mock));
    assert(!fseek(f,0x9B90,SEEK_SET) && fread(mock+0x9B90,1,4,f)==4);
    assert(!fseek(f,0x440A8,SEEK_SET) && fread(mock+0x440A8,1,9,f)==9);
    mock[0x9B92]^=1;
    assert(!main_owner_load(mock));
    mock[0x9B92]^=1;
    mock[0x440AB]^=1;
    assert(!main_owner_load(mock));
    mock[0x440AB]^=1;
    deny_write=1;
    assert(!main_owner_load(mock));
    deny_write=0;
    assert(main_owner_load(mock) && !main_owner_load(mock));
    assert(!memcmp(mock+0x440AA,mock+0x9B90,3));
    assert((unsigned char)mock[0x440AD]==0x90 && (unsigned char)mock[0x440AE]==0x90);
    assert((unsigned char)mock[0x440AF]==0x8B);
    mock[SCENE_DRAW_SITE - 4] ^= 1;
    assert(!scene_draw_matches(mock) && scene_points_match(mock));
    mock[SCENE_DRAW_SITE - 4] ^= 1;
    mock[0x4AF60] ^= 1;
    assert(!scene_draw_matches(mock));
    mock[0x4AF60] ^= 1;
    memcpy(before, mock + PERF_SCENE_METHOD, sizeof before);
    for (i = 0; i < 3; ++i) {
        const PassPoint *p = &pass_points[i];
        assert(!fseek(f, p->target, SEEK_SET));
        assert(fread(mock + p->target, 1, sizeof p->entry, f) == sizeof p->entry);
        assert(!fseek(f, p->tail, SEEK_SET));
        assert(fread(mock + p->tail, 1, sizeof p->ret, f) == sizeof p->ret);
    }
    assert(pass_points_match(mock));
    for (i = 0; i < 3; ++i) {
        const PassPoint *p = &pass_points[i];
        mock[p->site+1] ^= 1;
        assert(!pass_points_match(mock));
        mock[p->site+1] ^= 1;
        mock[p->target] ^= 1;
        assert(!pass_points_match(mock));
        mock[p->target] ^= 1;
        mock[p->tail+7] ^= 1;
        assert(!pass_points_match(mock));
        mock[p->tail+7] ^= 1;
    }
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
    assert(!shadow_attach(mock) && shadow_matches(mock));
    assert(!scene_attach_parts(mock) && scene_points_match(mock));
    assert(scene_draw_matches(mock) && !scene_draw_original);
    assert(pass_points_match(mock));
    deny_write = 0;
    assert(scene_attach_parts(mock) && !scene_attach_parts(mock));
    assert(shadow_original == (perf_phase_fn)(mock + SHADOW_TARGET) && !shadow_attach(mock));
    memcpy(&offset, mock + SHADOW_SITE + 1, 4);
    assert((unsigned)(mock + SHADOW_SITE + 5) + offset == (unsigned)shadow_draw);
    shadow_original = 0;
    assert(!fseek(f, SHADOW_SITE, SEEK_SET));
    assert(fread(mock + SHADOW_SITE, 1, 5, f) == 5);
    assert(scene_draw_original == (scene_draw_fn)(mock + SCENE_DRAW_TARGET));
    memcpy(&offset, mock + SCENE_DRAW_SITE + 1, 4);
    assert((unsigned)(mock + SCENE_DRAW_SITE + 5) + offset == (unsigned)scene_draw);
    for (i = 0; i < 3; ++i) {
        const PassPoint *p = &pass_points[i];
        assert(pass_original[i] == mock + p->target);
        memcpy(&offset, mock + p->site + 1, 4);
        assert((unsigned)(mock + p->site + 5) + offset == (unsigned)p->hook);
    }
    for (i = 0; i < 3; ++i) {
        const ScenePoint *p = &scene_points[i];
        assert(scene_original[i] == (scene_part_fn)(mock + p->target));
        memcpy(&offset, mock + p->site + 1, 4);
        assert((unsigned)(mock + p->site + 5) + offset == (unsigned)p->hook);
    }
    memset(scene_original, 0, sizeof scene_original);
    scene_draw_original = 0;
    memset(pass_original, 0, sizeof pass_original);
    memcpy(mock + PERF_SCENE_METHOD, before, sizeof before);
    mock[pass_points[2].tail+7] ^= 1;
    assert(scene_attach_parts(mock) && scene_draw_original);
    assert(shadow_matches(mock));
    mock[pass_points[2].tail+7] ^= 1;
    assert(pass_points_match(mock));
    memset(scene_original, 0, sizeof scene_original);
    scene_draw_original = 0;
    memcpy(mock + PERF_SCENE_METHOD, before, sizeof before);
    mock[SCENE_DRAW_SITE+1] ^= 1;
    assert(scene_attach_parts(mock) && !scene_draw_original);
    assert(pass_points_match(mock));
    assert((unsigned char)mock[SCENE_DRAW_SITE+1] == (0x59 ^ 1));
    memset(scene_original, 0, sizeof scene_original);
    mock[0x4AEAD]^=1;
    assert(!main_parts_attach(mock) && (unsigned char)mock[0x4ADB6]==0x26);
    mock[0x4AEAD]^=1;
    deny_write=1;
    assert(!main_parts_attach(mock));
    deny_write=0;
    assert(main_parts_attach(mock) && !main_parts_attach(mock));
    memcpy(&offset,mock+0x4AEAD,4);
    assert((unsigned)(mock+0x4AEB1)+offset==(unsigned)main_batches);
    check_main_calls();
    main_objects_fn=main_aux_fn=0;
    main_batch_fn=0;
    puts("World2 scene parts OK");
}

static HRESULT WINAPI test_lock(void *buf,unsigned off,unsigned size,void **out,unsigned flags)
{
    assert(off==1 && size==17 && flags==2);
    *out=buf;
    return 0;
}
static HRESULT WINAPI test_unlock(void *buf) { now+=5; return 0; }
static HRESULT WINAPI test_draw(void *dev,unsigned mode,int base,unsigned first,unsigned count,
                                unsigned index,unsigned primitives)
{
    assert(mode==4 && base==-1 && first==1 && count==20 && index==4 && primitives==6);
    now+=7;
    return 12;
}
static void *test_copy(void *dst,const void *src,unsigned n) { now+=3; return memcpy(dst,src,n); }
static void *__attribute__((fastcall)) test_matrix(void *obj,int unused) { now+=1; return obj; }
static unsigned __attribute__((fastcall)) test_setup(void *self,int unused,unsigned a,unsigned b,
    unsigned c,unsigned d,unsigned e,unsigned f,unsigned g)
{
    now+=2;
    return a+b+c+d+e+f+g;
}
static unsigned corners;
static unsigned __attribute__((fastcall)) fake_corner(void *self,int unused,unsigned *out,unsigned k)
{
    ++corners;
    out[0]=k; out[1]=0x80000000u+k; out[2]=~k;
    return (unsigned)out;
}

static unsigned __attribute__((fastcall)) fake_expand(void *self,int unused,void *point)
{
    ((unsigned *)self)[6]=*(unsigned *)point;
    return (unsigned)self;
}

static void check_edges(void)
{
    unsigned v[74]={0}, i, point=0;
    static const unsigned char expected[24]={0,1,0,2,0,4,3,1,3,2,3,7,5,1,5,4,5,7,6,2,6,4,6,7};
    assert(!memcmp(expected,edge_order,sizeof expected));
    shadow_corner=fake_corner;
    shadow_expand=fake_expand;
    box_check=0;
    shadow_edges(v,v+1);
    assert(corners==8 && !v[0] && !v[73]);
    for (i=0;i<24;++i) {
        unsigned k=edge_order[i];
        assert(v[1+i*3]==k && v[2+i*3]==0x80000000u+k && v[3+i*3]==~k);
    }
    prep_owner=GetCurrentThreadId();
    box_check=1;
    shadow_edges(v,v+1);
    assert(corners==40 && prep.checked==24 && !box_failed);
    point=v[6];
    assert(check_expand(v,0,&point)==(unsigned)v && prep.repeated==1 && !box_failed);
    ++point;
    prep.points=0;
    check_expand(v,0,&point);
    assert(box_failed && v[6]==point);
    box_failed=box_check=prep_owner=0;
    memset(&prep,0,sizeof prep);
    shadow_corner=NULL; shadow_expand=NULL;
}

static unsigned clip_calls, clip_seen, clip_limit, clip_diff;
static unsigned __attribute__((fastcall)) fake_emit(void *self,int unused,void *point)
{
    unsigned *v=point;
    assert(v[0]==clip_seen++ && v[1]==v[0]+1 && v[2]==clip_diff);
    return 0;
}
static unsigned __attribute__((fastcall)) fake_clip(void *self,int unused,void *box,unsigned flag)
{
    unsigned i;
    ++clip_calls;
    for (i=0;i<clip_limit;++i) {
        unsigned point[3]={i,i+1,clip_diff};
        clip_point(self,0,point);
    }
    return 0;
}
static void check_clip(void)
{
    unsigned view[0x360/4]={0}, box[16]={0};
    clip_owner=GetCurrentThreadId();
    clip_emit=fake_emit;
    prep_fn[0]=fake_clip;
    box[10]=0x41000000;
    clip_limit=3;
    prep_box(view,0,box,0);
    assert(clip_seen==3 && clip_calls==1);
    clip_seen=0;
    prep_box(view,0,box,0);
    assert(clip_seen==3 && clip_calls==1);
    clip_seen=0;
    view[0x288/4]++;
    prep_box(view,0,box,0);
    assert(clip_calls==2);
    clip_seen=0;
    view[0x35C/4]++;
    prep_box(view,0,box,0);
    assert(clip_calls==3);
    box[1]++;
    clip_limit=0;
    prep_box(view,0,box,0);
    prep_box(view,0,box,0);
    assert(clip_calls==4);
    clip_limit=CLIP_LIMIT+1;
    box[2]++;
    clip_seen=0;
    prep_box(view,0,box,0);
    clip_seen=0;
    prep_box(view,0,box,0);
    assert(clip_seen==CLIP_LIMIT+1 && clip_calls==6);
    clip_seen=0;
    clip_limit=1;
    prep_box(view,0,box,0);
    clip_seen=0;
    clip_box(view,box,0,1);
    assert(!clip_failed && prep.matches==1 && prep.emitted==1);
    clip_seen=0;
    clip_diff=1;
    clip_box(view,box,0,1);
    assert(clip_failed && !clip_context && !clip_record);
    clip_seen=0;
    prep_box(view,0,box,0);
    assert(clip_seen==1 && clip_calls==10);
    clip_failed=0;
    clip_limit=CLIP_LIMIT;
    {
        unsigned i;
        /* Change every word of the shape, then both frustum arrays.
         * Most of these mutations deliberately collide in the same set. */
        for (i=0;i<64;++i) {
            unsigned before=clip_calls;
            if (i<16) box[i]^=1;
            else if (i<40) view[0x288/4+i-16]^=1;
            else view[0x300/4+i-40]^=1;
            clip_diff=100+i;
            clip_seen=0;
            prep_box(view,0,box,0);
            assert(clip_seen==CLIP_LIMIT && clip_calls==before+1);
            clip_seen=0;
            prep_box(view,0,box,0);
            assert(clip_seen==CLIP_LIMIT && clip_calls==before+1);
        }
    }
    {
        unsigned before=clip_calls;
        clip_limit=0;
        box[5]++;
        view[0x288/4]++;
        clip_first=1;
        clip_box(view,box,0,1);
        clip_box(view,box,0,1);
        assert(clip_moving && prep.bypassed==2 && clip_calls==before+2);
        clip_first=1;
        prep_box(view,0,box,0);
        prep_box(view,0,box,0);
        assert(!clip_moving && clip_calls==before+3);
        view[0x300/4]++;
        clip_first=1;
        prep_box(view,0,box,0);
        assert(clip_moving && clip_calls==before+4);
        clip_moving=0;
    }
    puts("World2 shadow clipping OK");
    clip_emit=NULL;
    clip_failed=0;
    prep_fn[0]=NULL;
    memset(clip_table,0,sizeof clip_table);
    memset(&prep,0,sizeof prep);
}

static void check_stream(void)
{
    void *table[83]={0}, **vt=table, *data=NULL;
    unsigned src=13,dst=0;
    LONGLONG save=now;
    table[11]=test_lock; table[12]=test_unlock; table[82]=test_draw;
    stream_copy_fn=test_copy; stream_matrix_fn=test_matrix; stream_setup_fn=test_setup;
    assert(stream_copy(&dst,&src,4)==&dst && dst==13 && !stream.meshes);
    stream_owner=GetCurrentThreadId();
    assert(stream_setup(&vt,0,1,2,3,4,5,6,7)==28);
    assert(!stream_lock(&vt,1,17,&data,2) && data==&vt);
    stream_copy(&dst,&src,4);
    now+=4;
    assert(stream_matrix(&vt,0)==&vt);
    assert(!stream_unlock(&vt));
    assert(stream_draw(&vt,4,-1,1,20,4,6)==12);
    assert(!stream.invalid && !stream.phase && stream.meshes==1 && stream.batches==1);
    assert(stream.bytes==4 && stream.vertices==20 && stream.triangles==6);
    assert(stream.setup==2 && stream.fill==8 && stream.copy==3 && stream.pack==4);
    assert(stream.submit==5 && stream.draw==7);
    stream_unlock(&vt);
    assert(stream.invalid);
    stream_owner=0;
    stream_copy_fn=NULL; stream_matrix_fn=NULL; stream_setup_fn=NULL;
    memset(&stream,0,sizeof stream);
    now=save;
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
static unsigned walk_item[10];
static unsigned walk_table[38];
static unsigned fake_sphere(void *p,void *d,void *box,void *out)
{
    assert(p==walk_item && d==last && box==gap_line && out==probe_mgr);
    now+=2;
    return 0x101;
}
static unsigned __attribute__((fastcall)) fake_detail(void *o,int unused,void *ray,void *hit,unsigned flag)
{
    assert(o==walk_item && ray==last && hit==probe_mgr && flag==13);
    now+=4;
    return 3;
}
static void __attribute__((fastcall)) fake_list(void *q,int unused,void *node,unsigned flag)
{
    assert(q==last && node==gap_line && flag==7);
    assert(sphere_probe(walk_item,q,node,probe_mgr)==0x101);
    assert(detail_probe(walk_item,0,q,probe_mgr,13)==3);
}
static unsigned __attribute__((fastcall)) fake_walk(void *tree,int unused,void *q,unsigned i,unsigned level,unsigned flag)
{
    assert(tree==probe_mgr && i==19 && level==3);
    now+=1;
    list_probe(q,0,gap_line,flag);
    return 12;
}
static unsigned inverse_calls;
static void __attribute__((fastcall)) fake_inverse(unsigned *p)
{
    ++inverse_calls;
    p[15]^=1;
    now+=3;
}

static void check_inverse(FILE *f)
{
    static char image[0x1D700];
    unsigned a[16]={0}, b[16]={0};
    InverseEntry *e=&inverse_table[inverse_slot(a)];
    assert(!fseek(f,0,SEEK_SET) && fread(image,1,sizeof image,f)==sizeof image);
    image[0x1D6EF]^=1;
    assert(!inverse_attach(image,1));
    image[0x1D6EF]^=1;
    deny_write=1;
    assert(!inverse_attach(image,1));
    deny_write=0;
    assert(inverse_attach(image,1) && !inverse_attach(image,1));
    inverse_original=fake_inverse;
    inverse_cached(a);
    inverse_cached(b);
    assert(inverse_calls==1 && a[15]==1 && !memcmp(a,b,64));
    b[15]=0;
    b[7]=0x80000000u;
    assert(inverse_slot(a)==inverse_slot(b));
    inverse_cached(b);
    assert(inverse_calls==2 && b[15]==1);
    e->control^=0x400;
    b[15]=0;
    inverse_cached(b);
    assert(inverse_calls==3);
    b[15]=0;
    active_sampling=inverse_owner;
    inverse_cached(b);
    assert(inverse_calls==4 && inverse_stats.hits==1 && !inverse_failed);
    active_sampling=0;
    inverse_report(stdout,1.0);
    assert(!inverse_failed && inverse_table==inverse_live && inverse_stats.count==1);
    active_sampling=inverse_owner;
    b[15]=0;
    e->output[2]=1;
    inverse_cached(b);
    assert(inverse_failed && inverse_stats.mismatch==1 && !b[2]);
    active_sampling=0;
    inverse_failed=0;
    b[2]=0x7f800000;
    inverse_cached(b);
    assert(!e->control);
    inverse_original=NULL;
    memset(&inverse_stats,0,sizeof inverse_stats);
    puts("World2 inverse OK");
}

static void check_walk(FILE *f)
{
    static char image[0x26200];
    WalkStats *s=&walk_stats[2];
    unsigned obj[103]={0}, fields[6]={0,1,2,3,4,5};
    assert(!walk_match(0x31D9E4,0x15320,fields,obj));
    obj[102]=5;
    assert(walk_match(0x31D9E4,0x15320,fields,obj));
    assert(!walk_match(0x31D9D8,0x15320,fields,obj));
    obj[102]=2;
    assert(walk_match(0x31D9D8,0x15320,fields,obj));
    assert(!walk_match(0,0x15320,fields,obj) && !walk_match(0x31D9D8,0,fields,obj));
    obj[90]=32;
    assert(!walk_match(0x31D9D8,0x15320,fields,obj));
    assert(!fseek(f,0,SEEK_SET) && fread(image,1,sizeof image,f)==sizeof image);
    image[0x2555D]^=1;
    assert(!walk_attach(image,1,1));
    image[0x2555D]^=1;
    deny_write=1;
    assert(!walk_attach(image,1,1));
    deny_write=0;
    assert(walk_attach(image,1,1) && !walk_attach(image,1,1));
    {
        unsigned vt[42]={0}, part[4]={0}, *ray[7]={0}, callback=0xE1A60;
        static unsigned tables[(0xCAAB8-0xC9760)/4+9];
        walk_logic=mock_logic=(unsigned)&callback-0x31D9D8;
        callback+=mock_logic;
        walk_world=(unsigned)tables-0xC9760;
        tables[37]=walk_world+0x15320;
        tables[41]=walk_world+0x17130;
        tables[(0xCAAB8-0xC9760)/4+8]=walk_world+0x1D620;
        obj[0]=(unsigned)tables;
        obj[9]=(unsigned)part;
        part[0]=walk_world+0xCAAB8;
        fields[0]=(unsigned)&callback;
        ray[6]=fields;
        assert(!walk_excluded(obj,ray));
        obj[90]=0;
        assert(walk_excluded(obj,ray) && !detail_fast(obj,0,ray,NULL,0));
        part[3]=1;
        assert(!walk_excluded(obj,ray));
        part[3]=0;
        ++callback;
        assert(!walk_excluded(obj,ray));
        --callback;
        obj[0]=(unsigned)vt;
        assert(!walk_excluded(obj,ray));
        walk_logic=mock_logic=0;
        walk_world=(unsigned)image;
    }
    walk_fn=fake_walk; list_fn=fake_list; detail_fn=fake_detail; sphere_fn=fake_sphere;
    walk_item[0]=(unsigned)walk_table;
    memset(last,0,32);
    active_probe.invalid=0;
    active_sampling=GetCurrentThreadId();
    active_probe.scope=2;
    assert(walk_probe(probe_mgr,0,last,19,3,7)==12 && !walk_current);
    assert(s->walks==1 && s->lists==1 && s->spheres==1 && s->hits==1);
    assert(s->details==1 && s->missing==1 && s->total==7 && s->objects==6 && s->exact==4);
    active_sampling=active_probe.scope=0;
    assert(walk_probe(probe_mgr,0,last,19,3,7)==12 && s->walks==1);
    walk_fn=NULL;
    assert(!fseek(f,0,SEEK_SET) && fread(image,1,sizeof image,f)==sizeof image);
    assert(walk_attach(image,0,1));
    {
        unsigned delta;
        memcpy(&delta,image+0x254E3,4);
        assert(delta+0x254E7==0x245A0);
        memcpy(&delta,image+0x2555D,4);
        assert(delta+(unsigned)(image+0x25561)==(unsigned)detail_fast);
    }
    walk_ready=0;
    walk_fn=NULL; list_fn=NULL; detail_fn=NULL; sphere_fn=NULL;
}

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
    if (backend == &perf_backends[0]) { check_scene(f); check_walk(f); check_inverse(f); }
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

static int __attribute__((fastcall)) force_descend(float *query,int unused,unsigned *node)
{
    return 2;
}
static void check_bounds(void)
{
    static char image[0x25920];
    char *site=image+0x25906;
    unsigned delta;
    float tree[11]={-10,10}, rec[18]={2,12,2,12,5}, query[27]={0};
    unsigned node[4]={(unsigned)tree,0,0,0};
    int i, quadrant;
    *(float **)(tree+10)=rec;
    assert(bounds_candidate(query,node)==-1);
    node[3]=3;
    assert(bounds_candidate(query,node)==0);
    query[15]=-1;
    assert(bounds_candidate(query,node)==0);
    bounds_capture(query,node,0);
    query[15]=query[16]=1;
    assert(bounds_candidate(query,node)==-1);
    query[12]=query[13]=7;
    assert(bounds_candidate(query,node)==-1);
    query[12]=query[13]=12;
    assert(bounds_candidate(query,node)==-1);
    query[14]=10;
    assert(bounds_candidate(query,node)==-1);
    rec[1]=100;
    assert(bounds_fast(bounds_samples[0].query,0,bounds_samples[0].node)==0);
    bounds_count=0;
    for (quadrant=0;quadrant<4;++quadrant) {
        node[3]=quadrant;
        for (i=0;i<8192;++i) {
            int outside;
            float dx,dy;
            query[12]=(i%256-64)*0.25f;
            query[13]=((i*37)%256-64)*0.25f;
            query[15]=(i&1024) ? 0 : (i&256) ? 1 : -1;
            query[16]=(i&2048) ? -0.0f : (i&512) ? 1 : -1;
            dx=query[12]-rec[quadrant&1];
            dy=query[13]-rec[2+(quadrant>>1)];
            outside=(dx>5.125f && query[15]>=0) || (dx< -5.125f && query[15]<=0) ||
                    (dy>5.125f && query[16]>=0) || (dy< -5.125f && query[16]<=0);
            assert(bounds_candidate(query,node)==(outside ? 0 : -1));
        }
    }
    query[12]=500;
    query[15]=1;
    assert(bounds_candidate(query,node)==0);
    query[17]=70000;
    assert(bounds_candidate(query,node)==-1);
    assert(!bounds_attach(image,0));
    memcpy(site,"\xe8\xa5\xfa\xff\xff",5);
    deny_write=1;
    assert(!bounds_attach(image,0));
    deny_write=0;
    assert(bounds_attach(image,0) && !bounds_attach(image,1));
    memcpy(&delta,site+1,4);
    assert((unsigned)(site+5)+delta==(unsigned)bounds_fast);
    bounds_original=force_descend;
    assert(bounds_fast(query,0,node)==2);
    query[17]=0;
    assert(bounds_compare(query,0,node)==0);
    active_sampling=GetCurrentThreadId();
    assert(bounds_compare(query,0,node)==2 && bounds_failed && bounds_disagree==1);
    active_sampling=0;
    assert(bounds_compare(query,0,node)==2);
    bounds_failed=bounds_disagree=bounds_calls=bounds_count=bounds_out=0;
    bounds_original=NULL;
}
/* Test both ways, a collision and each bit of the 256-byte geometric key.
 * No x87 conversion of negative zero, denormals or NaN payloads is allowed. */
#ifdef WTO_CPP
static void check_clip_probe(void)
{
    unsigned raw[17]={0}, data[55]={0}, *box=raw+1, *view=data+1;
    ClipSet *set, *a, *b;
    unsigned i, way;
    box[13]=0x80000000u;
    box[14]=0x7fc0beefu;
    box[15]=1;
    set=clip_table+clip_slot(box);
    for (way=0;way<2;way++) {
        ClipEntry *expected=&set->entries[way];
        memset(set,0,sizeof *set);
        memcpy(expected->box,box,64);
        expected->control=63;
        set->entries[1-way]=*expected;
        set->entries[1-way].box[0]=42;
        assert(clip_probe(clip_table,63,box,(char *)view,&a)==expected && a==set);
        assert(!clip_probe(clip_table,63^0x400,box,(char *)view,&a) && a==set);
        for (i=0;i<64*32;i++) {
            unsigned k=i/32;
            unsigned *word=k<16 ? box+k : view+(k-16)+(k>=40 ? 6 : 0);
            *word^=1u<<(i%32);
            assert(!clip_scalar(clip_table,63,box,(char *)view,&a));
            assert(!clip_probe(clip_table,63,box,(char *)view,&b) && a==b);
            *word^=1u<<(i%32);
        }
    }
    memset(set,0,sizeof *set);
    puts("Shadow cache SSE2 exact keys OK");
}
#endif

/* Compare the optimized and scalar paths on unaligned addresses. */
static void check_geometry(void)
{
#ifdef WTO_CPP
    static InverseEntry reference[INVERSE_SLOTS], candidate[INVERSE_SLOTS];
    unsigned a[18], b[18], view[56]={0}, planes[26]={0}, corners[26]={0};
    unsigned i, j;
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) return;
    check_clip_probe();
    for (i=0;i<48*32;i++) {
        unsigned n=1+i/32+(i>=24*32 ? 6 : 0);
        view[n]=1u<<(i%32);
        assert(!same_frustum_sse2(planes+1,corners+1,(char *)(view+1)));
        view[n]=0;
    }
    assert(same_frustum_sse2(planes+1,corners+1,(char *)(view+1)));
    for (i=0;i<512;i++) {
        unsigned slot;
        InverseEntry *r,*c;
        memset(a,0,sizeof a);
        a[0]=a[17]=0x12345678;
        a[1+i/32]=1u<<(i%32);
        slot=inverse_slot(a+1);
        assert(slot<INVERSE_SLOTS);
        memset(reference+slot,0,sizeof *reference);
        reference[slot].control=63;
        candidate[slot]=reference[slot];
        for (j=0;j<3;j++) {
            memcpy(b,a,sizeof a);
            r=inverse_scalar(reference,a+1,63,j==1);
            c=inverse_probe(candidate,b+1,63,j==1);
            assert(!memcmp(a,b,sizeof a) && !memcmp(reference+slot,candidate+slot,sizeof *c));
            if (!j) {
                assert(r==reference+slot && c==candidate+slot);
                r->control=c->control=63;
                r->output[15]=c->output[15]=42;
            } else {
                assert(!r && !c);
                if (j==2) assert(a[16]==42);
            }
        }
    }
    puts("Geometry SSE2 exact keys OK");
#endif
}

static unsigned __attribute__((fastcall)) fake_tail(void *p,int unused,unsigned arg)
{
    assert(p==last && arg==0xf0123456u);
    now+=4;
    return ~arg;
}

static void check_tail(void)
{
    int i;
    LONGLONG saved=now;
    now=10;
    tail_ready=1;
    perf_phase_owner=GetCurrentThreadId();
    perf_phase.valid=2;
    for (i=0;i<8;i++) {
        tail_fn[i]=fake_tail;
        assert(tail_sites[i].hook(last,0,0xf0123456u)==~0xf0123456u);
        now+=i+1;
    }
    assert(tail_step.count==8);
    tail_log(&tail_step,10,now,1);
    assert(strstr(last,"gap80=1.000") && strstr(last,"gap68=6.000") &&
           strstr(last,"gapa0=7.000") && strstr(last,"rest=22.000"));
#ifdef WTO_CPP
    {
        extern int check_gap68_log(Gap68 *,const char *);
        gap68_ready=check_gap68_log(&tail_step.gap,NULL);
        tail_log(&tail_step,10,now,1);
        assert(check_gap68_log(&tail_step.gap,last));
        gap68_ready=0;
    }
#endif
    last[0]=0;
    tail_log(&tail_step,11,now,1);
    assert(!last[0]);
    tail_step.count=0;
    tail_sites[1].hook(last,0,0xf0123456u);
    assert(tail_step.count==-1);
    tail_ready=perf_phase_owner=perf_phase.valid=0;
    memset(&tail_step,0,sizeof tail_step);
    memset(tail_fn,0,sizeof tail_fn);
    now=saved;
}

#ifdef WTO_CPP
static void check_frame_limits(void)
{
    static double a[8192], b[8192], heap[411];
    unsigned n,i,seed=1;
    char actual[13],ref[13];
    for (n=0;n<=8192;n=n<128?n+1:n*2) {
        double p,m;
        for (i=0;i<n;++i) {
            seed=seed*1664525u+1013904223u;
            a[i]=b[i]=(seed%997)*0.03125;
        }
        heap[n/20+1]=-2;
        frame_limits(a,n,heap,&p,&m);
        assert(heap[n/20+1]==-2 && !memcmp(a,b,n*sizeof(double)));
        qsort(b,n,sizeof(double),perf_compare);
        assert(p==(n?b[(95*n+99)/100-1]:-1) && m==(n?b[n-1]:-1));
    }
    for (i=0;i<10000;i++) {
        unsigned x=i==0?0:i==1?~0u:i*78299u;
        *frame_digits(actual,x)=0;
        sprintf(ref," %u",x);
        assert(!strcmp(actual,ref));
    }
}
#endif

#include "active_perf.inc"
#include "draw_perf.inc"

int main(int argc, char **argv)
{
    int i;
    unsigned src[132], out[70], *end, j, add;
    check_tail();
#ifdef WTO_CPP
    check_frame_limits();
#endif
    perf_frequency=1000;
    perf_map=pacing_enabled=1;
    perf_phase_owner=GetCurrentThreadId();
    perf_phase.valid=2;
    perf_phase.ai_begin.QuadPart=20;
    perf_phase.ai_end.QuadPart=30;
    perf_phase.vis_begin.QuadPart=90;
    perf_phase.vis_end.QuadPart=95;
    perf_finish(10,110,1);
    perf_finish(10,100,1);
    perf_finish(25,190,1);
    assert(perf_windows[0].peak.total==100 && perf_windows[0].peak.before==10 &&
           perf_windows[0].peak.ai==10 && perf_windows[0].peak.active==60 &&
           perf_windows[0].peak.visibility==5 && perf_windows[0].peak.after==15);
    memset(&perf_phase,0,sizeof perf_phase);
    memset(perf_windows,0,sizeof perf_windows);
    memset(&pacing_frame,0,sizeof pacing_frame);
    perf_frequency=perf_map=pacing_enabled=perf_phase_owner=0;
    check_geometry();
    test_active_perf();
    test_draw_perf();
    if (IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) check_bounds();
    for (j=0; j<132; ++j) src[j] = j < 65 ? j * 13u : j * 178431u;
    for (i=0; i<=64 && IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE); ++i) {
        end = out+1;
        add = (i&1) ? 250 : 0xffff1234u;
        memset(out,0xcc,sizeof out);
        assert(pack_indices(src+1,&end,i,add) == src+1+2*i);
        assert(end == out+1+i && *end == 0xcccccccc && out[0] == 0xcccccccc);
        stream_owner=GetCurrentThreadId();
        stream.meshes=1;
        stream.checked=0;
        end=out+1;
        assert(checked_indices(src+1,&end,i,add)==src+1+2*i);
        assert(!index_failed && stream.checked==i && end==out+1+i);
        index_failed=1;
        end=out+1;
        assert(checked_indices(src+1,&end,i,add)==src+1+2*i && end==out+1+i);
        index_failed=0;
        stream_owner=0;
        memset(&stream,0,sizeof stream);
        for (j=0; j<i; ++j)
            assert(out[j+1] == ((src[1+2*j]+add) | ((src[2+2*j]+add)<<16)));
    }
    assert(sizeof(void *) == 4);
    assert(!strcmp(perf_backends[0].module, "world2.dll"));
    if (argc > 1) {
        check_step_signature(argv[1]);
        check_stream();
        check_edges();
        check_clip();
        check_renderer(argv[1], &perf_backends[0]);
        check_renderer(argv[1], &perf_backends[1]);
    }
    perf_frequency = 1000;
    {
        static PerfWindow w;
        pacing_mark(&w, 1, 100, 101, 0, 0);
        perf_last = 100;
        pacing_mark(&w, 1, 104, 120, 1, 0);
        pacing_mark(&w, 1, 125, 160, 1, 0);
        pacing_mark(&w, 1, 240, 241, 0, 180);
        assert(w.slow.calls == 1 && w.slow.total == 140 &&
               w.slow_sim.total == 51 && w.slow_scene.total == 60);
        perf_last = 240;
        pacing_mark(&w, 1, 340, 341, 0, 290);
        perf_last = 340;
        pacing_mark(&w, 2, 350, 370, 1, 0);
        pacing_mark(&w, 1, 500, 501, 0, 400);
        perf_last = 500;
        pacing_mark(&w, 1, 510, 550, 1, 0);
        pacing_mark(&w, 1, 640, 641, 0, 540);
        assert(w.slow.calls == 1);
        perf_last = 0;
        pacing_frame.tid = 0;
    }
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
