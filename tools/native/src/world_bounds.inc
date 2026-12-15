/* World2 +25906, called after the quadrant mask check. The original
 * +253B0 returns 0 (skip) or 2 (descend). Compare only in benchmarks. */
typedef int (__attribute__((fastcall)) *BoundsFn)(float *,int,unsigned *);
static BoundsFn bounds_original;
static unsigned bounds_calls, bounds_out, bounds_disagree;
static volatile LONG bounds_failed;
/* Replay only the pure node test. Rebuild the node, including its
 * pointers, in private storage. No live engine references survive. */
typedef struct {
    float tree[11], rec[18], query[27];
    unsigned node[4];
    int expected;
} BoundsSample;
static BoundsSample bounds_samples[1024];
static unsigned bounds_count;

static void bounds_capture(float *query,unsigned *node,int result)
{
    const float *tree=(const float *)node[0];
    const float *rec=*(const float * const *)(tree+10)+18*node[1];
    BoundsSample *s=&bounds_samples[bounds_count++];
    memcpy(s->tree,tree,8);
    *(float **)(s->tree+10)=s->rec;
    memcpy(s->rec,rec,20);
    memcpy(s->query+12,query+12,24);
    s->query[26]=query[26];
    s->node[0]=(unsigned)s->tree;
    s->node[3]=node[3];
    s->expected=result;
}

/* Conservative XY rejection. Only an axis already outside the
 * expanded cell and pointing out can reject the node. TinyCC has no
 * SSE2 mnemonics. ECX = query, EDX = node, EAX = rejection mask. */
static int bounds_candidate(const float *query,const unsigned *node)
{
    unsigned mask;
    __asm__ volatile (
        "mov (%%edx),%%eax\n mov 40(%%eax),%%eax\n mov 4(%%edx),%%ebx\n"
        "lea (%%ebx,%%ebx,8),%%ebx\n lea (%%eax,%%ebx,8),%%eax\n"
        "mov 12(%%edx),%%edx\n mov %%edx,%%ebx\n and $1,%%ebx\n"
        "shr $1,%%edx\n and $1,%%edx\n"
        /* Center xy, half-width. Negative, oversized or nonfinite widths fall back. */
        ".byte 0xf3,0x0f,0x10,0x14,0x98, 0xf3,0x0f,0x10,0x6c,0x90,8, 0x0f,0x14,0xd5\n"
        "mov 16(%%eax),%%ebx\n cmp $0x47800000,%%ebx\n jae 1f\n"
        /* xmm0 = origin, xmm1 = direction, xmm3 = absolute mask.
         * Integer comparisons exclude infinities, NaNs and |x| >= 65536. */
        ".byte 0x0f,0x10,0x41,48, 0x0f,0x10,0x49,60\n"
        ".byte 0x66,0x0f,0x76,0xdb, 0x66,0x0f,0x72,0xd3,1\n"
        "mov $0x477fffff,%%eax\n"
        ".byte 0x66,0x0f,0x6e,0xe0, 0x66,0x0f,0x70,0xe4,0\n"
        ".byte 0x0f,0x28,0xf0, 0x0f,0x54,0xf3, 0x66,0x0f,0x66,0xf4\n"
        ".byte 0x0f,0x28,0xf9, 0x0f,0x54,0xfb, 0x66,0x0f,0x66,0xfc, 0x0f,0x56,0xf7\n"
        ".byte 0x0f,0x28,0xfa, 0x0f,0x54,0xfb, 0x66,0x0f,0x66,0xfc, 0x0f,0x56,0xf7\n"
        ".byte 0x0f,0x50,0xc6\n test $7,%%eax\n jnz 1f\n"
        /* Signed zero never moves toward the cell. Compare the bits
         * rather than allowing DAZ to round a tiny direction to zero. */
        ".byte 0x0f,0x28,0xf9, 0x0f,0x54,0xfb, 0x0f,0x57,0xf6, 0x66,0x0f,0x76,0xfe\n"
        /* Compare half-width + 0.125 with abs(origin-center).
         * Remove axes with opposite signs of offset and nonzero direction. */
        "mov $0x3e000000,%%eax\n"
        ".byte 0x66,0x0f,0x6e,0xeb, 0x66,0x0f,0x6e,0xe0, 0xf3,0x0f,0x58,0xec\n"
        ".byte 0x0f,0xc6,0xed,0, 0x0f,0x5c,0xc2, 0x0f,0x57,0xc8, 0x0f,0x54,0xc3\n"
        ".byte 0x0f,0xc2,0xe8,1, 0x0f,0x55,0xf9, 0x0f,0x55,0xfd, 0x0f,0x50,0xc7\n"
        "and $3,%%eax\n jmp 2f\n 1: xor %%eax,%%eax\n 2:\n"
        : "=a"(mask), "+d"(node) : "c"(query) : "ebx","memory","cc");
    return mask ? 0 : -1;
}

static int __attribute__((fastcall)) bounds_fast(float *query,int unused,unsigned *node)
{
    int result=bounds_candidate(query,node);
    return result<0 ? bounds_original(query,0,node) : result;
}

static LONGLONG bounds_replay(BoundsFn fn)
{
    LARGE_INTEGER start,end;
    unsigned i;
    if (!QueryPerformanceCounter(&start)) return 0;
    for (i=0;i<bounds_count;++i) {
        BoundsSample *s=&bounds_samples[i];
        if (fn(s->query,0,s->node)!=s->expected) ++bounds_disagree;
    }
    return QueryPerformanceCounter(&end) ? end.QuadPart-start.QuadPart : 0;
}

static void bounds_report(FILE *log,double ms)
{
    static int order;
    LONGLONG original, fast;
    if (order++ & 1) {
        fast=bounds_replay(bounds_fast);
        original=bounds_replay(bounds_original);
    } else {
        original=bounds_replay(bounds_original);
        fast=bounds_replay(bounds_fast);
    }
    wto_log_line(log,"active_bounds: calls=%u out=%u in=%u disagree=%u replay=%u original_us=%.2f fast_us=%.2f",
                 bounds_calls,bounds_out,0u,bounds_disagree,bounds_count,original*ms*1000,fast*ms*1000);
    if (bounds_disagree) InterlockedExchange(&bounds_failed,1);
}

static int __attribute__((fastcall)) bounds_compare(float *query,int unused,unsigned *node)
{
    int predicted,result;
    if (bounds_failed) return bounds_original(query,0,node);
    if (!active_sampling || active_sampling!=(LONG)GetCurrentThreadId())
        return bounds_fast(query,0,node);
    predicted=bounds_candidate(query,node);
    result=bounds_original(query,0,node);
    if (bounds_count<1024 && !(bounds_calls&3)) bounds_capture(query,node,result);
    ++bounds_calls;
    if (predicted==0) ++bounds_out;
    if (predicted>=0 && predicted!=result) {
        ++bounds_disagree;
        InterlockedExchange(&bounds_failed,1);
    }
    return result;
}

static int bounds_attach(char *base,int benchmark)
{
    char *site=base+0x25906;
    DWORD old;
    unsigned delta=(unsigned)(benchmark ? bounds_compare : bounds_fast)-(unsigned)(site+5);
    if (bounds_original || !IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE) ||
        !readable(site,5) || memcmp(site,"\xe8\xa5\xfa\xff\xff",5) ||
        !VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)) return 0;
    bounds_original=(BoundsFn)(base+0x253B0);
    memcpy(site+1,&delta,4);
    VirtualProtect(site,5,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,5);
    return 1;
}
