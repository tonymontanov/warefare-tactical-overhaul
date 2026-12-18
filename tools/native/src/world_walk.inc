/* World2 scene queries. Measure only the top-level walk, not each
 * recursive call. An object query may itself start another walk. */
typedef unsigned (__attribute__((fastcall)) *WalkFn)(void *,int,void *,unsigned,unsigned,unsigned);
typedef void (__attribute__((fastcall)) *ListFn)(void *,int,void *,unsigned);
typedef unsigned (__attribute__((fastcall)) *DetailFn)(void *,int,void *,void *,unsigned);
typedef unsigned (*SphereFn)(void *,void *,void *,void *);
static WalkFn walk_fn;
static ListFn list_fn;
static DetailFn detail_fn;
static SphereFn sphere_fn;
/* Module bases remain fixed while the verified call sites are installed. */
static unsigned walk_world, walk_logic;
typedef struct {
    unsigned filter, getter, shape, calls, matched, unstable, positive;
    LONGLONG ticks, matched_ticks;
} WalkGroup;
typedef struct {
    unsigned walks, lists, spheres, hits, details, missing;
    LONGLONG total, objects, exact;
    WalkGroup groups[32];
    unsigned used,overflow;
} WalkStats;
static WalkStats walk_stats[3], *walk_current;
static int walk_ready;

static LONGLONG walk_clock(void)
{
    LARGE_INTEGER t;
    if (!QueryPerformanceCounter(&t)) active_probe.invalid=1;
    return active_probe.invalid ? 0 : t.QuadPart;
}

static unsigned __attribute__((fastcall)) walk_probe(void *tree,int unused,void *query,
                                                     unsigned index,unsigned level,unsigned check)
{
    WalkStats *s;
    LONGLONG begin;
    unsigned result;
    if (!walk_ready || !active_sampling || active_sampling!=(LONG)GetCurrentThreadId())
        return walk_fn(tree,0,query,index,level,check);
    if (walk_current) {
        active_probe.invalid=1;
        return walk_fn(tree,0,query,index,level,check);
    }
    walk_current=s=&walk_stats[active_probe.scope];
    begin=walk_clock();
    result=walk_fn(tree,0,query,index,level,check);
    s->total+=walk_clock()-begin;
    ++s->walks;
    walk_current=NULL;
    return result;
}

static void __attribute__((fastcall)) list_probe(void *query,int unused,void *node,unsigned check)
{
    if (active_sampling && active_sampling==(LONG)GetCurrentThreadId() && walk_current) {
        LONGLONG begin=walk_clock();
        list_fn(query,0,node,check);
        walk_current->objects+=walk_clock()-begin;
        ++walk_current->lists;
    } else list_fn(query,0,node,check);
}

static unsigned sphere_probe(void *p,void *d,void *box,void *out)
{
    unsigned result=sphere_fn(p,d,box,out);
    if (active_sampling && active_sampling==(LONG)GetCurrentThreadId() && walk_current) {
        ++walk_current->spheres;
        if (result&255) ++walk_current->hits;
    }
    return result;
}

#include "walk_filter.h"
/* Only the verified World2 +15320 getter is a plain field read. */
static inline int walk_match(unsigned filter,unsigned getter,const unsigned *fields,const unsigned *obj)
{
    unsigned id;
    if (getter!=0x15320 || (filter!=0x31D9D8 && filter!=0x31D9E4)) return 0;
    if (obj[0x168/4]&0x20) return 0;
    id=obj[0x198/4];
    return id && (id==fields[2] || id==fields[4] || (filter==0x31D9E4 && id==fields[5]));
}

/* +2555C uses a temporary hit. +2558D drops it for these identities.
 * +17130 must not rebuild the inverse matrix. +1D620 only writes the
 * temporary hit. Never bypass an unverified second component. */
static volatile LONG walk_fast;
typedef unsigned (__attribute__((fastcall)) *WalkFilter)(void *,int,void *);
#ifdef WTO_CPP
#define walk_excluded(obj,ray) walk_filter_cpp((obj),(ray),walk_world,walk_logic)
#else
static int walk_excluded(unsigned *obj,void *ray)
{
    unsigned *fields, *vt, *part;
    unsigned filter,logic,type;
    /* Reject unrelated meshes before following the ray's filter pointer.
     * Only the two verified classes have the identity fields below. */
    type=*obj-walk_world;
    if (type!=0xC9760 && type!=0xC9CC0) return 0;
    fields=((unsigned **)ray)[6];
    if (!fields) return 0;
    logic=walk_logic;
    filter=*fields-logic;
    if (filter!=0x31D9D8 && filter!=0x31D9E4) return 0;
    vt=(unsigned *)*obj;
    if (vt[0xA4/4]!=walk_world+0x17130 ||
        !walk_match(filter,vt[0x94/4]-walk_world,fields,obj)) return 0;
    part=(unsigned *)obj[9];
    return part && !part[3] && *part==walk_world+0xCAAB8 &&
           (*(unsigned **)part)[8]==walk_world+0x1D620 &&
           **(unsigned **)fields==logic+(filter==0x31D9D8 ? 0xE1A60 : 0xE1B60);
}
#endif

static unsigned __attribute__((fastcall)) detail_fast(void *obj,int unused,void *ray,void *out,unsigned flag)
{
    if (walk_fast && walk_excluded(obj,ray)) return 0;
    return detail_fn(obj,0,ray,out,flag);
}

static WalkGroup *walk_group(unsigned filter,unsigned getter,unsigned shape)
{
    unsigned i;
    for (i=0;i<walk_current->used;++i) {
        WalkGroup *g=&walk_current->groups[i];
        if (g->filter==filter && g->getter==getter && g->shape==shape) return g;
    }
    if (i==32) { ++walk_current->overflow; return NULL; }
    walk_current->groups[i].filter=filter;
    walk_current->groups[i].getter=getter;
    walk_current->groups[i].shape=shape;
    return &walk_current->groups[walk_current->used++];
}

static unsigned __attribute__((fastcall)) detail_probe(void *obj,int unused,void *ray,void *out,unsigned flag)
{
    unsigned result, filter, getter, shape;
    unsigned *fields, *part;
    WalkGroup *group;
    int matched;
    LONGLONG begin,elapsed;
    if (!active_sampling || active_sampling!=(LONG)GetCurrentThreadId() || !walk_current)
        return detail_fast(obj,0,ray,out,flag);
    part=((unsigned **)obj)[9];
    if (!part) ++walk_current->missing;
    fields=((unsigned **)ray)[6];
    filter=fields ? *fields-walk_logic : 0;
    getter=(*(unsigned **)obj)[0x94/4]-walk_world;
    shape=part ? (*(unsigned **)part)[8]-walk_world : 0;
    group=walk_group(filter,getter,shape);
    matched=walk_excluded(obj,ray);
    begin=walk_clock();
    result=detail_fn(obj,0,ray,out,flag);
    elapsed=walk_clock()-begin;
    walk_current->exact+=elapsed;
    if (matched && (!walk_excluded(obj,ray) || ((**(WalkFilter **)fields)(fields,0,obj)&255))) {
        walk_fast=0;
        if (group) ++group->unstable;
        wto_logf("perf: World2 filter mismatch, bypass disabled");
    }
    if (group) {
        ++group->calls;
        group->ticks+=elapsed;
        if (matched) {
            ++group->matched;
            group->matched_ticks+=elapsed;
            if (result&255) ++group->positive;
        }
    }
    ++walk_current->details;
    return result;
}

static int walk_attach(char *base,int benchmark,int fast)
{
    static const unsigned offsets[]={0x26120,0x25950,0x254E2,0x2555C};
    static const unsigned targets[]={0x25880,0x25450,0x245A0,0x171C0};
    void *hooks[]={walk_probe,list_probe,sphere_probe,benchmark ? detail_probe : detail_fast};
    DWORD old;
    unsigned i,delta;
    char *start=base+0x254E2;
    if (walk_fn || !readable(start,0x26125-0x254E2)) return 0;
    for (i=benchmark ? 0 : 3;i<4;++i) {
        char *site=base+offsets[i];
        memcpy(&delta,site+1,4);
        if ((unsigned char)*site!=0xE8 || offsets[i]+5+delta!=targets[i]) return 0;
    }
    if (!VirtualProtect(start,0x26125-0x254E2,PAGE_EXECUTE_READWRITE,&old)) return 0;
    walk_fast=fast;
    walk_world=(unsigned)base;
    walk_logic=(unsigned)logic_addr(0x10000000);
    walk_fn=(WalkFn)(base+targets[0]);
    list_fn=(ListFn)(base+targets[1]);
    sphere_fn=(SphereFn)(base+targets[2]);
    detail_fn=(DetailFn)(base+targets[3]);
    for (i=benchmark ? 0 : 3;i<4;++i) {
        char *site=base+offsets[i];
        delta=(unsigned)hooks[i]-(unsigned)(site+5);
        memcpy(site+1,&delta,4);
    }
    VirtualProtect(start,0x26125-0x254E2,old,&old);
    FlushInstructionCache(GetCurrentProcess(),start,0x26125-0x254E2);
    return walk_ready=1;
}

static void walk_report(FILE *log,double ms)
{
    int i;
    for (i=0;i<3;++i) {
        WalkStats *s=&walk_stats[i];
        unsigned j;
        wto_log_line(log,"active_walk: scope=%d walks=%u lists=%u spheres=%u hits=%u details=%u missing=%u total_ms=%.4f objects_ms=%.4f exact_ms=%.4f",
                     i,s->walks,s->lists,s->spheres,s->hits,s->details,s->missing,
                     s->total*ms,s->objects*ms,s->exact*ms);
        for (j=0;j<s->used;++j) {
            WalkGroup *g=&s->groups[j];
            wto_log_line(log,"walk_group: scope=%d filter=%08X getter=%08X shape=%08X calls=%u matched=%u positive=%u unstable=%u ms=%.4f matched_ms=%.4f",
                         i,g->filter,g->getter,g->shape,g->calls,g->matched,g->positive,g->unstable,g->ticks*ms,g->matched_ticks*ms);
        }
        if (s->overflow) wto_log_line(log,"walk_group: overflow=%u",s->overflow);
    }
}
