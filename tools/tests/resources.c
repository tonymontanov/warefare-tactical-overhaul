#include <windows.h>
#include <stdio.h>
#include <assert.h>
#define wto_logf(...) ((void)0)
#include "resources.inc"
int main(void)
{
    ResourceSample a = {1,100,100,100}, b = {1,10100,150000100,90000100};
    FILETIME t = {7,1};
    double s,p,h;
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
    profile_resources(1,10,0);
    assert(resource_previous.tid == GetCurrentThreadId());
    puts("CPU counters OK");
    return 0;
}
