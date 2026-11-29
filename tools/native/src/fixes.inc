/* Fixes of crashes of the engine (session W0, "Dead Man", 2026-11-29). Included by wto.c after air.inc.
 *
 * Mines: logic.dll crashed at 0x1009E727 (read of 0x18 at address 0) when a mine went off near other mines.
 * MinefieldMgrFacet (the check of the mines around a unit that moved, FUN_100E06D0) calls for every mine around
 * it the check MineFacet 0x1009E630 (thiscall, 2 args, "ret 8"; call at 0x100E07D9) and, after a mine went off,
 * the show of the mines near it 0x1009E710 (thiscall, no args, "ret"; call at 0x100E0958). Both read the flag "the
 * mine is shown" (+0x18) of the MineVisualFacet behind the handle at mine+0x24 without checking that the facet
 * exists; the engine releases visual facets (MineVisualFacet::yieldFacet in the symbols of the editor), and a mine
 * whose facet is gone crashes the game. Four crash dumps of the user (2026-11-28/29, "Dead Man", waiting for the
 * king's airplane) have the same place and stack (docs\framework\tasks\BUGS.md, B-20).
 * The fix: the two calls go to wrappers. A mine without a visual facet is treated as a shown one - the branch the
 * engine itself takes for a shown mine: the check gets a stand-in facet with the flag set for the time of the call,
 * the show is skipped (there is nothing to show). Everything else of the mines (going off, damage) is untouched.
 */
#define LOGIC_FN_MINE_CHECK   0x1009E630u   /* MineFacet: check against a unit, thiscall(mine, char, char) "ret 8" */
#define LOGIC_FN_MINE_SHOW    0x1009E710u   /* MineFacet: show the mine, thiscall(mine) "ret" */
#define LOGIC_CALL_MINE_CHECK 0x100E07D9u   /* E8 rel32 in FUN_100E06D0 */
#define LOGIC_CALL_MINE_SHOW  0x100E0958u   /* E8 rel32 in FUN_100E06D0 */
#define MINE_VISUAL           0x24          /* handle of the MineVisualFacet: +8 the facet; facet +0x18 char shown */
#define MINE_OWNER            0x18          /* handle: +8 the object asked by the show (vtable +0x40) */

typedef char (__attribute__((fastcall)) *mine_check_fn)(void *self, int unused, int a, int b);
typedef void (__attribute__((fastcall)) *mine_show_fn)(void *self);

static mine_check_fn g_mine_check = 0;
static mine_show_fn  g_mine_show = 0;
static int g_fix_hooks = 0, g_mine_saved_check = 0, g_mine_saved_show = 0;
static unsigned char g_mine_stand_in[0x40];      /* stand-in visual facet: +0x18 = 1 */
static void *g_mine_stand_in_handle[4];          /* stand-in handle: +8 -> the facet */

static void *handle_target(char *h) { return h ? *(void **)(h + 8) : 0; }

static char __attribute__((fastcall)) mine_check_hook(char *mine, int unused, int a, int b)
{
    char *h = *(char **)(mine + MINE_VISUAL), r;
    if (handle_target(h)) return g_mine_check(mine, 0, a, b);
    if (g_mine_saved_check++ < 5) wto_logf("fix: mine %p without a visual facet, check made safe (%d)", mine, g_mine_saved_check);
    *(void **)(mine + MINE_VISUAL) = g_mine_stand_in_handle;
    r = g_mine_check(mine, 0, a, b);
    *(void **)(mine + MINE_VISUAL) = h;
    return r;
}

static void __attribute__((fastcall)) mine_show_hook(char *mine)
{
    if (handle_target(*(char **)(mine + MINE_VISUAL)) && handle_target(*(char **)(mine + MINE_OWNER))) {
        g_mine_show(mine);
        return;
    }
    if (g_mine_saved_show++ < 5) wto_logf("fix: mine %p without a visual facet or owner, show skipped (%d)", mine, g_mine_saved_show);
}

/* Points the call (E8 rel32) at `site` to `hook` if it calls `target` now. */
static int fix_call(unsigned site, unsigned target, void *hook)
{
    unsigned char *p = (unsigned char *)logic_addr(site);
    DWORD old;
    if (!readable(p, 5) || p[0] != 0xE8) return 0;
    if (p + 5 + *(int *)(p + 1) != (unsigned char *)logic_addr(target)) return 0;
    if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return 0;
    *(int *)(p + 1) = (int)((unsigned char *)hook - (p + 5));
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}

static void install_fix_hooks(void)
{
    if (g_fix_hooks || !g_engine_ok) return;
    g_fix_hooks = 1;
    g_mine_stand_in[0x18] = 1;
    g_mine_stand_in_handle[2] = g_mine_stand_in;
    g_mine_check = (mine_check_fn)logic_addr(LOGIC_FN_MINE_CHECK);
    g_mine_show = (mine_show_fn)logic_addr(LOGIC_FN_MINE_SHOW);
    wto_logf("fix: mines without a visual facet: check %s, show %s",
             fix_call(LOGIC_CALL_MINE_CHECK, LOGIC_FN_MINE_CHECK, (void *)mine_check_hook) ? "hooked" : "NOT hooked",
             fix_call(LOGIC_CALL_MINE_SHOW, LOGIC_FN_MINE_SHOW, (void *)mine_show_hook) ? "hooked" : "NOT hooked");
}
