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
 *     r<old> t<new>  two tags in a row: replace gun mount <old> with <new> (only if the human has <old>); the
 *                    ammunition only the old gun fired goes too (W3, 0.38: an auxiliary MP5 replaced by an HK no
 *                    longer leaves its 9 mm); ammunition another gun of the human fires stays
 *     k<N>_<ammo>    add N rounds of ammunition <ammo> unless the human has it (comes after a pair r/t)
 *     g<mount>       add a missing mount with one matching round (inf_c4) or three light_sg (inf_sg)
 * Tags of a squad:
 *     c<N>   the price of the squad grows by N command points
 *     b<N>   specialty of the squad: 0 none, 1 engineer (C-4), 2 bomber (may call air support)
 *     m<i> t<human>  two tags in a row: member number i (1-based) becomes prototype <human>
 *     every other tag (except c<N> and b<N>) is passed on to all members
 *
 * Tags of a vehicle (tanks.txt, cars.txt, helicopters.txt):
 *     c<N>   the price grows by N command points
 *     v<N>   speed, percent: max_velocity, max_acceleration and max_reverse_velocity (tanks, cars) or
 *            max_vert_velocity (helicopters)
 *     s<N>   vision radius, percent             d<N>   detection radii, percent (lower = harder to notice)
 *     h<N>   health of every module, percent
 *     p<N>   scattering of every gun, percent (lower = more accurate)
 *     f<N>   shot and burst periods of every gun, percent (lower = faster fire)
 *     The modules, gun mounts and guns a tag changes are copied for the vehicle; the shared objects
 *     of the engine stay as they are.
 *
 * Copies are byte copies with inner pointers moved (dyn_relocate): STLport stores short strings
 * inside the object and points at them.
 *
 * Layouts (R6_engine_notes.md, sections 4.11 and 4.28) were read from the loaders of the analysed build.
 */

#define LOGIC_FN_SQUADS      0x10036860u   /* cdecl handler(repo, std::string *table, std::string *name, std::string *extra) */
#define LOGIC_FN_HUMANS      0x1003E720u
#define LOGIC_FN_TANKS       0x100414F0u   /* the same kind of handler for tanks.txt, cars.txt, helicopters.txt */
#define LOGIC_FN_CARS        0x10041630u
#define LOGIC_FN_HELIS       0x10041240u

/* vehicles: TankScriptInfo / CarScriptInfo 0x344 bytes, HelicopterScriptInfo 0x334 bytes
   (loaders FUN_1003B710 -> FUN_1003CDF0 -> FUN_1003EBC0 -> FUN_1003F490 / FUN_10040200) */
#define VEH_SIZE_GROUND      0x344
#define VEH_SIZE_HELI        0x334
#define UNIT_SPEED           0xB4          /* float max_velocity (all units) */
#define UNIT_ACCEL           0xB8          /* float max_acceleration */
#define VEH_MODULES          0xFC          /* vector of ModuleScriptInfo* (column "modules") */
#define VEH_CAPACITY         0x294         /* int people_capacity */
#define VEH_COST             0x2B8         /* int cost */
#define VEH_SPEED2           0x2D4         /* float: max_reverse_velocity (tanks, cars), max_vert_velocity (helicopters) */
#define MODULE_SIZE          0xF0          /* ModuleScriptInfo, loader FUN_1003AD00 */
#define MODULE_HEALTH        0x1C          /* int health */
#define MOUNT_SIZE           0x40          /* GunMountScriptInfo, loader FUN_10038CF0 */
#define MOUNT_GUN            0x28          /* GunScriptInfo* (column "gun") */
#define GUN_SIZE             0xE4          /* GunScriptInfo, loader FUN_10027500 */
#define GUN_SCATTER          0x64          /* float bullet_scattering, then float penalty_bullet_scattering */
#define GUN_BURST_PERIOD     0xCC          /* vector of 6 { float, float }: one range per experience level */
#define GUN_SHOT_PERIOD      0xD8
#define GUN_AMMO             0xC0          /* vector of { ammunition*, int count }: column "ammunition" (W3, loader
                                              FUN_10027500 pushes the pairs at +0xC4, capacity +0xC8) */

#define SQUAD_SIZE           0xB8
#define SQUAD_HOVER          0x48          /* R6: hover_image, adjacent enemy image at 0x60 */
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
#define HUMAN_UNIT_TYPE      0xE8          /* int: column "unit_type": 0 "engineer", 1 anything else */
#define HUMAN_MINE_RADIUS    0x118         /* float: column "detection_radius_mine", metres */

#define DYN_NAME_MAX         256
#include "badges.h"
#define DYN_CACHE_MAX        1024

typedef void *(__cdecl *table_handler_fn)(void *repo, void *table, void *name, void *extra);

/* Kinds of script info objects that may carry tags. `names` is the static list of sysnames the spawn
   code of that kind checks a name against (FUN_1024C550 squads, FUN_1024A030 tanks, FUN_1024AC60 cars,
   FUN_1024BE10 helicopters): the vector, the byte "built" and the dword whose bit 0 says that the
   vector was zero-initialised. Humans are spawned only as members of squads and have no such list. */
enum { DYN_SQUAD, DYN_HUMAN, DYN_TANK, DYN_CAR, DYN_HELI, DYN_KINDS };
static const struct {
    const char *title; unsigned handler; int size; const char *table;
    unsigned names, ready, once;
} g_kind[DYN_KINDS] = {
    { "squad",      LOGIC_FN_SQUADS, SQUAD_SIZE,      "scripts/species/squads.txt",      0x1038BC94u, 0x1038BC90u, 0x1038BCA0u },
    { "human",      LOGIC_FN_HUMANS, HUMAN_SIZE,      "scripts/species/humans.txt",      0, 0, 0 },
    { "tank",       LOGIC_FN_TANKS,  VEH_SIZE_GROUND, "scripts/species/tanks.txt",       0x1038BC0Cu, 0x1038BC08u, 0x1038BC18u },
    { "car",        LOGIC_FN_CARS,   VEH_SIZE_GROUND, "scripts/species/cars.txt",        0x1038BC4Cu, 0x1038BC48u, 0x1038BC58u },
    { "helicopter", LOGIC_FN_HELIS,  VEH_SIZE_HELI,   "scripts/species/helicopters.txt", 0x1038BC64u, 0x1038BC60u, 0x1038BC70u },
};
static table_handler_fn g_orig[DYN_KINDS];
#define g_orig_squads g_orig[DYN_SQUAD]
#define g_orig_humans g_orig[DYN_HUMAN]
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

/* Указатель на патрон из столбца ammunition оружия. */
static char *dyn_gun_ammo(char *mount, const char *ammo_name)
{
    char *gun, *buf, name[96];
    int count, i;
    if (!readable(mount, MOUNT_SIZE)) return 0;
    gun = *(char **)(mount + MOUNT_GUN);
    if (!readable(gun, GUN_SIZE)) return 0;
    buf = *(char **)(gun + GUN_AMMO);
    count = (int)(*(char **)(gun + GUN_AMMO + 4) - buf) / 8;
    if (count <= 0 || count > 64 || !readable(buf, count * 8)) return 0;
    for (i = 0; i < count; i++) {
        char *a = *(char **)(buf + i * 8);
        if (readable(a, 0x20) && read_string(a + INFO_NAME, name, sizeof name) && strcmp(name, ammo_name) == 0) return a;
    }
    return 0;
}

/* W3, 0.38: gun mount `old` of human `h` has just been replaced (its mounts vector already holds the new one):
   the ammunition the old gun fired and no gun of the human fires now is dropped from his ammunition. The tag k
   that follows the pair adds the ammunition of the new gun. Ammunition is compared by name. */
static void dyn_replace_ammo(char *h, char *old, char *replacement)
{
    char *mounts = *(char **)(h + HUMAN_MOUNTS), *buf = *(char **)(h + HUMAN_AMMO), name[96];
    int mcount = (int)(*(char **)(h + HUMAN_MOUNTS + 4) - mounts) / 4;
    int count = (int)(*(char **)(h + HUMAN_AMMO + 4) - buf) / 8;
    int i, j, kept = 0, drop = 0, source = -1, shared = 0, supplied = 0;
    char *target = 0;
    const char *from = 0;
    if (mcount < 0 || mcount > 64 || (mcount && !readable(mounts, mcount * 4))) return;
    if (count <= 0 || count > 64 || !readable(buf, count * 8)) return;
    /* W1. Дальность М4 задана отдельным патроном. Переносим фактический запас
       вместе с бонусом разгрузки даже у старых имён без тега k. */
    if (dyn_gun_ammo(old, "ammo_556") && (target = dyn_gun_ammo(replacement, "wto_ammo_m4")) != 0)
        from = "ammo_556";
    else if (dyn_gun_ammo(old, "wto_ammo_m4") && (target = dyn_gun_ammo(replacement, "ammo_556")) != 0)
        from = "wto_ammo_m4";
    for (i = 0; i < count; i++) {
        char *a = *(char **)(buf + i * 8);
        if (target && a == target) supplied = 1;
        if (!readable(a, 0x20) || !read_string(a + INFO_NAME, name, sizeof name) || !dyn_gun_ammo(old, name)) continue;
        for (j = 0; j < mcount && !dyn_gun_ammo(((char **)mounts)[j], name); j++) ;
        if (from && !strcmp(name, from)) { source = i; shared = j < mcount; }
        if (j == mcount) drop++;
    }
    if (supplied) source = -1;
    if (source >= 0 && shared) {
        /* Если другим оружием используется тот же калибр, оставляем его запас. */
        int rounds = *(int *)(buf + source * 8 + 4);
        char *room = dyn_grow_vector(h + HUMAN_AMMO, 8);
        if (!room) return;
        *(char **)room = target;
        *(int *)(room + 4) = rounds;
        count++;
    }
    if (!drop || (buf = dyn_own_vector(h + HUMAN_AMMO, 0)) == 0) return;
    for (i = 0; i < count; i++) {
        char *a = *(char **)(buf + i * 8);
        int keep = 1;
        if (i == source && !shared) {
            *(char **)(buf + i * 8) = target;
        } else if (readable(a, 0x20) && read_string(a + INFO_NAME, name, sizeof name) && dyn_gun_ammo(old, name)) {
            for (j = 0; j < mcount && !dyn_gun_ammo(((char **)mounts)[j], name); j++) ;
            keep = (j < mcount);
        }
        if (keep) {
            if (kept != i) memcpy(buf + kept * 8, buf + i * 8, 8);
            kept++;
        }
    }
    *(char **)(h + HUMAN_AMMO + 4) = buf + kept * 8;      /* end; the capacity stays behind it */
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
    case 'e':       /* radius of mine detection, in decimetres: e40 = 4 m */
        if (n > 0) *(float *)(h + HUMAN_MINE_RADIUS) = (float)n / 10.0f;
        break;
    case 'u':       /* unit type: u0 = "engineer" */
        if (tag[1] >= '0' && tag[1] <= '9') *(int *)(h + HUMAN_UNIT_TYPE) = n;
        break;
    case 'g': {
        const char *wanted = tag + 1;
        const int smoke = !strcmp(wanted, "inf_sg");
        const char *ammo_name = smoke ? "light_sg" : wanted;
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
        ammo  = dyn_lookup(repo, "scripts/species/ammunition.txt", ammo_name);
        if (!mount || !dyn_is_named(mount, wanted) || !readable(ammo, 0x20) || !dyn_is_named(ammo, ammo_name)) { wto_logf("dyn: cannot give %s", wanted); break; }
        room = dyn_grow_vector(h + HUMAN_MOUNTS, 4);
        if (!room) break;
        *(void **)room = mount;
        room = dyn_grow_vector(h + HUMAN_AMMO, 8);
        if (!room) break;
        *(void **)room = ammo;
        *(int *)(room + 4) = smoke ? 3 : 1;
        break;
    }
    case 'k': {
        /* k<count>_<ammunition>: adds ammunition for a weapon that came with a replaced gun mount */
        const char *us = strchr(tag + 1, '_');
        void *ammo;
        char *room;
        int count, have = 0;
        if (n <= 0 || !us || !us[1]) break;
        /* W1. Тег отряда с MP5A2 передаётся и специалистам без оружия под 9 мм. */
        if (!strcmp(us + 1, "ammo_9mm")) {
            buf = *(char **)(h + HUMAN_MOUNTS);
            count = (int)(*(char **)(h + HUMAN_MOUNTS + 4) - buf) / 4;
            if (count <= 0 || count > 64 || !readable(buf, count * 4)) break;
            for (i = 0; i < count; i++) if (dyn_gun_ammo(((char **)buf)[i], us + 1)) break;
            if (i == count) break;
        }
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
            if (buf) {
                ((void **)buf)[i] = mount;
                dyn_replace_ammo(h, m, (char *)mount);
            }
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
        if (!strcmp(tags[i], "ou1") || !strcmp(tags[i], "own") || !strcmp(tags[i], "w5")) continue;
        if (strlen(pass) + strlen(tags[i]) + 3 >= sizeof pass) return 0;
        strcat(pass, "__");
        strcat(pass, tags[i]);
    }

    {
        char original[sizeof(HOVER_PREFIX)+CARD_BASE];
        const char *s=base+SQUAD_HOVER;
        if (read_string(s,original,sizeof original)) {
            const char *start=(*(const char **)(s+0x14)==s+16) ? s : *(const char **)s;
            if (*(const char **)(s+0x10)==start+strlen(original)) {
                const char *pic=hover_picture(full,original);
                if (pic) make_string(copy+SQUAD_HOVER,pic);
            }
        }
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

/* ---- vehicles ---- */

/* A tag "<letter><digits>"; returns 1 and the number, or 0. */
static int dyn_tag_number(const char *tag, int *value)
{
    const char *p = tag + 1;
    if (!tag[0] || !*p) return 0;
    for (; *p; p++) if (*p < '0' || *p > '9') return 0;
    *value = atoi(tag + 1);
    return 1;
}

/* Every module of the vehicle becomes a private copy with its health scaled by `percent`. */
static void dyn_vehicle_modules(char *v, int percent)
{
    char *buf = dyn_own_vector(v + VEH_MODULES, 0);
    int count, i;
    if (!buf) return;
    count = (int)(*(char **)(v + VEH_MODULES + 4) - buf) / 4;
    for (i = 0; i < count && i < 64; i++) {
        char *m = ((char **)buf)[i], *copy, name[96];
        if (!readable(m, MODULE_SIZE) || !read_string(m + INFO_NAME, name, sizeof name)) continue;
        copy = dyn_alloc(MODULE_SIZE);
        if (!copy) return;
        memcpy(copy, m, MODULE_SIZE);
        dyn_relocate(copy, m, MODULE_SIZE);
        *(int *)(copy + MODULE_HEALTH) = *(int *)(m + MODULE_HEALTH) * percent / 100;
        ((char **)buf)[i] = copy;
    }
}

/* Scales every float of the vector at gun + offset (a period range per experience level). */
static void dyn_scale_period(char *gun, int offset, int percent)
{
    char *buf = dyn_own_vector(gun + offset, 0);
    int n;
    if (!buf) return;
    n = (int)(*(char **)(gun + offset + 4) - buf) / 4;
    if (n > 0 && n <= 64) dyn_scale_floats((float *)buf, n, percent);
}

/* Every gun mount of the vehicle becomes a private copy that points at a private copy of its gun;
   scattering and periods of the gun copy are scaled. */
static void dyn_vehicle_guns(char *v, int scatter, int period)
{
    char *buf = dyn_own_vector(v + HUMAN_MOUNTS, 0);
    int count, i;
    if (!buf) return;
    count = (int)(*(char **)(v + HUMAN_MOUNTS + 4) - buf) / 4;
    for (i = 0; i < count && i < 64; i++) {
        char *m = ((char **)buf)[i], *gun, *mc, *gc, name[96];
        if (!readable(m, MOUNT_SIZE)) continue;
        gun = *(char **)(m + MOUNT_GUN);
        if (!readable(gun, GUN_SIZE) || !read_string(gun + INFO_NAME, name, sizeof name)) continue;
        mc = dyn_alloc(MOUNT_SIZE);
        gc = dyn_alloc(GUN_SIZE);
        if (!mc || !gc) return;
        memcpy(mc, m, MOUNT_SIZE);
        dyn_relocate(mc, m, MOUNT_SIZE);
        memcpy(gc, gun, GUN_SIZE);
        dyn_relocate(gc, gun, GUN_SIZE);
        if (scatter != 100) dyn_scale_floats((float *)(gc + GUN_SCATTER), 2, scatter);
        if (period != 100) {
            dyn_scale_period(gc, GUN_BURST_PERIOD, period);
            dyn_scale_period(gc, GUN_SHOT_PERIOD, period);
        }
        *(char **)(mc + MOUNT_GUN) = gc;
        ((char **)buf)[i] = mc;
    }
}

static void *dyn_make_vehicle(int kind, void *repo, void *table, const char *full, void *extra, char **base_out)
{
    char work[DYN_NAME_MAX], base_str[0x18], *tags[32], *base, *copy;
    int size = g_kind[kind].size, n, i, value;
    int cost = 0, speed = 100, vision = 100, detect = 100, health = 100, scatter = 100, period = 100;
    strcpy(work, full);
    n = dyn_split(work, tags, 32);
    if (!make_string(base_str, work)) return 0;
    base = g_orig[kind](repo, table, base_str, extra);
    if (!readable(base, size) || !dyn_is_named(base, work)) return 0;
    copy = dyn_alloc(size);
    if (!copy) return 0;
    *base_out = base;
    memcpy(copy, base, size);
    dyn_relocate(copy, base, size);
    if (!make_string(copy + INFO_NAME, full)) return 0;

    for (i = 0; i < n; i++) {
        if (!dyn_tag_number(tags[i], &value)) continue;
        if (tags[i][0] == 'c') { if (value < 100000) cost = value; continue; }
        if (value < 10 || value > 1000) continue;       /* percent tags */
        switch (tags[i][0]) {
        case 'v': speed = value; break;
        case 's': vision = value; break;
        case 'd': detect = value; break;
        case 'h': health = value; break;
        case 'p': scatter = value; break;
        case 'f': period = value; break;
        }
    }
    if (cost) *(int *)(copy + VEH_COST) += cost;
    if (speed != 100) {
        dyn_scale_floats((float *)(copy + UNIT_SPEED), 2, speed);      /* max_velocity, max_acceleration */
        dyn_scale_floats((float *)(copy + VEH_SPEED2), 1, speed);
    }
    if (vision != 100) dyn_scale_floats((float *)(copy + HUMAN_VISION), 1, vision);
    if (detect != 100) dyn_scale_floats((float *)(copy + HUMAN_DETECT), 3, detect);
    if (health != 100) dyn_vehicle_modules(copy, health);
    if (scatter != 100 || period != 100) dyn_vehicle_guns(copy, scatter, period);
    return copy;
}

/* ---- lists of names used by the spawn code ---- */
/*
 * FUN_1024C550 (spawn of a squad) keeps a static vector with every sysname of squads.txt and
 * replaces a name it does not find there with another squad. A dynamic name therefore has to be
 * appended to that vector. The vector is built by the engine on the first spawn; if it is not
 * built yet, it is built here the same way the engine does it. The spawn code of tanks, cars and
 * helicopters is the same, each with a list of its own (addresses in g_kind).
 *   squads: 0x1038BC94  vector<string> (begin, end, capacity)     0x1038BC90  byte: vector is built
 *           0x1038BCA0  dword, bit 0: the vector was zero-initialised by the engine
 *   0x102AE350  cdecl: returns the table reader           0x102AEEE0  thiscall(reader, table*, column*, vector*, 1), "ret 16"
 * Memory comes from STLport's node allocator, so the engine can grow or free the vector itself.
 */
#define LOGIC_FN_TABLE_READER    0x102AE350u
#define LOGIC_FN_READ_COLUMN     0x102AEEE0u
#define STLPORT_NODE_ALLOC   "?allocate@__node_alloc@stlpmtx_std@@SAPAXAAI@Z"
#define STLPORT_NODE_FREE    "?deallocate@__node_alloc@stlpmtx_std@@SAXPAXI@Z"

typedef void *(__cdecl *table_reader_fn)(void);
typedef void  (__attribute__((fastcall)) *read_column_fn)(void *reader, int unused, void *table, void *column, void *vec, int flag);
typedef void *(__cdecl *node_alloc_fn)(unsigned *size);
typedef void  (__cdecl *node_free_fn)(void *p, unsigned size);

static void dyn_register_name(int kind, const char *name)
{
    char **vec = (char **)logic_addr(g_kind[kind].names);
    unsigned char *ready = (unsigned char *)logic_addr(g_kind[kind].ready);
    unsigned *once = (unsigned *)logic_addr(g_kind[kind].once);
    HMODULE stl = GetModuleHandleA("stlport.dll");
    node_alloc_fn node_alloc = stl ? (node_alloc_fn)GetProcAddress(stl, STLPORT_NODE_ALLOC) : 0;
    node_free_fn  node_free  = stl ? (node_free_fn)GetProcAddress(stl, STLPORT_NODE_FREE) : 0;
    char existing[DYN_NAME_MAX], table[0x18], column[0x18], *begin, *end, *cap, *buf;
    unsigned size;
    int n, i;

    if (!g_kind[kind].names || !node_alloc || !node_free || !readable(vec, 12)) return;
    if (!*ready) {
        void *reader = ((table_reader_fn)logic_addr(LOGIC_FN_TABLE_READER))();
        if (!reader || !make_string(table, g_kind[kind].table) || !make_string(column, "sysname")) return;
        if (!(*once & 1)) { vec[0] = vec[1] = vec[2] = 0; *once |= 1; }
        ((read_column_fn)logic_addr(LOGIC_FN_READ_COLUMN))(reader, 0, table, column, vec, 1);
        *ready = 1;
        wto_logf("dyn: list of %s names built, %d names", g_kind[kind].title, (int)(vec[1] - vec[0]) / 0x18);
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

#include "dyn_names.h"
#ifdef WTO_CPP
#define WTO_DYN_NAMES
static int dyn_names_enabled;
static DWORD dyn_names_thread;
static unsigned dyn_names_total[3], dyn_names_skipped[3];
#endif

static int dyn_read_tagged(const char *s,char *out,unsigned cap,unsigned mode)
{
    char *start,*cut;
#ifdef WTO_CPP
    int measure=dyn_names_thread && GetCurrentThreadId()==dyn_names_thread;
    if (measure) ++dyn_names_total[mode];
    if (dyn_names_enabled) {
        int tagged=dyn_tagged_name(s,out,cap,mode,readable);
        if (measure && !tagged) ++dyn_names_skipped[mode];
        return tagged;
    }
#endif
    if (!read_string(s,out,cap)) return 0;
    start=out;
    if (mode==DYN_NAME_LOCALE) {
        if (strncmp(out,"locale/",7) || !(start=strchr(out,'#'))) return 0;
    }
    if (!(cut=strstr(start,"__"))) return 0;
    if (mode!=DYN_NAME_FULL) *cut=0;
    return 1;
}

static void *dyn_handle(int kind, void *repo, void *table, void *name, void *extra)
{
    table_handler_fn orig = g_orig[kind];
    char full[DYN_NAME_MAX], *base = 0;
    void *obj;
    int i, size;
    full[0] = 0;
    if (!g_engine_ok || !dyn_read_tagged(name,full,sizeof full,DYN_NAME_FULL)) {
        obj = orig(repo, table, name, extra);
        if (DYN_TRACE && strstr(full, "us_infantry_01")) wto_logf("trace: handler %d %s -> %p", kind, full, obj);
        return obj;
    }
    if (DYN_TRACE) wto_logf("trace: handler %d %s", kind, full);
    size = g_kind[kind].size;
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
    if (kind == DYN_SQUAD)      obj = dyn_make_squad(repo, table, full, extra, &base);
    else if (kind == DYN_HUMAN) obj = dyn_make_human(repo, table, full, extra, &base);
    else                        obj = dyn_make_vehicle(kind, repo, table, full, extra, &base);
    if (!obj) {
        wto_logf("dyn: cannot build %s", full);
        return orig(repo, table, name, extra);          /* the engine reports the unknown name itself */
    }
    dyn_cache_put(full, kind, repo, base, size, obj);
    if (g_kind[kind].names) dyn_register_name(kind, full);
    wto_logf("dyn: built %s %s", g_kind[kind].title, full);
    return obj;
}

static void *__cdecl hook_squads(void *repo, void *table, void *name, void *extra) { return dyn_handle(DYN_SQUAD, repo, table, name, extra); }
static void *__cdecl hook_humans(void *repo, void *table, void *name, void *extra) { return dyn_handle(DYN_HUMAN, repo, table, name, extra); }
static void *__cdecl hook_tanks(void *repo, void *table, void *name, void *extra)  { return dyn_handle(DYN_TANK, repo, table, name, extra); }
static void *__cdecl hook_cars(void *repo, void *table, void *name, void *extra)   { return dyn_handle(DYN_CAR, repo, table, name, extra); }
static void *__cdecl hook_helis(void *repo, void *table, void *name, void *extra)  { return dyn_handle(DYN_HELI, repo, table, name, extra); }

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
    char text[DYN_NAME_MAX + 64];
    if (!dyn_read_tagged(name,text,sizeof text,DYN_NAME_BASE)) return name;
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

/* ---- class of a vehicle for the limits of the battle group ---- */
/*
 * logic.dll 0x100641F0, UnitPoolFacet slot 25: thiscall(pool, unit record*), "ret 4". Returns the unit set
 * (FUN_10024200: 1 infantry, 2 light_vehicle, 3 armored_transport, 4 combat_vehicle, 5 tank, 7 helicopter)
 * that the shop counts against unit_class_counts of spawns.xml. For a tank or a car it reads every sysname
 * of the table and looks for the name of the unit; a name with tags is not there, and the function falls
 * back to 2 (light_vehicle). The hook hands it a record with the base name: of the record the function uses
 * only the name (+0x00) and the type (+0x18).
 */
#define LOGIC_FN_UNIT_SET    0x100641F0u
#define POOL_SLOT_UNIT_SET   25

typedef int (__attribute__((fastcall)) *unit_set_fn)(void *pool, int unused, void *unit);
static unit_set_fn g_orig_unit_set = 0;

static int __attribute__((fastcall)) hook_unit_set(void *pool, int unused, void *unit)
{
    char text[DYN_NAME_MAX], fake[0x20], *cut;
    if (readable(unit, 0x1C) && read_string(unit, text, sizeof text) && (cut = strstr(text, "__")) != 0) {
        /* a read-only STLport string over our own buffer: start, finish, end of storage (not this+16) */
        *cut = 0;
        memset(fake, 0, sizeof fake);
        *(char **)(fake + 0x00) = text;
        *(char **)(fake + 0x10) = cut;
        *(char **)(fake + 0x14) = cut + 1;
        *(int *)(fake + UNIT_TYPE) = *(int *)((char *)unit + UNIT_TYPE);
        return g_orig_unit_set(pool, 0, fake);
    }
    return g_orig_unit_set(pool, 0, unit);
}

/* wto.debugUnitSet(list, index) -> unit set as the shop sees it, unit set without the hook (live pool) */
static int l_debug_unit_set(lua_State *L)
{
    const char *list_name = lua_tostring(L, 1);
    int index = (int)lua_tonumber(L, 2);
    char *pool = get_pool(L), *slot = find_slot(find_list(L, list_name), index, 0), *unit;
    if (!pool || !slot || !g_orig_unit_set) { lua_pushnil(L); return 1; }
    unit = *(char **)slot;
    if (!readable(unit, UNIT_SIZE)) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, ((unit_set_fn)(*(void ***)pool)[POOL_SLOT_UNIT_SET])(pool, 0, unit));
    lua_pushnumber(L, g_orig_unit_set(pool, 0, unit));
    return 2;
}

static void *__attribute__((fastcall)) hook_lookup(void *repo, int unused, void *type, void *id)
{
    char text[DYN_NAME_MAX + 64], base[0x18];
    if (dyn_read_tagged(id,text,sizeof text,DYN_NAME_LOCALE)) {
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
    /* Each squad has its own six XP thresholds, including the two PMC curves. */
    {
        int *xp = *(int **)(squad + 0x20);
        if (readable(xp, 24) && *(int **)(squad + 0x24) == xp + 6 && !xp[0]) {
            lua_pushstring(L, "thresholds"); lua_newtable(L);
            for (i = 0; i < 6; ++i) { lua_pushnumber(L, xp[i]); lua_rawseti(L, -2, i + 1); }
            lua_settable(L, -3);
        }
    }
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
            /* the member table is below "mounts" and the mounts table */
            int *hp = *(int **)(human + HUMAN_HEALTH);
            char *ammo = *(char **)(human + HUMAN_AMMO);
            if (readable(hp, 24) && *(int **)(human + HUMAN_HEALTH + 4) == hp + 6) {
                lua_pushstring(L, "health"); lua_newtable(L);
                for (i = 0; i < 6; ++i) { lua_pushnumber(L, hp[i]); lua_rawseti(L, -2, i + 1); }
                lua_settable(L, -5);
            }
            n = (int)(*(char **)(human + HUMAN_AMMO + 4) - ammo) / 8;
            if (n > 0 && n <= 64 && readable(ammo, n * 8)) {
                lua_pushstring(L, "ammunition"); lua_newtable(L);
                for (i = 0; i < n; ++i) {
                    char *a = *(char **)(ammo + i * 8), id[96];
                    if (readable(a, 0x20) && read_string(a + INFO_NAME, id, sizeof id)) {
                        lua_pushstring(L, id); lua_pushnumber(L, *(int *)(ammo + i * 8 + 4)); lua_settable(L, -3);
                    }
                }
                lua_settable(L, -5);
            }
            lua_pushstring(L, "mine_radius"); lua_pushnumber(L, *(float *)(human + HUMAN_MINE_RADIUS)); lua_settable(L, -5);
            lua_pushstring(L, "unit_type"); lua_pushnumber(L, *(int *)(human + HUMAN_UNIT_TYPE)); lua_settable(L, -5);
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

/* ---- description of a vehicle for Lua --------------------------------------------------------------- */

/* unit type of the pool (0 tank, 1 helicopter, 2 car) -> kind */
static int dyn_vehicle_kind(int type)
{
    return type == 0 ? DYN_TANK : type == 1 ? DYN_HELI : type == 2 ? DYN_CAR : -1;
}

static void set_float(lua_State *L, const char *key, float value)
{
    lua_pushstring(L, key); lua_pushnumber(L, value); lua_settable(L, -3);
}

/* the floats of the vector at p + offset as text "a b c ..." */
static void vector_floats(const char *p, int offset, char *out, int cap)
{
    const char *begin = *(char **)(p + offset), *end = *(char **)(p + offset + 4);
    int n = (int)(end - begin) / 4, i, k = 0;
    out[0] = 0;
    if (n <= 0 || n > 32 || !readable(begin, n * 4)) return;
    for (i = 0; i < n && k < cap - 16; i++) k += sprintf(out + k, "%s%g", i ? " " : "", ((const float *)begin)[i]);
}

/* wto.vehicleInfo(sysname, type) -> { cost, capacity, speed, accel, speed2, vision, detect = {3},
       modules = { { name, health }, ... }, guns = { { mount, gun, scatter, penalty, shot, burst }, ... } } or nil.
   type: 0 tank, 1 helicopter, 2 car (as in the pool). Read from the script info objects of the engine,
   so it also works for names with tags. `shot` and `burst` are the period ranges per experience level, as text. */
static int l_vehicle_info(lua_State *L)
{
    const char *sysname = lua_tostring(L, 1);
    int kind = dyn_vehicle_kind((int)lua_tonumber(L, 2)), count, i;
    char *repo = get_repo(L), *v, *vec, name[DYN_NAME_MAX], text[400];
    if (kind < 0 || !repo || !sysname || strlen(sysname) >= DYN_NAME_MAX) { lua_pushnil(L); return 1; }
    v = dyn_lookup(repo, g_kind[kind].table, sysname);
    if (!readable(v, g_kind[kind].size) || !dyn_is_named(v, sysname)) { lua_pushnil(L); return 1; }

    lua_newtable(L);
    lua_pushstring(L, "cost");     lua_pushnumber(L, *(int *)(v + VEH_COST));     lua_settable(L, -3);
    lua_pushstring(L, "capacity"); lua_pushnumber(L, *(int *)(v + VEH_CAPACITY)); lua_settable(L, -3);
    set_float(L, "speed",  *(float *)(v + UNIT_SPEED));
    set_float(L, "accel",  *(float *)(v + UNIT_ACCEL));
    set_float(L, "speed2", *(float *)(v + VEH_SPEED2));
    set_float(L, "vision", *(float *)(v + HUMAN_VISION));
    lua_pushstring(L, "detect");
    lua_newtable(L);
    for (i = 0; i < 3; i++) { lua_pushnumber(L, ((float *)(v + HUMAN_DETECT))[i]); lua_rawseti(L, -2, i + 1); }
    lua_settable(L, -3);

    lua_pushstring(L, "modules");
    lua_newtable(L);
    vec = *(char **)(v + VEH_MODULES);
    count = (int)(*(char **)(v + VEH_MODULES + 4) - vec) / 4;
    if (count > 0 && count <= 64 && readable(vec, count * 4)) {
        for (i = 0; i < count; i++) {
            char *m = ((char **)vec)[i];
            if (!readable(m, MODULE_SIZE) || !read_string(m + INFO_NAME, name, sizeof name)) continue;
            lua_newtable(L);
            lua_pushstring(L, "name");   lua_pushstring(L, name);                          lua_settable(L, -3);
            lua_pushstring(L, "health"); lua_pushnumber(L, *(int *)(m + MODULE_HEALTH));  lua_settable(L, -3);
            lua_rawseti(L, -2, i + 1);
        }
    }
    lua_settable(L, -3);

    lua_pushstring(L, "guns");
    lua_newtable(L);
    vec = *(char **)(v + HUMAN_MOUNTS);
    count = (int)(*(char **)(v + HUMAN_MOUNTS + 4) - vec) / 4;
    if (count > 0 && count <= 64 && readable(vec, count * 4)) {
        for (i = 0; i < count; i++) {
            char *m = ((char **)vec)[i], *gun;
            if (!readable(m, MOUNT_SIZE) || !read_string(m + INFO_NAME, name, sizeof name)) continue;
            lua_newtable(L);
            lua_pushstring(L, "mount"); lua_pushstring(L, name); lua_settable(L, -3);
            gun = *(char **)(m + MOUNT_GUN);
            if (readable(gun, GUN_SIZE) && read_string(gun + INFO_NAME, name, sizeof name)) {
                lua_pushstring(L, "gun"); lua_pushstring(L, name); lua_settable(L, -3);
                set_float(L, "scatter", *(float *)(gun + GUN_SCATTER));
                set_float(L, "penalty", *(float *)(gun + GUN_SCATTER + 4));
                vector_floats(gun, GUN_SHOT_PERIOD, text, sizeof text);
                lua_pushstring(L, "shot"); lua_pushstring(L, text); lua_settable(L, -3);
                vector_floats(gun, GUN_BURST_PERIOD, text, sizeof text);
                lua_pushstring(L, "burst"); lua_pushstring(L, text); lua_settable(L, -3);
            }
            lua_rawseti(L, -2, i + 1);
        }
    }
    lua_settable(L, -3);
    return 1;
}

static void install_dyn_hooks(void)
{
    if (g_dyn_installed || !g_engine_ok) return;
#ifdef WTO_CPP
    {
        char flag[4];
        dyn_names_enabled=!DYN_TRACE &&
            !(GetEnvironmentVariableA("WTO_TEST_KEEP_NAMES",flag,sizeof flag)==1 && flag[0]=='1');
        wto_logf("dyn: names %s",dyn_names_enabled ? "C++17" : "original");
    }
#endif
    g_orig_squads = dyn_detour(LOGIC_FN_SQUADS, hook_squads);
    g_orig_humans = dyn_detour(LOGIC_FN_HUMANS, hook_humans);
    g_orig[DYN_TANK] = dyn_detour(LOGIC_FN_TANKS, hook_tanks);
    g_orig[DYN_CAR]  = dyn_detour(LOGIC_FN_CARS, hook_cars);
    g_orig[DYN_HELI] = dyn_detour(LOGIC_FN_HELIS, hook_helis);
    g_dyn_installed = 1;
    {
        static const unsigned char prologue[3] = { 0x6A, 0xFF, 0x68 };   /* push -1 / push imm32: 7 bytes */
        g_orig_pic_a  = (tech_pic_fn)dyn_detour_n(game_addr(GAME_FN_TECH_PIC_A), hook_pic_a, prologue, 7);
        g_orig_pic_b  = (tech_pic_fn)dyn_detour_n(game_addr(GAME_FN_TECH_PIC_B), hook_pic_b, prologue, 7);
        g_orig_lookup = (lookup_fn)dyn_detour_n(logic_addr(LOGIC_FN_LOOKUP), hook_lookup, prologue, 7);
        g_orig_unit_set = (unit_set_fn)dyn_detour_n(logic_addr(LOGIC_FN_UNIT_SET), hook_unit_set, prologue, 7);
        wto_logf("dyn: unit set hook %p", g_orig_unit_set);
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
    if (g_orig[DYN_TANK] && g_orig[DYN_CAR] && g_orig[DYN_HELI]) wto_logf("dyn: handlers of tanks, cars and helicopters are detoured");
    else wto_logf("dyn: detour failed (tanks %p, cars %p, helicopters %p)", g_orig[DYN_TANK], g_orig[DYN_CAR], g_orig[DYN_HELI]);
}
