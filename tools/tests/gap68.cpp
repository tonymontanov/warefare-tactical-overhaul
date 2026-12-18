// Runs in the x86 integration test against the actual Logic code bytes.
#include "../native/src/gap68.h"

namespace {
using Hook=unsigned (__attribute__((fastcall)) *)(void *,unsigned,void *);
static long long stamp;
long long tick() { return ++stamp; }
static unsigned __attribute__((fastcall)) mock(void *self,unsigned target,void *dt)
{
    return self && target==reinterpret_cast<unsigned>(mock) && dt==&stamp ? 0x12345678 : 0;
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
    if (gap68_remaining(&state,2)!=-1) return 0;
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
