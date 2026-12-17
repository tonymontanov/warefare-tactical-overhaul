/* Warfare pins the whole process to CPU0 before Lua starts. Recover
 * the launcher's allowed mask once, without changing any other process.
 * The bundled Win32 TinyCC lacks tlhelp32.h and GetThreadGroupAffinity. */
typedef struct {
    DWORD size, usage, pid;
    ULONG_PTR heap;
    DWORD module, threads, parent;
    LONG priority;
    DWORD flags;
    char name[MAX_PATH];
} WtoProcessEntry;
HANDLE WINAPI CreateToolhelp32Snapshot(DWORD,DWORD);
BOOL WINAPI Process32First(HANDLE,WtoProcessEntry *);
BOOL WINAPI Process32Next(HANDLE,WtoProcessEntry *);

static unsigned simulation_mask(void)
{
    struct { ULONG_PTR mask; WORD group, reserved[3]; } g;
    typedef BOOL (WINAPI *query_fn)(HANDLE,void *);
    query_fn query = (query_fn)GetProcAddress(GetModuleHandleA("kernel32.dll"),"GetThreadGroupAffinity");
    return query && query(GetCurrentThread(),&g) ? (unsigned)g.mask : 0;
}

static DWORD_PTR missing_launcher_mask(DWORD error,DWORD_PTR system)
{
    /* A short-lived launcher can exit before Lua starts. Never broaden
     * an unreadable live launcher's mask on access denied. */
    return error==ERROR_INVALID_PARAMETER ? system : 0;
}

static DWORD_PTR launcher_mask(DWORD_PTR fallback)
{
    WtoProcessEntry entry;
    DWORD id = GetCurrentProcessId(), parent = 0;
    DWORD_PTR mask = 0, system;
    FILETIME born, launched, exited, kernel, user;
    HANDLE process, snapshot = CreateToolhelp32Snapshot(2,0); /* TH32CS_SNAPPROCESS */
    if (snapshot == INVALID_HANDLE_VALUE) return 0;
    entry.size = sizeof entry;
    if (Process32First(snapshot,&entry)) {
        do {
            if (entry.pid == id) { parent = entry.parent; break; }
        } while (Process32Next(snapshot,&entry));
    }
    CloseHandle(snapshot);
    if (!parent || parent == id) return 0;
    process = OpenProcess(PROCESS_QUERY_INFORMATION,FALSE,parent);
    if (!process && GetLastError()==ERROR_ACCESS_DENIED)
        process = OpenProcess(0x1000,FALSE,parent); /* PROCESS_QUERY_LIMITED_INFORMATION */
    if (!process) {
        DWORD error=GetLastError();
        mask=missing_launcher_mask(error,fallback);
        wto_logf("affinity: launcher=%lu open_error=%lu fallback=%u",parent,error,(unsigned)mask);
        return mask;
    }
    /* Reject a reused parent PID. Do not guess when access is restricted. */
    if (!GetProcessTimes(process,&born,&exited,&kernel,&user) ||
        !GetProcessTimes(GetCurrentProcess(),&launched,&exited,&kernel,&user) ||
        CompareFileTime(&born,&launched)>0 ||
        !GetProcessAffinityMask(process,&mask,&system)) mask = 0;
    if (!mask) wto_logf("affinity: launcher=%lu times or mask unavailable",parent);
    CloseHandle(process);
    return mask;
}

static DWORD_PTR affinity_target(DWORD_PTR current,DWORD_PTR system,DWORD_PTR allowed,int keep)
{
    DWORD_PTR target = system & allowed;
    return !keep && current == 1 && (target & 1) && target != 1 ? target : current;
}

static void restore_affinity(void)
{
    static int checked;
    HANDLE process = GetCurrentProcess();
    DWORD_PTR before, after, system, target, allowed = 0;
    char flag[2];
    int keep;
    if (checked) return;
    checked = 1;
    keep = GetEnvironmentVariableA("WTO_KEEP_AFFINITY",flag,sizeof flag)==1 && flag[0]=='1';
    if (!GetProcessAffinityMask(process,&before,&system)) return;
    if (!keep && before == 1) allowed = launcher_mask(system);
    target = affinity_target(before,system,allowed,keep);
    if (target != before && GetProcessAffinityMask(process,&after,&system) && after == before &&
        !SetProcessAffinityMask(process,target))
        wto_logf("affinity: cannot restore mask, error=%lu",GetLastError());
    if (!GetProcessAffinityMask(process,&after,&system)) after = 0;
    wto_logf("affinity: pid=%lu before=%u parent=%u keep=%d after=%u thread=%u",
             GetCurrentProcessId(),(unsigned)before,(unsigned)allowed,keep,(unsigned)after,simulation_mask());
}
