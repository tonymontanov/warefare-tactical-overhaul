// Runs in the x86 integration test against the actual Logic code bytes.
#include "../native/src/gap68.h"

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
    gap68_record(&stats,&state,3,150,1);
    state.elapsed[2]=22;
    state.parts=TriggerParts{{1,2,3,4,5,1,2},127,0,7050,3};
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
