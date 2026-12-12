/* W6, included after brem.inc. The 38 cursor names in game.dll 100E5740
 * index the frame lists loaded by 10012D10. The "spares" folder is absent
 * in Warfare. Reuse "ammorecharge" for rendering only. The command keeps its
 * own order, hit test and cursor ID outside the frame lookup at 100102DE. */
#define BREM_CURSOR_ID      0x10013B40u
#define BREM_CURSOR_DRAW    0x100102D5u
#define BREM_CURSOR_SPARES  36
#define BREM_CURSOR_SUPPLY  23

typedef int (__attribute__((fastcall)) *brem_cursor_fn)(void *);

static int __attribute__((fastcall)) brem_cursor_image(void *cursor)
{
    int id = ((brem_cursor_fn)game_addr(BREM_CURSOR_ID))(cursor);
    return id == BREM_CURSOR_SPARES ? BREM_CURSOR_SUPPLY : id;
}

/* Both actions have a constant ID getter at virtual slot +20. Check the
 * tables as well as the original call target before installing the mapping. */
static int brem_cursor_id_matches(unsigned table, unsigned getter, unsigned id)
{
    unsigned char *fn = game_addr(getter);
    void **slot = game_addr(table + 0x20);
    unsigned value;
    if (!readable(slot, 4) || *slot != fn || !readable(fn, 6) ||
        fn[0] != 0xB8 || fn[5] != 0xC3) return 0;
    memcpy(&value, fn + 1, sizeof value);
    return value == id;
}

static void install_brem_ui(void)
{
    static int installed;
    if (installed || !g_engine_ok) return;
    installed = brem_cursor_id_matches(0x100EE458u, 0x1001C8A0u, BREM_CURSOR_SPARES) &&
                brem_cursor_id_matches(0x100EE2C8u, 0x1001C2D0u, BREM_CURSOR_SUPPLY) &&
                brem_fix_call(BREM_CURSOR_DRAW, BREM_CURSOR_ID, (void *)brem_cursor_image);
    wto_logf("brem: supply cursor %s", installed ? "installed" : "NOT installed");
}
