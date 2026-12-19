#include "gap68.h"

// Logic +DC413 tests AL before +DC437 can dispose of the object.
namespace release_peak {
using Predicate=unsigned (__attribute__((cdecl)) *)(void *);
using Method=unsigned (__attribute__((fastcall)) *)(void *,unsigned,unsigned);
Predicate predicate;
static InnerPeak *peaks;
static GapClock timer;

template<unsigned I,typename Call>
static unsigned measure(unsigned table,unsigned method,Call call)
{
    const auto start=timer();
    if (!start || !peaks[I].active || peaks[0].busy || peaks[1].busy) return call();
    peaks[I].busy=1;
    const auto result=call();
    inner_finish(peaks+I,start,timer(),table,method,0,0);
    return result;
}

static unsigned __attribute__((cdecl)) test_object(void *object)
{
    return measure<1>(0,reinterpret_cast<unsigned>(predicate),[=]{return predicate(object);});
}

static unsigned __attribute__((fastcall)) dispose(void *object,unsigned,unsigned flag)
{
    // Both loads replace the original MOVs. The object can be gone on return.
    unsigned table;
    Method target;
    __builtin_memcpy(&table,object,4);
    __builtin_memcpy(&target,reinterpret_cast<void *>(table),4);
    const auto method=reinterpret_cast<unsigned>(target);
    return measure<0>(table,method,[=]{return target(object,method,flag);});
}
}

int release_prepare(const unsigned char *site,unsigned char *out,InnerPeak *data,
                    GapClock clock,TriggerReadable readable)
{
    constexpr unsigned char body[]={
        0xe8,0x58,0x78,0x17,0x00,0x83,0xc4,0x04,0x84,0xc0,0x75,0x1a,0x8b,0x06,0x3b,0xc3,
        0x74,0x14,0x39,0x58,0x08,0x74,0x0f,0x8b,0x48,0x08,0x3b,0xcb,0x74,0x08,
        0x8b,0x01,0x8b,0x10,0x6a,0x01,0xff,0xd2};
    static_assert(sizeof body==WTO_RELEASE_SIZE && sizeof(void *)==4);
    if (!site || !out || !data || !clock || !readable ||
        !readable(const_cast<unsigned char *>(site),sizeof body) ||
        __builtin_memcmp(site,body,sizeof body)) return 0;
    const auto base=reinterpret_cast<unsigned>(site);
    release_peak::predicate=reinterpret_cast<release_peak::Predicate>(base+(0x10253c70u-WTO_RELEASE_SITE));
    release_peak::peaks=data;
    release_peak::timer=clock;
    __builtin_memcpy(out,body,sizeof body);
    const auto redirect=[=](unsigned offset,auto hook){
        const unsigned delta=reinterpret_cast<unsigned>(hook)-(base+offset+5);
        out[offset]=0xe8;
        __builtin_memcpy(out+offset+1,&delta,4);
    };
    redirect(0,release_peak::test_object);
    out[30]=0x6a;
    out[31]=1;
    redirect(32,release_peak::dispose);
    out[37]=0x90;
    return 1;
}
