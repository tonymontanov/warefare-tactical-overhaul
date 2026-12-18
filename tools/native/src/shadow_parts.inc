/* World2 +48400 first filters +278, then adds items from other lists.
 * The final +2B4 vector can be larger. Inspect only the two headers. */
#define SHADOW_SITE   0x48805u
#define SHADOW_TARGET 0x43D00u
static perf_phase_fn shadow_original;
#include "shadow_sample.inc"
#include "main_parts.inc"
#include "shadow_prepare.inc"
#include "shadow_matrix.inc"
#include "scene_indices.inc"

static int shadow_count(void *self, void *list, unsigned offset)
{
    unsigned v[3];
    if (!self || !list || (unsigned)list - (unsigned)self != offset ||
        !readable(list, sizeof v)) return -1;
    memcpy(v, list, sizeof v);
    if (((v[0] | v[1] | v[2]) & 3) || (!v[0] && v[2]) ||
        v[0] > v[1] || v[1] > v[2]) return -1;
    return (v[1] - v[0]) / 4;
}

/* ECX = World2, ret 4. The caller ignores the result. A missing or
 * repeated call affects only the inner measurements of this frame. */
static void __attribute__((fastcall)) shadow_draw(void *self, int unused, int *list)
{
    SceneTimeline *t = &perf_timeline;
    LARGE_INTEGER begin, end;
    int measure = 0;
    if (stream_active()) {
        stream.invalid=1;
        shadow_original(self,0,list);
        return;
    }
    if (perf_scene_owner == (LONG)GetCurrentThreadId() && t->shadow_owner) {
        if (!t->shadow_valid && self == t->shadow_owner) {
            t->shadow_output = shadow_count(self, list, 0x2B4);
            measure = QueryPerformanceCounter(&begin);
            t->shadow_valid = measure ? 2 : -1;
        } else t->shadow_valid = -1;
    }
    if (measure && shadow_calls[0] && !(shadow_sequence++ % 17)) {
        if (prep_owner==(LONG)GetCurrentThreadId()) {
            prep.total=begin.QuadPart-prep.start;
            prep_owner=0;
        }
        memset(&shadow_sample, 0, sizeof shadow_sample);
        memset(&stream,0,sizeof stream);
        shadow_sampling = perf_scene_owner;
    }
    shadow_original(self, 0, list);
    if (measure) shadow_sampling = 0;
    if (measure && QueryPerformanceCounter(&end) && t->shadow_valid == 2) {
        t->shadow_begin = begin.QuadPart;
        t->shadow_end = end.QuadPart;
        t->shadow_valid = 1;
        if (shadow_calls[0] && shadow_sequence % 17 == 1 && perf_frequency)
        {
            prep_report(1000.0/perf_frequency);
            shadow_report(end.QuadPart - begin.QuadPart);
        }
    }
}

static int shadow_matches(char *base)
{
    static const unsigned char call[] = {
        0x74,0x19,0x8D,0x95,0xB4,2,0,0,0x52,0x8B,0xCD,0xE8,0xF6,0xB4,0xFF,0xFF,
        0x8B,0x8D,0xDC,2,0,0,0xE8,0x5B,0x42,0xFF,0xFF
    };
    static const unsigned char entry[] = {0x83,0xEC,0x60,0x55,0x57,0x8B,0xE9,0x6A,3,0x89};
    static const unsigned char tail[] = {0x5F,0x5D,0x83,0xC4,0x60,0xC2,4,0};
    return !shadow_original && readable(base + SHADOW_SITE - 11, sizeof call) &&
           !memcmp(base + SHADOW_SITE - 11, call, sizeof call) &&
           readable(base + SHADOW_TARGET, sizeof entry) &&
           !memcmp(base + SHADOW_TARGET, entry, sizeof entry) &&
           readable(base + 0x43FCB, sizeof tail) && !memcmp(base + 0x43FCB, tail, sizeof tail);
}

/* Separate page from the outer markers. Keep them if this page is locked. */
static int shadow_attach(char *base)
{
    char *site = base + SHADOW_SITE;
    unsigned offset = (unsigned)shadow_draw - (unsigned)(site + 5);
    DWORD old;
    if (!shadow_matches(base) || !VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    shadow_original = (perf_phase_fn)(base + SHADOW_TARGET);
    memcpy(site + 1, &offset, 4);
    VirtualProtect(site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), site, 5);
    {
        char flag[2];
        int benchmark=benchmark_details();
        int verify=benchmark && !(GetEnvironmentVariableA("WTO_TEST_FAST_BOX",flag,sizeof flag)==1 && flag[0]=='1');
        if (GetEnvironmentVariableA("WTO_KEEP_INDICES",flag,sizeof flag)==1 && flag[0]=='1')
            wto_logf("perf: original World2 indices requested");
        else wto_logf("perf: packed indices %s",scene_indices_attach(base,benchmark) ? "installed" : "unavailable");
        if (GetEnvironmentVariableA("WTO_KEEP_SHADOW_BOX",flag,sizeof flag)==1 && flag[0]=='1')
            wto_logf("perf: original shadow boxes requested");
        else wto_logf("perf: shadow boxes %s %s",verify ? "checked" : "fast",
                      shadow_box_attach(base,verify) ? "installed" : "unavailable");
        if (benchmark && shadow_sample_attach(base)) {
            wto_logf("perf: shadow sampling installed");
            wto_logf("perf: shadow stream %s",stream_attach(base) ? "installed" : "unavailable");
            if (stream_copy_fn && scene_draw_original)
                wto_logf("perf: main parts %s",main_parts_attach(base) ? "installed" : "unavailable");
            wto_logf("perf: shadow preparation %s",prep_attach(base) ? "installed" : "unavailable");
        } else if (benchmark) wto_logf("perf: shadow sampling unavailable");
        if (GetEnvironmentVariableA("WTO_KEEP_CLIP",flag,sizeof flag)==1 && flag[0]=='1')
            wto_logf("perf: original shadow clipping requested");
        else if (!benchmark || prep_fn[1])
            wto_logf("perf: shadow clipping cache %s",clip_attach(base) ? "installed" : "unavailable");
        if (!benchmark) return 1;
        if (GetEnvironmentVariableA("WTO_TEST_MATRIX",flag,sizeof flag) == 1 && flag[0] == '1')
            wto_logf("perf: direct matrix copy %s", shadow_matrix_attach(base) ? "installed" : "unavailable");
    }
    return 1;
}
