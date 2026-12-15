#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
static int calls, success = 1;
static char line[512];
static BOOL WINAPI fake_affinity(HANDLE process, PDWORD_PTR mask, PDWORD_PTR system_mask)
{
    assert(process == GetCurrentProcess());
    ++calls;
    *mask = 0x80000001u;
    *system_mask = 0xffffffffu;
    return success;
}
#define GetProcessAffinityMask fake_affinity
#define wto_logf(...) sprintf(line, __VA_ARGS__)
#include "resources.inc"
int main(void)
{
    ResourceSample a = {1,100,100,100}, b = {1,10100,150000100,90000100};
    FILETIME t = {7,1};
    double s,p,h;
    assert(affinity_target(1,15,15,0)==15);
    assert(affinity_target(1,15,5,0)==5);
    assert(affinity_target(1,15,15,1)==1);
    assert(affinity_target(1,15,0,0)==1);
    assert(affinity_target(1,15,1,0)==1);
    assert(affinity_target(1,15,12,0)==1);
    assert(affinity_target(3,15,15,0)==3);
    assert(affinity_target(1,15,255,0)==15);
    assert(resource_time(t) == 4294967303LL);
    assert(resource_delta(a,b,100,1000,&s,&p,&h) && s == 10 && p == 150 && h == 90);
    assert(!resource_delta(a,b,101,1000,&s,&p,&h));
    assert(!resource_delta(a,a,0,1000,&s,&p,&h));
    assert(!resource_delta(a,b,0,0,&s,&p,&h));
    b.tid = 2;
    assert(!resource_delta(a,b,0,1000,&s,&p,&h));
    b.tid = 1;
    b.thread = 0;
    assert(!resource_delta(a,b,0,1000,&s,&p,&h));
    profile_baseline();
    assert(!calls);
    profile_resources(1,10,0);
    assert(calls == 1 && strstr(line, " affinity=2147483649"));
    assert(resource_previous.tid == GetCurrentThreadId());
    success = 0;
    profile_resources(1,20,0);
    assert(calls == 2 && strstr(line, " affinity=0"));
    puts("CPU counters OK");
    return 0;
}
