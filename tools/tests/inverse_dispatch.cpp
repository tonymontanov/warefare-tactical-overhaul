#include "../native/src/geometry.h"
extern "C" int puts(const char *);

namespace {
unsigned calls, checks, tid=1;
unsigned long __attribute__((stdcall)) thread_id() { return tid; }
void __attribute__((fastcall)) original(unsigned *p) { ++calls; p[15]^=1; }
void __attribute__((fastcall)) validate(unsigned *p) { ++checks; original(p); }
InverseEntry live[INVERSE_SLOTS], replay[INVERSE_SLOTS];
}

extern "C" int main()
{
    InverseEntry *table=live;
    InverseCallback fn=original;
    volatile long sample=0;
    int failed=0;
    InverseContext ctx{&table,&fn,validate,thread_id,1,&sample,&failed};
    inverse_configure(&ctx);
    unsigned p[16]{};
    auto run=[&](unsigned expected) {
        p[15]=0;
        inverse_dispatch(p);
        return p[15]==1 && calls==expected;
    };
    if (!run(1) || !run(1)) return 1;
    tid=2;
    if (!run(2)) return 2;
    tid=1;
    sample=1;
    if (!run(3) || checks!=1) return 3;
    sample=0;
    failed=1;
    if (!run(4)) return 4;
    failed=0;
    table=replay;
    if (!run(5) || !run(5)) return 5;
    table=live;
    if (!run(5)) return 6;
    p[7]=0x80000000u;
    if (!run(6) || !run(6)) return 7;
    p[7]=0x7f800000u;
    if (!run(7) || !run(8)) return 8;
    puts("Inverse dispatch x86 OK");
    return 0;
}
