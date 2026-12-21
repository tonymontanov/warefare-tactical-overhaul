/* Logic +19FA40 after visibility. The first seven calls pass &dt.
 * The last takes the one-word value left on the stack at +19FD7C.
 * Forward the raw x86 slot unchanged. Never time a different thread. */
typedef unsigned (__attribute__((fastcall)) *TailCall)(void *,int,unsigned);
#ifdef WTO_CPP
#include "gap68.h"
static int gap68_ready;
static DcMethods dc_methods;
static int dc_ready;
#endif
typedef struct {
    LONGLONG start[8], stop[8];
#ifdef WTO_CPP
    Gap68 gap;
#endif
    int count;
} SimTail;
static SimTail tail_step;
static TailCall tail_fn[8];
static int tail_ready;

#ifdef WTO_CPP
static LONGLONG gap68_clock(void)
{
    LARGE_INTEGER stamp;
    return perf_phase_owner==(LONG)GetCurrentThreadId() && perf_phase.valid==2 &&
           tail_step.count==6 && QueryPerformanceCounter(&stamp) ? stamp.QuadPart : 0;
}

static int gap68_attach(void)
{
    unsigned char patch[GAP68_SIZE], *site=logic_addr(GAP68_BASE);
    DWORD old;
    if (!tail_ready || gap68_ready || !readable(site,sizeof patch) ||
        !gap68_prepare(site,patch,&tail_step.gap,gap68_clock) ||
        !VirtualProtect(site,sizeof patch,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(site,patch,sizeof patch);
    VirtualProtect(site,sizeof patch,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof patch);
    gap68_init_cycles((ThreadCycles)GetProcAddress(GetModuleHandleA("kernel32.dll"),"QueryThreadCycleTime"));
    return gap68_ready=1;
}

static int trigger_readable(void *p,unsigned n) { return readable(p,n); }

static void inner_attach(const char *name,unsigned address,unsigned size,InnerPrepare prepare,InnerPeak *data)
{
    unsigned char patch[WTO_RELEASE_SIZE], *site=logic_addr(address);
    char flag[4];
    DWORD old;
    if (GetEnvironmentVariableA("WTO_TEST_KEEP_INNER",flag,sizeof flag)==1 && flag[0]=='1') {
        wto_logf("perf: %s peak disabled",name);
        return;
    }
    if (size>sizeof patch || !readable(site,size) ||
        !prepare(site,patch,data,gap68_clock,trigger_readable) ||
        !VirtualProtect(site,size,PAGE_EXECUTE_READWRITE,&old)) {
        wto_logf("perf: %s peak unavailable",name);
        return;
    }
    memcpy(site,patch,size);
    VirtualProtect(site,size,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,size);
    wto_logf("perf: %s peak installed",name);
}

static void event_attach(void)
{
    unsigned i;
    unsigned char patch[4][5],*site[4];
    DWORD old;
    char flag[4];
    if (GetEnvironmentVariableA("WTO_TEST_KEEP_INNER",flag,sizeof flag)==1 && flag[0]=='1') return;
    for (i=0;i<4;i++) {
        site[i]=logic_addr(event_site(i));
        if (!readable(site[i],8) || !event_prepare(i,site[i],patch[i],&tail_step.gap,gap68_clock)) {
            wto_logf("perf: event signature unavailable %u",i);
            return;
        }
    }
    for (i=0;i<4;i++) {
        if (!VirtualProtect(site[i],5,PAGE_EXECUTE_READWRITE,&old)) {
            wto_logf("perf: event timing unavailable %u",i);
            continue;
        }
        memcpy(site[i],patch[i],5);
        VirtualProtect(site[i],5,old,&old);
        FlushInstructionCache(GetCurrentProcess(),site[i],5);
    }
}

static void dc_attach(void)
{
    unsigned char *site=logic_addr(DC_BASE);
    char flag[4];
    if (GetEnvironmentVariableA("WTO_TEST_KEEP_DC",flag,sizeof flag)==1 && flag[0]=='1') {
        wto_logf("perf: dc parts disabled");
        return;
    }
    dc_ready=readable(site,WTO_DC_SIZE) && dc_prepare(site,&dc_methods,trigger_readable,gap68_clock);
    wto_logf("perf: dc parts %s",dc_ready ? "installed" : "unavailable");
    if (dc_ready)
        inner_attach("release",WTO_RELEASE_SITE,WTO_RELEASE_SIZE,release_prepare,tail_step.gap.graveyard.release);
}

static void trigger_attach(void)
{
    unsigned char patch[TRIGGER_SIZE], *site=logic_addr(TRIGGER_BASE);
    char flag[4];
    DWORD old;
    if (GetEnvironmentVariableA("WTO_TEST_KEEP_TRIGGER",flag,sizeof flag)==1 && flag[0]=='1') {
        wto_logf("perf: trigger parts disabled");
        return;
    }
    if (!readable(site,sizeof patch) || !trigger_prepare(site,patch,trigger_readable) ||
        !VirtualProtect(site,sizeof patch,PAGE_EXECUTE_READWRITE,&old)) {
        wto_logf("perf: trigger parts unavailable");
        return;
    }
    memcpy(site,patch,sizeof patch);
    VirtualProtect(site,sizeof patch,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof patch);
    wto_logf("perf: trigger parts installed");
    inner_attach("action",WTO_ACTION_SITE,WTO_ACTION_SIZE,action_prepare,&tail_step.gap.parts.action);
}
#endif

static unsigned tail_run(int slot,void *self,unsigned arg)
{
    LARGE_INTEGER stamp;
    int measure=tail_ready && perf_phase_owner==(LONG)GetCurrentThreadId() && perf_phase.valid==2;
    unsigned result;
    if (measure) {
        if (tail_step.count==slot && QueryPerformanceCounter(&stamp))
            tail_step.start[slot]=stamp.QuadPart;
        else tail_step.count=-1;
    }
#ifdef WTO_CPP
    if (measure && slot==6 && gap68_ready) {
        LONGLONG start=gap68_cycles(), finish;
        if (dc_ready && tail_step.count==slot)
            result=dc_measure(&dc_methods,&tail_step.gap.graveyard,self,(void *)arg);
        else result=tail_fn[slot](self,0,arg);
        finish=gap68_cycles();
        tail_step.gap.dc_cycles=start>=0 && finish>=start ? finish-start : -1;
    } else
#endif
    result=tail_fn[slot](self,0,arg);
    if (measure && tail_step.count==slot) {
        if (QueryPerformanceCounter(&stamp)) {
            tail_step.stop[slot]=stamp.QuadPart;
            ++tail_step.count;
        } else tail_step.count=-1;
    }
    return result;
}
#define TAIL_WRAP(n) static unsigned __attribute__((fastcall)) tail_call_##n(void *p,int unused,unsigned arg) { return tail_run(n,p,arg); }
TAIL_WRAP(0) TAIL_WRAP(1) TAIL_WRAP(2) TAIL_WRAP(3)
TAIL_WRAP(4) TAIL_WRAP(5) TAIL_WRAP(6) TAIL_WRAP(7)
#undef TAIL_WRAP

static const struct { unsigned site, target; TailCall hook; } tail_sites[]={
    {0x19FBC1,0xC1970,tail_call_0},{0x19FC2A,0xD95D0,tail_call_1},
    {0x19FC4D,0xEABA0,tail_call_2},{0x19FC70,0xE31B0,tail_call_3},
    {0x19FC93,0xEAE80,tail_call_4},{0x19FCB6,0xE1130,tail_call_5},
    {0x19FD52,0xDC640,tail_call_6},{0x19FD99,0x1A57A0,tail_call_7}
};

static int tail_signature(unsigned char *start)
{
    int i;
    if (!readable(start,0x19FD9E - 0x19FBC1)) return 0;
    for (i=0;i<8;i++) {
        unsigned delta;
        unsigned char *p=start+(tail_sites[i].site-0x19FBC1);
        memcpy(&delta,p+1,4);
        if (*p!=0xe8 || tail_sites[i].site+5+delta!=tail_sites[i].target) return 0;
    }
    return 1;
}

static int tail_attach(void)
{
    int i;
    if (tail_ready || !tail_signature(logic_addr(0x1019FBC1))) return 0;
    for (i=0;i<8;i++) {
        unsigned target=0x10000000u+tail_sites[i].target;
        tail_fn[i]=(TailCall)logic_addr(target);
        if (!fix_call(0x10000000u+tail_sites[i].site,target,tail_sites[i].hook)) return 0;
    }
    return tail_ready=1;
}

static void tail_log(const SimTail *t,LONGLONG begin,LONGLONG end,double scale)
{
    int i;
    LONGLONG last=begin, rest=end-begin;
    double calls[8], gaps[3];
    if (t->count!=8) return;
    for (i=0;i<8;i++) {
        LONGLONG dt=t->stop[i]-t->start[i];
        if (t->start[i]<last || dt<0 || t->stop[i]>end) return;
        calls[i]=dt*scale;
        rest-=dt;
        if (i==1 || i==6 || i==7) {
            gaps[i==1 ? 0 : i-5]=(t->start[i]-last)*scale;
            rest-=t->start[i]-last;
        }
        last=t->stop[i];
    }
    wto_logf("sim_tail: c1970=%.3f gap80=%.3f d95d0=%.3f eaba0=%.3f e31b0=%.3f eae80=%.3f e1130=%.3f gap68=%.3f dc640=%.3f gapa0=%.3f final=%.3f rest=%.3f",
             calls[0],gaps[0],calls[1],calls[2],calls[3],calls[4],calls[5],gaps[1],calls[6],gaps[2],calls[7],rest*scale);
#ifdef WTO_CPP
    if (gap68_ready) {
        const Gap68 *g=&t->gap;
        LONGLONG budget=t->start[6]-t->stop[5];
        LONGLONG remaining=gap68_remaining(g,budget);
        if (remaining>=0)
            wto_logf("gap68: mask=%u fce2=%.3f fd07=%.3f fd35=%.3f rest=%.3f",g->mask,
                     g->elapsed[0]*scale,g->elapsed[1]*scale,g->elapsed[2]*scale,
                     remaining*scale);
        else wto_logf("gap68: invalid=1");
    }
#endif
}
