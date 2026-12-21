/* The retail game uses Galileo.World2, not the separate render.dll on disk.
 * The main window's vtable at 100CCA68 has Present at +84. Ignore the
 * secondary swap chain (100CCB94). Only monitor the game's own wrapper. */
typedef struct {
    const char *module, *hash;
    unsigned method, slot;
} PerfBackend;
static const PerfBackend perf_backends[] = {
    { "world2.dll", "43c38e640d794807c02e7a650d1def5b", 0x5BAD0, 0xCCAEC },
    { "render.dll", "64c7c3b5d38a1abee39bae9b0fabf9d8", 0x2A80, 0x63B44 }
};
#define PERF_MAX_SAMPLES 8192
#define PERF_SECONDS     10
#define PERF_STEP_CALL 0x101A31CCu
#define PERF_STEP_FN   0x1019FA40u
#define PERF_AI_CALL   0x1019FB50u
#define PERF_AI_FN     0x1017C660u
#define PERF_LIST_CALL 0x1019FB81u
#define PERF_LIST_FN   0x100D8330u
#define PERF_VIS_CALL  0x1019FBA1u
#define PERF_VIS_FN    0x100C8210u
static int fix_call(unsigned site, unsigned target, void *hook);
typedef int (__attribute__((fastcall)) *perf_present_fn)(void *);
typedef void (__attribute__((fastcall)) *perf_step_fn)(void *, int, int);
typedef struct { int calls; double total, peak; } PerfDuration;
#include "frame_gaps.inc"
typedef void (__attribute__((fastcall)) *perf_phase_fn)(void *, int, int *);
static perf_phase_fn perf_ai_original, perf_visibility_original;
static perf_step_fn perf_lists_original;
static volatile LONG perf_phase_owner;
static struct {
    LARGE_INTEGER ai_begin, ai_end, vis_begin, vis_end;
    LARGE_INTEGER lists;
    int valid;
} perf_phase;
#include "sim_tail.inc"
#ifdef WTO_CPP
void frame_limits(const double *, unsigned, double *, double *, double *);
char *frame_digits(char *, unsigned);
#endif
typedef struct {
    int count, overflow;
    PerfDuration step, present, ai, active, visibility, manager, lists;
    struct {
        LONGLONG total, before, ai, active, visibility, after, tail_begin;
        SimTail tail;
    } peak;
#ifdef WTO_CPP
    TailStats calls;
    EventTiming navigation;
#endif
    FrameGaps gaps;
    PerfDuration slow, slow_sim, slow_scene;
    double ms[PERF_MAX_SAMPLES];
} PerfWindow;
static PerfWindow perf_windows[2];
#ifdef WTO_CPP
static EventTiming nav_step;
static int nav_ready;
static LONGLONG nav_clock(void)
{
    LARGE_INTEGER stamp;
    return perf_phase_owner==(LONG)GetCurrentThreadId() && QueryPerformanceCounter(&stamp) ? stamp.QuadPart : 0;
}
static int nav_attach(void)
{
    unsigned char *a=logic_addr(0x1011EEF0), *b=logic_addr(0x1011EF49);
    unsigned char *fn=logic_addr(0x102B0FA6);
    if (!readable(a,12) || !readable(b,12) || !readable(fn,6) ||
        fn[0]!=0xff || fn[1]!=0x25 || *(unsigned *)(fn+2)!=(unsigned)logic_addr(0x1030D33C) ||
        !nav_prepare(a,b,(NavUpdate)fn,&nav_step,nav_clock)) return 0;
    return fix_call(0x1011EEF0,0x102B0FA6,nav_update) &&
           fix_call(0x1011EF49,0x102B0FA6,nav_update);
}
#endif
static int perf_index, perf_map;
static LONGLONG perf_frequency, perf_start, perf_last, perf_heartbeat, perf_reset;
static volatile LONG perf_busy;
static DWORD perf_lua_thread;
static perf_present_fn perf_original;
static perf_step_fn perf_step_original;

/* game.dll 1004C937 calls the World2 scene method (+10) with a pointer
 * to its frame argument. Mark only Present nested in that same call and
 * thread. Early returns without a swap cannot leak a mark to another frame. */
#define PERF_SCENE_METHOD 0x4CD10u
#define PERF_SCENE_SLOT   0xCC298u
static perf_phase_fn perf_scene_original;
static volatile LONG perf_scene_owner;
static SceneTimeline perf_timeline;
#include "scene_parts.inc"
#include "active_sample.inc"

static void __attribute__((fastcall)) perf_scene(void *world, int unused, int *frame)
{
    LONG tid = (LONG)GetCurrentThreadId();
    LONG owner = InterlockedCompareExchange(&perf_scene_owner, tid, 0);
    if (!owner) {
        LARGE_INTEGER start;
        perf_timeline.start = QueryPerformanceCounter(&start) ? start.QuadPart : 0;
        perf_timeline.marks = 0;
    }
    if (owner == tid) perf_timeline.start = 0;
    perf_scene_original(world, 0, frame);
    if (!owner) InterlockedExchange(&perf_scene_owner, 0);
}

/* Accessed under a nonblocking gate. After 2 s without simulation, stop
 * recording. A new map or a resumed simulation starts with a fresh baseline. */
static void perf_record(LONGLONG now)
{
    PerfWindow *w = &perf_windows[perf_index];
    if (!perf_map || now - perf_heartbeat > 2 * perf_frequency) return;
    if (perf_last && now > perf_last) {
        if (w->count < PERF_MAX_SAMPLES)
            w->ms[w->count++] = (double)(now - perf_last) * 1000.0 / perf_frequency;
        else w->overflow = 1;
    }
    perf_last = now;
}

/* The world constructor binds AiAgentMgrFacet (+B8), ActiveMgrFacet (+6C)
 * and VisibilityMgrFacet (+5C). Both direct calls pass &dt and return with
 * ret 4. Split the intervening virtual update and 100D8330 without
 * touching object vtables. Detailed loop sampling is benchmark-only. */
static void __attribute__((fastcall)) perf_ai(void *mgr, int unused, int *dt)
{
    int measure = perf_phase_owner == (LONG)GetCurrentThreadId() &&
                  QueryPerformanceCounter(&perf_phase.ai_begin);
    perf_ai_original(mgr, 0, dt);
    if (measure && QueryPerformanceCounter(&perf_phase.ai_end)) {
        perf_phase.lists.QuadPart = -1;
        perf_phase.valid = 1;
        if (active_timer) active_begin();
    }
}

/* 100D8330 receives dt by value and passes its address to both lists.
 * A single timestamp per step suffices. Reject duplicate boundaries. */
static void __attribute__((fastcall)) perf_lists(void *mgr, int unused, int dt)
{
    if (perf_phase_owner == (LONG)GetCurrentThreadId() && perf_phase.valid == 1) {
        if (perf_phase.lists.QuadPart != -1 || !QueryPerformanceCounter(&perf_phase.lists))
            perf_phase.lists.QuadPart = -2;
        if (active_sampling) {
            active_sampling = 0;
            active_pending = 1;
        }
    }
    perf_lists_original(mgr, 0, dt);
}

static void __attribute__((fastcall)) perf_visibility(void *mgr, int unused, int *dt)
{
    int measure = perf_phase_owner == (LONG)GetCurrentThreadId() && perf_phase.valid == 1 &&
                  QueryPerformanceCounter(&perf_phase.vis_begin);
    perf_visibility_original(mgr, 0, dt);
    if (measure && QueryPerformanceCounter(&perf_phase.vis_end))
        perf_phase.valid = 2;
}

static void perf_add_duration(PerfDuration *d, LONGLONG ticks)
{
    double ms = (double)ticks * 1000.0 / perf_frequency;
    ++d->calls;
    d->total += ms;
    if (ms > d->peak) d->peak = ms;
}

/* For slow frames, pair complete simulation calls with the current
 * World2 scene. Reject cross-thread calls, resets and overlapping spans. */
static struct {
    DWORD tid;
    LONGLONG start, end, sim;
} pacing_frame;
static int pacing_enabled;

static void pacing_mark(PerfWindow *w, DWORD tid, LONGLONG begin, LONGLONG end,
                        int step, LONGLONG scene)
{
    if (pacing_frame.tid != tid || pacing_frame.start != perf_last ||
        begin < pacing_frame.end || end < begin) pacing_frame.tid = 0;
    if (step) {
        pacing_frame.sim += end - begin;
    } else {
        if (pacing_frame.tid && perf_last && begin - perf_last > perf_frequency / 10 &&
            pacing_frame.end <= scene && scene <= begin) {
            perf_add_duration(&w->slow, begin - perf_last);
            perf_add_duration(&w->slow_sim, pacing_frame.sim);
            perf_add_duration(&w->slow_scene, begin - scene);
        }
        pacing_frame.tid = tid;
        pacing_frame.start = begin;
        pacing_frame.sim = 0;
    }
    pacing_frame.end = end;
}

/* Attribute a complete call to the window in which it finishes. Drop calls
 * spanning a pause or map change. Do not hold the gate during game code. */
static void perf_finish(LONGLONG begin, LONGLONG end, int step)
{
    if (end < begin || InterlockedCompareExchange(&perf_busy, 1, 0)) return;
    if (perf_map && begin >= perf_reset && end - perf_heartbeat <= 2 * perf_frequency) {
        PerfWindow *w = &perf_windows[perf_index];
        SceneTimeline *scene = !step && perf_scene_owner == (LONG)GetCurrentThreadId()
                               ? &perf_timeline : 0;
        frame_gap_record(&w->gaps, begin, end, step, perf_frequency, scene);
        if (pacing_enabled)
            pacing_mark(w, GetCurrentThreadId(), begin, end, step, scene ? scene->start : 0);
        if (!step) perf_record(begin);
        perf_add_duration(step ? &w->step : &w->present, end - begin);
#ifdef WTO_CPP
        if (step && nav_ready && perf_phase_owner==(LONG)GetCurrentThreadId() &&
            !nav_step.busy && nav_step.total<=end-begin) {
            w->navigation.count+=nav_step.count;
            w->navigation.total+=nav_step.total;
            if (nav_step.peak>w->navigation.peak) w->navigation.peak=nav_step.peak;
        }
#endif
        if (step && perf_phase_owner == (LONG)GetCurrentThreadId() && perf_phase.valid == 2) {
            LONGLONG a = perf_phase.ai_begin.QuadPart, b = perf_phase.ai_end.QuadPart;
            LONGLONG c = perf_phase.vis_begin.QuadPart, d = perf_phase.vis_end.QuadPart;
            if (begin <= a && a <= b && b <= c && c <= d && d <= end) {
#ifdef WTO_CPP
                if (gap68_ready && tail_step.count==8 && tail_step.stop[5]>=d && tail_step.stop[6]<=end)
                    gap68_record(&w->calls,&tail_step.gap,tail_step.start[6]-tail_step.stop[5],
                                 tail_step.stop[6]-tail_step.start[6],w->step.calls);
#endif
                if (pacing_enabled && end - begin > w->peak.total) {
                    w->peak.total = end - begin;
                    w->peak.before = a - begin;
                    w->peak.ai = b - a;
                    w->peak.active = c - b;
                    w->peak.visibility = d - c;
                    w->peak.after = end - d;
                    w->peak.tail_begin = d;
                    w->peak.tail = tail_step;
                }
                perf_add_duration(&w->ai, b - a);
                perf_add_duration(&w->active, c - b);
                perf_add_duration(&w->visibility, d - c);
                if (b <= perf_phase.lists.QuadPart && perf_phase.lists.QuadPart <= c) {
                    perf_add_duration(&w->manager, perf_phase.lists.QuadPart - b);
                    perf_add_duration(&w->lists, c - perf_phase.lists.QuadPart);
                }
            }
        }
    }
    InterlockedExchange(&perf_busy, 0);
}

static int __attribute__((fastcall)) perf_present(void *device)
{
    LARGE_INTEGER begin, end;
    int measure = QueryPerformanceCounter(&begin);
    int result = perf_original(device);
    if (measure && QueryPerformanceCounter(&end)) perf_finish(begin.QuadPart, end.QuadPart, 0);
    return result;
}

/* The sole direct call in logic.dll 101A31A0. The game loop 1004C240
 * can run several such steps before displaying a single frame. */
static void __attribute__((fastcall)) perf_step(void *world, int unused, int dt)
{
    LARGE_INTEGER begin, end;
    int measure = dt > 0 && QueryPerformanceCounter(&begin);
    LONG tid = (LONG)GetCurrentThreadId();
    LONG owner = measure ? InterlockedCompareExchange(&perf_phase_owner, tid, 0) : -1;
    if (measure && (!owner || owner == tid)) perf_phase.valid = 0;
    if (!owner && tail_ready) tail_step.count=0;
#ifdef WTO_CPP
    if (!owner && gap68_ready) memset(&tail_step.gap,0,sizeof tail_step.gap);
    if (!owner && nav_ready) memset(&nav_step,0,sizeof nav_step);
#endif
    perf_step_original(world, 0, dt);
    if (measure && owner != tid && QueryPerformanceCounter(&end))
        perf_finish(begin.QuadPart, end.QuadPart, 1);
    if (measure && owner == tid) perf_phase.valid = 0;
    if (!owner) {
        /* Keep sample logging out of the measured list and step times. */
        if (active_pending && perf_phase.valid == 2) active_end(perf_phase.lists.QuadPart);
        active_pending = 0;
        active_sampling = 0;
        InterlockedExchange(&perf_phase_owner, 0);
    }
}

static int perf_step_signature(unsigned char *target, unsigned char *site)
{
    static const unsigned char entry[] = {0x83,0x7C,0x24,0x04,0,0x56,0x8B,0xF1,0x75,0x32};
    static const unsigned char call[] = {0x8B,0xCE,0xE8,0x6F,0xC8,0xFF,0xFF,0x5E,0xC2,4,0};
    return readable(target, sizeof entry) && !memcmp(target, entry, sizeof entry) &&
           readable(site - 2, sizeof call) && !memcmp(site - 2, call, sizeof call);
}

static int perf_phase_signature(unsigned char *ai, unsigned char *vis, unsigned char *site)
{
    /* Skip the relocated exception-handler addresses at entry +3. */
    static const unsigned char ai_call[] = {0x8D,0x4C,0x24,8,0x51,0x8B,0xC8,0xE8,0x0B,0xCB,0xFD,0xFF,0x8B,0x46,0x6C};
    static const unsigned char vis_call[] = {0x8D,0x54,0x24,8,0x52,0x8B,0xC8,0xE8,0x6A,0x86,0xF2,0xFF,0x8B,0x46,0x60};
    static const unsigned char entry[] = {0x6A,0xFF,0x68}, ret[] = {0xC2,4,0};
    return readable(ai, 0xFA) && readable(vis, 0x399) &&
           !memcmp(ai, entry, sizeof entry) && !memcmp(vis, entry, sizeof entry) &&
           !memcmp(ai + 0xF7, ret, sizeof ret) && !memcmp(vis + 0x396, ret, sizeof ret) &&
           readable(site - 7, PERF_VIS_CALL - PERF_AI_CALL + sizeof vis_call) &&
           !memcmp(site - 7, ai_call, sizeof ai_call) &&
           !memcmp(site - 7 + (PERF_VIS_CALL - PERF_AI_CALL), vis_call, sizeof vis_call);
}

static int perf_lists_signature(unsigned char *target, unsigned char *site)
{
    static const unsigned char entry[] = {0x56,0x57,0x8B,0xF9,0x8B,0x37,0x3B,0x77,4};
    static const unsigned char tail[] = {0x5F,0x5E,0xC2,4,0};
    static const unsigned char call[] = {0xFF,0xD2,0x51,0x8B,0x4C,0x24,0x0C,0x8B,0xC4,0x89,8,
                                         0x8B,0x4E,0x30,0xE8,0xAA,0x87,0xF3,0xFF,0x8B,0x46,0x5C};
    return readable(target, 0x4B) && !memcmp(target, entry, sizeof entry) &&
           !memcmp(target + 0x46, tail, sizeof tail) &&
           readable(site - 14, sizeof call) && !memcmp(site - 14, call, sizeof call);
}

static int perf_compare(const void *a, const void *b)
{
    double d = *(const double *)a - *(const double *)b;
    return (d > 0) - (d < 0);
}

static PerfWindow *perf_window(int map, int ms, LONGLONG now)
{
    PerfWindow *done = 0;
    if (ms <= 0 || map != perf_map || now < perf_heartbeat ||
        now - perf_heartbeat > 2 * perf_frequency) {
        perf_map = ms > 0 ? map : 0;
        perf_last = 0;
        perf_start = perf_reset = now;
        frame_gap_reset();
        pacing_frame.tid = 0;
    } else if (now - perf_start >= PERF_SECONDS * perf_frequency) {
        done = &perf_windows[perf_index];
        perf_index ^= 1;
        perf_start = now;
    } else {
        perf_heartbeat = now;
        return 0;
    }
    perf_heartbeat = now;
    perf_windows[perf_index].count = perf_windows[perf_index].overflow = 0;
    memset(&perf_windows[perf_index].slow, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].slow_sim, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].slow_scene, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].peak, 0, sizeof perf_windows[0].peak);
#ifdef WTO_CPP
    memset(&perf_windows[perf_index].calls,0,sizeof(TailStats));
    memset(&perf_windows[perf_index].navigation,0,sizeof(EventTiming));
#endif
    memset(&perf_windows[perf_index].step, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].present, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].ai, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].active, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].manager, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].lists, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].visibility, 0, sizeof(PerfDuration));
    memset(&perf_windows[perf_index].gaps, 0, sizeof(FrameGaps));
    return done;
}

/* Game-thread heartbeat only. Present never invokes Lua, sorts or writes a
 * file. Swap buffers before gathering units so no lock spans the snapshot. */
static void battle_perf_tick(int map, int ms, double seconds)
{
    LARGE_INTEGER stamp;
    PerfWindow *w;
    static int warned;
    int i, n, units = -1, squads = -1, vehicles = -1, ok;
    LONGLONG reset;
    double sum = 0, p95 = -1, maximum = -1;
#ifdef WTO_CPP
    double heap[PERF_MAX_SAMPLES/20+1];
#endif
    if (!g_engine_ok || !perf_frequency) return;
    if (InterlockedCompareExchange(&perf_busy, 1, 0)) return;
    ok = QueryPerformanceCounter(&stamp);
    w = ok ? perf_window(map, ms, stamp.QuadPart) : 0;
    reset = perf_reset;
    InterlockedExchange(&perf_busy, 0);
    if (!w && ok && ms > 0 && reset == stamp.QuadPart) profile_baseline();
#ifdef WTO_DYN_NAMES
    if (dyn_names_thread && (w || (ok && reset==stamp.QuadPart)) && GetCurrentThreadId()==dyn_names_thread) {
        if (w) wto_logf("names: enabled=%d handle=%u base=%u lookup=%u skip_handle=%u skip_base=%u skip_lookup=%u",
            dyn_names_enabled,dyn_names_total[0],dyn_names_total[1],dyn_names_total[2],
            dyn_names_skipped[0],dyn_names_skipped[1],dyn_names_skipped[2]);
        memset(dyn_names_total,0,sizeof dyn_names_total);
        memset(dyn_names_skipped,0,sizeof dyn_names_skipped);
    }
#endif
    if (!w) return;
    if (GetCurrentThreadId() == perf_lua_thread) {
        units = active_unit_count();
        squads = g_perf_squads;
        vehicles = g_perf_vehicles;
    } else if (!warned) {
        warned = 1;
        wto_logf("perf: simulation thread differs from Lua owner, units unavailable");
    }
    n = w->count;
    if (n) {
        for (i = 0; i < n; ++i) sum += w->ms[i];
#ifdef WTO_CPP
        frame_limits(w->ms,n,heap,&p95,&maximum);
#else
        qsort(w->ms, n, sizeof(double), perf_compare);
        p95 = w->ms[(95*n+99)/100-1];
        maximum = w->ms[n-1];
#endif
    }
    wto_logf("perf: map=%d game_s=%.1f units=%d squads=%d vehicles=%d frames=%d avg_ms=%.3f p95_ms=%.3f max_ms=%.3f truncated=%d"
             " sim_ticks=%d sim_total_ms=%.3f sim_avg_ms=%.3f sim_max_ms=%.3f"
             " present_calls=%d present_total_ms=%.3f present_avg_ms=%.3f present_max_ms=%.3f"
             " ai_calls=%d ai_total_ms=%.3f active_calls=%d active_total_ms=%.3f visibility_calls=%d visibility_total_ms=%.3f"
             " active_parts_n=%d active_manager_ms=%.3f active_lists_ms=%.3f",
             map, seconds, units, squads, vehicles, n, n ? sum/n : -1.0,
             p95, maximum, w->overflow,
             w->step.calls, w->step.total, w->step.calls ? w->step.total / w->step.calls : -1.0,
             w->step.calls ? w->step.peak : -1.0, w->present.calls, w->present.total,
             w->present.calls ? w->present.total / w->present.calls : -1.0,
             w->present.calls ? w->present.peak : -1.0,
             w->ai.calls, w->ai.total, w->active.calls, w->active.total,
             w->visibility.calls, w->visibility.total, w->manager.calls, w->manager.total, w->lists.total);
    /* Keep all intervals for pooled lows. One write per completed window,
     * outside the Present hook. Each interval fits in 10 decimal digits. */
    if (pacing_enabled) {
        static char samples[PERF_MAX_SAMPLES * 11 + 1];
        char *out = samples;
        double scale = 1000.0 / perf_frequency;
        if (w->peak.total)
            wto_logf("sim_peak: map=%d game_s=%.1f total_ms=%.3f before_ms=%.3f ai_ms=%.3f active_ms=%.3f visibility_ms=%.3f after_ms=%.3f",
                     map, seconds, w->peak.total * scale, w->peak.before * scale,
                     w->peak.ai * scale, w->peak.active * scale, w->peak.visibility * scale,
                     w->peak.after * scale);
        if (w->peak.total && tail_ready)
            tail_log(&w->peak.tail,w->peak.tail_begin,w->peak.tail_begin+w->peak.after,scale);
#ifdef WTO_CPP
        if (nav_ready)
            wto_logf("navigation: steps=%d calls=%u total_ms=%.3f peak_ms=%.3f",
                w->step.calls,w->navigation.count,w->navigation.total*scale,w->navigation.peak*scale);
        if (w->calls.dc.count) {
            const CallStats *fd=&w->calls.fd, *dc=&w->calls.dc;
            wto_logf("tail_calls: fd_n=%u fd_total_ms=%.3f fd_max_ms=%.3f fd_step=%u fd_mcycles=%.4f dc_n=%u dc_total_ms=%.3f dc_max_ms=%.3f dc_step=%u dc_mcycles=%.4f logic=%08X method=%08X table=%08X",
                fd->count,fd->total*scale,fd->peak*scale,fd->step,fd->peak_cycles<0 ? -1.0 : fd->peak_cycles/1e6,
                dc->count,dc->total*scale,dc->peak*scale,dc->step,dc->peak_cycles<0 ? -1.0 : dc->peak_cycles/1e6,
                (unsigned)logic_addr(0x10000000),w->calls.method,w->calls.table);
            if (fd->count) {
                const LONGLONG *t=w->calls.parts.elapsed;
                const InnerPeak *a=&w->calls.parts.action;
                LONGLONG rest=trigger_remaining(&w->calls.parts,fd->peak);
                if (rest>=0)
                    wto_logf("trigger_parts: fd_step=%u total_ms=%.3f update=%.3f queue=%.3f list1=%.3f list2=%.3f list3=%.3f list4=%.3f extra=%.3f rest=%.3f",
                        fd->step,fd->peak*scale,t[0]*scale,t[1]*scale,t[2]*scale,t[3]*scale,
                        t[4]*scale,t[5]*scale,t[6]*scale,rest*scale);
                if (rest>=0 && (w->calls.parts.mask&2) && w->calls.parts.actions_plus_one)
                    wto_logf("trigger_id: fd_step=%u raw=%u actions=%u",fd->step,
                             w->calls.parts.raw,w->calls.parts.actions_plus_one-1);
                if (rest>=0 && (w->calls.parts.mask&2) && a->count && inner_valid(a,t[1])) {
                    wto_logf("action_peak: fd_step=%u n=%u total_ms=%.3f peak_ms=%.3f index=%u type=%u table=%08X method=%08X",
                        fd->step,a->count,a->total*scale,a->peak*scale,a->index,a->type,a->table,a->method);
                    const EventTiming *s=w->calls.parts.spawn;
                    if (event_valid(s,a->total))
                        wto_logf("spawn_cost: step=%u squad_n=%u squad_ms=%.3f squad_peak=%.3f car_n=%u car_ms=%.3f car_peak=%.3f",
                                 fd->step,s[0].count,s[0].total*scale,s[0].peak*scale,s[1].count,s[1].total*scale,s[1].peak*scale);
                }
            }
            if (dc_ready) {
                const DcParts *p=&w->calls.graveyard;
                const InnerPeak *r=p->release, *check=r+1;
                LONGLONG rest=dc_remaining(p,dc->peak);
                if (rest>=0)
                    wto_logf("dc_parts: dc_step=%u total_ms=%.3f queue1=%.3f queue2=%.3f timers=%.3f rest=%.3f n1=%d n2=%d nt=%d",
                        dc->step,dc->peak*scale,p->elapsed[0]*scale,p->elapsed[1]*scale,
                        p->elapsed[2]*scale,rest*scale,p->count[0],p->count[1],p->count[2]);
                if (rest>=0 && (r->count || check->count) && inner_valid(r,p->elapsed[0]) &&
                    inner_valid(check,p->elapsed[0]-r->total)) {
                    wto_logf("release_peak: dc_step=%u n=%u total_ms=%.3f peak_ms=%.3f table=%08X method=%08X check_n=%u check_ms=%.3f check_peak_ms=%.3f",
                        dc->step,r->count,r->total*scale,r->peak*scale,r->table,r->method,
                        check->count,check->total*scale,check->peak*scale);
                    const EventTiming *s=p->death;
                    if (event_valid(s,check->total))
                        wto_logf("death_cost: step=%u killed_n=%u killed_ms=%.3f killed_peak=%.3f burn_n=%u burn_ms=%.3f burn_peak=%.3f",
                                 dc->step,s[0].count,s[0].total*scale,s[0].peak*scale,s[1].count,s[1].total*scale,s[1].peak*scale);
                }
            }
        }
#endif
        for (i = 0; i < n; ++i) {
            unsigned us=(unsigned)(w->ms[i] * 1000.0 + 0.5);
#ifdef WTO_CPP
            out=frame_digits(out,us);
#else
            out+=sprintf(out," %u",us);
#endif
        }
        *out = 0;
        wto_logf("slow: matched=%d total_ms=%.3f sim_ms=%.3f scene_ms=%.3f",
                 w->slow.calls, w->slow.total, w->slow_sim.total, w->slow_scene.total);
        wto_logf("pacing: n=%d truncated=%d us%s", n, w->overflow, samples);
    }
    profile_resources(map, seconds, reset);
    if (units >= 0) profile_camera(map, seconds);
    frame_gap_log(&w->gaps, map, seconds);
}

static int perf_signature(char *target, const PerfBackend *backend)
{
    static const unsigned char legacy[] = {
        0x8B,0x41,0x54,0x8B,0x08,0x6A,0,0x6A,0,0x6A,0,0x6A,0,0x50,0xFF,0x51,0x44,0xC3
    };
    /* Skip the relocated exception-handler operand at method +9. The
       unconditional tail at +FF calls IDirect3DDevice9::Present and returns. */
    static const unsigned char start[] = {0x64,0xA1,0,0,0,0,0x6A,0xFF,0x68};
    static const unsigned char tail[] = {
        0x8B,0x45,0x70,0x8B,0x10,0x6A,0,0x6A,0,0x6A,0,0x6A,0,0x50,0x8B,0x42,0x44,
        0xFF,0xD0,0x8B,0x4C,0x24,0x14,0x5D,0x64,0x89,0x0D,0,0,0,0,0x83,0xC4,0x1C,0xC3
    };
    if (backend == &perf_backends[0])
        return readable(target, 0xFF + sizeof tail) && !memcmp(target, start, sizeof start) &&
               !memcmp(target + 0xFF, tail, sizeof tail);
    return backend == &perf_backends[1] && readable(target, sizeof legacy) &&
           !memcmp(target, legacy, sizeof legacy);
}

static int perf_attach(char *render, const PerfBackend *backend)
{
    char *target = render + backend->method;
    void **slot = (void **)(render + backend->slot);
    DWORD old;
    LONG previous;
    if (!perf_signature(target, backend) ||
        !readable(slot, 4) || *slot != target) return 0;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return 0;
    perf_original = (perf_present_fn)target;
    previous = InterlockedCompareExchange((LONG *)slot, (LONG)perf_present, (LONG)target);
    VirtualProtect(slot, 4, old, &old);
    return previous == (LONG)target;
}

static int perf_scene_signature(const unsigned char *target)
{
    /* The SEH address at +3 is relocated. Check stack argument, BeginScene,
     * EndScene, the window's +84 call and callee stack cleanup separately. */
    static const unsigned char arg[] = {0x8B,0x44,0x24,0x24,0x8B,0x08,0x53,0x57};
    static const unsigned char begin[] = {0x8B,0x91,0xA4,0,0,0,0x50,0xFF,0xD2};
    static const unsigned char end[] = {0x8B,0x91,0xA8,0,0,0,0x50,0xFF,0xD2};
    static const unsigned char swap[] = {0x8B,0x4E,0x10,0x8B,0x01,0x8B,0x90,0x84,0,0,0,0xFF,0xD2};
    static const unsigned char ret[] = {0x83,0xC4,0x18,0xC2,4,0};
    return readable((void *)target, 0x587) &&
           target[0] == 0x6A && target[1] == 0xFF && target[2] == 0x68 &&
           !memcmp(target + 0x51, arg, sizeof arg) &&
           !memcmp(target + 0xE0, begin, sizeof begin) &&
           !memcmp(target + 0x508, end, sizeof end) &&
           !memcmp(target + 0x55C, swap, sizeof swap) &&
           !memcmp(target + 0x581, ret, sizeof ret);
}

static int perf_attach_scene(char *render)
{
    void **slot = (void **)(render + PERF_SCENE_SLOT);
    void *target = render + PERF_SCENE_METHOD;
    DWORD old;
    LONG previous;
    if (perf_scene_original || !readable(slot, 4) || *slot != target ||
        !perf_scene_signature(target)) return 0;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &old)) return 0;
    perf_scene_original = (perf_phase_fn)target;
    previous = InterlockedCompareExchange((LONG *)slot, (LONG)perf_scene, (LONG)target);
    VirtualProtect(slot, 4, old, &old);
    if (previous != (LONG)target) perf_scene_original = 0;
    return previous == (LONG)target;
}

static void install_battle_perf(void)
{
    const PerfBackend *backend;
    char *render;
    char path[MAX_PATH], digest[33];
    LARGE_INTEGER frequency;
    DWORD length;
    unsigned i;
    if (!g_engine_ok) return;
    perf_lua_thread = GetCurrentThreadId();
    if (perf_frequency) return;
    if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0) return;
    perf_frequency = frequency.QuadPart;
    perf_step_original = (perf_step_fn)logic_addr(PERF_STEP_FN);
    pacing_enabled = shadow_benchmark(GetCommandLineA());
#ifdef WTO_DYN_NAMES
    dyn_names_thread=pacing_enabled ? perf_lua_thread : 0;
#endif
    if (pacing_enabled) wto_logf("pacing: benchmark %s", benchmark_details() ? "detailed" : "light");
    if (perf_step_signature(logic_addr(PERF_STEP_FN), logic_addr(PERF_STEP_CALL)) &&
        fix_call(PERF_STEP_CALL, PERF_STEP_FN, (void *)perf_step)) {
        wto_logf("perf: simulation step installed");
        perf_ai_original = (perf_phase_fn)logic_addr(PERF_AI_FN);
        perf_visibility_original = (perf_phase_fn)logic_addr(PERF_VIS_FN);
        if (perf_phase_signature(logic_addr(PERF_AI_FN), logic_addr(PERF_VIS_FN), logic_addr(PERF_AI_CALL)) &&
            fix_call(PERF_AI_CALL, PERF_AI_FN, (void *)perf_ai) &&
            fix_call(PERF_VIS_CALL, PERF_VIS_FN, (void *)perf_visibility)) {
            wto_logf("perf: simulation phases installed");
            if (pacing_enabled)
                wto_logf("perf: simulation tail %s",tail_attach() ? "installed" : "unavailable");
#ifdef WTO_CPP
            if (tail_ready) wto_logf("perf: gap68 %s",gap68_attach() ? "installed" : "unavailable");
            if (pacing_enabled && gap68_ready) trigger_attach();
            if (pacing_enabled && gap68_ready) dc_attach();
            if (pacing_enabled && gap68_ready && dc_ready) event_attach();
#endif
            perf_lists_original = (perf_step_fn)logic_addr(PERF_LIST_FN);
            if (perf_lists_signature(logic_addr(PERF_LIST_FN), logic_addr(PERF_LIST_CALL)) &&
                fix_call(PERF_LIST_CALL, PERF_LIST_FN, (void *)perf_lists)) {
                wto_logf("perf: active parts installed");
                if (benchmark_details()) {
#ifdef WTO_CPP
                    nav_ready=nav_attach();
                    wto_logf("perf: navigation %s",nav_ready ? "installed" : "unavailable");
#endif
                    int ok = active_attach(logic_addr(0x100D5F6E));
                    wto_logf("perf: active sampling %s", ok ? "installed" : "unavailable");
                    if (ok) wto_logf("perf: active components %s",
                        active_parts_attach(logic_addr(0x10124200)) ? "installed" : "unavailable");
                    if (ok) wto_logf("perf: AI machines %s",
                        machine_attach(logic_addr(0x100B7120),0) ? "installed" : "unavailable");
                    if (ok) wto_logf("perf: AI auxiliary %s",
                        machine_attach(logic_addr(0x100B704E),1) ? "installed" : "unavailable");
                    if (ok) ai_nested_attach();
                }
            }
            else wto_logf("perf: active parts unavailable");
        }
        else wto_logf("perf: simulation phases unavailable");
    } else wto_logf("perf: simulation step unavailable");
    for (i = 0; i < sizeof perf_backends / sizeof perf_backends[0]; ++i) {
        backend = &perf_backends[i];
        render = (char *)GetModuleHandleA(backend->module);
        if (!render) continue;
        length = GetModuleFileNameA((HMODULE)render, path, sizeof path);
        if (!length || length >= sizeof path || !file_md5(path, digest) || strcmp(digest, backend->hash))
            wto_logf("perf: Present unavailable, units only (%s file verification failed)", backend->module);
        else if (!perf_attach(render, backend))
            wto_logf("perf: Present unavailable, units only (%s method unavailable)", backend->module);
        else {
            wto_logf("perf: Present installed, window %d s (%s)", PERF_SECONDS, backend->module);
            if (backend == &perf_backends[0]) {
                char flag[2];
                int benchmark=benchmark_details();
                int early=!(GetEnvironmentVariableA("WTO_KEEP_DETAIL",flag,sizeof flag)==1 && flag[0]=='1');
                int cache=!(GetEnvironmentVariableA("WTO_KEEP_INVERSE",flag,sizeof flag)==1 && flag[0]=='1');
                if (!cache) wto_logf("perf: original World2 inverse requested");
                else wto_logf("perf: World2 inverse cache %s",
                    inverse_attach(render,benchmark) ? "installed" : "unavailable");
                if (benchmark || early) wto_logf("perf: World2 detail %s %s",early ? "filtered" : "original",
                    walk_attach(render,benchmark,early) ? "installed" : "unavailable");
                if (GetEnvironmentVariableA("WTO_KEEP_BOUNDS",flag,sizeof flag)==1 && flag[0]=='1')
                    wto_logf("perf: original World2 bounds requested");
                else wto_logf("perf: World2 bounds %s %s",benchmark ? "checked" : "fast",
                              bounds_attach(render,benchmark) ? "installed" : "unavailable");
                if (!perf_attach_scene(render)) wto_logf("perf: World2 scene unavailable");
                else {
                    wto_logf("perf: World2 scene installed");
                    wto_logf("perf: World2 scene parts %s",
                             scene_attach_parts(render) ? "installed" : "unavailable");
                }
            }
        }
        return;
    }
    wto_logf("perf: Present unavailable, units only (no known renderer loaded)");
}
