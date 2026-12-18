#pragma once
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <map>
#include <cstdio>
#include <cstdlib>

namespace threads {
struct Times {
    unsigned long long created, cpu;
};
struct Sample {
    ULONGLONG wall;
    std::map<DWORD,Times> times;
};
inline unsigned long long ticks(FILETIME t) {
    return (static_cast<ULONGLONG>(t.dwHighDateTime)<<32) | t.dwLowDateTime;
}
// Only the selected process. No suspended threads, stack walks or writes.
inline Sample sample(DWORD pid) {
    Sample s{GetTickCount64(),{}};
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if (snap==INVALID_HANDLE_VALUE) return s;
    THREADENTRY32 e{};
    e.dwSize=sizeof e;
    if (Thread32First(snap,&e)) do {
        if (e.th32OwnerProcessID!=pid) continue;
        HANDLE thread=OpenThread(THREAD_QUERY_LIMITED_INFORMATION,FALSE,e.th32ThreadID);
        if (!thread) continue;
        FILETIME birth,exit,kernel,user;
        if (GetProcessIdOfThread(thread)==pid && GetThreadTimes(thread,&birth,&exit,&kernel,&user))
            s.times[e.th32ThreadID]={ticks(birth),ticks(kernel)+ticks(user)};
        CloseHandle(thread);
    } while (Thread32Next(snap,&e));
    CloseHandle(snap);
    return s;
}

inline std::map<DWORD,double> delta(const Sample &a,const Sample &b) {
    std::map<DWORD,double> usage;
    if (b.wall<=a.wall) return usage;
    for (const auto &[id,t]:b.times) {
        const auto old=a.times.find(id);
        if (old==a.times.end() || old->second.created!=t.created || t.cpu<old->second.cpu) continue;
        usage[id]=(t.cpu-old->second.cpu)/(100.0*(b.wall-a.wall));
    }
    return usage;
}

inline int watch(const char *arg) {
    char *end=nullptr;
    DWORD pid=std::strtoul(arg,&end,10);
    if (!pid || *end) return 2;
    HANDLE game=OpenProcess(SYNCHRONIZE,FALSE,pid);
    if (!game) return 2;
    auto *log=std::fopen("wto_threads.log","a");
    if (!log) { CloseHandle(game); return 2; }
    Sample prev=sample(pid);
    DWORD result;
    while ((result=WaitForSingleObject(game,2000))==WAIT_TIMEOUT) {
        Sample next=sample(pid);
        const auto usage=delta(prev,next);
        SYSTEMTIME t;
        GetLocalTime(&t);
        std::fprintf(log,"%04u-%02u-%02u %02u:%02u:%02u pid=%lu interval_ms=%llu observed=%zu matched=%zu",
            t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,pid,next.wall-prev.wall,next.times.size(),usage.size());
        for (auto [id,pct]:usage) if (pct>0) std::fprintf(log," tid%lu=%.2f",id,pct);
        std::fputc('\n',log);
        std::fflush(log);
        prev=std::move(next);
    }
    std::fclose(log);
    CloseHandle(game);
    return result==WAIT_OBJECT_0?0:1;
}
}
