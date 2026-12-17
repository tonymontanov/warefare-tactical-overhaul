/* Only change the short-lived 32-bit test process. */
#include <windows.h>
#include <stdio.h>
#include <assert.h>
#define wto_logf(...) do { printf(__VA_ARGS__); puts(""); } while (0)
#include "affinity.inc"
int main(void)
{
    DWORD_PTR original, system, current;
    HANDLE self = GetCurrentProcess();
    assert(missing_launcher_mask(ERROR_INVALID_PARAMETER,15)==15);
    assert(!missing_launcher_mask(ERROR_ACCESS_DENIED,15));
    assert(!missing_launcher_mask(ERROR_INVALID_HANDLE,15));
    assert(sizeof(WtoProcessEntry) == 296);
    assert(GetProcessAffinityMask(self,&original,&system));
    if (!(original & 1) || original == 1 || launcher_mask(0) != original) {
        puts("Affinity integration skipped: restricted parent or CPU set");
        return 0;
    }
    assert(SetProcessAffinityMask(self,1));
    assert(SetEnvironmentVariableA("WTO_KEEP_AFFINITY",NULL) || GetLastError()==ERROR_ENVVAR_NOT_FOUND);
    restore_affinity();
    assert(GetProcessAffinityMask(self,&current,&system) && current==original);
    assert(SetProcessAffinityMask(self,1));
    restore_affinity();
    assert(GetProcessAffinityMask(self,&current,&system) && current==1);
    assert(SetProcessAffinityMask(self,original));
    puts("Affinity integration OK");
    return 0;
}
