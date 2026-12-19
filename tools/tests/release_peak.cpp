#include "../native/src/gap68.h"

namespace release_peak {
extern unsigned (__attribute__((cdecl)) *predicate)(void *);
}

namespace release_test {
using Method=unsigned (__attribute__((fastcall)) *)(void *,unsigned,unsigned);
static Method table;
static Method *object;
static decltype(release_peak::predicate) check;
static long long stamp;
static long long tick() { return stamp ? ++stamp : 0; }
static int readable(void *,unsigned n) { return n==WTO_RELEASE_SIZE; }
static unsigned __attribute__((cdecl)) test_object(void *arg)
{
    return arg==&object ? 0xabcdef01u : 0;
}
static unsigned __attribute__((fastcall)) dispose(void *arg,unsigned edx,unsigned flag)
{
    if (arg!=&object || edx!=reinterpret_cast<unsigned>(dispose) || flag!=1 ||
        check(arg)!=0xabcdef01u) return 0;
    object=nullptr;
    return 0xfedcba98u;
}

static bool run()
{
    unsigned char code[]={
        0xe8,0x58,0x78,0x17,0x00,0x83,0xc4,0x04,0x84,0xc0,0x75,0x1a,0x8b,0x06,0x3b,0xc3,
        0x74,0x14,0x39,0x58,0x08,0x74,0x0f,0x8b,0x48,0x08,0x3b,0xcb,0x74,0x08,
        0x8b,0x01,0x8b,0x10,0x6a,0x01,0xff,0xd2};
    unsigned char patch[sizeof code]={},blank[sizeof code]={};
    InnerPeak peaks[2]={};
    for (auto &byte:code) {
        byte^=1;
        if (release_prepare(code,patch,peaks,tick,readable) ||
            __builtin_memcmp(blank,patch,sizeof code)) return false;
        byte^=1;
    }
    if (!release_prepare(code,patch,peaks,tick,readable) ||
        patch[0]!=0xe8 || __builtin_memcmp(code+5,patch+5,25) ||
        patch[30]!=0x6a || patch[31]!=1 || patch[32]!=0xe8 || patch[37]!=0x90 ||
        reinterpret_cast<unsigned>(release_peak::predicate)!=reinterpret_cast<unsigned>(code)+5+0x177858)
        return false;
    const auto address=[&](unsigned off) {
        unsigned delta;
        __builtin_memcpy(&delta,patch+off+1,4);
        return reinterpret_cast<unsigned>(code)+off+5+delta;
    };
    check=reinterpret_cast<decltype(check)>(address(0));
    const auto drop=reinterpret_cast<Method>(address(32));
    release_peak::predicate=test_object;
    table=dispose;
    stamp=1;
    for (unsigned i=0;i<3;++i) {
        object=&table;
        peaks[0].active=peaks[1].active=i!=0;
        if (i==1) stamp=0;
        if (i==2) stamp=1;
        if (check(&object)!=0xabcdef01u || drop(&object,0,1)!=0xfedcba98u || object) return false;
    }
    return peaks[0].count==1 && peaks[0].total==2 && peaks[0].peak==2 &&
        peaks[0].method==reinterpret_cast<unsigned>(dispose) &&
        peaks[0].table==reinterpret_cast<unsigned>(&table) && !peaks[0].busy &&
        peaks[1].count==1 && peaks[1].total==1 && peaks[1].peak==1 &&
        peaks[1].method==reinterpret_cast<unsigned>(test_object) &&
        !peaks[1].table && !peaks[1].busy;
}
}

bool check_release_peak() { return release_test::run(); }
