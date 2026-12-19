// Freestanding i386, cdecl. No CRT, exceptions, heap or floating-point math.
#include "geometry.h"
#include "clip_store.h"
static_assert(sizeof(unsigned) == 4 && sizeof(void*) == 4 && sizeof(InverseEntry) == 132);

template<unsigned N>
static bool same(const void *a, const void *b)
{
    return __builtin_memcmp(a, b, N) == 0;
}

int same_frustum(const unsigned *planes, const unsigned *corners, const char *view)
{
    return same<96>(planes, view) && same<96>(corners, view + 0x78);
}

static int inverse_finite(const unsigned *p)
{
    unsigned i;
    for (i=0;i<16;++i)
        if ((p[i]&0x7f800000u)==0x7f800000u) return 0;
    return 1;
}

// All accesses are unaligned and bounded. Compare bits, including signed
// zeros, without changing the engine's floating point state.
using Words = unsigned __attribute__((vector_size(16)));
template<unsigned N>
__attribute__((target("sse2"),always_inline))
static inline bool equal_blocks(const void *left, const void *right)
{
    static_assert(N % 16 == 0);
    Words diff = {};
    for (unsigned i = 0; i < N; i += 16) {
        Words a, b;
        __builtin_memcpy(&a, static_cast<const char *>(left) + i, 16);
        __builtin_memcpy(&b, static_cast<const char *>(right) + i, 16);
        diff |= a ^ b;
    }
    return __builtin_reduce_or(diff) == 0;
}

__attribute__((target("sse2")))
int same_frustum_sse2(const unsigned *planes, const unsigned *corners, const char *view)
{
    return equal_blocks<96>(planes, view) && equal_blocks<96>(corners, view + 0x78);
}

// A miss still selects the same set for replacement. Only the engine
// wrapper may write a new entry after it has seen the full point stream.
static_assert(sizeof(ClipPoints) == 292 && sizeof(ClipEntry) == 552 && sizeof(ClipSet) == 1108);
__attribute__((target("sse2")))
ClipEntry *clip_probe(ClipSet *table, unsigned cw, const unsigned *box,
                      const char *view, ClipSet **selected)
{
    auto *set = table + clip_slot(box);
    *selected = set;
    for (auto &entry : set->entries) {
        if (entry.control == cw && equal_blocks<64>(entry.box, box) &&
            same_frustum_sse2(entry.planes, entry.corners, view))
            return &entry;
    }
    return nullptr;
}

// A null return means a hit. Validation samples leave the input untouched.
__attribute__((target("sse2")))
InverseEntry *inverse_probe(InverseEntry *table, unsigned *p, unsigned cw, int sample)
{
    auto *entry = table + inverse_slot(p);
    if (entry->control == cw && equal_blocks<64>(entry->input, p)) {
        if (!sample) __builtin_memcpy(p, entry->output, 64);
        return nullptr;
    }
    entry->control = 0;
    __builtin_memcpy(entry->input, p, 64);
    return entry;
}

void inverse_store(InverseEntry *entry, const unsigned *p, unsigned cw)
{
    __builtin_memcpy(entry->output, p, 64);
    if (inverse_finite(entry->input) && inverse_finite(p)) entry->control = cw;
}

// Combining the output copy with integer exponent checks avoids a
// second read and leaves x87 and MXCSR untouched even for signaling NaNs.
__attribute__((target("sse2")))
void inverse_store_sse2(InverseEntry *entry, const unsigned *p, unsigned cw)
{
    Words invalid = {};
    constexpr unsigned exponent = 0x7f800000u;
    for (unsigned i = 0; i < 16; i += 4) {
        Words a, b;
        __builtin_memcpy(&a, entry->input + i, 16);
        __builtin_memcpy(&b, p + i, 16);
        __builtin_memcpy(entry->output + i, &b, 16);
        invalid |= (a & exponent) == exponent;
        invalid |= (b & exponent) == exponent;
    }
    if (!__builtin_reduce_or(invalid)) entry->control = cw;
}

// The engine passes a local 4x4 matrix in ECX. Keep the table and the
// validation path shared with the reference wrapper, including replay.
static InverseContext inverse_context;
void inverse_configure(const InverseContext *context)
{
    inverse_context=*context;
}

__attribute__((target("sse2"),fastcall))
void inverse_dispatch(unsigned *p)
{
    const auto &ctx=inverse_context;
    if (ctx.thread()!=ctx.owner || *ctx.failed) return (*ctx.original)(p);
    if (ctx.sampling && unsigned(*ctx.sampling)==ctx.owner) return ctx.validate(p);
    unsigned short cw;
    __asm__ volatile ("fnstcw %0" : "=m"(cw));
    if ((cw&63)!=63) return (*ctx.original)(p);
    auto *entry=inverse_probe(*ctx.table,p,cw,0);
    if (!entry) return;
    (*ctx.original)(p);
    inverse_store_sse2(entry,p,cw);
}

// SSE2 is checked by scene_indices_attach before installing the call.
// Do not truncate even indices on overflow. World2 merges with OR.
__attribute__((target("sse2")))
const unsigned *pack_indices(const unsigned *src, unsigned **output, unsigned pairs, unsigned base)
{
    using Lanes = unsigned __attribute__((vector_size(16)));
    unsigned *dst = *output;
    // Eight independent groups per branch, retaining the four-pair tail.
    #pragma clang loop unroll_count(8)
    while (pairs >= 4) {
        Lanes a, b;
        __builtin_memcpy(&a, src, 16);
        __builtin_memcpy(&b, src + 4, 16);
        a += base;
        b += base;
        const Lanes even = __builtin_shufflevector(a, b, 0, 2, 4, 6);
        const Lanes odd = __builtin_shufflevector(a, b, 1, 3, 5, 7);
        const Lanes packed = even | (odd << 16);
        __builtin_memcpy(dst, &packed, 16);
        src += 8;
        dst += 4;
        pairs -= 4;
    }
    while (pairs--) {
        *dst++ = (src[0] + base) | ((src[1] + base) << 16);
        src += 2;
    }
    *output = dst;
    return src;
}

#include "shadow_edges.cpp"
#include "walk_filter.cpp"
#include "frame_stats.cpp"
