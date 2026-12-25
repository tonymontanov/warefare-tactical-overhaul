// Runs in the x86 integration test against the actual Logic code bytes.
#include "../native/src/gap68.h"
#include "action_peak.cpp"
#include "release_peak.cpp"
#include "event_timing.cpp"
#include "pickup_balance.cpp"

namespace {
using Hook=unsigned (__attribute__((fastcall)) *)(void *,unsigned,void *);
static long long stamp;
long long tick() { return ++stamp; }
static int __attribute__((stdcall)) cycles(void *thread,unsigned long long *out)
{
    static unsigned long long value=0x100000000ULL;
    *out=value+=500;
    return thread==reinterpret_cast<void *>(-2);
}
static unsigned __attribute__((fastcall)) mock(void *self,unsigned target,void *dt)
{
    return self && target==reinterpret_cast<unsigned>(mock) && dt==&stamp ? 0x12345678 : 0;
}

unsigned header[3];
int readable_header(void *ptr,unsigned n)
{
    return (ptr==header && n==12) || (reinterpret_cast<unsigned>(ptr)==0x20000 && n==48);
}

unsigned vectors[12], order;
int dc_readable(void *self,unsigned n) { return self==vectors && n==sizeof vectors; }
unsigned __attribute__((fastcall)) first_queue(void *self,unsigned)
{
    if (self==vectors && !order) order=1;
    vectors[8]+=8;
    return 0;
}
unsigned __attribute__((fastcall)) second_queue(void *self,unsigned)
{
    if (self==vectors && order==1) order=2;
    vectors[11]+=24;
    return 0;
}
unsigned __attribute__((fastcall)) timers(void *self,unsigned,void *dt)
{
    return self==vectors && order==2 && dt==&stamp ? 0x12345678 : 0;
}
bool check_dc()
{
    unsigned char code[]={0x56,0x8b,0xf1,0xe8,0x38,0xfc,0xff,0xff,0x8b,0xce,
        0xe8,0x21,0xfe,0xff,0xff,0x8b,0x44,0x24,0x08,0x50,0x8b,0xce,
        0xe8,0xa5,0xf2,0xff,0xff,0x5e,0xc2,4,0};
    DcMethods m{};
    for (auto &b:code) {
        b^=1;
        if (dc_prepare(code,&m,dc_readable,tick)) return false;
        b^=1;
    }
    const unsigned base=reinterpret_cast<unsigned>(code)-0xdc640;
    if (!dc_prepare(code,&m,dc_readable,tick) ||
        reinterpret_cast<unsigned>(m.first)!=base+0xdc280 ||
        reinterpret_cast<unsigned>(m.second)!=base+0xdc470 ||
        reinterpret_cast<unsigned>(m.timers)!=base+0xdb900) return false;
    m.first=first_queue;
    m.second=second_queue;
    m.timers=timers;
    vectors[4]=vectors[7]=vectors[8]=vectors[10]=vectors[11]=0x10000;
    vectors[5]=0x10004;
    order=0;
    DcParts p{};
    if (dc_measure(&m,&p,vectors,&stamp)!=0x12345678 ||
        p.count[0]!=1 || p.count[1]!=2 || p.count[2]!=3 ||
        dc_remaining(&p,5)!=2 || dc_remaining(&p,2)!=-1) return false;
    for (unsigned i=0;i<16;++i) {
        p.mask=i;
        if (dc_remaining(&p,3)!=(i==7 ? 0 : -1)) return false;
    }
    p=DcParts{};
    vectors[5]=0x10002;
    vectors[8]=0;
    vectors[11]=0x10004;
    order=0;
    return dc_measure(&m,&p,vectors,&stamp)==0x12345678 &&
        p.count[0]==-1 && p.count[1]==-1 && p.count[2]==-1;
}

bool check_trigger()
{
    TriggerParts parts{};
    header[0]=0xff001b8a;
    header[1]=0x20000;
    header[2]=0x20030;
    trigger_identity(&parts,header,readable_header);
    if (parts.raw!=header[0] || parts.actions_plus_one!=3) return false;
    trigger_identity(&parts,header+1,readable_header);
    if (parts.actions_plus_one) return false;
    const unsigned bad[]={0x1ffff,0x20001,0x20018,0xfffffff0};
    for (auto end:bad) {
        header[2]=end;
        trigger_identity(&parts,header,readable_header);
        if (parts.actions_plus_one) return false;
    }
    header[1]=header[2]=0;
    trigger_identity(&parts,header,readable_header);
    if (parts.actions_plus_one!=1) return false;
    unsigned char code[TRIGGER_SIZE]={}, patch[TRIGGER_SIZE];
    constexpr unsigned offsets[]={0x42,0x75,0xae,0xba,0xc6,0xd2,0x12e};
    constexpr unsigned deltas[]={0x11ce19,0xfffff3c6,0xffffc27d,0xffffc2f1,
                                 0xffffc365,0xffffc3d9,0xffffc3fd};
    for (unsigned i=0;i<7;++i) {
        code[offsets[i]]=0xe8;
        __builtin_memcpy(code+offsets[i]+1,&deltas[i],4);
    }
    for (auto off:offsets) for (unsigned b=0;b<5;++b) {
        code[off+b]^=1;
        if (trigger_prepare(code,patch,readable_header)) return false;
        code[off+b]^=1;
    }
    if (!trigger_prepare(code,patch,readable_header)) return false;
    for (auto off:offsets) {
        if (!__builtin_memcmp(code+off+1,patch+off+1,4)) return false;
        __builtin_memcpy(patch+off+1,code+off+1,4);
    }
    if (__builtin_memcmp(code,patch,sizeof code)) return false;
    for (unsigned mask=0;mask<256;++mask) {
        TriggerParts p{{1,0,2,3,4,5,0},mask,0};
        const bool ok=mask==61 || mask==63 || mask==125 || mask==127;
        if (trigger_remaining(&p,17)!=(ok ? 2 : -1) || trigger_remaining(&p,14)!=-1)
            return false;
    }
    return true;
}
}

extern "C" int check_gap68(unsigned char *site)
{
    if (!pickup_test::check()) return 0;
    Gap68 state{};
    unsigned char patch[GAP68_SIZE];
    const unsigned offsets[]={0,0x23,0x51};
    const unsigned methods[]={0x50,0x24,0x2c};
    Hook hooks[3];
    for (unsigned i:offsets) {
        site[i+4]^=1;
        const int accepted=gap68_prepare(site,patch,&state,tick);
        site[i+4]^=1;
        if (accepted) return 0;
    }
    if (!gap68_prepare(site,patch,&state,tick)) return 0;
    if (gap68_cycles()!=-1) return 0;
    gap68_init_cycles(cycles);
    for (unsigned j=0;j<3;j++) {
        const unsigned off=offsets[j],len=j?7:5,call=off+len;
        if (__builtin_memcmp(site+off+5,patch+off,len) || patch[call]!=0xe8 ||
            patch[call+5]!=0x90 || patch[call+6]!=0x90) return 0;
        unsigned delta;
        __builtin_memcpy(&delta,patch+call+1,4);
        hooks[j]=reinterpret_cast<Hook>(reinterpret_cast<unsigned>(site+call+5)+delta);
    }
    for (unsigned n=0;n<4;n++) {
        state=Gap68{};
        for (unsigned j=0;j<n;j++) {
            Hook table[21]={}, *object=table;
            table[methods[j]/4]=mock;
            if (hooks[j](&object,0,&stamp)!=0x12345678 || state.elapsed[j]!=1) return 0;
        }
        if (gap68_remaining(&state,n)!=(n==1 ? -1 : 0)) return 0;
    }
    gap68_init_cycles(nullptr);
    if (state.fd_cycles!=500 || state.method!=reinterpret_cast<unsigned>(mock)) return 0;
    TailStats stats{};
    inner_finish(state.graveyard.release,1,7,10,20,0,0);
    if (!inner_valid(state.graveyard.release,6) || inner_valid(state.graveyard.release,5)) return 0;
    inner_finish(state.graveyard.release,3,1,10,20,0,0);
    if (inner_valid(state.graveyard.release,10)) return 0;
    state.graveyard=DcParts{{10,20,30},{1,2,3},7};
    inner_finish(state.graveyard.release,1,7,10,20,0,0);
    inner_finish(state.graveyard.release+1,9,12,0,40,0,0);
    gap68_record(&stats,&state,3,150,1);
    state.graveyard=DcParts{};
    state.elapsed[2]=22;
    state.parts=TriggerParts{{1,2,3,4,5,1,2},127,0,7050,3};
    inner_finish(&state.parts.action,10,12,20,30,1,42);
    state.dc_cycles=1000;
    gap68_record(&stats,&state,24,80,2);
    state.parts=TriggerParts{};
    gap68_record(&stats,&state,2,200,3);
    Gap68 skipped{};
    gap68_record(&stats,&skipped,0,10,4);
    if (stats.fd.count!=2 || stats.fd.total!=23 || stats.fd.peak!=22 ||
        stats.fd.step!=2 || stats.fd.peak_cycles!=500 || stats.dc.count!=3 ||
        stats.dc.step!=1 || stats.dc.total!=240 || stats.dc.peak_cycles!=0) return 0;
    if (gap68_remaining(&state,2)!=-1 || trigger_remaining(&stats.parts,stats.fd.peak)!=4 ||
        stats.parts.raw!=7050 || stats.parts.actions_plus_one!=3 || !check_trigger()) return 0;
    if (dc_remaining(&stats.graveyard,stats.dc.peak)!=90 || !check_dc()) return 0;
    if (stats.graveyard.release[0].method!=20 || stats.graveyard.release[1].total!=3 ||
        stats.parts.action.type!=42 || !check_action_peak() || !check_release_peak() || !check_events()) return 0;
    state=Gap68{{29980,10,474150},7,0};
    if (gap68_remaining(&state,504160)!=20) return 0;
    state.invalid=1;
    return gap68_remaining(&state,504160)==-1;
}

extern "C" int check_gap68_log(Gap68 *sample,const char *line)
{
    if (!line) {
        *sample=Gap68{{1,1,3},7,0};
        return 1;
    }
    return !__builtin_strcmp(line,"gap68: mask=7 fce2=1.000 fd07=1.000 fd35=3.000 rest=1.000");
}
