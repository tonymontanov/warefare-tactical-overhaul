/* ---- air support ------------------------------------------------------------------------------ */
/*
 * Included into wto.c. Session "Air support" (2026-11-27): enemy air strikes started by mission triggers,
 * new strike types of the player. Addresses and how they were found: research/R8_air_support.md.
 *
 * logic.dll, Leonardo::AirstrikeMgrFacet (virtual table 0x1031CE64, object 0x74 bytes), one per tactical map:
 *   +0x10 + 0x1C*i  strike slot i (0 rockets, 1 bombs, 2 missiles, as in spawns.xml): std::string airplane
 *                   sysname; +0x18 of the slot: int number of strikes left
 *   +0x64  char: some strike is left
 *   +0x68  std::list of ordered strikes (sentinel: +0 next, +4 prev); a node is 0x28 bytes:
 *          +8 slot, +0xC pos[3], +0x18 target ref, +0x1C dir[2], +0x24 float seconds left to the start
 *   +0x70  host
 *   slot 10 count(slot), slot 12 strikePoint(slot, pos*, dir*) "ret 0xC", slot 14 update(int ms) "ret 4"
 * The start of an airplane in update (0x100BF970), only the first node of the list is counted down:
 *   owner = host->[0x18]()   (no arguments: the entity of the player, host+0xC8)
 *   x = host->[0x2C]()->[0x20]()
 *   x->[0x98](owner, const std::string *sysname, pos*, dir*)   "ret 0x10", calls cdecl 0x101B0030 with the same:
 *     team = team of the owner (0x10245640(owner)->[0x2C], ->[0x34])
 *     airplane = 0x1024A840(sysname, pos, dir, owner, const std::string *team)   cdecl: a spawn record of
 *       airplanes.txt with "position" at the edge of the map behind the run, "target_pos" = pos, "team" = team
 *     then every airplane made gets a target point (0x101AE8C0) through its [0x1C].
 *   dir is the direction of the run: the airplane comes from the edge of the map opposite to it.
 * 0x1024A840 is detoured: while the mod starts its own strike, the team argument is replaced (an enemy airplane).
 *
 * logic.dll, trigger action a_placeLogMessage (virtual table 0x10322008: dtor, execute, init):
 *   init reads parameter 0 into the std::string at +0x14; execute writes it to the console log.
 *   The hooked execute sends a message that starts with "wto " to Lua WTO.onTriggerCommand(text) instead.
 */

#define LOGIC_VT_AIRSTRIKE   0x1031CE64u
#define LOGIC_FN_AIR_POINT   0x100BF750u   /* slot 12 */
#define LOGIC_FN_AIR_UPDATE  0x100BF970u   /* slot 14 */
#define LOGIC_FN_AIR_COUNT   0x100BF390u   /* slot 10 */
#define LOGIC_FN_AIR_CREATE  0x1024A840u   /* cdecl(sysname*, pos*, dir*, owner, team*) -> airplane */
#define LOGIC_DAT_MS_FACTOR  0x10319AE0u   /* float: milliseconds -> seconds in update */
#define LOGIC_VT_LOGMSG      0x10322008u
#define LOGIC_FN_LOGMSG_EXEC 0x10185C90u   /* slot 1 */
#define LOGIC_FN_LOGMSG_INIT 0x10184550u   /* slot 2 */

#define AIR_SLOT_NAME(f, i)  ((f) + 0x10 + 0x1C * (i))
#define AIR_SLOT_COUNT(f, i) (*(int *)((f) + 0x28 + 0x1C * (i)))
#define AIR_LIST             0x68
#define AIR_HOST             0x70
#define AIR_FACET_SIZE       0x74
#define LOGMSG_TEXT          0x14

#define AIR_QUEUE            32
#define AIR_NAME             16            /* a sysname must fit the static buffer of std::string (15 chars) */

typedef void  (__attribute__((fastcall)) *air_update_fn)(void *self, int unused, int ms);
typedef void  (__attribute__((fastcall)) *air_point_fn)(void *self, int unused, int slot, float *pos, float *dir);
typedef void *(__attribute__((fastcall)) *air_get_fn)(void *self);
typedef void  (__attribute__((fastcall)) *air_launch_fn)(void *self, int unused, void *owner, void *name, float *pos, float *dir);
typedef void *(__cdecl *air_create_fn)(void *name, float *pos, float *dir, void *owner, void *team);
typedef char  (__attribute__((fastcall)) *logmsg_init_fn)(void *self);
typedef void  (__attribute__((fastcall)) *logmsg_exec_fn)(void *self);

static int   g_air_hooks = 0;
static char *g_air_facet = 0;          /* the airstrike manager of the current map, seen in update */
static void *g_air_orig_update = 0, *g_air_orig_point = 0, *g_logmsg_orig_exec = 0, *g_logmsg_init = 0;
static air_create_fn g_air_orig_create = 0;
static float g_air_ms_factor = 0.001f;
static unsigned g_air_ticks = 0;
static double g_air_clock = 0;          /* seconds of game time since the manager was first seen */
static int   g_air_map = 0;            /* number of the tactical map: grows when a new manager is seen */
static char  g_air_team[0x18];         /* std::string: the team of the airplane being started by the mod */
static int   g_air_team_on = 0;

/* strikes of the mod: started by the mod itself, the slots and counts of the player are not touched */
static struct {
    int used;
    char name[AIR_NAME];
    char team[AIR_NAME];                 /* side of forces.xml; empty - the side of the player */
    float pos[3], dir[2];
    double start;                        /* g_air_clock when it starts */
} g_air_queue[AIR_QUEUE];

/* The manager seen in update, if it still is one. */
static char *air_facet(void)
{
    char *f = g_air_facet;
    if (!g_engine_ok || !readable(f, AIR_FACET_SIZE)) return 0;
    if (*(void **)f != logic_addr(LOGIC_VT_AIRSTRIKE)) return 0;
    return f;
}

/* ---- research probe: ammunition of the guns of a strike airplane (wto.airProbe) ----
 * airplane->[0x4C]() + 0x14: its gunners (->[0x4C]() count, ->[0x48](i) gunner, as 0x101B0030 gives them the target);
 * gunner (Leonardo::Gunner, table 0x103277B8): +0x10/+0x14 vector of guns; gun (Leonardo::Gun, 0x103275A0): +0x24 int,
 * zero when the gun is empty (slot 9). Read only within a few seconds after the airplane is made. */
#define AIR_PROBES 8
static struct { char *plane; void *vt; char name[AIR_NAME]; double until; int last, phase; } g_air_probe[AIR_PROBES];
static int g_air_probe_on = 0;

typedef void *(__attribute__((fastcall)) *air_get1_fn)(void *self, int unused, int i);

static int air_probe_ammo(char *plane, char *out, int cap, const char *dump)
{
    char *info, *cont, *g, **gb, **ge, *gun;
    int n, i, k = 0, sum = 0;
    if (!readable(plane, 4) || !readable(*(void **)plane, 0x50)) return -1;
    info = (char *)((air_get_fn)(*(void ***)plane)[0x4C / 4])(plane);
    if (!readable(info, 0x18)) return -1;
    cont = *(char **)(info + 0x14);
    if (!readable(cont, 4) || !readable(*(void **)cont, 0x50)) return -1;
    n = (int)(size_t)((air_get_fn)(*(void ***)cont)[0x4C / 4])(cont);
    out[0] = 0;
    for (i = 0; i < n && i < 8; i++) {
        g = (char *)((air_get1_fn)(*(void ***)cont)[0x48 / 4])(cont, 0, i);
        if (!readable(g, 0x18)) continue;
        gb = *(char ***)(g + 0x10); ge = *(char ***)(g + 0x14);
        if (ge < gb || ge - gb > 8 || (ge > gb && !readable(gb, (unsigned)(ge - gb) * 4))) continue;
        for (; gb < ge; gb++) {
            gun = *gb;
            if (!readable(gun, 0x28)) continue;
            sum += *(int *)(gun + 0x20);
            if (dump) { char title[80]; sprintf(title, "air: probe %s gunner %d gun", dump, i); log_dump(title, (unsigned char *)gun, 0x104); }
            if (k < cap - 40) k += sprintf(out + k, " [%d] type %d shots %d", i, *(int *)(gun + 0x24), *(int *)(gun + 0x20));
        }
    }
    return sum;
}

/* wto.airProbe(on) - remember the airplanes made from now on; wto.airProbe() - log the ammunition of their guns
   when it changes (research) */
static int l_air_probe(lua_State *L)
{
    char s[300];
    int i, sum;
    if (lua_gettop(L) > 0) { g_air_probe_on = lua_toboolean(L, 1); return 0; }
    for (i = 0; i < AIR_PROBES; i++) {
        if (!g_air_probe[i].plane) continue;
        if (g_air_clock > g_air_probe[i].until || *(void **)g_air_probe[i].plane != g_air_probe[i].vt) {
            wto_logf("air: probe %s: last %d", g_air_probe[i].name, g_air_probe[i].last);
            g_air_probe[i].plane = 0;
            continue;
        }
        {
            const char *d = 0; char tag[40];
            if (g_air_probe[i].phase == 0) { g_air_probe[i].phase = 1; sprintf(tag, "%s start", g_air_probe[i].name); d = tag; }
            else if (g_air_probe[i].phase == 1 && g_air_clock > g_air_probe[i].until - 1) { g_air_probe[i].phase = 2; sprintf(tag, "%s end", g_air_probe[i].name); d = tag; }
            sum = air_probe_ammo(g_air_probe[i].plane, s, sizeof s, d);
        }
        if (sum != g_air_probe[i].last) {
            wto_logf("air: probe %s at %.1f s: ammo%s (sum %d)", g_air_probe[i].name, g_air_clock, s, sum);
            g_air_probe[i].last = sum;
        }
    }
    return 0;
}

/* every airplane the engine makes for an air strike passes here; the mod may replace its team */
static void *__cdecl hook_air_create(void *name, float *pos, float *dir, void *owner, void *team)
{
    char n[64], t[64];
    void *r;
    int i;
    if (g_air_team_on) team = g_air_team;
    r = g_air_orig_create(name, pos, dir, owner, team);
    if (!read_string(name, n, sizeof n)) strcpy(n, "?");
    if (!read_string(team, t, sizeof t)) strcpy(t, "?");
    wto_logf("air: airplane %s, team %s -> %p", n, t, r);
    if (g_air_probe_on && r && readable(r, 4))
        for (i = 0; i < AIR_PROBES; i++) if (!g_air_probe[i].plane) {
            g_air_probe[i].plane = (char *)r; g_air_probe[i].vt = *(void **)r; g_air_probe[i].until = g_air_clock + 14;
            g_air_probe[i].last = -2; g_air_probe[i].phase = 0; strncpy(g_air_probe[i].name, n, AIR_NAME - 1); g_air_probe[i].name[AIR_NAME - 1] = 0;
            break;
        }
    return r;
}

/* The engine path of update: start one airplane `name` of side `team` ("" - the player's) at pos/dir now.
   Returns 1 if it was started. */
static int air_launch(char *facet, const char *name, const char *team, float *pos, float *dir)
{
    char *host, *a, *x, *owner, str[0x18];
    host = *(char **)(facet + AIR_HOST);
    if (!readable(host, 4) || !readable(*(void **)host, 0x30)) { wto_logf("air: launch %s: no host", name); return 0; }
    owner = (char *)((air_get_fn)(*(void ***)host)[0x18 / 4])(host);
    if (!readable(owner, 4) || !readable(*(void **)owner, 0x20)) { wto_logf("air: launch %s: no owner", name); return 0; }
    a = (char *)((air_get_fn)(*(void ***)host)[0x2C / 4])(host);
    if (!readable(a, 4) || !readable(*(void **)a, 0x24)) { wto_logf("air: launch %s: host[0x2C] gave %p", name, a); return 0; }
    x = (char *)((air_get_fn)(*(void ***)a)[0x20 / 4])(a);
    if (!readable(x, 4) || !readable(*(void **)x, 0x9C)) { wto_logf("air: launch %s: [0x20] gave %p", name, x); return 0; }
    if (!make_string(str, name)) { wto_logf("air: launch %s: no string", name); return 0; }
    if (team[0]) {
        if (!g_air_orig_create || !make_string(g_air_team, team)) { wto_logf("air: launch %s: team %s is not possible", name, team); return 0; }
        g_air_team_on = 1;
    }
    wto_logf("air: start %s (%s) at %.1f %.1f %.1f dir %.2f %.2f", name, team[0] ? team : "side of the player",
             pos[0], pos[1], pos[2], dir[0], dir[1]);
    ((air_launch_fn)(*(void ***)x)[0x98 / 4])(x, 0, owner, str, pos, dir);
    g_air_team_on = 0;
    return 1;
}

static void air_run_queue(char *facet)
{
    int i;
    for (i = 0; i < AIR_QUEUE; i++) {
        if (!g_air_queue[i].used || g_air_queue[i].start > g_air_clock) continue;
        g_air_queue[i].used = 0;
        air_launch(facet, g_air_queue[i].name, g_air_queue[i].team, g_air_queue[i].pos, g_air_queue[i].dir);
    }
}

/* ---- gun run of the A-10: the fourth button of the strike menu -------------------------------------------------
 * Its own number of sorties per mission (WTO.air.GUN_RUNS in wto_air.lua -> wto.airGunConfig). The number is kept in
 * the name of slot 0 of the manager as a suffix, "pl_wto_a10_nurs|g3": the engine writes that name into the saved
 * game, so the number survives saving and loading. The suffix is set when the mission starts (slot 9 init, by the
 * name of the mission in its description) and is taken off the name for the time of update (the only place where
 * the engine makes an airplane from the name).
 * The button starts the order of rockets (7); the strike of slot 0 that order makes (strikePoint, or strikeUnit at a
 * unit or a building) is queued by the engine as usual, then the mod gives slot 0 its count back, lowers its own
 * number and remembers the node. When that node is at the head of the queue, slot 0 names the gun airplane for the
 * time of update, so the engine starts it by its own path.
 */
#define AIR_GUN_PLANE  "pl_wto_a10_gau8"
#define AIR_GUN_TAG    "|g"
#define AIR_GUN_NODES  8
#define AIR_GUN_CONFIG 32
#define LOGIC_FN_AIR_INIT  0x100BF3E0u   /* slot 9, thiscall(manager, mission description) "ret 4" */
#define LOGIC_FN_AIR_UNIT  0x100BF850u   /* slot 11, thiscall(manager, slot, entity *target, dir*) "ret 0xC" */

typedef void (__attribute__((fastcall)) *air_init_fn)(void *self, int unused, void *desc);
typedef void (__attribute__((fastcall)) *air_unit_fn)(void *self, int unused, int slot, void *target, float *dir);

static int    g_gun_pending = 0;           /* the gun button was clicked: the next strike of slot 0 is a gun run */
static double g_gun_pending_until = 0;     /* ... until this time (a cancelled order must not stay armed) */
static char  *g_gun_nodes[AIR_GUN_NODES];  /* nodes of the engine queue that are gun runs */
static void  *g_air_orig_init = 0, *g_air_orig_unit = 0;
static int    g_air_desc_name = -1;        /* offset of the std::string with the name of the mission in its description */
static struct { char mission[40]; int runs; } g_gun_config[AIR_GUN_CONFIG];

/* engine string = text; the engine owns the string and frees it later through the same STLport */
static int air_assign(char *str, const char *text)
{
    HMODULE stl = GetModuleHandleA("stlport.dll");
    str_assign_fn assign = stl ? (str_assign_fn)GetProcAddress(stl, STLPORT_ASSIGN) : 0;
    if (!assign) return 0;
    assign(str, 0, text);
    return 1;
}

/* slot 0 name -> the name without the suffix and the number of gun runs (-1 if there is no suffix) */
static int air_slot0(char *f, char *clean, int cap, int *runs)
{
    char *t;
    *runs = -1;
    if (!read_string(AIR_SLOT_NAME(f, 0), clean, cap)) return 0;
    t = strstr(clean, AIR_GUN_TAG);
    if (t) { *runs = atoi(t + 2); *t = 0; }
    return 1;
}

static int air_gun_runs(void)
{
    char clean[64], *f = air_facet();
    int runs;
    return (f && air_slot0(f, clean, sizeof clean, &runs) && runs > 0) ? runs : 0;
}

static void air_set_gun_runs(char *f, int runs)
{
    char clean[64], text[80];
    int old;
    if (!air_slot0(f, clean, sizeof clean, &old)) return;
    sprintf(text, "%s%s%d", clean, AIR_GUN_TAG, runs < 0 ? 0 : runs);
    air_assign(AIR_SLOT_NAME(f, 0), text);
    if (runs > 0) *(f + 0x64) = 1;                  /* "some strike is left": the airstrike button of the spotter */
}

static int air_node_queued(char *f, char *n)
{
    char *node;
    int k = 0;
    for (node = *(char **)(f + AIR_LIST); readable(node, 0x28) && node != f + AIR_LIST && k < 64; node = *(char **)node, k++)
        if (node == n) return 1;
    return 0;
}

static void __attribute__((fastcall)) hook_air_update(void *self, int unused, int ms)
{
    char *f = (char *)self, *head, clean[64], full[80];
    int i, gun = 0, runs = -1, named = 0;
    if (f != g_air_facet) {
        /* a new map: the queues of the old one are dropped */
        memset(g_air_queue, 0, sizeof g_air_queue);
        memset(g_gun_nodes, 0, sizeof g_gun_nodes);
        g_gun_pending = 0;
        g_air_facet = f;
        g_air_clock = 0;
        g_air_map++;
        wto_logf("air: manager %p (map %d), gun runs %d", f, g_air_map, air_gun_runs());
    }
    g_air_ticks++;
    if (ms > 0 && ms < 10000) g_air_clock += ms * (double)g_air_ms_factor;
    air_run_queue(f);
    /* Lua is not called from here: update runs inside the loop of the logic over its objects, and game.spawn* or
       game.disappear (it deletes the entity at once) must not run there. Lua reads the clock with wto.airClock(). */
    head = *(char **)(f + AIR_LIST);
    for (i = 0; i < AIR_GUN_NODES; i++) {
        if (!g_gun_nodes[i]) continue;
        if (!air_node_queued(f, g_gun_nodes[i])) { g_gun_nodes[i] = 0; continue; }
        if (g_gun_nodes[i] == head) gun = 1;
    }
    /* slot 0 must name a real airplane while the engine may start one: without the suffix, or the gun airplane */
    if (read_string(AIR_SLOT_NAME(f, 0), full, sizeof full) && air_slot0(f, clean, sizeof clean, &runs) && (gun || runs >= 0))
        named = air_assign(AIR_SLOT_NAME(f, 0), gun ? AIR_GUN_PLANE : clean);
    ((air_update_fn)g_air_orig_update)(self, 0, ms);
    if (named) air_assign(AIR_SLOT_NAME(f, 0), full);
    if (runs > 0) *(f + 0x64) = 1;
}

/* after the engine queued a strike of slot 0 that is a gun run: the count of slot 0 back, one gun run less */
static void air_gun_queued(char *f)
{
    char *tail = *(char **)(f + AIR_LIST + 4);         /* the node just added */
    int i;
    AIR_SLOT_COUNT(f, 0)++;
    air_set_gun_runs(f, air_gun_runs() - 1);
    if (AIR_SLOT_COUNT(f, 0) != 0 || AIR_SLOT_COUNT(f, 1) != 0 || AIR_SLOT_COUNT(f, 2) != 0) *(f + 0x64) = 1;
    if (tail == f + AIR_LIST || !readable(tail, 0x28) || *(int *)(tail + 8) != 0) return;
    for (i = 0; i < AIR_GUN_NODES; i++) if (!g_gun_nodes[i]) { g_gun_nodes[i] = tail; return; }
    wto_logf("air: too many gun runs in the queue, this one flies with rockets");
}

static int air_gun_now(int slot)
{
    int gun = g_gun_pending && slot == 0 && g_air_clock <= g_gun_pending_until && air_gun_runs() > 0;
    g_gun_pending = 0;
    return gun;
}

/* strikePoint of the player (the order of the strike menu, a point of the ground) */
static void __attribute__((fastcall)) hook_air_point(void *self, int unused, int slot, float *pos, float *dir)
{
    char who[300], *f = (char *)self;
    int gun = air_gun_now(slot);
    describe_addr(__builtin_return_address(0), who);
    if (readable(pos, 12) && readable(dir, 8))
        wto_logf("air: strikePoint slot %d%s at %.1f %.1f %.1f dir %.3f %.3f (from %s)", slot, gun ? " (gun run)" : "",
                 pos[0], pos[1], pos[2], dir[0], dir[1], who);
    ((air_point_fn)g_air_orig_point)(self, 0, slot, pos, dir);
    if (gun && readable(f, AIR_FACET_SIZE)) air_gun_queued(f);
}

/* strikeUnit of the player (the order pointed at a unit or a building) */
static void __attribute__((fastcall)) hook_air_unit(void *self, int unused, int slot, void *target, float *dir)
{
    char *f = (char *)self;
    int gun = air_gun_now(slot);
    wto_logf("air: strikeUnit slot %d%s at %p", slot, gun ? " (gun run)" : "", target);
    ((air_unit_fn)g_air_orig_unit)(self, 0, slot, target, dir);
    if (gun && readable(f, AIR_FACET_SIZE)) air_gun_queued(f);
}

/* the mission starts: the gun runs of its config into slot 0 */
static void __attribute__((fastcall)) hook_air_init(void *self, int unused, void *desc)
{
    char *f = (char *)self, *d = (char *)desc, name[64];
    int i, off, runs = 0;
    ((air_init_fn)g_air_orig_init)(self, 0, desc);
    if (g_air_desc_name < 0 && readable(d, 0x100))      /* find the name: a std::string equal to a mission of the config */
        for (off = 4; off < 0xE0 && g_air_desc_name < 0; off += 4)
            if (read_string(d + off, name, sizeof name) && name[0])
                for (i = 0; i < AIR_GUN_CONFIG; i++)
                    if (g_gun_config[i].mission[0] && strcmp(name, g_gun_config[i].mission) == 0) { g_air_desc_name = off; break; }
    if (g_air_desc_name < 0 || !read_string(d + g_air_desc_name, name, sizeof name)) {
        wto_logf("air: mission start, the name of the mission is not found in its description; no gun runs");
        return;
    }
    for (i = 0; i < AIR_GUN_CONFIG; i++) if (strcmp(name, g_gun_config[i].mission) == 0) runs = g_gun_config[i].runs;
    if (runs > 0) air_set_gun_runs(f, runs);
    wto_logf("air: mission %s starts (name at +0x%X of its description): %d gun runs", name, g_air_desc_name, runs);
}

/* ---- the strike menu ---------------------------------------------------------------------------------------------
 * game.dll, Leonardo::AirstrikeMenu (virtual table 0x100F1CF8), the menu of a selected spotter (AirstrikeMenu.txt):
 *   +0x08 + 0x28*i  entry i (0 rockets, 1 bombs, 2 missiles, 3 quit): std::string widget name; +0x18 order (7, 6, 8);
 *                   +0x1C slot; +0x20 button; +0x24 text of the count
 *   +0xC0 game: +0x1C the cursor of orders, thiscall 0x10001060(cursor, order) "ret 4" starts a targeting order
 *   +0xC4 dialog; +0xC8 an object whose slot 7 the menu calls after a choice
 *   slot 3 hide() "ret", slot 7 show() "ret" (buttons of the strikes with a count > 0), slot 11 onClick(widget, a2, a3)
 *   "ret 0xC": a button of an entry starts its order, then hide() and +0xC8->[7]().
 * The mod's button "wto_gun_strike" and its text "wto_gun_strike_count" are subscribed to the menu like the others.
 */
#define GAME_VT_AIRMENU        0x100F1CF8u
#define GAME_FN_AIRMENU_HIDE   0x1005AE40u   /* slot 3 */
#define GAME_FN_AIRMENU_SHOW   0x1005B230u   /* slot 7 */
#define GAME_FN_AIRMENU_CLICK  0x1005AE80u   /* slot 11 */
#define GAME_FN_START_ORDER    0x10001060u
#define GAME_FN_BTN_RESET      0x10090390u   /* thiscall(button): the state after a click, as the menu does it */
#define AIRMENU_GAME           0xC0
#define AIRMENU_DIALOG         0xC4
#define AIRMENU_AFTER          0xC8
#define AIRMENU_SIZE           0xF0
#define AIRMENU_ORDER_ROCKETS  7

typedef void (__attribute__((fastcall)) *airmenu_fn)(void *self);
typedef int  (__attribute__((fastcall)) *airmenu_click_fn)(void *self, int unused, void *widget, int a2, int a3);
typedef void (__attribute__((fastcall)) *start_order_fn)(void *cursor, int unused, int order);

static void *g_airmenu_orig_show = 0, *g_airmenu_orig_hide = 0, *g_airmenu_orig_click = 0;

static void *airmenu_widget(char *menu, const char *name, unsigned cast)
{
    char str[0x18], *dialog;
    void *w;
    if (!readable(menu, AIRMENU_SIZE)) return 0;
    dialog = *(char **)(menu + AIRMENU_DIALOG);
    if (!readable(dialog, 0x30) || !make_string(str, name)) return 0;
    w = ((find_widget_fn)game_addr(GAME_FN_FIND_WIDGET))(dialog, 0, str);
    return w ? ((cast_fn)game_addr(cast))(w) : 0;
}

/* the gun button: subscribed to the menu; shown with the number of gun runs while the menu shows its strikes */
static void airmenu_gun_button(char *menu, int show)
{
    char *btn = (char *)airmenu_widget(menu, "wto_gun_strike", GAME_FN_AS_BUTTON), *f = air_facet(), str[0x18], num[16];
    void *txt = airmenu_widget(menu, "wto_gun_strike_count", GAME_FN_AS_TEXT);
    int left = f ? air_gun_runs() : 0;
    if (!btn) return;
    if (!is_subscribed(btn, menu)) ((subscribe_fn)game_addr(GAME_FN_SUBSCRIBE))(btn, menu);
    if (show && left > 0) {
        ((widget_fn)game_addr(GAME_FN_SHOW))(btn);
        if (txt) {
            sprintf(num, "%d", left);
            if (make_string(str, num)) ((set_text_fn)game_addr(GAME_FN_SET_TEXT))(txt, 0, str);
            ((widget_fn)game_addr(GAME_FN_SHOW))(txt);
        }
    } else {
        ((widget_fn)game_addr(GAME_FN_HIDE))(btn);
        if (txt) ((widget_fn)game_addr(GAME_FN_HIDE))(txt);
    }
}

/* the constructor (0x1005BEA0, thiscall(menu, game, dialog, x) "ret 0xC") hides the buttons of the entries; the mod's
   button is hidden there too, else it would stay on the screen until the menu is opened for the first time */
#define GAME_FN_AIRMENU_CTOR   0x1005BEA0u
typedef void *(__attribute__((fastcall)) *airmenu_ctor_fn)(void *self, int unused, void *game, void *dialog, void *x);
static airmenu_ctor_fn g_airmenu_orig_ctor = 0;

static void *__attribute__((fastcall)) hook_airmenu_ctor(void *self, int unused, void *game, void *dialog, void *x)
{
    void *r = g_airmenu_orig_ctor(self, 0, game, dialog, x);
    airmenu_gun_button((char *)self, 0);
    return r;
}

static void __attribute__((fastcall)) hook_airmenu_show(void *self)
{
    ((airmenu_fn)g_airmenu_orig_show)(self);
    airmenu_gun_button((char *)self, 1);
}

static void __attribute__((fastcall)) hook_airmenu_hide(void *self)
{
    ((airmenu_fn)g_airmenu_orig_hide)(self);
    airmenu_gun_button((char *)self, 0);
}

static int __attribute__((fastcall)) hook_airmenu_click(void *self, int unused, void *widget, int a2, int a3)
{
    char *menu = (char *)self, *game, *after;
    void *btn = widget ? airmenu_widget(menu, "wto_gun_strike", GAME_FN_AS_BUTTON) : 0;
    if (!widget || widget != btn) {
        g_gun_pending = 0;                              /* another strike, or the menu is closed */
        return ((airmenu_click_fn)g_airmenu_orig_click)(self, 0, widget, a2, a3);
    }
    game = *(char **)(menu + AIRMENU_GAME);
    if (readable(game, 0x20) && readable(*(char **)(game + 0x1C), 4) && air_gun_runs() > 0) {
        g_gun_pending = 1;
        g_gun_pending_until = g_air_clock + 120;       /* time to point the order (the clock stands while paused) */
        ((start_order_fn)game_addr(GAME_FN_START_ORDER))(*(char **)(game + 0x1C), 0, AIRMENU_ORDER_ROCKETS);
        wto_logf("air: gun run ordered, %d gun runs left", air_gun_runs());
    }
    ((airmenu_fn)game_addr(GAME_FN_BTN_RESET))(btn);
    ((airmenu_fn)(*(void ***)menu)[3])(menu);           /* hide(), as after the other buttons */
    after = *(char **)(menu + AIRMENU_AFTER);
    if (readable(after, 4) && readable(*(void **)after, 0x20)) ((airmenu_fn)(*(void ***)after)[7])(after);
    return 0;
}

static void __attribute__((fastcall)) hook_logmsg_exec(void *self)
{
    char text[256];
    char *a = (char *)self;
    if (readable(a, LOGMSG_TEXT + 0x18) && ((logmsg_init_fn)g_logmsg_init)(self)
        && read_string(a + LOGMSG_TEXT, text, sizeof text) && strncmp(text, "wto ", 4) == 0) {
        wto_logf("air: trigger command \"%s\" at %.1f s", text, g_air_clock);
        call_lua("onTriggerCommand", 1, text, 0);
        return;
    }
    ((logmsg_exec_fn)g_logmsg_orig_exec)(self);
}

static void install_air_hooks(void)
{
    void **vt;
    DWORD old;
    if (g_air_hooks || !g_engine_ok) return;
    g_air_hooks = 1;
    if (readable(logic_addr(LOGIC_DAT_MS_FACTOR), 4)) g_air_ms_factor = *(float *)logic_addr(LOGIC_DAT_MS_FACTOR);
    vt = (void **)logic_addr(LOGIC_VT_AIRSTRIKE);
    if (readable(vt, 16 * 4) && vt[12] == logic_addr(LOGIC_FN_AIR_POINT) && vt[14] == logic_addr(LOGIC_FN_AIR_UPDATE)
        && vt[9] == logic_addr(LOGIC_FN_AIR_INIT) && vt[11] == logic_addr(LOGIC_FN_AIR_UNIT)
        && VirtualProtect(vt, 16 * 4, PAGE_READWRITE, &old)) {
        g_air_orig_point = vt[12];  vt[12] = (void *)hook_air_point;
        g_air_orig_update = vt[14]; vt[14] = (void *)hook_air_update;
        g_air_orig_init = vt[9];    vt[9] = (void *)hook_air_init;
        g_air_orig_unit = vt[11];   vt[11] = (void *)hook_air_unit;
        VirtualProtect(vt, 16 * 4, old, &old);
        wto_logf("air: hooks of the airstrike manager installed");
    } else wto_logf("air: virtual table of the airstrike manager does not match, its hooks are not installed");
    vt = (void **)logic_addr(LOGIC_VT_LOGMSG);
    if (readable(vt, 3 * 4) && vt[1] == logic_addr(LOGIC_FN_LOGMSG_EXEC) && vt[2] == logic_addr(LOGIC_FN_LOGMSG_INIT)
        && VirtualProtect(vt, 3 * 4, PAGE_READWRITE, &old)) {
        g_logmsg_init = vt[2];
        g_logmsg_orig_exec = vt[1]; vt[1] = (void *)hook_logmsg_exec;
        VirtualProtect(vt, 3 * 4, old, &old);
        wto_logf("air: hook of a_placeLogMessage installed");
    } else wto_logf("air: virtual table of a_placeLogMessage does not match, trigger commands are off");
    vt = (void **)game_addr(GAME_VT_AIRMENU);
    if (readable(vt, 12 * 4) && vt[3] == game_addr(GAME_FN_AIRMENU_HIDE) && vt[7] == game_addr(GAME_FN_AIRMENU_SHOW)
        && vt[11] == game_addr(GAME_FN_AIRMENU_CLICK) && VirtualProtect(vt, 12 * 4, PAGE_READWRITE, &old)) {
        g_airmenu_orig_hide = vt[3];   vt[3] = (void *)hook_airmenu_hide;
        g_airmenu_orig_show = vt[7];   vt[7] = (void *)hook_airmenu_show;
        g_airmenu_orig_click = vt[11]; vt[11] = (void *)hook_airmenu_click;
        VirtualProtect(vt, 12 * 4, old, &old);
        wto_logf("air: hooks of the strike menu installed");
        {
            /* push -1; push imm32 (the handler, an address already relocated): 7 bytes, moved whole */
            static const unsigned char expect[3] = { 0x6A, 0xFF, 0x68 };
            unsigned char *fn = (unsigned char *)game_addr(GAME_FN_AIRMENU_CTOR);
            if (readable(fn, 16) && memcmp(fn, expect, sizeof expect) == 0 && fn[7] == 0x64 && fn[8] == 0xA1)
                g_airmenu_orig_ctor = (airmenu_ctor_fn)dyn_detour_n(fn, (void *)hook_airmenu_ctor, expect, 7);
            wto_logf("air: constructor of the strike menu %s", g_airmenu_orig_ctor ? "detoured" : "is not detoured");
        }
    } else wto_logf("air: virtual table of the strike menu does not match, the gun run is off");
    {
        /* push ebp; mov ebp, esp; push -1; push imm32 (an address, already relocated): 10 bytes, moved whole */
        static const unsigned char expect[6] = { 0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68 };
        unsigned char *fn = (unsigned char *)logic_addr(LOGIC_FN_AIR_CREATE);
        if (readable(fn, 16) && memcmp(fn, expect, sizeof expect) == 0)
            g_air_orig_create = (air_create_fn)dyn_detour_n(fn, (void *)hook_air_create, expect, 10);
        wto_logf("air: airplane creation %s", g_air_orig_create ? "detoured" : "is not detoured, strikes of other sides are off");
    }
}

/* ---- Lua ---- */

static int air_name_ok(const char *s)
{
    int n = 0;
    if (!s) return 0;
    for (; s[n]; n++) if (!((s[n] >= 'a' && s[n] <= 'z') || (s[n] >= '0' && s[n] <= '9') || s[n] == '_')) return 0;
    return n > 0 && n < AIR_NAME;
}

/* wto.airStrike(sysname, x, y, z, dirx, diry, delay, side) -> true if queued.
   An airplane of airplanes.xml flies the strike at the point; dir is the direction of the run (the airplane comes
   from the edge of the map behind it); side - a side of forces.xml, nil or "" - the side of the player. */
static int l_air_strike(lua_State *L)
{
    const char *name = lua_tostring(L, 1), *team = lua_tostring(L, 8);
    int i;
    if (!team) team = "";
    if (!air_facet() || !air_name_ok(name) || (team[0] && !air_name_ok(team))) { lua_pushboolean(L, 0); return 1; }
    for (i = 0; i < AIR_QUEUE; i++) {
        if (g_air_queue[i].used) continue;
        strcpy(g_air_queue[i].name, name);
        strcpy(g_air_queue[i].team, team);
        g_air_queue[i].pos[0] = (float)lua_tonumber(L, 2);
        g_air_queue[i].pos[1] = (float)lua_tonumber(L, 3);
        g_air_queue[i].pos[2] = (float)lua_tonumber(L, 4);
        g_air_queue[i].dir[0] = (float)lua_tonumber(L, 5);
        g_air_queue[i].dir[1] = (float)lua_tonumber(L, 6);
        g_air_queue[i].start = g_air_clock + lua_tonumber(L, 7);
        g_air_queue[i].used = 1;
        lua_pushboolean(L, 1);
        return 1;
    }
    wto_logf("air: queue is full, %s dropped", name);
    lua_pushboolean(L, 0);
    return 1;
}

/* wto.airEngineStrike(slot, x, y, z, dirx, diry, gun) -> true: the player's own strike of the slot, as the order of
   the strike menu makes it (the count of the slot goes down); gun - as after the gun button. Test helper. */
static int l_air_engine_strike(lua_State *L)
{
    char *f = air_facet();
    int slot = (int)lua_tonumber(L, 1);
    float pos[3], dir[2];
    if (!f || slot < 0 || slot > 2) { lua_pushboolean(L, 0); return 1; }
    pos[0] = (float)lua_tonumber(L, 2); pos[1] = (float)lua_tonumber(L, 3); pos[2] = (float)lua_tonumber(L, 4);
    dir[0] = (float)lua_tonumber(L, 5); dir[1] = (float)lua_tonumber(L, 6);
    if (lua_toboolean(L, 7)) { g_gun_pending = 1; g_gun_pending_until = g_air_clock + 120; }
    ((air_point_fn)(*(void ***)f)[12])(f, 0, slot, pos, dir);       /* through the table: the hook of the mod */
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.airGunConfig(mission, runs) - gun runs of a mission (sysname of spawns.xml), given when the mission starts */
static int l_air_gun_config(lua_State *L)
{
    const char *m = lua_tostring(L, 1);
    int runs = (int)lua_tonumber(L, 2), i, free_i = -1;
    if (!m || strlen(m) >= sizeof g_gun_config[0].mission) { lua_pushboolean(L, 0); return 1; }
    for (i = 0; i < AIR_GUN_CONFIG; i++) {
        if (g_gun_config[i].mission[0] && strcmp(g_gun_config[i].mission, m) == 0) { g_gun_config[i].runs = runs; lua_pushboolean(L, 1); return 1; }
        if (!g_gun_config[i].mission[0] && free_i < 0) free_i = i;
    }
    if (free_i < 0) { lua_pushboolean(L, 0); return 1; }
    strcpy(g_gun_config[free_i].mission, m);
    g_gun_config[free_i].runs = runs;
    lua_pushboolean(L, 1);
    return 1;
}

/* wto.airGunRuns([runs]) -> gun runs left on this map; with an argument sets them (tests) */
static int l_air_gun_runs(lua_State *L)
{
    char *f = air_facet();
    if (f && lua_gettop(L) > 0) air_set_gun_runs(f, (int)lua_tonumber(L, 1));
    lua_pushnumber(L, air_gun_runs());
    return 1;
}

/* wto.airClock() -> seconds of game time on the current tactical map, number of the map, number of updates;
   nil if no map has been seen. The clock stands still while the game is paused and after the map is left. */
static int l_air_clock(lua_State *L)
{
    if (!g_engine_ok || g_air_map == 0) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, g_air_clock);
    lua_pushnumber(L, g_air_map);
    lua_pushnumber(L, g_air_ticks);
    return 3;
}

/* wto.airStatus() -> string: the manager, its slots and queues, the classes of the start path (for the log) */
static int l_air_status(lua_State *L)
{
    char out[1500], s[64], a1[300], a2[300], a3[300], *f = air_facet(), *host, *a, *x, *node;
    int n = 0, i, k = 0, q = 0;
    if (!f) { sprintf(out, "air: no manager (ticks %u)", g_air_ticks); lua_pushstring(L, out); return 1; }
    n += sprintf(out + n, "air: manager %p, clock %.1f s, ticks %u, slots:", f, g_air_clock, g_air_ticks);
    for (i = 0; i < 3; i++) {
        if (!read_string(AIR_SLOT_NAME(f, i), s, sizeof s)) strcpy(s, "?");
        n += sprintf(out + n, " [%d] %s x%d", i, s, AIR_SLOT_COUNT(f, i));
    }
    for (node = *(char **)(f + AIR_LIST); readable(node, 0x28) && node != f + AIR_LIST && k < 50; node = *(char **)node) k++;
    for (i = 0; i < AIR_QUEUE; i++) q += g_air_queue[i].used;
    n += sprintf(out + n, "; engine queue %d, mod queue %d", k, q);
    host = *(char **)(f + AIR_HOST);
    if (readable(host, 4) && readable(*(void **)host, 0x30)) {
        describe_addr(*(void **)host, a1);
        describe_addr((*(void ***)host)[0x18 / 4], a2);
        n += sprintf(out + n, "; host vt %s desc %s", a1, a2);
        a = (char *)((air_get_fn)(*(void ***)host)[0x2C / 4])(host);
        if (readable(a, 4) && readable(*(void **)a, 0x24)) {
            x = (char *)((air_get_fn)(*(void ***)a)[0x20 / 4])(a);
            describe_addr(*(void **)a, a1);
            if (readable(x, 4) && readable(*(void **)x, 0x9C)) {
                describe_addr(*(void **)x, a2);
                describe_addr((*(void ***)x)[0x98 / 4], a3);
                n += sprintf(out + n, "; a vt %s; launcher %p vt %s point %s", a1, x, a2, a3);
                describe_addr((*(void ***)x)[0x94 / 4], a3);
                n += sprintf(out + n, " unit %s", a3);
            }
        }
    }
    lua_pushstring(L, out);
    return 1;
}
