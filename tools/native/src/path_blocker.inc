/* B-21. Если объект препятствия исчез, движок зануляет ECX и тут же
 * обращается к нему. Перенаправляем только ветку с пустой ссылкой к
 * штатному освобождению временного дескриптора и проверке следующей точки.
 * Ветка живого объекта и его обработка остаются прежними. */
#define PATH_CHECK 0x10140A71u
#define PATH_SKIP  0x10140AC5u

static int path_blocker_fix(void)
{
    static const unsigned char check[] = {
        0x74,0x05, 0x39,0x58,0x08, 0x75,0x04, 0x33,0xC9,
        0xEB,0x03, 0x8B,0x48,0x08, 0x8B,0x01, 0x8B,0x50,0x4C, 0xFF,0xD2
    };
    static const unsigned char cleanup[] = {
        0x8B,0x44,0x24,0x30, 0x3B,0xC3, 0xC7,0x44,0x24,0x24,
        0xFF,0xFF,0xFF,0xFF, 0x74,0x14, 0x83,0x40,0x04,0xFF
    };
    unsigned char *start, *skip, *delta;
    DWORD old;
    if (!g_engine_ok) return 0;
    start = (unsigned char *)logic_addr(PATH_CHECK);
    skip = (unsigned char *)logic_addr(PATH_SKIP);
    if (!readable(start, sizeof check) || !readable(skip, sizeof cleanup) ||
        memcmp(start, check, sizeof check) || memcmp(skip, cleanup, sizeof cleanup)) return 0;
    delta = start + 10;
    if (!VirtualProtect(delta, 1, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *delta = (unsigned char)(skip - (delta + 1));
    VirtualProtect(delta, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), delta, 1);
    return 1;
}

static void install_path_blocker_fix(void)
{
    static int installed;
    if (installed || !g_engine_ok) return;
    installed = path_blocker_fix();
    wto_logf("fix: missing path blocker %s", installed ? "guarded" : "NOT guarded");
}
