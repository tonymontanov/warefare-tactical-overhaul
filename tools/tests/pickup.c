/* tcc -m32 -Wall -I tools/native/src -run tools/tests/pickup.c */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <assert.h>
#include <string.h>
#define FAST __attribute__((fastcall))
static int g_engine_ok, calls, logs, getter_calls, allow;
static char logline[512];
static void wto_logf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap,fmt);
    vsnprintf(logline,sizeof logline,fmt,ap);
    va_end(ap);
    ++logs;
}
static void *logic_addr(unsigned);
static int fix_call(unsigned, unsigned, void *);
static int readable(const void *p, unsigned n) { return p && !IsBadReadPtr(p,n); }
#include "pickup.inc"

static void *carrier[5], *entity[1], *facets[6], *inventory[1], *vt[29], *depot[9];
static void *info[50], *ground[2], *table;
static int row[9], replacement[9];
static PickupPair entry, prototype;
static char *FAST get_facets(char *p) { ++getter_calls; assert(p==(char *)entity); return (char *)facets; }
static char *FAST get_depot(char *p) { ++getter_calls; assert(p==(char *)inventory); return (char *)depot; }
static void FAST apply(char *p, int edx, char *i, void *vec)
{
    assert(p==(char *)carrier && edx==123 && i==(char *)info && vec==ground);
    ++calls;
    depot[2]=replacement;
    depot[3]=replacement+9;
}
static void *logic_addr(unsigned va)
{
    if (va==PICKUP_APPLY) return (void *)apply;
    assert(va==PICKUP_DEPOT);
    return &table;
}
static int fix_call(unsigned site, unsigned target, void *hook)
{
    assert(site==0x100E9170 && target==0x10214FC0 && hook==(void *)pickup_hook);
    return allow;
}
static void run(void)
{
    int old=calls;
    pickup_hook((char *)carrier,123,(char *)info,ground);
    assert(calls==old+1);
}
int main(void)
{
    int old;
    install_pickup(); assert(!pickup_apply && !logs);
    g_engine_ok=1;
    install_pickup(); assert(!pickup_apply);
    allow=1;
    install_pickup(); assert(pickup_apply==apply);
    carrier[4]=entity; entity[0]=inventory[0]=vt; facets[5]=inventory;
    vt[0x4c/4]=(void *)get_facets; vt[0x70/4]=(void *)get_depot;
    depot[0]=&table; depot[2]=row; depot[3]=row+9;
    row[0]=replacement[0]=(int)&entry;
    row[1]=80; row[2]=50; row[4]=1;
    replacement[1]=180; replacement[2]=90; replacement[4]=2;
    entry.key=prototype.key=&entry; entry.count=40; prototype.count=100;
    info[48]=&prototype; info[49]=&prototype+1;
    ground[0]=&entry; ground[1]=&entry+1;
    *(float *)&depot[8]=0.75f;
    run();
    assert(strstr(logline,"ground=40 template=100 stock/cap/users=50/80/1 -> 90/180/2 factor=0.75"));
    assert(row[2]==50 && replacement[2]==90 && entry.count==40 && prototype.count==100);
    depot[2]=depot[3]=0; run(); assert(strstr(logline,"0/0/0 -> 90/180/2"));
    depot[0]=0; run(); assert(strstr(logline,"-1/-1/-1 -> -1/-1/-1"));
    ground[1]=ground[0]; run(); assert(strstr(logline,"empty"));
    ground[1]=(char *)ground[0]+1; run(); assert(strstr(logline,"invalid"));
    ground[1]=&entry+1;
    while (calls<24) run();
    old=getter_calls; logs=0; run(); assert(!logs && old==getter_calls);
    puts("B-17 pickup observer OK");
    return 0;
}
