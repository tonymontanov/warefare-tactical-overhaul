#include "gap68.h"

// Only the three indirect calls inside Logic +19FCC4..+19FD36.
// Keep the original dt address, ECX and the per-object virtual dispatch.
// +19FD35 may be skipped. The enclosing branch can skip all three.
namespace gap68 {
using Method = unsigned (__attribute__((fastcall)) *)(void *,unsigned,void *);
static Gap68 *sample;
static GapClock read_clock;

template<unsigned Index,unsigned Offset>
static unsigned __attribute__((fastcall)) measure(void *self,unsigned,void *dt)
{
    const char *table;
    Method method;
    __builtin_memcpy(&table,self,sizeof table);
    __builtin_memcpy(&method,table+Offset,sizeof method);
    const auto begin=read_clock();
    const auto result=method(self,reinterpret_cast<unsigned>(method),dt);
    if (begin) {
        const auto end=read_clock();
        if (end>=begin) {
            if (sample->mask!=((1u<<Index)-1)) sample->invalid=1;
            sample->mask|=1u<<Index;
            sample->elapsed[Index]=end-begin;
        }
    }
    return result;
}

struct Site {
    unsigned offset, size;
    unsigned char original[14];
    Method hook;
};
static const Site sites[]={
    {0,12,{0x8b,0x11,0x8b,0x52,0x50,0x8d,0x44,0x24,8,0x50,0xff,0xd2},measure<0,0x50>},
    {0x23,14,{0x8b,0x10,0x8b,0x52,0x24,0x8d,0x4c,0x24,8,0x51,0x8b,0xc8,0xff,0xd2},measure<1,0x24>},
    {0x51,14,{0x8b,0x10,0x8b,0x52,0x2c,0x8d,0x4c,0x24,8,0x51,0x8b,0xc8,0xff,0xd2},measure<2,0x2c>}
};
}

int gap68_prepare(const unsigned char *site,unsigned char *out,Gap68 *data,GapClock clock)
{
    static_assert(sizeof(void*)==4 && sizeof(Gap68)==32);
    for (const auto &s:gap68::sites)
        if (__builtin_memcmp(site+s.offset,s.original,s.size)) return 0;
    __builtin_memcpy(out,site,GAP68_SIZE);
    for (const auto &s:gap68::sites) {
        auto *p=out+s.offset;
        const auto setup=s.size-7; // remove vtable lookup and call edx
        __builtin_memcpy(p,s.original+5,setup);
        p[setup]=0xe8;
        const unsigned delta=reinterpret_cast<unsigned>(s.hook)-
                             reinterpret_cast<unsigned>(site+s.offset+setup+5);
        __builtin_memcpy(p+setup+1,&delta,4);
        p[setup+5]=p[setup+6]=0x90;
    }
    gap68::sample=data;
    gap68::read_clock=clock;
    return 1;
}

long long gap68_remaining(const Gap68 *data,long long budget)
{
    if (data->invalid || (data->mask!=0 && data->mask!=3 && data->mask!=7)) return -1;
    for (unsigned i=0;i<3;i++) {
        const auto t=data->elapsed[i];
        if (t<0 || t>budget || (t && !(data->mask&(1u<<i)))) return -1;
        budget-=t;
    }
    return budget;
}
