/* TinyCC 32-bit. Synthetic clock, no engine files or system traces needed. */
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_engine_ok, g_perf_squads = 12, g_perf_vehicles = 8;
static int samples, forwards, warnings, reports;
static LONGLONG now;
static char last[512];
static int readable(void *p, int n) { return p && n > 0; }
static int file_md5(const char *p, char *out) { return 0; }
static int active_unit_count(void) { ++samples; return 20; }
static int fake_clock(LARGE_INTEGER *t) { t->QuadPart = now; return 1; }
#define QueryPerformanceCounter fake_clock
static void wto_logf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsprintf(last, fmt, ap);
    va_end(ap);
    if (strstr(last, "thread differs")) ++warnings;
    if (strstr(last, "perf: map=")) ++reports;
}
#include "battle_perf.inc"

static int __attribute__((fastcall)) fake_present(void *p)
{
    assert(p == last);
    ++forwards;
    return -77;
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
    puts("Battle performance simulation OK");
    return 0;
}
