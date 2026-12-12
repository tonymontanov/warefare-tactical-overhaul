/* B-17. Observe only the transfer from a ground entry into the recipient.
 * The old item has already been removed at this point. No pointers retained. */
#define PICKUP_CALL  0x100E9170u
#define PICKUP_APPLY 0x10214FC0u
#define PICKUP_DEPOT 0x103235E8u
#define PICKUP_LIMIT 24

typedef void (__attribute__((fastcall)) *pickup_fn)(char *, int, char *, void *);
typedef char *(__attribute__((fastcall)) *pickup_get_fn)(char *);
typedef struct { void *key; int count; } PickupPair;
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

static void __attribute__((fastcall)) pickup_hook(char *carrier, int edx, char *info, void *vec)
{
    PickupPair incoming[PICKUP_LIMIT], *full;
    PickupStock before[PICKUP_LIMIT], after;
    float factor = -1;
    int cap[PICKUP_LIMIT], i, j, n = 0, m;
    char *src, *items, *depot;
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
    wto_logf("B-17: pickup diagnostics %s", pickup_apply ? "enabled" : "NOT hooked");
}
