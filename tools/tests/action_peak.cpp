#include "../native/src/gap68.h"

namespace action_peak_test {
using Method=unsigned (__attribute__((fastcall)) *)(void *,unsigned);
static Method hook,table[2];
static unsigned trigger[3],entries[12],self[4],calls;
static long long now;
static bool nested,deny;
static long long tick() { return now; }
static int readable(void *ptr,unsigned size)
{
    return (ptr==trigger && size==12) ||
           (!deny && size==4 && (ptr==entries+1 || ptr==entries+7));
}
static unsigned __attribute__((fastcall)) dispatch(void *object,unsigned edx)
{
    ++calls;
    if (object!=self || edx!=reinterpret_cast<unsigned>(table)) return 0;
    if (nested) {
        nested=false;
        if (hook(self,0)!=0x12345678) return 0;
    }
    // Both index and action data can change during the call.
    self[3]=0;
    entries[7]=0;
    now+=7;
    return 0x12345678;
}

static bool run()
{
    unsigned char code[]={0x8b,0x11,0x8b,0x42,0x04,0xff,0xd0},patch[7]{};
    InnerPeak p{};
    for (auto &byte:code) {
        byte^=1;
        if (action_prepare(code,patch,&p,tick,readable)) return false;
        byte^=1;
        for (auto b:patch) if (b) return false;
    }
    if (!action_prepare(code,patch,&p,tick,readable) || patch[0]!=0xe8 ||
        patch[5]!=0x90 || patch[6]!=0x90) return false;
    unsigned delta;
    __builtin_memcpy(&delta,patch+1,4);
    hook=reinterpret_cast<Method>(reinterpret_cast<unsigned>(code+5)+delta);
    table[1]=dispatch;
    trigger[1]=reinterpret_cast<unsigned>(entries);
    trigger[2]=trigger[1]+sizeof entries;
    self[0]=reinterpret_cast<unsigned>(table);
    self[2]=reinterpret_cast<unsigned>(trigger);
    calls=0;
    nested=deny=false;
    now=1;
    auto invoke=[] { return hook(self,0)==0x12345678; };
    if (!invoke()) return false;
    p.active=1;
    if (!invoke()) return false; // different owner
    p.owner=self[2];
    now=0;
    if (!invoke() || p.count || p.busy || p.invalid || calls!=3) return false;
    nested=true;
    self[3]=1;
    entries[7]=41;
    if (!invoke() || p.count!=1 || p.busy || p.invalid || calls!=5 ||
        p.peak!=14 || p.total!=14 || p.table!=self[0] || p.index!=1 ||
        p.type!=41 || p.method!=reinterpret_cast<unsigned>(dispatch)) return false;
    if (!invoke() || p.count!=2 || p.total!=21 || p.peak!=14 || p.type!=41) return false;
    for (unsigned i=0;i<3;++i) {
        p=InnerPeak{};
        p.active=1;
        p.owner=self[2];
        self[3]=i==0 ? 2 : 1;
        deny=i==1;
        if (i==2) trigger[2]--;
        if (!invoke() || p.count!=1 || p.type!=~0u || p.busy || p.invalid) return false;
    }
    return calls==9;
}
}

static bool check_action_peak() { return action_peak_test::run(); }
