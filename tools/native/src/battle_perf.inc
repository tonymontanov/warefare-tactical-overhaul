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
typedef int (__attribute__((fastcall)) *perf_present_fn)(void *);
typedef struct {
    int count, overflow;
    double ms[PERF_MAX_SAMPLES];
} PerfWindow;
static PerfWindow perf_windows[2];
static int perf_index, perf_map;
static LONGLONG perf_frequency, perf_start, perf_last, perf_heartbeat;
static volatile LONG perf_busy;
static DWORD perf_lua_thread;
static perf_present_fn perf_original;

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

static int __attribute__((fastcall)) perf_present(void *device)
{
    LARGE_INTEGER stamp;
    if (!InterlockedCompareExchange(&perf_busy, 1, 0)) {
        if (QueryPerformanceCounter(&stamp)) perf_record(stamp.QuadPart);
        InterlockedExchange(&perf_busy, 0);
    }
    return perf_original(device);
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
        perf_start = now;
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
    return done;
}

/* Game-thread heartbeat only. Present never invokes Lua, sorts or writes a
 * file. Swap buffers before gathering units so no lock spans the snapshot. */
static void battle_perf_tick(int map, int ms, double seconds)
{
    LARGE_INTEGER stamp;
    PerfWindow *w;
    static int warned;
    int i, n, units = -1, squads = -1, vehicles = -1;
    double sum = 0;
    if (!g_engine_ok || !perf_frequency) return;
    if (InterlockedCompareExchange(&perf_busy, 1, 0)) return;
    w = QueryPerformanceCounter(&stamp) ? perf_window(map, ms, stamp.QuadPart) : 0;
    InterlockedExchange(&perf_busy, 0);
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
        qsort(w->ms, n, sizeof(double), perf_compare);
    }
    wto_logf("perf: map=%d game_s=%.1f units=%d squads=%d vehicles=%d frames=%d avg_ms=%.3f p95_ms=%.3f max_ms=%.3f truncated=%d",
             map, seconds, units, squads, vehicles, n, n ? sum/n : -1.0,
             n ? w->ms[(95*n+99)/100-1] : -1.0, n ? w->ms[n-1] : -1.0, w->overflow);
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
    for (i = 0; i < sizeof perf_backends / sizeof perf_backends[0]; ++i) {
        backend = &perf_backends[i];
        render = (char *)GetModuleHandleA(backend->module);
        if (!render) continue;
        length = GetModuleFileNameA((HMODULE)render, path, sizeof path);
        if (!length || length >= sizeof path || !file_md5(path, digest) || strcmp(digest, backend->hash))
            wto_logf("perf: Present unavailable, units only (%s file verification failed)", backend->module);
        else if (!perf_attach(render, backend))
            wto_logf("perf: Present unavailable, units only (%s method unavailable)", backend->module);
        else wto_logf("perf: Present installed, window %d s (%s)", PERF_SECONDS, backend->module);
        return;
    }
    wto_logf("perf: Present unavailable, units only (no known renderer loaded)");
}
