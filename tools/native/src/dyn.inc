/* ---- dynamic prototypes ------------------------------------------------------------------------ */
/*
 * Included into wto.c. Makes the engine accept prototype names that carry upgrades:
 *
 *     <base>__<tag>__<tag>...      e.g.  us_infantry_01__h110__v90__rinf_m16__tinf_m4
 *
 * Only letters, digits and underscores are used: the engine passes prototype names through text
 * descriptions of spawned units, and a name with "__" or '=' silently fails to spawn.
 *
 * The engine creates a "script info" object for a name on first request, from the row of the
 * species table (handlers of squads.txt and humans.txt in logic.dll). Both handlers are detoured
 * in memory. For a name with '+' our code asks the original handler for the base object, copies
 * it and applies the tags. The copy is never registered in the engine's cache and never freed,
 * so the engine never destroys it; buffers it still shares with the base object stay valid
 * because base objects live until the game exits.
 *
 * The upgrade state lives in the name itself, so it is stored in saves by the engine and needs
 * no file of ours.
 *
 * Tags of a human:
 *     h<N>   health, percent of the base            v<N>   movement speed, percent
 *     a<N>   ammunition of the main weapon, percent  s<N>   vision radius, percent
 *     d<N>   detection radii, percent (lower = harder to notice)
 *     r<old> t<new>  two tags in a row: replace gun mount <old> with <new> (only if the human has <old>)
 *     g<mount>       give one more gun mount and one piece of ammunition of the same name (used for C-4:
 *                    mount inf_c4, ammunition inf_c4); nothing happens if the human already has the mount
 * Tags of a squad:
 *     c<N>   the price of the squad grows by N command points
 *     b<N>   specialty of the squad: 0 none, 1 engineer (C-4), 2 bomber (may call air support)
 *     m<i> t<human>  two tags in a row: member number i (1-based) becomes prototype <human>
 *     every other tag (except c<N> and b<N>) is passed on to all members
 *
 * Copies are byte copies with inner pointers moved (dyn_relocate): STLport stores short strings
 * inside the object and points at them.
 *
 * Layouts (R6_engine_notes.md, section 4.11) were read from live objects of the analysed build.
 */

#define LOGIC_FN_SQUADS      0x10036860u   /* cdecl handler(repo, std::string *table, std::string *name, std::string *extra) */
#define LOGIC_FN_HUMANS      0x1003E720u

#define SQUAD_SIZE           0xB8
#define SQUAD_MEMBERS        0x2C          /* vector of 0x24-byte elements: member name (string) + 12 bytes */
#define SQUAD_MEMBER_SIZE    0x24
#define SQUAD_COST            0xB4          /* int: price in command points */
#define SQUAD_SPECIALTY       0x1C          /* int: 0 none, 1 engineer, 2 bomber, 3 crew (column "specialty") */
#define HUMAN_SIZE           0x120
#define INFO_NAME            0x04          /* string: sysname */
#define HUMAN_MOUNTS         0xA8          /* vector of GunMountScriptInfo* */
#define HUMAN_VELOCITY0      0xB4          /* float: first value of the velocity set */
#define HUMAN_AMMO           0xC4          /* vector of { ammunition*, int count } */
#define HUMAN_DETECT         0xD0          /* 3 floats: stay, move, shoot */
#define HUMAN_VISION         0xDC          /* float */
#define HUMAN_VELOCITY       0xEC          /* vector of float, one per experience level */
#define HUMAN_HEALTH         0xF8          /* vector of int, one per experience level */
#define HUMAN_WALK           0x108         /* 3 floats: walk, crouch, crawl */

#define DYN_NAME_MAX         256
#define DYN_CACHE_MAX        1024

typedef void *(__cdecl *table_handler_fn)(void *repo, void *table, void *name, void *extra);

static table_handler_fn g_orig_squads = 0, g_orig_humans = 0;
static int g_dyn_installed = 0;

/* A copy is valid only while its base object is the one it was made from: the engine rebuilds
   all script info objects when a map is loaded. `snapshot` is the base as it was at copy time;
   if the current base differs in any byte, the copy is rebuilt. */
static struct { char name[DYN_NAME_MAX]; void *obj; int kind; void *repo; char *base; char *snapshot; int size; } *g_dyn_cache = 0;
static int g_dyn_count = 0;

static void *dyn_alloc(unsigned size) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size); }

/* Returns the index of the cache entry for `name`, or -1. */
static int dyn_cache_index(const char *name, int kind)
{
    int i;
    for (i = 0; i < g_dyn_count; i++)
        if (g_dyn_cache[i].kind == kind && strcmp(g_dyn_cache[i].name, name) == 0) return i;
    return -1;
}

/* Stores a copy; replaces the entry of the same name (the old copy is left allocated: something
   may still point at it). */
static void dyn_cache_put(const char *name, int kind, void *repo, char *base, int size, void *obj)
{
    int i = dyn_cache_index(name, kind);
    char *snapshot = dyn_alloc(size);
    if (!g_dyn_cache) g_dyn_cache = dyn_alloc(DYN_CACHE_MAX * sizeof *g_dyn_cache);
    if (!g_dyn_cache || !snapshot) return;
    if (i < 0) {
        if (g_dyn_count >= DYN_CACHE_MAX) return;
        i = g_dyn_count++;
        strcpy(g_dyn_cache[i].name, name);
        g_dyn_cache[i].kind = kind;
    }
    memcpy(snapshot, base, size);
    g_dyn_cache[i].obj = obj;
    g_dyn_cache[i].repo = repo;
    g_dyn_cache[i].base = base;
    g_dyn_cache[i].snapshot = snapshot;
    g_dyn_cache[i].size = size;
}

/* STLport keeps short strings inside the object and points at them (finish, end of storage).
   After a byte copy those pointers still aim at the original; this moves every pointer that
   aims into [old, old + size) so that it aims at the same place of the copy. */
static void dyn_relocate(char *copy, const char *old, int size)
{
    int i;
    for (i = 0; i + 4 <= size; i += 4) {
        char *p = *(char **)(copy + i);
        if (p >= old && p <= old + size) *(char **)(copy + i) = copy + (p - old);
    }
}

/* Replaces the vector at `vec` (begin, end, capacity) with a private copy of its contents.
   `strings`: the elements contain strings, so inner pointers have to be moved as well. */
static char *dyn_own_vector(char *vec, int strings)
{
    char *begin = *(char **)vec, *end = *(char **)(vec + 4), *copy;
    int size = (int)(end - begin);
    if (size <= 0 || size > 0x4000 || !readable(begin, size)) return 0;
    copy = dyn_alloc(size);
    if (!copy) return 0;
    memcpy(copy, begin, size);
    if (strings) dyn_relocate(copy, begin, size);
    *(char **)vec = copy;
    *(char **)(vec + 4) = copy + size;
    *(char **)(vec + 8) = copy + size;
    return copy;
}

static void dyn_scale_floats(float *p, int n, int percent)
{
    int i;
    for (i = 0; i < n; i++) p[i] = p[i] * (float)percent / 100.0f;
}

/* Asks the engine for an object by "table#name" through the repository. */
static void *dyn_lookup(void *repo, const char *table, const char *name)
{
    char id[DYN_NAME_MAX + 64], idstr[0x18], empty[0x18];
    if (strlen(table) + strlen(name) + 2 > sizeof id) return 0;
    sprintf(id, "%s#%s", table, name);
    if (!make_string(idstr, id) || !make_string(empty, "")) return 0;
    return ((repo_lookup_fn)(*(void ***)repo)[0])(repo, 0, empty, idstr);
}

/* For an unknown name the engine hands out a stand-in object; a real one carries the name asked for. */
static int dyn_is_named(const char *obj, const char *name)
{
    char actual[DYN_NAME_MAX];
    return read_string(obj + INFO_NAME, actual, sizeof actual) && strcmp(actual, name) == 0;
}

/* Replaces the vector at `vec` with a private copy that has room for `extra` more bytes at the end;
   returns the address of that room. */
static char *dyn_grow_vector(char *vec, int extra)
{
    char *begin = *(char **)vec, *end = *(char **)(vec + 4), *copy;
    int size = (int)(end - begin);
    if (size < 0 || size > 0x4000 || (size && !readable(begin, size))) return 0;
    copy = dyn_alloc(size + extra);
    if (!copy) return 0;
    if (size) memcpy(copy, begin, size);
    *(char **)vec = copy;
    *(char **)(vec + 4) = copy + size + extra;
    *(char **)(vec + 8) = copy + size + extra;
    return copy + size;
}

/* Applies one tag to a copied human. */
static void dyn_human_tag(void *repo, char *h, const char *tag, const char *next)
{
    int n = atoi(tag + 1), i;
    char *buf;
    switch (tag[0]) {
    case 'h':
        if (n > 0 && (buf = dyn_own_vector(h + HUMAN_HEALTH, 0)) != 0) {
            int count = (int)(*(char **)(h + HUMAN_HEALTH + 4) - buf) / 4;
            for (i = 0; i < count; i++) ((int *)buf)[i] = ((int *)buf)[i] * n / 100;
        }
        break;
    case 'v':
        if (n > 0) {
            if ((buf = dyn_own_vector(h + HUMAN_VELOCITY, 0)) != 0) {
                int count = (int)(*(char **)(h + HUMAN_VELOCITY + 4) - buf) / 4;
                dyn_scale_floats((float *)buf, count, n);
                *(float *)(h + HUMAN_VELOCITY0) = *(float *)buf;
            }
            dyn_scale_floats((float *)(h + HUMAN_WALK), 3, n);
        }
        break;
    case 'a':
        if (n > 0 && (buf = dyn_own_vector(h + HUMAN_AMMO, 0)) != 0)
            ((int *)buf)[1] = ((int *)buf)[1] * n / 100;       /* first entry: main weapon */
        break;
    case 's':
        if (n > 0) dyn_scale_floats((float *)(h + HUMAN_VISION), 1, n);
        break;
    case 'd':
        if (n > 0) dyn_scale_floats((float *)(h + HUMAN_DETECT), 3, n);
        break;
    case 'g': {
        const char *wanted = tag + 1;
        char mount_name[96], *room;
        void *mount, *ammo;
        int count, has = 0;
        buf = *(char **)(h + HUMAN_MOUNTS);
        count = (int)(*(char **)(h + HUMAN_MOUNTS + 4) - buf) / 4;
        if (count < 0 || count > 64 || (count && !readable(buf, count * 4))) break;
        for (i = 0; i < count; i++) {
            char *m = ((char **)buf)[i];
            if (readable(m, 0x20) && read_string(m + INFO_NAME, mount_name, sizeof mount_name) && strcmp(mount_name, wanted) == 0) has = 1;
        }
        if (has) break;
        mount = dyn_lookup(repo, "scripts/species/gun_mounts.txt", wanted);
        ammo  = dyn_lookup(repo, "scripts/species/ammunition.txt", wanted);
        if (!mount || !dyn_is_named(mount, wanted) || !readable(ammo, 0x20)) { wto_logf("dyn: cannot give %s", wanted); break; }
        room = dyn_grow_vector(h + HUMAN_MOUNTS, 4);
        if (!room) break;
        *(void **)room = mount;
        room = dyn_grow_vector(h + HUMAN_AMMO, 8);
        if (!room) break;
        *(void **)room = ammo;
        *(int *)(room + 4) = 1;
        break;
    }
    case 'k': {
        /* k<count>_<ammunition>: adds ammunition for a weapon that came with a replaced gun mount */
        const char *us = strchr(tag + 1, '_');
        void *ammo;
        char *room;
        int count, have = 0;
        if (n <= 0 || !us || !us[1]) break;
        ammo = dyn_lookup(repo, "scripts/species/ammunition.txt", us + 1);
        if (!readable(ammo, 0x20) || !dyn_is_named(ammo, us + 1)) { wto_logf("dyn: ammunition %s not found", us + 1); break; }
        buf = *(char **)(h + HUMAN_AMMO);
        count = (int)(*(char **)(h + HUMAN_AMMO + 4) - buf) / 8;
        if (count < 0 || count > 64 || (count && !readable(buf, count * 8))) break;
        for (i = 0; i < count; i++) if (*(void **)(buf + i * 8) == ammo) have = 1;
        if (have) break;
        room = dyn_grow_vector(h + HUMAN_AMMO, 8);
        if (!room) break;
        *(void **)room = ammo;
        *(int *)(room + 4) = n;
        break;
    }
    case 'r': {
        char mount_name[96];
        const char *old_name = tag + 1, *new_name = (next && next[0] == 't') ? next + 1 : 0;
        void *mount;
        int count;
        if (!new_name || !*new_name) break;
        buf = *(char **)(h + HUMAN_MOUNTS);
        count = (int)(*(char **)(h + HUMAN_MOUNTS + 4) - buf) / 4;
        if (count <= 0 || count > 64 || !readable(buf, count * 4)) break;
        for (i = 0; i < count; i++) {
            char *m = ((char **)buf)[i];
            if (!readable(m, 0x20) || !read_string(m + INFO_NAME, mount_name, sizeof mount_name)) continue;
            if (strcmp(mount_name, old_name) != 0) continue;
            mount = dyn_lookup(repo, "scripts/species/gun_mounts.txt", new_name);
            if (!mount || !dyn_is_named(mount, new_name)) { wto_logf("dyn: gun mount %s not found", new_name); break; }
            buf = dyn_own_vector(h + HUMAN_MOUNTS, 0);
            if (buf) ((void **)buf)[i] = mount;
            break;
        }
        break;
    }
    }
}

/* Splits "base__tag__tag" in place; returns the number of tags. */
static int dyn_split(char *name, char **tags, int max)
{
    int n = 0;
    char *p = strstr(name, "__");
    while (p && n < max) {
        *p = 0;
        tags[n++] = p + 2;
        p = strstr(p + 2, "__");
    }
    return n;
}

static void *dyn_make_human(void *repo, void *table, const char *full, void *extra, char **base_out)
{
    char work[DYN_NAME_MAX], base_str[0x18], *tags[32], *base, *copy;
    int n, i;
    strcpy(work, full);
    n = dyn_split(work, tags, 32);
    if (!make_string(base_str, work)) return 0;
    base = g_orig_humans(repo, table, base_str, extra);
    if (!readable(base, HUMAN_SIZE) || !dyn_is_named(base, work)) return 0;
    copy = dyn_alloc(HUMAN_SIZE);
    if (!copy) return 0;
    *base_out = base;
    memcpy(copy, base, HUMAN_SIZE);
    dyn_relocate(copy, base, HUMAN_SIZE);
    if (!make_string(copy + INFO_NAME, full)) return 0;
    for (i = 0; i < n; i++) dyn_human_tag(repo, copy, tags[i], i + 1 < n ? tags[i + 1] : 0);
    return copy;
}

static void *dyn_make_squad(void *repo, void *table, const char *full, void *extra, char **base_out)
{
    char work[DYN_NAME_MAX], base_str[0x18], pass[DYN_NAME_MAX], member[DYN_NAME_MAX], *tags[32], *base, *copy, *members;
    int n, i, k, count;
    strcpy(work, full);
    n = dyn_split(work, tags, 32);
    if (!make_string(base_str, work)) return 0;
    base = g_orig_squads(repo, table, base_str, extra);
    if (!readable(base, SQUAD_SIZE) || !dyn_is_named(base, work)) return 0;
    copy = dyn_alloc(SQUAD_SIZE);
    if (!copy) return 0;
    *base_out = base;
    memcpy(copy, base, SQUAD_SIZE);
    dyn_relocate(copy, base, SQUAD_SIZE);
    if (!make_string(copy + INFO_NAME, full)) return 0;

    /* tags passed on to the members: everything except the pairs m<i> t<human> and the price c<N> */
    pass[0] = 0;
    for (i = 0; i < n; i++) {
        if (tags[i][0] == 'm' && i + 1 < n && tags[i + 1][0] == 't') { i++; continue; }
        if (tags[i][0] == 'c') {
            int add = atoi(tags[i] + 1);
            if (add > 0 && add < 100000) *(int *)(copy + SQUAD_COST) += add;
            continue;
        }
        if (tags[i][0] == 'b' && tags[i][1] >= '0' && tags[i][1] <= '2' && tags[i][2] == 0) {
            *(int *)(copy + SQUAD_SPECIALTY) = tags[i][1] - '0';
            continue;
        }
        if (strlen(pass) + strlen(tags[i]) + 3 >= sizeof pass) return 0;
        strcat(pass, "__");
        strcat(pass, tags[i]);
    }

    members = dyn_own_vector(copy + SQUAD_MEMBERS, 1);
    if (!members) return copy;
    count = (int)(*(char **)(copy + SQUAD_MEMBERS + 4) - members) / SQUAD_MEMBER_SIZE;
    for (k = 0; k < count; k++) {
        char *elem = members + k * SQUAD_MEMBER_SIZE;
        if (!read_string(elem, member, sizeof member)) continue;
        for (i = 0; i + 1 < n; i++) {
            if (tags[i][0] == 'm' && tags[i + 1][0] == 't' && atoi(tags[i] + 1) == k + 1 && strlen(tags[i + 1] + 1) < sizeof member)
                strcpy(member, tags[i + 1] + 1);
        }
        if (strlen(member) + strlen(pass) + 1 >= sizeof member) continue;
        strcat(member, pass);
        make_string(elem, member);      /* the element is now a private string; the base keeps its own */
    }
    return copy;
}

/* ---- list of squad names used by the spawn code ---- */
/*
 * FUN_1024C550 (spawn of a squad) keeps a static vector with every sysname of squads.txt and
 * replaces a name it does not find there with another squad. A dynamic name therefore has to be
 * appended to that vector. The vector is built by the engine on the first spawn; if it is not
 * built yet, it is built here the same way the engine does it.
 *   0x1038BC94  vector<string> (begin, end, capacity)     0x1038BC90  byte: vector is built
 *   0x1038BCA0  dword, bit 0: the vector was zero-initialised by the engine
 *   0x102AE350  cdecl: returns the table reader           0x102AEEE0  thiscall(reader, table*, column*, vector*, 1), "ret 16"
 * Memory comes from STLport's node allocator, so the engine can grow or free the vector itself.
 */
#define LOGIC_SQUAD_NAMES        0x1038BC94u
#define LOGIC_SQUAD_NAMES_READY  0x1038BC90u
#define LOGIC_SQUAD_NAMES_ONCE   0x1038BCA0u
#define LOGIC_FN_TABLE_READER    0x102AE350u
#define LOGIC_FN_READ_COLUMN     0x102AEEE0u
#define STLPORT_NODE_ALLOC   "?allocate@__node_alloc@stlpmtx_std@@SAPAXAAI@Z"
#define STLPORT_NODE_FREE    "?deallocate@__node_alloc@stlpmtx_std@@SAXPAXI@Z"

typedef void *(__cdecl *table_reader_fn)(void);
typedef void  (__attribute__((fastcall)) *read_column_fn)(void *reader, int unused, void *table, void *column, void *vec, int flag);
typedef void *(__cdecl *node_alloc_fn)(unsigned *size);
typedef void  (__cdecl *node_free_fn)(void *p, unsigned size);

static void dyn_register_squad_name(const char *name)
{
    char **vec = (char **)logic_addr(LOGIC_SQUAD_NAMES);
    unsigned char *ready = (unsigned char *)logic_addr(LOGIC_SQUAD_NAMES_READY);
    unsigned *once = (unsigned *)logic_addr(LOGIC_SQUAD_NAMES_ONCE);
    HMODULE stl = GetModuleHandleA("stlport.dll");
    node_alloc_fn node_alloc = stl ? (node_alloc_fn)GetProcAddress(stl, STLPORT_NODE_ALLOC) : 0;
    node_free_fn  node_free  = stl ? (node_free_fn)GetProcAddress(stl, STLPORT_NODE_FREE) : 0;
    char existing[DYN_NAME_MAX], table[0x18], column[0x18], *begin, *end, *cap, *buf;
    unsigned size;
    int n, i;

    if (!node_alloc || !node_free || !readable(vec, 12)) return;
    if (!*ready) {
        void *reader = ((table_reader_fn)logic_addr(LOGIC_FN_TABLE_READER))();
        if (!reader || !make_string(table, "scripts/species/squads.txt") || !make_string(column, "sysname")) return;
        if (!(*once & 1)) { vec[0] = vec[1] = vec[2] = 0; *once |= 1; }
        ((read_column_fn)logic_addr(LOGIC_FN_READ_COLUMN))(reader, 0, table, column, vec, 1);
        *ready = 1;
        wto_logf("dyn: list of squad names built, %d names", (int)(vec[1] - vec[0]) / 0x18);
    }
    begin = vec[0]; end = vec[1]; cap = vec[2];
    n = (int)(end - begin) / 0x18;
    if (n < 0 || n > 4096 || (n && !readable(begin, n * 0x18))) return;
    for (i = 0; i < n; i++)
        if (read_string(begin + i * 0x18, existing, sizeof existing) && strcmp(existing, name) == 0) return;

    if (end + 0x18 > cap) {                         /* grow: room for 32 more names */
        size = (unsigned)(n + 32) * 0x18;
        buf = node_alloc(&size);
        if (!buf) return;
        if (n) { memcpy(buf, begin, n * 0x18); dyn_relocate(buf, begin, n * 0x18); }
        vec[0] = buf; vec[1] = buf + n * 0x18; vec[2] = buf + size;
        if (begin) node_free(begin, (unsigned)(cap - begin));
        begin = buf; end = vec[1];
    }
    if (!make_string(end, name)) return;
    vec[1] = end + 0x18;
}

/* ---- research trace: which names the engine looks up in the script info cache ---- */
#define DYN_TRACE 0
#define LOGIC_FN_CACHE_FIND  0x10016960u   /* thiscall(repo, std::string *table, std::string *name), "ret 8" */
typedef void *(__attribute__((fastcall)) *cache_find_fn)(void *self, int unused, void *table, void *name);
static cache_find_fn g_orig_cache_find = 0;

static void *__attribute__((fastcall)) hook_cache_find(void *self, int unused, void *table, void *name)
{
    void *r = g_orig_cache_find(self, 0, table, name);
    char n[DYN_NAME_MAX], tb[160];
    if (read_string(name, n, sizeof n) && (strstr(n, "__") || strstr(n, "us_infantry_01"))) {
        tb[0] = 0; read_string(table, tb, sizeof tb);
        wto_logf("trace: cache %s # %s -> %p", tb, n, r);
    }
    return r;
}

/* Generic detour: the first `len` bytes (whole, position independent instructions) are replaced
   by a jump to `hook`; returns a trampoline that runs them and continues. */
static void *dyn_detour_n(void *address, void *hook, const unsigned char *expect, int len)
{
    unsigned char *fn = (unsigned char *)address, *tramp;
    DWORD old;
    if (!readable(fn, 16) || memcmp(fn, expect, 3) != 0) return 0;
    tramp = VirtualAlloc(0, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return 0;
    memcpy(tramp, fn, len);
    tramp[len] = 0xE9;
    *(int *)(tramp + len + 1) = (int)((fn + len) - (tramp + len + 5));
    if (!VirtualProtect(fn, len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    fn[0] = 0xE9;
    *(int *)(fn + 1) = (int)((unsigned char *)hook - (fn + 5));
    memset(fn + 5, 0x90, len - 5);
    VirtualProtect(fn, len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, len);
    return tramp;
}

static void *dyn_handle(int kind, void *repo, void *table, void *name, void *extra)
{
    table_handler_fn orig = kind ? g_orig_humans : g_orig_squads;
    char full[DYN_NAME_MAX], *base = 0;
    void *obj;
    int i, size;
    if (!g_engine_ok || !read_string(name, full, sizeof full) || !strstr(full, "__")) {
        obj = orig(repo, table, name, extra);
        if (DYN_TRACE && strstr(full, "us_infantry_01")) wto_logf("trace: handler %d %s -> %p", kind, full, obj);
        return obj;
    }
    if (DYN_TRACE) wto_logf("trace: handler %d %s", kind, full);
    size = kind ? HUMAN_SIZE : SQUAD_SIZE;
    i = dyn_cache_index(full, kind);
    if (i >= 0 && g_dyn_cache[i].repo == repo) {
        /* still made from the current base object? */
        char work[DYN_NAME_MAX], base_str[0x18], *cut, *now;
        strcpy(work, full);
        cut = strstr(work, "__");
        *cut = 0;
        now = make_string(base_str, work) ? orig(repo, table, base_str, extra) : 0;
        if (now == g_dyn_cache[i].base && readable(now, size) && memcmp(now, g_dyn_cache[i].snapshot, size) == 0)
            return g_dyn_cache[i].obj;
    }
    obj = kind ? dyn_make_human(repo, table, full, extra, &base) : dyn_make_squad(repo, table, full, extra, &base);
    if (!obj) {
        wto_logf("dyn: cannot build %s", full);
        return orig(repo, table, name, extra);          /* the engine reports the unknown name itself */
    }
    dyn_cache_put(full, kind, repo, base, size, obj);
    if (kind == 0) dyn_register_squad_name(full);
    wto_logf("dyn: built %s %s", kind ? "human" : "squad", full);
    return obj;
}

static void *__cdecl hook_squads(void *repo, void *table, void *name, void *extra) { return dyn_handle(0, repo, table, name, extra); }
static void *__cdecl hook_humans(void *repo, void *table, void *name, void *extra) { return dyn_handle(1, repo, table, name, extra); }

/* Detours one handler: its first instruction, "mov eax, fs:[0]" (6 bytes, position independent),
   is replaced by a jump to `hook`; the returned trampoline runs that instruction and continues. */
static table_handler_fn dyn_detour(unsigned va, void *hook)
{
    static const unsigned char expect[9] = { 0x64, 0xA1, 0, 0, 0, 0, 0x6A, 0xFF, 0x68 };
    unsigned char *fn = (unsigned char *)logic_addr(va), *tramp;
    DWORD old;
    if (!readable(fn, 16) || memcmp(fn, expect, sizeof expect) != 0) return 0;
    tramp = VirtualAlloc(0, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return 0;
    memcpy(tramp, fn, 6);
    tramp[6] = 0xE9;
    *(int *)(tramp + 7) = (int)((fn + 6) - (tramp + 11));
    if (!VirtualProtect(fn, 6, PAGE_EXECUTE_READWRITE, &old)) return 0;
    fn[0] = 0xE9;
    *(int *)(fn + 1) = (int)((unsigned char *)hook - (fn + 5));
    fn[5] = 0x90;
    VirtualProtect(fn, 6, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, 6);
    return (table_handler_fn)tramp;
}

/* ---- presentation of dynamic names -------------------------------------------------------------- */
/*
 * A unit card in the shop takes its picture from textures\ui\pictures\tech_pic\<sysname>.tga and its
 * title from the locale table by sysname. For a name with tags neither exists, so both requests are
 * answered as if the base name had been asked for.
 *   game.dll 0x100A1A90, 0x100A1E10   cdecl(widget, std::string *name): set the tech_pic picture
 *   logic.dll 0x10016650              thiscall(repo, type, std::string *id), "ret 8": object by "table#name";
 *                                     only ids of locale tables ("locale/...") are rewritten here
 *   game.dll 0x100C6470, logic.dll 0x102AFDE0
 *                                     stdcall(std::string *table, std::string *column, std::string *key, std::string *out), "ret 16":
 *                                     text of a locale table; an unknown key gives "[Resource not found]".
 *                                     This is what the shop uses for the title of a unit card.
 */
#define GAME_FN_TECH_PIC_A   0x100A1A90u
#define GAME_FN_TECH_PIC_B   0x100A1E10u
#define LOGIC_FN_LOOKUP      0x10016650u

typedef void  (__cdecl *tech_pic_fn)(void *widget, void *name);
typedef void *(__attribute__((fastcall)) *lookup_fn)(void *repo, int unused, void *type, void *id);

#define GAME_FN_LOCALE_TEXT  0x100C6470u
#define LOGIC_FN_LOCALE_TEXT 0x102AFDE0u

typedef void  (__attribute__((stdcall)) *locale_text_fn)(void *table, void *column, void *key, void *out);

static locale_text_fn g_orig_text_game = 0, g_orig_text_logic = 0;
static tech_pic_fn g_orig_pic_a = 0, g_orig_pic_b = 0;
static lookup_fn   g_orig_lookup = 0;

/* If the string holds a name with tags, builds a string with the base name in `out` (24 bytes)
   and returns it; otherwise returns the original string. */
static void *dyn_base_name(void *name, char *out)
{
    char text[DYN_NAME_MAX + 64], *cut;
    if (!read_string(name, text, sizeof text)) return name;
    cut = strstr(text, "__");
    if (!cut) return name;
    *cut = 0;
    return make_string(out, text) ? (void *)out : name;
}

static void __cdecl hook_pic_a(void *widget, void *name)
{
    char base[0x18];
    g_orig_pic_a(widget, dyn_base_name(name, base));
}

static void __cdecl hook_pic_b(void *widget, void *name)
{
    char base[0x18];
    g_orig_pic_b(widget, dyn_base_name(name, base));
}

static void __attribute__((stdcall)) hook_text_game(void *table, void *column, void *key, void *out)
{
    char base[0x18];
    g_orig_text_game(table, column, dyn_base_name(key, base), out);
}

static void __attribute__((stdcall)) hook_text_logic(void *table, void *column, void *key, void *out)
{
    char base[0x18];
    g_orig_text_logic(table, column, dyn_base_name(key, base), out);
}

static void *__attribute__((fastcall)) hook_lookup(void *repo, int unused, void *type, void *id)
{
    char text[DYN_NAME_MAX + 64], base[0x18], *hash, *cut;
    if (read_string(id, text, sizeof text) && strncmp(text, "locale/", 7) == 0 &&
        (hash = strchr(text, '#')) != 0 && (cut = strstr(hash, "__")) != 0) {
        *cut = 0;
        if (make_string(base, text)) return g_orig_lookup(repo, 0, type, base);
    }
    return g_orig_lookup(repo, 0, type, id);
}

/* ---- description of a squad for Lua --------------------------------------------------------------- */

/* wto.squadInfo(sysname) -> { cost = n, specialty = n, members = { { name = "...", mounts = { "inf_m16", ... } }, ... } } or nil.
   Read from the script info objects of the engine, so it also works for names with tags. */
static int l_squad_info(lua_State *L)
{
    const char *sysname = lua_tostring(L, 1);
    char *repo = get_repo(L), *squad, *members, name[DYN_NAME_MAX];
    int count, k, i;
    if (!repo || !sysname || strlen(sysname) >= DYN_NAME_MAX) { lua_pushnil(L); return 1; }
    squad = dyn_lookup(repo, "scripts/species/squads.txt", sysname);
    if (!readable(squad, SQUAD_SIZE) || !dyn_is_named(squad, sysname)) { lua_pushnil(L); return 1; }
    members = *(char **)(squad + SQUAD_MEMBERS);
    count = (int)(*(char **)(squad + SQUAD_MEMBERS + 4) - members) / SQUAD_MEMBER_SIZE;
    if (count < 0 || count > 32 || (count && !readable(members, count * SQUAD_MEMBER_SIZE))) { lua_pushnil(L); return 1; }

    lua_newtable(L);
    lua_pushstring(L, "cost"); lua_pushnumber(L, *(int *)(squad + SQUAD_COST)); lua_settable(L, -3);
    lua_pushstring(L, "specialty"); lua_pushnumber(L, *(int *)(squad + SQUAD_SPECIALTY)); lua_settable(L, -3);
    lua_pushstring(L, "members");
    lua_newtable(L);
    for (k = 0; k < count; k++) {
        char *human, *mounts;
        int n;
        if (!read_string(members + k * SQUAD_MEMBER_SIZE, name, sizeof name)) continue;
        lua_newtable(L);
        lua_pushstring(L, "name"); lua_pushstring(L, name); lua_settable(L, -3);
        lua_pushstring(L, "mounts");
        lua_newtable(L);
        human = dyn_lookup(repo, "scripts/species/humans.txt", name);
        if (readable(human, HUMAN_SIZE) && dyn_is_named(human, name)) {
            mounts = *(char **)(human + HUMAN_MOUNTS);
            n = (int)(*(char **)(human + HUMAN_MOUNTS + 4) - mounts) / 4;
            if (n > 0 && n <= 32 && readable(mounts, n * 4)) {
                for (i = 0; i < n; i++) {
                    char *m = ((char **)mounts)[i], mount_name[96];
                    if (readable(m, 0x20) && read_string(m + INFO_NAME, mount_name, sizeof mount_name)) {
                        lua_pushstring(L, mount_name);
                        lua_rawseti(L, -2, i + 1);
                    }
                }
            }
        }
        lua_settable(L, -3);            /* mounts */
        lua_rawseti(L, -2, k + 1);      /* member */
    }
    lua_settable(L, -3);                /* members */
    return 1;
}

static void install_dyn_hooks(void)
{
    if (g_dyn_installed || !g_engine_ok) return;
    g_orig_squads = dyn_detour(LOGIC_FN_SQUADS, hook_squads);
    g_orig_humans = dyn_detour(LOGIC_FN_HUMANS, hook_humans);
    g_dyn_installed = 1;
    {
        static const unsigned char prologue[3] = { 0x6A, 0xFF, 0x68 };   /* push -1 / push imm32: 7 bytes */
        g_orig_pic_a  = (tech_pic_fn)dyn_detour_n(game_addr(GAME_FN_TECH_PIC_A), hook_pic_a, prologue, 7);
        g_orig_pic_b  = (tech_pic_fn)dyn_detour_n(game_addr(GAME_FN_TECH_PIC_B), hook_pic_b, prologue, 7);
        g_orig_lookup = (lookup_fn)dyn_detour_n(logic_addr(LOGIC_FN_LOOKUP), hook_lookup, prologue, 7);
        {
            /* push ebp / lea ebp,[esp-58h] / sub esp,58h: 8 bytes */
            static const unsigned char frame[3] = { 0x55, 0x8D, 0x6C };
            g_orig_text_game  = (locale_text_fn)dyn_detour_n(game_addr(GAME_FN_LOCALE_TEXT), hook_text_game, frame, 8);
            g_orig_text_logic = (locale_text_fn)dyn_detour_n(logic_addr(LOGIC_FN_LOCALE_TEXT), hook_text_logic, frame, 8);
        }
        wto_logf("dyn: presentation hooks: picture %p %p, locale %p, text %p %p", g_orig_pic_a, g_orig_pic_b, g_orig_lookup, g_orig_text_game, g_orig_text_logic);
    }
    if (DYN_TRACE) {
        static const unsigned char e[3] = { 0x6A, 0xFF, 0x68 };
        g_orig_cache_find = (cache_find_fn)dyn_detour_n(logic_addr(LOGIC_FN_CACHE_FIND), hook_cache_find, e, 7);
    }
    if (g_orig_squads && g_orig_humans) wto_logf("dyn: handlers of squads and humans are detoured");
    else wto_logf("dyn: detour failed (squads %p, humans %p): code does not match the analysed build", g_orig_squads, g_orig_humans);
}
