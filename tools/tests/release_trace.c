/* Моделируем только контекст. Не генерируем реальное исключение. */
#include <windows.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
static char *g_logic_base;
static int g_engine_ok;
static int calls;
static char result[128];
static BOOL capture(HANDLE file, const void *buf, DWORD n, DWORD *written, void *unused)
{
    assert(n < sizeof result);
    memcpy(result, buf, n);
    result[n] = 0;
    ++calls;
    return TRUE;
}
#define WriteFile capture
#define wto_logf(...) ((void)0)
#include "release_trace.inc"

int main(void)
{
    EXCEPTION_RECORD record = {0};
    CONTEXT context = {0};
    EXCEPTION_POINTERS p = {&record, &context};
    DWORD stack[] = {0, 0, 0x1002CCFC};
    install_release_trace();
    assert(release_file == INVALID_HANDLE_VALUE);
    release_site = 0x1002203F;
    context.Esp = (DWORD)stack;
    context.Esi = 0x120;
    context.Edi = 0x100;
    context.Ecx = 0xABC123;
    context.Eax = 0xDEADBEEF;
    record.ExceptionAddress = (void *)release_site;
    assert(release_trace(&p) == EXCEPTION_CONTINUE_SEARCH && !calls);
    record.ExceptionCode = EXCEPTION_ACCESS_VIOLATION;
    record.ExceptionAddress = (void *)(release_site - 1);
    assert(release_trace(&p) == EXCEPTION_CONTINUE_SEARCH && !calls);
    record.ExceptionAddress = (void *)release_site;
    assert(release_trace(&p) == EXCEPTION_CONTINUE_SEARCH && calls == 1);
    assert(!strcmp(result + 12, " caller_rva=0002CCFC object=00ABC123 vtable=DEADBEEF remaining=00000008\r\n"));
    assert(release_trace(&p) == EXCEPTION_CONTINUE_SEARCH && calls == 1);
    assert(context.Eax == 0xDEADBEEF && context.Ecx == 0xABC123);
    puts("release trace OK");
    return 0;
}
