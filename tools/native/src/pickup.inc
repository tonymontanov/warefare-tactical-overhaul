/* B-17. Точки обмена и ABI logic.dll. Резервная сборка C только наблюдает. */
#include "pickup_balance.h"
#define PICKUP_CALL  0x100E9170u
#define PICKUP_APPLY 0x10214FC0u
#define PICKUP_DEPOT 0x103235E8u
#define PICKUP_LIMIT 24

typedef void (__attribute__((fastcall)) *pickup_fn)(char *, int, char *, void *);
typedef char *(__attribute__((fastcall)) *pickup_get_fn)(char *);
typedef struct { int stock, capacity, users; } PickupStock;
static pickup_fn pickup_apply;
static int pickup_logged;

/* Bounds for the two STLport vectors of pairs and the depot's 36-byte rows. */
static int pickup_rows(void *vec, int stride, unsigned max, char **begin)
{
    unsigned size;
    if (!readable(vec, 8)) return -1;
    *begin = *(char **)vec;
    size = ((unsigned *)vec)[1] - ((unsigned *)vec)[0];
    if (!size) return 0;
    if (size > max * stride || size % stride || !readable(*begin, size)) return -1;
    return size / stride;
}

static char *pickup_get(char *obj, unsigned slot)
{
    char *vt;
    pickup_get_fn fn;
    if (!readable(obj, 4)) return 0;
    vt = *(char **)obj;
    if (!readable(vt, slot + 4)) return 0;
    fn = *(pickup_get_fn *)(vt + slot);
    return readable((void *)fn, 1) ? fn(obj) : 0;
}

/* Same accessors as 10215064..10215083. Reacquire after the engine call:
 * the original can add, reorder and reallocate inventory rows. */
static char *pickup_depot(char *carrier)
{
    char *facets, *depot;
    if (!readable(carrier, 0x14)) return 0;
    facets = pickup_get(*(char **)(carrier + 0x10), 0x4C);
    if (!readable(facets, 0x18)) return 0;
    depot = pickup_get(*(char **)(facets + 0x14), 0x70);
    return readable(depot, 0x24) && *(void **)depot == logic_addr(PICKUP_DEPOT) ? depot : 0;
}

static PickupStock pickup_stock(char *depot, void *key)
{
    PickupStock s = {-1,-1,-1};
    char *row;
    int n = depot ? pickup_rows(depot + 8, 36, 256, &row) : -1;
    if (n < 0) return s;
    s.stock = s.capacity = s.users = 0;
    for (; n; n--, row += 36) {
        if (*(void **)row != key) continue;
        s.capacity = *(int *)(row + 4);
        s.stock = *(int *)(row + 8);
        s.users = *(int *)(row + 16);
        break;
    }
    return s;
}

#ifdef WTO_CPP
#define PICKUP_PREPARE 0x102134B0u
#define PICKUP_REMOVE  0x102138A0u
#define PICKUP_GROUND  0x10109470u
typedef void (__attribute__((fastcall)) *pickup_prepare_fn)(char *, int, void *);
typedef void (__attribute__((fastcall)) *pickup_remove_fn)(char *, int);
typedef char (__attribute__((fastcall)) *pickup_ground_fn)(char *, int, char *);
static const PickupAccess pickup_api = {readable, pickup_rows, pickup_depot, wto_logf};
static DWORD pickup_tls;
static int pickup_enabled;

static void __attribute__((fastcall)) pickup_prepare_hook(char *carrier, int unused, void *vec)
{
    if (!pickup_enabled || !pickup_prepare(&pickup_api, carrier, vec))
        ((pickup_prepare_fn)logic_addr(PICKUP_PREPARE))(carrier, unused, vec);
}

/* Выдача предмета на землю также вызывается при смерти. Ограничиваем
 * корректировку стеком синхронного обмена в том же потоке. */
static char __attribute__((fastcall)) pickup_ground_hook(char *obj, int unused, char *entry)
{
    char ok = ((pickup_ground_fn)logic_addr(PICKUP_GROUND))(obj, unused, entry);
    if (ok && pickup_enabled && readable(entry, 12)) {
        PickupTransfer *tx = (PickupTransfer *)TlsGetValue(pickup_tls);
        if (tx && !tx->size)
            pickup_plan(&pickup_api, tx, *(char **)entry, entry + 4, 0);
    }
    return ok;
}

static void __attribute__((fastcall)) pickup_remove_hook(char *carrier, int unused)
{
    PickupTransfer tx;
    void *outer;
    pickup_remove_fn remove = (pickup_remove_fn)logic_addr(PICKUP_REMOVE);
    if (!pickup_enabled) { remove(carrier, unused); return; }
    outer = TlsGetValue(pickup_tls);
    tx.carrier = carrier;
    tx.size = 0;
    if (!TlsSetValue(pickup_tls, &tx)) { remove(carrier, unused); return; }
    remove(carrier, unused);
    TlsSetValue(pickup_tls, outer);
    pickup_commit(&pickup_api, &tx, 0);
}
#endif

static void __attribute__((fastcall)) pickup_hook(char *carrier, int edx, char *info, void *vec)
{
    PickupPair incoming[PICKUP_LIMIT], *full;
    PickupStock before[PICKUP_LIMIT], after;
    float factor = -1;
    int cap[PICKUP_LIMIT], i, j, n = 0, m;
    char *src, *items, *depot;
#ifdef WTO_CPP
    PickupTransfer tx;
    tx.carrier = carrier;
    if (pickup_enabled) pickup_plan(&pickup_api, &tx, info, vec, 1);
#endif
    if (pickup_logged < PICKUP_LIMIT) {
        n = pickup_rows(vec, 8, 256, &src);
        if (n > PICKUP_LIMIT - pickup_logged) n = PICKUP_LIMIT - pickup_logged;
        if (n > 0) {
            pickup_logged += n;
            m = readable(info, 0xC8) ? pickup_rows(info + 0xC0, 8, 256, &items) : -1;
            depot = pickup_depot(carrier);
            if (depot) factor = *(float *)(depot + 0x20); /* used for existing keys in 101B4750 */
            for (i = 0; i < n; ++i) {
                incoming[i] = ((PickupPair *)src)[i];
                cap[i] = -1;
                for (j = 0; j < m; ++j) {
                    full = (PickupPair *)items + j;
                    if (full->key == incoming[i].key) { cap[i] = full->count; break; }
                }
                before[i] = pickup_stock(depot, incoming[i].key);
            }
        } else {
            ++pickup_logged;
            wto_logf("B-17: item=%p ground vector %s", info, n ? "invalid" : "empty");
        }
    }
    pickup_apply(carrier, edx, info, vec);
#ifdef WTO_CPP
    if (pickup_enabled) pickup_commit(&pickup_api, &tx, 1);
#endif
    if (n <= 0) return;
    depot = pickup_depot(carrier);
    for (i = 0; i < n; ++i) {
        after = pickup_stock(depot, incoming[i].key);
        wto_logf("B-17: item=%p key=%p ground=%d template=%d stock/cap/users=%d/%d/%d -> %d/%d/%d factor=%.6g",
                 info, incoming[i].key, incoming[i].count, cap[i],
                 before[i].stock, before[i].capacity, before[i].users,
                 after.stock, after.capacity, after.users, factor);
    }
}

static void install_pickup(void)
{
    if (!g_engine_ok || pickup_apply) return;
    pickup_apply = (pickup_fn)logic_addr(PICKUP_APPLY);
    if (!fix_call(PICKUP_CALL, PICKUP_APPLY, (void *)pickup_hook)) pickup_apply = 0;
#ifdef WTO_CPP
    if (pickup_apply) {
        pickup_tls = TlsAlloc();
        pickup_enabled = pickup_tls != TLS_OUT_OF_INDEXES &&
            fix_call(0x100EA173u, PICKUP_GROUND, (void *)pickup_ground_hook) &&
            fix_call(0x100E9142u, PICKUP_REMOVE, (void *)pickup_remove_hook) &&
            fix_call(0x100E913Bu, PICKUP_PREPARE, (void *)pickup_prepare_hook);
        if (!pickup_enabled && pickup_tls != TLS_OUT_OF_INDEXES) TlsFree(pickup_tls);
    }
    wto_logf("B-17: ammo exchange %s", pickup_enabled ? "enabled" : "NOT hooked");
#endif
    wto_logf("B-17: pickup diagnostics %s", pickup_apply ? "enabled" : "NOT hooked");
}
