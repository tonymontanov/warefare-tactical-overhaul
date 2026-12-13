/* At exit logic.dll+1C0CCD releases references through a vtable ending
 * in DB64. Keep one reference to the verified World2 module for the
 * lifetime of the process. Do not bypass the engine's destructors. */
#define WORLD2_RELEASE_TABLE 0xCDB64u
static int renderer_release_signature(unsigned base, const unsigned *table, const unsigned char *code)
{
    static const unsigned char release[] = {
        0x85,0xC9,0x74,0x08,0x8B,0x01,0x8B,0x10,0x6A,0x01,0xFF,0xD2,0xC3
    };
    return table[0] == base + 0x75C10 && table[1] == base + 0x1DEF0 &&
           table[2] == base + 0x1310 && !memcmp(code, release, sizeof release);
}

static void retain_battle_renderer(void)
{
    static HMODULE held;
    const PerfBackend *b = &perf_backends[0];
    char *base;
    unsigned *table;
    if (held || !g_engine_ok || !perf_original) return;
    /* install_battle_perf verifies the file hash before replacing the slot. */
    base = (char *)GetModuleHandleA(b->module);
    if (!base || (char *)perf_original != base + b->method ||
        !readable(base + b->slot, 4) || *(void **)(base + b->slot) != (void *)perf_present) return;
    table = (unsigned *)(base + WORLD2_RELEASE_TABLE);
    if (!readable(table, 12) || !readable(base + 0x1310, 13) ||
        !renderer_release_signature((unsigned)base, table, (unsigned char *)base + 0x1310)) {
        wto_logf("release: unexpected World2 table");
        return;
    }
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCSTR)table, &held))
        wto_logf("release: retained %s table=%p", b->module, table);
    else wto_logf("release: World2 reference unavailable");
}
