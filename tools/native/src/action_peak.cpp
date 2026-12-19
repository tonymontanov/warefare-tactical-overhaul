#include "gap68.h"

namespace action_peak {
using Method=unsigned (__attribute__((fastcall)) *)(void *,unsigned);
static InnerPeak *data;
static GapClock clock;
static TriggerReadable readable;

// Logic +2B38E0: [trigger+4,trigger+8) contains 24-byte records.
static unsigned action_type(unsigned owner,unsigned index)
{
    unsigned fields[3],type;
    auto trigger=reinterpret_cast<void *>(owner);
    if (!trigger || !readable(trigger,sizeof fields)) return ~0u;
    __builtin_memcpy(fields,trigger,sizeof fields);
    const unsigned start=fields[1],end=fields[2];
    if (!start || (start&3) || end<start || (end-start)%24 ||
        index>=(end-start)/24) return ~0u;
    auto ptr=reinterpret_cast<void *>(start+24*index+4);
    if (!readable(ptr,sizeof type)) return ~0u;
    __builtin_memcpy(&type,ptr,sizeof type);
    return type;
}

static unsigned __attribute__((fastcall)) measure(void *self,unsigned)
{
    unsigned table;
    Method method;
    __builtin_memcpy(&table,self,4);
    __builtin_memcpy(&method,reinterpret_cast<void *>(table+4),4);
    const auto start=clock();
    if (!start || !data->active || data->busy) return method(self,table);
    // +18E4B4..BD only reaches the call for [ECX+C]==EBX and [ECX+8]==EBP.
    // Recover both from the object before dispatch; it can be released inside.
    unsigned owner,index;
    __builtin_memcpy(&owner,static_cast<char *>(self)+8,4);
    if (owner!=data->owner) return method(self,table);
    data->busy=1;
    __builtin_memcpy(&index,static_cast<char *>(self)+12,4);
    const unsigned type=action_type(owner,index);
    const unsigned result=method(self,table);
    inner_finish(data,start,clock(),table,reinterpret_cast<unsigned>(method),index,type);
    return result;
}
}

int action_prepare(const unsigned char *site,unsigned char *out,InnerPeak *data,
                   GapClock clock,TriggerReadable readable)
{
    static_assert(sizeof(void *)==4);
    constexpr unsigned char original[]={0x8b,0x11,0x8b,0x42,0x04,0xff,0xd0};
    if (!site || !out || !data || !clock || !readable ||
        __builtin_memcmp(site,original,sizeof original)) return 0;
    const unsigned delta=reinterpret_cast<unsigned>(action_peak::measure)-
                         reinterpret_cast<unsigned>(site+5);
    out[0]=0xe8;
    __builtin_memcpy(out+1,&delta,4);
    out[5]=out[6]=0x90;
    action_peak::data=data;
    action_peak::clock=clock;
    action_peak::readable=readable;
    return 1;
}
