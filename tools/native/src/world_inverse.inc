/* World2 +1D620 inverts a local copy. The call site ignores EAX.
 * Cache values only, never pointers into the scene. */
typedef void (__attribute__((fastcall)) *InverseFn)(unsigned *);
static InverseFn inverse_original;
typedef struct {
    unsigned input[16], output[16], control;
} InverseEntry;
static InverseEntry inverse_live[2048], *inverse_table=inverse_live;
static unsigned inverse_inputs[4096][16];
static DWORD inverse_owner;
static int inverse_benchmark, inverse_failed;
static struct {
    unsigned calls, hits, mismatch;
    unsigned count, control;
} inverse_stats;

static unsigned inverse_control(void)
{
    unsigned short cw;
    __asm__ volatile ("fnstcw %0" : "=m"(cw));
    return cw;
}

static int inverse_finite(const unsigned *p)
{
    unsigned i;
    for (i=0;i<16;++i)
        if ((p[i]&0x7f800000u)==0x7f800000u) return 0;
    return 1;
}

static unsigned inverse_slot(const unsigned *p)
{
    unsigned h=p[0]^p[5]^p[10];
    h=(h*16777619u)^p[12];
    h=(h*16777619u)^p[13];
    h=(h*16777619u)^p[14];
    return (h*2654435761u)>>21;
}

static void __attribute__((fastcall)) inverse_cached(unsigned *p)
{
    unsigned cw;
    InverseEntry *entry;
    int sample;
    if (GetCurrentThreadId()!=inverse_owner || inverse_failed) {
        inverse_original(p);
        return;
    }
    cw=inverse_control();
    if ((cw&63)!=63) {
        inverse_original(p);
        return;
    }
    sample=inverse_benchmark && active_sampling==(LONG)inverse_owner;
    if (sample) {
        if (!inverse_stats.calls++) inverse_stats.control=cw;
        if (inverse_stats.count<4096 && cw==inverse_stats.control)
            memcpy(inverse_inputs[inverse_stats.count++],p,64);
    }
    entry=&inverse_table[inverse_slot(p)];
    if (entry->control==cw && !memcmp(entry->input,p,64)) {
        if (sample) {
            inverse_original(p);
            ++inverse_stats.hits;
            if (memcmp(entry->output,p,64)) {
                ++inverse_stats.mismatch;
                inverse_failed=1;
                wto_logf("perf: inverse mismatch, cache disabled");
            }
        } else memcpy(p,entry->output,64);
        return;
    }
    entry->control=0;
    memcpy(entry->input,p,64);
    inverse_original(p);
    memcpy(entry->output,p,64);
    if (inverse_finite(entry->input) && inverse_finite(p)) entry->control=cw;
}

/* Replay the same prefix twice, alternating order. A cold table avoids
 * crediting the candidate with hits from the live validation pass. */
static LONGLONG inverse_run(InverseFn fn,unsigned dst[][16],unsigned count)
{
    LARGE_INTEGER start,end;
    unsigned i;
    memcpy(dst,inverse_inputs,count*64);
    if (!QueryPerformanceCounter(&start)) return 0;
    for (i=0;i<count;++i) fn(dst[i]);
    return QueryPerformanceCounter(&end) ? end.QuadPart-start.QuadPart : 0;
}

static void inverse_report(FILE *log,double ms)
{
    static unsigned plain[4096][16], cached[4096][16], order;
    static InverseEntry scratch[2048];
    LONGLONG a=0,b=0;
    unsigned n=inverse_stats.count;
    if (inverse_failed || inverse_owner!=GetCurrentThreadId() ||
        inverse_control()!=inverse_stats.control) n=0;
    if (n) {
        memset(scratch,0,sizeof scratch);
        inverse_table=scratch;
        if (order++&1) {
            b=inverse_run(inverse_cached,cached,n);
            a=inverse_run(inverse_original,plain,n);
        } else {
            a=inverse_run(inverse_original,plain,n);
            b=inverse_run(inverse_cached,cached,n);
        }
        inverse_table=inverse_live;
        if (!a || !b) n=0;
        if (memcmp(plain,cached,n*64)) {
            ++inverse_stats.mismatch;
            inverse_failed=1;
        }
    }
    wto_log_line(log,"inverse: calls=%u hits=%u mismatch=%u disabled=%d replay=%u original_us=%.3f cache_us=%.3f",
                 inverse_stats.calls,inverse_stats.hits,inverse_stats.mismatch,inverse_failed,n,
                 a*ms*1000,b*ms*1000);
}

static int inverse_attach(char *base,int benchmark)
{
    static const unsigned char code[]={
        0x8d,0x4c,0x24,0x30,0xe8,0x3d,0x8d,0xff,0xff,0x8d,0x4c,0x24,0x30
    };
    char *site=base+0x1D6EA;
    DWORD old;
    unsigned delta=(unsigned)inverse_cached-(unsigned)(site+9);
    if (inverse_original || !readable(site,sizeof code) || memcmp(site,code,sizeof code)) return 0;
    if (!VirtualProtect(site+5,4,PAGE_EXECUTE_READWRITE,&old)) return 0;
    inverse_owner=GetCurrentThreadId();
    inverse_benchmark=benchmark;
    inverse_original=(InverseFn)(base+0x16430);
    memcpy(site+5,&delta,4);
    VirtualProtect(site+5,4,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site+4,5);
    return 1;
}
