/* World2 +48400. Time only the preparation preceding a sampled +43D00. */
typedef unsigned (__attribute__((fastcall)) *Prep0)(void *,int);
typedef unsigned (__attribute__((fastcall)) *Prep1)(void *,int,void *);
typedef unsigned (__attribute__((fastcall)) *Prep2)(void *,int,void *,unsigned);
typedef unsigned (__attribute__((fastcall)) *Prep3)(void *,int,void *,unsigned,unsigned);
static void *prep_fn[7];
static volatile LONG prep_owner;
static struct {
    unsigned n[7], large, edges, points, checked, repeated, matches, emitted, overflow, bypassed;
    int bad;
    LONGLONG start, total, ticks[7];
} prep;
#include "shadow_box.inc"

static LONGLONG prep_clock(void)
{
    LARGE_INTEGER t;
    if (QueryPerformanceCounter(&t)) return t.QuadPart;
    prep.bad=1;
    return 0;
}

static unsigned __attribute__((fastcall)) prep_box(void *,int,void *,unsigned);
#include "shadow_clip.inc"
static LONGLONG prep_start(void)
{
    return prep_owner && prep_owner==(LONG)GetCurrentThreadId() ? prep_clock() : 0;
}

static unsigned prep_end(unsigned i,LONGLONG begin,unsigned result)
{
    if (begin) {
        ++prep.n[i];
        prep.ticks[i]+=prep_clock()-begin;
    }
    return result;
}

static unsigned __attribute__((fastcall)) prep_box(void *self,int unused,void *box,unsigned flag)
{
    LONGLONG t=prep_start();
    if (!(flag&255)) {
        const float *p=box;
        if (!(p[10]<7 && p[11]<7 && p[12]<7)) {
            if (t) ++prep.large;
            if (clip_emit) return prep_end(0,t,clip_box(self,box,flag,t!=0));
        }
    }
    return prep_end(0,t,((Prep2)prep_fn[0])(self,0,box,flag));
}
static unsigned __attribute__((fastcall)) prep_state(void *self,int unused)
{
    LONGLONG t=prep_start();
    return prep_end(1,t,((Prep0)prep_fn[1])(self,0));
}
static unsigned __attribute__((fastcall)) prep_collect(void *self,int unused)
{
    LONGLONG t=prep_start();
    return prep_end(2,t,((Prep0)prep_fn[2])(self,0));
}
static unsigned __attribute__((fastcall)) prep_four(void *self,int unused,void *obj,unsigned flag)
{
    LONGLONG t=prep_start();
    return prep_end(3,t,((Prep2)prep_fn[3])(self,0,obj,flag));
}
static unsigned __attribute__((fastcall)) prep_one(void *self,int unused,void *obj,unsigned a,unsigned b)
{
    LONGLONG t=prep_start();
    return prep_end(4,t,((Prep3)prep_fn[4])(self,0,obj,a,b));
}
static unsigned __attribute__((fastcall)) prep_lookup(void *self,int unused,void *key)
{
    LONGLONG t=prep_start();
    return prep_end(5,t,((Prep1)prep_fn[5])(self,0,key));
}
static unsigned __attribute__((fastcall)) prep_append(void *self,int unused,void *item)
{
    LONGLONG t=prep_start();
    return prep_end(6,t,((Prep1)prep_fn[6])(self,0,item));
}

static int prep_attach(char *base)
{
    static const unsigned site[]={0x484DC,0x48500,0x4851C,0x485EB,0x48642,0x56123,0x5613F};
    static const unsigned target[]={0x3DC60,0x3C830,0x643C0,0x53220,0x56030,0x55F10,0x54330};
    static void *hook[]={prep_box,prep_state,prep_collect,prep_four,prep_one,prep_lookup,prep_append};
    unsigned i,delta;
    DWORD a,b;
    char *first=base+site[0], *second=base+site[5];
    if (prep_fn[0] || !readable(first,0x16B) || !readable(second,0x21)) return 0;
    for (i=0;i<7;++i) {
        memcpy(&delta,base+site[i]+1,4);
        if ((unsigned char)base[site[i]]!=0xE8 || site[i]+5+delta!=target[i]) return 0;
    }
    if (!VirtualProtect(first,0x16B,PAGE_EXECUTE_READWRITE,&a)) return 0;
    if (!VirtualProtect(second,0x21,PAGE_EXECUTE_READWRITE,&b)) {
        VirtualProtect(first,0x16B,a,&a);
        return 0;
    }
    for (i=0;i<7;++i) {
        prep_fn[i]=base+target[i];
        delta=(unsigned)hook[i]-(unsigned)(base+site[i]+5);
        memcpy(base+site[i]+1,&delta,4);
    }
    VirtualProtect(second,0x21,b,&b);
    VirtualProtect(first,0x16B,a,&a);
    FlushInstructionCache(GetCurrentProcess(),first,0x16B);
    FlushInstructionCache(GetCurrentProcess(),second,0x21);
    return 1;
}

static void prep_report(double ms)
{
    if (!prep_fn[0] || prep.bad || prep.total<=0) return;
    wto_logf("shadow_prep: total_ms=%.4f boxes=%u large=%u box_ms=%.4f state_ms=%.4f collect_ms=%.4f four=%u four_ms=%.4f one=%u one_ms=%.4f keys=%u lookup_ms=%.4f adds=%u append_ms=%.4f corners=%u repeats=%u failed=%d matched=%u emitted=%u overflow=%u clip_failed=%d bypassed=%u",
        prep.total*ms,prep.n[0],prep.large,prep.ticks[0]*ms,prep.ticks[1]*ms,prep.ticks[2]*ms,
        prep.n[3],prep.ticks[3]*ms,prep.n[4],prep.ticks[4]*ms,prep.n[5],prep.ticks[5]*ms,prep.n[6],prep.ticks[6]*ms,
        prep.checked,prep.repeated,box_failed,prep.matches,prep.emitted,prep.overflow,clip_failed,prep.bypassed);
}
