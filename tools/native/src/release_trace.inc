/* Уточняем источник сбоя при освобождении списка. Не меняем ни состояние
 * движка, ни порядок обработки исключений. В момент сбоя CRT уже может
 * завершать работу, поэтому файл открываем заранее и пишем без stdio. */
static HANDLE release_file = INVALID_HANDLE_VALUE;
static LONG release_seen;
static DWORD release_site;

static void release_hex(char *out, DWORD value)
{
    int i;
    for (i = 7; i >= 0; --i, value >>= 4)
        out[i] = "0123456789ABCDEF"[value & 15];
}

static LONG WINAPI release_trace(EXCEPTION_POINTERS *ex)
{
    CONTEXT *c;
    DWORD written, ret = 0;
    char row[] = "pid=00000000 caller_rva=00000000 object=00000000 vtable=00000000 remaining=00000000\r\n";
    if (ex->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION ||
        (DWORD)ex->ExceptionRecord->ExceptionAddress != release_site ||
        InterlockedCompareExchange(&release_seen, 1, 0))
        return EXCEPTION_CONTINUE_SEARCH;
    /* push esi, push edi. В точке mov edx,[eax+8] адрес возврата на ESP+8.
       Не читаем сам объект и не вызываем его методы. */
    c = ex->ContextRecord;
    if (ReadProcessMemory(GetCurrentProcess(), (void *)(c->Esp + 8), &ret, 4, NULL))
        ret -= release_site - 0x2203F;
    else ret = 0;
    release_hex(row + 4, GetCurrentProcessId());
    release_hex(row + 24, ret);
    release_hex(row + 40, c->Ecx);
    release_hex(row + 56, c->Eax);
    release_hex(row + 75, (c->Esi - c->Edi) / 4);
    WriteFile(release_file, row, sizeof row - 1, &written, NULL);
    return EXCEPTION_CONTINUE_SEARCH;
}

static void install_release_trace(void)
{
    typedef PVOID (WINAPI *add_handler_fn)(ULONG, PVECTORED_EXCEPTION_HANDLER);
    add_handler_fn add;
    HMODULE self;
    static const unsigned char code[] = {0x8B,0x01,0x8B,0x50,0x08,0xFF,0xD2};
    if (!g_engine_ok || release_file != INVALID_HANDLE_VALUE) return;
    add = (add_handler_fn)GetProcAddress(GetModuleHandleA("kernel32.dll"), "AddVectoredExceptionHandler");
    if (!add || memcmp(g_logic_base + 0x2203D, code, sizeof code)) {
        wto_logf("release: handler or instruction unavailable");
        return;
    }
    release_site = (DWORD)g_logic_base + 0x2203F;
    release_file = CreateFileA("wto_release.log", FILE_APPEND_DATA,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    /* Обработчик действует до выхода из процесса, как и перехваты мода. */
    if (release_file != INVALID_HANDLE_VALUE &&
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                           (LPCSTR)release_trace, &self) && add(0, release_trace)) {
        wto_logf("release: tracing logic+2203F pid=%08lX", GetCurrentProcessId());
        return;
    }
    if (release_file != INVALID_HANDLE_VALUE) CloseHandle(release_file);
    release_file = INVALID_HANDLE_VALUE;
    wto_logf("release: trace unavailable");
}
