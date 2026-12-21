#include "gap68.h"

// Each caller pops its own arguments. Forward the raw x86 words, including
// the float and any destination storage supplied by the engine.
namespace event_timing {
struct Site { unsigned rva,target,bytes; };
constexpr Site sites[]={{0x198b7e,0x24c550,20},{0x198bce,0x24ac60,24},
                        {0x254215,0x246b70,8},{0x2542ed,0x95250,8}};
static unsigned targets[4];
static GapClock timer;
static Gap68 *step;

template<unsigned I,typename... Args>
static unsigned __attribute__((cdecl)) measure(Args... args)
{
    using Fn=unsigned (__attribute__((cdecl)) *)(Args...);
    const auto original=reinterpret_cast<Fn>(targets[I]);
    auto *pair=I<2 ? step->parts.spawn : step->graveyard.death;
    const auto &outer=I<2 ? step->parts.action : step->graveyard.release[1];
    if (!outer.busy || pair[0].busy || pair[1].busy) return original(args...);
    const auto start=timer();
    if (start<=0) return original(args...);
    auto &s=pair[I%2];
    s.busy=1;
    const auto result=original(args...);
    const auto stop=timer();
    if (stop<start || s.total>0x7fffffffffffffffLL-(stop-start)) return result;
    const auto dt=stop-start;
    s.total+=dt;
    if (dt>s.peak) s.peak=dt;
    ++s.count;
    s.busy=0;
    return result;
}
using U=unsigned;
static NavUpdate original_nav;
static EventTiming *nav;
static GapClock nav_timer;
static unsigned wrapper(unsigned i)
{
    switch (i) {
    case 0: return U(&measure<0,U,U,U,U,U>);
    case 1: return U(&measure<1,U,U,U,U,U,U>);
    case 2: return U(&measure<2,U,U>);
    default:return U(&measure<3,U,U>);
    }
}
}

// PathFinderUtils::update(long). Обе точки используют один импорт.
int nav_prepare(const unsigned char *a,const unsigned char *b,NavUpdate target,
                EventTiming *stats,GapClock timer)
{
    constexpr unsigned char first[]={0xe8,0xb1,0x20,0x19,0,0x83,0xc4,4,0x5e,0xc2,4,0};
    constexpr unsigned char second[]={0xe8,0x58,0x20,0x19,0,0x83,0xc4,4,0x5f,0x5e,0x59,0xc3};
    if (!target || !stats || !timer || __builtin_memcmp(a,first,sizeof first) ||
        __builtin_memcmp(b,second,sizeof second)) return 0;
    event_timing::original_nav=target;
    event_timing::nav=stats;
    event_timing::nav_timer=timer;
    return 1;
}

void nav_update(int dt)
{
    using namespace event_timing;
    const auto start=nav_timer();
    if (start<=0 || nav->busy) return original_nav(dt);
    nav->busy=1;
    original_nav(dt);
    const auto end=nav_timer();
    if (end<start || nav->total>0x7fffffffffffffffLL-(end-start)) return;
    const auto cost=end-start;
    nav->total+=cost;
    if (cost>nav->peak) nav->peak=cost;
    ++nav->count;
    nav->busy=0;
}

unsigned event_site(unsigned i)
{
    return i<4 ? 0x10000000u+event_timing::sites[i].rva : 0;
}
int event_prepare(unsigned i,const unsigned char *site,unsigned char *patch,Gap68 *sample,GapClock clock)
{
    if (i>=4 || !site || !patch || !sample || !clock) return 0;
    const auto spec=event_timing::sites[i];
    unsigned offset;
    __builtin_memcpy(&offset,site+1,4);
    if (site[0]!=0xe8 || spec.rva+5+offset!=spec.target ||
        site[5]!=0x83 || site[6]!=0xc4 || site[7]!=spec.bytes) return 0;
    event_timing::targets[i]=unsigned(site)+5+offset;
    event_timing::step=sample;
    event_timing::timer=clock;
    const auto delta=event_timing::wrapper(i)-(unsigned(site)+5);
    patch[0]=0xe8;
    __builtin_memcpy(patch+1,&delta,4);
    return 1;
}

int event_valid(const EventTiming *p,long long budget)
{
    for (unsigned i=0;i<2;++i) {
        if (p[i].busy || p[i].peak<0 || p[i].peak>p[i].total || p[i].total>budget ||
            (!p[i].count && p[i].total)) return 0;
        budget-=p[i].total;
    }
    return p[0].count || p[1].count;
}
