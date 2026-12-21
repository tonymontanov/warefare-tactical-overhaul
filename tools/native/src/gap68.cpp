#include "gap68.h"
#include "event_timing.cpp"
#include "action_peak.cpp"
#include "release_peak.cpp"

// Проба кэша одного шага. Движок всегда получает собственный ответ.
// Совпадение координат не гарантирует, что состояние сцены сохранилось.
int segment_probe(SegmentSlot *slot,const unsigned *key,unsigned result)
{
    unsigned diff=0;
    for(unsigned i=0;i<10;++i) diff|=slot->key[i]^key[i];
    const int hit=slot->used && !diff ? (slot->result==(result&255) ? 1 : -1) : 0;
    __builtin_memcpy(slot->key,key,sizeof slot->key);
    slot->result=result&255;
    slot->used=1;
    return hit;
}

void inner_finish(InnerPeak *p,long long start,long long stop,unsigned table,unsigned method,
                  unsigned index,unsigned type)
{
    p->busy=0;
    if (start<=0 || stop<start || p->total>0x7fffffffffffffffLL-(stop-start)) {
        p->invalid=1;
        return;
    }
    const auto elapsed=stop-start;
    p->total+=elapsed;
    if (++p->count==1 || elapsed>p->peak) {
        p->peak=elapsed;
        p->table=table;
        p->method=method;
        p->index=index;
        p->type=type;
    }
}

int inner_valid(const InnerPeak *p,long long budget)
{
    return !p->busy && !p->active && !p->invalid && p->peak>=0 && p->peak<=p->total &&
           p->total<=budget && (p->count || !p->total);
}

// Only the three indirect calls inside Logic +19FCC4..+19FD36.
// Keep the original dt address, ECX and the per-object virtual dispatch.
// +19FD35 may be skipped. The enclosing branch can skip all three.
namespace gap68 {
using Method = unsigned (__attribute__((fastcall)) *)(void *,unsigned,void *);
static Gap68 *sample;
static GapClock read_clock;
static ThreadCycles query_cycles;
static unsigned trigger_method;
static TriggerReadable readable;

// Each original thiscall pops one pointer. Preserve ECX, the raw argument
// and EAX. Only the owner of the enclosing FD35 sample may write timings.
static Method original[7];
template<unsigned I>
static unsigned __attribute__((fastcall)) part(void *self,unsigned edx,void *arg)
{
    auto begin=read_clock();
    const bool record=begin && sample->parts.active;
    if constexpr (I==1) {
        if (record) {
            // +197850 may release the queue entry. Snapshot it before dispatch.
            trigger_identity(&sample->parts,arg,readable);
            sample->parts.action.owner=reinterpret_cast<unsigned>(arg);
            sample->parts.action.active=1;
            begin=read_clock();
        }
    }
    const auto result=original[I](self,edx,arg);
    if (record) {
        const auto end=read_clock();
        auto &p=sample->parts;
        if constexpr (I==1) {
            p.action.active=0;
            p.action.owner=0;
        }
        if (!begin || end<begin || (p.mask>>I)) p.mask|=0x80;
        else {
            p.mask|=1u<<I;
            p.elapsed[I]=end-begin;
        }
    }
    return result;
}

struct DirectCall { unsigned site, target; Method hook; };
static constexpr DirectCall calls[]={
    {0x198452,0x2B5270,part<0>},{0x198485,0x197850,part<1>},
    {0x1984BE,0x194740,part<2>},{0x1984CA,0x1947C0,part<3>},
    {0x1984D6,0x194840,part<4>},{0x1984E2,0x1948C0,part<5>},
    {0x19853E,0x194940,part<6>}
};

template<unsigned Index,unsigned Offset>
static unsigned __attribute__((fastcall)) measure(void *self,unsigned,void *dt)
{
    const char *table;
    Method method;
    __builtin_memcpy(&table,self,sizeof table);
    __builtin_memcpy(&method,table+Offset,sizeof method);
    const auto begin=read_clock();
    const auto cycles=Index==2 && begin ? gap68_cycles() : -1;
    if constexpr (Index==2)
        if (begin) sample->parts.active=trigger_method==reinterpret_cast<unsigned>(method);
    const auto result=method(self,reinterpret_cast<unsigned>(method),dt);
    if (begin) {
        if constexpr (Index==2) sample->parts.active=0;
        const auto finish=Index==2 && cycles>=0 ? gap68_cycles() : -1;
        const auto end=read_clock();
        if (end>=begin) {
            if (sample->mask!=((1u<<Index)-1)) sample->invalid=1;
            sample->mask|=1u<<Index;
            sample->elapsed[Index]=end-begin;
            if constexpr (Index==2) {
                sample->fd_cycles=cycles>=0 && finish>=cycles ? finish-cycles : -1;
                sample->method=reinterpret_cast<unsigned>(method);
                sample->table=reinterpret_cast<unsigned>(table);
            }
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
    static_assert(sizeof(void*)==4 && sizeof(InnerPeak)==56 && sizeof(Gap68)==432 && sizeof(TailStats)==448);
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

// Only replace the dispatch inside the existing benchmark hook. Match the
// entire function, including this, stack argument setup and RET 4.
int dc_prepare(const unsigned char *site,DcMethods *m,TriggerReadable readable,GapClock clock)
{
    constexpr unsigned char body[]={
        0x56,0x8b,0xf1,0xe8,0x38,0xfc,0xff,0xff,0x8b,0xce,0xe8,0x21,0xfe,0xff,0xff,
        0x8b,0x44,0x24,0x08,0x50,0x8b,0xce,0xe8,0xa5,0xf2,0xff,0xff,0x5e,0xc2,4,0};
    static_assert(sizeof body==WTO_DC_SIZE);
    if (!clock || !readable || __builtin_memcmp(site,body,sizeof body)) return 0;
    const auto target=[site](unsigned off) {
        unsigned delta;
        __builtin_memcpy(&delta,site+off+1,4);
        return reinterpret_cast<unsigned>(site)+off+5+delta;
    };
    *m={reinterpret_cast<DcQueue>(target(3)),reinterpret_cast<DcQueue>(target(10)),
        reinterpret_cast<DcTimers>(target(22)),readable,clock};
    return 1;
}

unsigned dc_measure(const DcMethods *m,DcParts *p,void *self,void *dt)
{
    // Earlier callbacks can enqueue work for later phases. Read the vector
    // bounds at each phase, without touching or retaining the elements.
    const bool valid=m->readable(self,0x30);
    unsigned result=0;
    for (unsigned i=0;i<3;++i) {
        p->count[i]=-1;
        if (valid) {
            unsigned bounds[2];
            __builtin_memcpy(bounds,static_cast<char *>(self)+0x10+12*i,sizeof bounds);
            const unsigned stride=i==2 ? 8 : 4;
            const unsigned bytes=bounds[1]-bounds[0];
            if (bounds[1]>=bounds[0] && (!bytes || bounds[0]) &&
                !(bounds[0]&3) && !(bytes%stride))
                p->count[i]=int(bytes/stride);
        }
        const auto start=m->clock();
        if (i==0) {
            p->release[0].active=p->release[1].active=1;
            m->first(self,0);
            p->release[0].active=p->release[1].active=0;
        }
        else if (i==1) m->second(self,0);
        else result=m->timers(self,0,dt);
        const auto stop=m->clock();
        if (start>0 && stop>=start && p->mask==((1u<<i)-1)) {
            p->elapsed[i]=stop-start;
            p->mask|=1u<<i;
        } else p->mask|=8;
    }
    return result;
}

long long dc_remaining(const DcParts *p,long long budget)
{
    if (p->mask!=7) return -1;
    for (auto elapsed:p->elapsed) {
        if (elapsed<0 || elapsed>budget) return -1;
        budget-=elapsed;
    }
    return budget;
}

void trigger_identity(TriggerParts *p,void *arg,TriggerReadable readable)
{
    // +197850 reads the packed ID. +2B3520 counts 24-byte entries in [+4,+8).
    unsigned fields[3];
    p->actions_plus_one=0;
    if (!arg || !readable || !readable(arg,sizeof fields)) return;
    __builtin_memcpy(fields,arg,sizeof fields);
    const unsigned start=fields[1],end=fields[2];
    if (end<start || (start&3) || (end-start)%24 || end-start>65536u*24) return;
    if (end!=start && (!start || !readable(reinterpret_cast<void *>(start),end-start))) return;
    p->raw=fields[0];
    p->actions_plus_one=(end-start)/24+1;
}

int trigger_prepare(const unsigned char *site,unsigned char *out,TriggerReadable readable)
{
    constexpr unsigned base=TRIGGER_BASE-0x10000000u;
    for (const auto &call:gap68::calls) {
        const auto p=site+(call.site-base);
        unsigned delta;
        __builtin_memcpy(&delta,p+1,4);
        if (*p!=0xe8 || call.site+5+delta!=call.target) return 0;
    }
    __builtin_memcpy(out,site,TRIGGER_SIZE);
    gap68::trigger_method=reinterpret_cast<unsigned>(site);
    gap68::readable=readable;
    const unsigned image=gap68::trigger_method-base;
    unsigned i=0;
    for (const auto &call:gap68::calls) {
        gap68::original[i++]=reinterpret_cast<gap68::Method>(image+call.target);
        const unsigned delta=reinterpret_cast<unsigned>(call.hook)-(image+call.site+5);
        __builtin_memcpy(out+(call.site-base)+1,&delta,4);
    }
    return 1;
}

long long trigger_remaining(const TriggerParts *p,long long budget)
{
    // update and four event lists are mandatory. Queue and extra may be skipped.
    if (p->active || (p->mask&~0x42u)!=0x3d) return -1;
    for (unsigned i=0;i<7;++i) {
        const auto elapsed=p->elapsed[i];
        if (elapsed<0 || elapsed>budget || (elapsed && !(p->mask&(1u<<i)))) return -1;
        budget-=elapsed;
    }
    return budget;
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

void gap68_init_cycles(ThreadCycles query) { gap68::query_cycles=query; }

long long gap68_cycles()
{
    unsigned long long value;
    // Current thread pseudo-handle. The counter is optional on older systems.
    if (!gap68::query_cycles || !gap68::query_cycles(reinterpret_cast<void *>(-2),&value)) return -1;
    return static_cast<long long>(value);
}

void gap68_record(TailStats *stats,const Gap68 *sample,long long budget,long long dc,unsigned step)
{
    if (dc<0 || budget<0 || gap68_remaining(sample,budget)<0) return;
    auto add=[step](CallStats &s,long long elapsed,long long cycles) {
        s.total+=elapsed;
        if (++s.count==1 || elapsed>s.peak) {
            s.peak=elapsed;
            s.peak_cycles=cycles;
            s.step=step;
        }
    };
    add(stats->dc,dc,sample->dc_cycles);
    if (stats->dc.step==step) stats->graveyard=sample->graveyard;
    if (sample->mask==7) {
        add(stats->fd,sample->elapsed[2],sample->fd_cycles);
        if (stats->fd.step==step) {
            stats->method=sample->method;
            stats->table=sample->table;
            stats->parts=sample->parts;
        }
    }
}
