#include "../native/src/gap68.h"
namespace event_test {
long long clock() {return 1;}
int forwarded;
void update(int dt){forwarded+=dt;}
bool verify()
{
    unsigned char a[]={0xe8,0xb1,0x20,0x19,0,0x83,0xc4,4,0x5e,0xc2,4,0};
    unsigned char b[]={0xe8,0x58,0x20,0x19,0,0x83,0xc4,4,0x5f,0x5e,0x59,0xc3};
    EventTiming nav{};
    if(!nav_prepare(a,b,update,&nav,clock))return false;
    forwarded=0;
    nav_update(23);
    if(nav.count!=1 || nav.busy || forwarded!=23)return false;
    b[7]=8;
    if(nav_prepare(a,b,update,&nav,clock))return false;
    SegmentSlot slot{};
    unsigned key[10]{};
    if(segment_probe(&slot,key,1)!=0 || segment_probe(&slot,key,257)!=1 ||
       segment_probe(&slot,key,0)!=-1)return false;
    for(auto& x:key){
        x^=0x80000000u;
        if(segment_probe(&slot,key,0)!=0)return false;
    }
    unsigned char sites[][8]={
        {0xe8,0xcd,0x39,0x0b,0,0x83,0xc4,20},
        {0xe8,0x8d,0x20,0x0b,0,0x83,0xc4,24},
        {0xe8,0x56,0x29,0xff,0xff,0x83,0xc4,8},
        {0xe8,0x5e,0x0f,0xe4,0xff,0x83,0xc4,8}
    };
    Gap68 sample{};
    unsigned char patch[5];
    for (unsigned i=0;i<4;i++) {
        for (auto &b:sites[i]) {
            b^=1;
            if (event_prepare(i,sites[i],patch,&sample,clock)) return false;
            b^=1;
        }
        if (!event_prepare(i,sites[i],patch,&sample,clock) || patch[0]!=0xe8) return false;
    }
    EventTiming p[]={{5,4,2,0},{6,6,1,0}};
    if (event_valid(p,10) || !event_valid(p,11)) return false;
    p[0].busy=1;
    if (event_valid(p,11)) return false;
    p[0]={};
    p[1].peak=7;
    return !event_valid(p,11);
}
}
static bool check_events() {return event_test::verify();}
