#include "affinity.inc"
/* CPU times are cumulative 100 ns units. 100% = one logical processor.
 * Sample only on the simulation thread at window boundaries. */
typedef struct {
    DWORD tid;
    LONGLONG wall, process, thread;
} ResourceSample;
static ResourceSample resource_previous;

static LONGLONG resource_time(FILETIME t)
{
    return ((LONGLONG)t.dwHighDateTime << 32) + t.dwLowDateTime;
}

static ResourceSample resource_sample(void)
{
    ResourceSample s = {0};
    FILETIME created, exited, kernel, user;
    LARGE_INTEGER now;
    if (!QueryPerformanceCounter(&now) ||
        !GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return s;
    s.process = resource_time(kernel) + resource_time(user);
    if (!GetThreadTimes(GetCurrentThread(), &created, &exited, &kernel, &user)) return s;
    s.thread = resource_time(kernel) + resource_time(user);
    s.tid = GetCurrentThreadId();
    s.wall = now.QuadPart;
    return s;
}

static void profile_baseline(void)
{
    resource_previous = resource_sample();
}

static int resource_delta(ResourceSample a, ResourceSample b, LONGLONG reset, LONGLONG hz,
                          double *seconds, double *process, double *thread)
{
    if (!a.tid || b.tid != a.tid || hz <= 0 || a.wall < reset || b.wall <= a.wall ||
        b.process < a.process || b.thread < a.thread) return 0;
    *seconds = (double)(b.wall - a.wall) / hz;
    *process = (b.process - a.process) / (100000.0 * *seconds);
    *thread = (b.thread - a.thread) / (100000.0 * *seconds);
    return 1;
}

static void profile_resources(int map, double game_s, LONGLONG reset)
{
    ResourceSample prev = resource_previous;
    LARGE_INTEGER hz;
    DWORD_PTR mask, system_mask;
    unsigned affinity;
    double seconds = -1, process = -1, thread = -1;
    profile_baseline();
    if (QueryPerformanceFrequency(&hz))
        resource_delta(prev, resource_previous, reset, hz.QuadPart, &seconds, &process, &thread);
    affinity = GetProcessAffinityMask(GetCurrentProcess(), &mask, &system_mask) ? (unsigned)mask : 0;
    wto_logf("cpu: map=%d game_s=%.1f pid=%lu tid=%lu wall_s=%.3f process_pct=%.2f simulation_thread_pct=%.2f affinity=%u thread_mask=%u",
             map, game_s, GetCurrentProcessId(), resource_previous.tid, seconds, process, thread, affinity,simulation_mask());
}
