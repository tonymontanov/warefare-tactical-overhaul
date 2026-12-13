/* AiRepairTechnicsState: only scale the time used to accumulate repaired
 * module points (10204474). The engine still selects the module, checks
 * the stock and spends the parts. Never change the shared module script.
 * 10204533..10204582 follows state -> damage facet -> repaired entity.
 */
#define REPAIR_STEP 0x102042E0u
#define REPAIR_CALL 0x102045BFu
typedef void (__attribute__((fastcall)) *repair_step_fn)(char *, int, unsigned);
static repair_step_fn repair_step;
static int repair_logs;

static void __attribute__((fastcall)) repair_hook(char *state, int unused, unsigned bits)
{
    char *modules;
    if (!g_brem_end) {
        repair_step(state, 0, bits);
        return;
    }
    modules = brem_ref(state, 0x20);
    if (readable(modules, 12)) {
        void *target = brem_ref(modules, 8);
        if (target && brem_supports(target)) {
            float dt;
            memcpy(&dt, &bits, sizeof dt);
            dt *= 2.0f;
            memcpy(&bits, &dt, sizeof bits);
            if (repair_logs < 8) {
                ++repair_logs;
                wto_logf("brem: repair x2, recipient %p", target);
            }
        }
    }
    repair_step(state, 0, bits);
}

static void install_repair_hook(void)
{
    if (!g_engine_ok || !g_brem_tick || repair_step) return;
    repair_step = (repair_step_fn)logic_addr(REPAIR_STEP);
    wto_logf("brem: repair hook %s",
             fix_call(REPAIR_CALL, REPAIR_STEP, (void *)repair_hook) ? "installed" : "NOT installed");
}
