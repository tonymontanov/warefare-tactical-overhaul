#include "pickup_balance.h"

namespace {
// logic.dll: вектор депо отсортирован заново после каждой операции.
struct PickupRow {
    void *key;
    int capacity, stock, reserved, users;
    unsigned other[4];
};
static_assert(sizeof(PickupRow) == 36 && sizeof(PickupPair) == 8);

PickupRow *pickup_find(const PickupAccess *api, char *depot, void *key) {
    char *data = nullptr;
    const int size = api->rows(depot + 8, 36, 256, &data);
    auto rows = reinterpret_cast<PickupRow *>(data);
    for (int i = 0; i < size; ++i)
        if (rows[i].key == key) return rows + i;
    return nullptr;
}

int pickup_keys(const PickupAccess *api, void *vec, PickupPair *&pairs) {
    char *data = nullptr;
    const int size = api->rows(vec, 8, PICKUP_MAX_KEYS, &data);
    pairs = reinterpret_cast<PickupPair *>(data);
    for (int i = 0; i < size; ++i) {
        if (!pairs[i].key) return -1;
        for (int j = 0; j < i; ++j)
            if (pairs[i].key == pairs[j].key) return -1;
    }
    return size;
}

int bounded(int value, int limit) {
    return value < 0 ? 0 : (value > limit ? limit : value);
}
}

// 102134B0 дополняет лежащий предмет из общего запаса ещё ДО снятия старого.
// При разной вместимости вычитание без знака может забрать весь запас стрелков.
extern "C" int pickup_prepare(const PickupAccess *api, char *carrier, void *vec) {
    if (!vec) return 0;
    // В 100E9135 передан адрес entry + 4. Первый член entry — описание оружия.
    auto entry = static_cast<char *>(vec) - 4;
    if (!api->readable(entry, 12)) return 0;
    PickupTransfer tx{carrier};
    pickup_plan(api, &tx, *reinterpret_cast<char **>(entry), vec, 1);
    return tx.size > 0;
}

// Отряд хранит один суммарный остаток на калибр. При смене оружия сначала
// сохраняем запас оставшихся бойцов до их общей ёмкости. Излишек уходит
// вместе со старым оружием. Для одиночного пользователя всё делает движок.
extern "C" void pickup_plan(const PickupAccess *api, PickupTransfer *tx, char *info,
                            void *vec, int taking) {
    PickupPair *ground, *model;
    tx->size = 0;
    if (!api->readable(info, 0xc8)) return;
    const int n = pickup_keys(api, vec, ground);
    const int m = pickup_keys(api, info + 0xc0, model);
    if (n <= 0 || m <= 0 || ground == model) return;
    char *depot = api->depot(tx->carrier);
    if (!depot) return;
    for (int i = 0; i < n; ++i) {
        auto &item = ground[i];
        int full = 0;
        for (int j = 0; j < m; ++j)
            if (model[j].key == item.key) full = model[j].count;
        if (full <= 0 || full > 1000000) continue;
        const auto row = pickup_find(api, depot, item.key);
        if (!row || row->users < 1 || row->users > 256 ||
            row->capacity <= 0 || row->capacity > 1000000000) continue;
        const int stock = bounded(row->stock, row->capacity);
        if (taking) {
            const int count = bounded(item.count, full);
            tx->changes[tx->size++] = {item.key, row->capacity + full, stock + count, row->users + 1};
        } else if (row->users > 1 && row->capacity > full) {
            const int remaining = row->capacity - full;
            if (row->reserved < 0 || row->reserved > remaining) continue;
            item.count = bounded(stock - remaining, full);
            tx->changes[tx->size++] = {item.key, remaining, stock - item.count, row->users - 1};
        }
    }
}

extern "C" void pickup_commit(const PickupAccess *api, const PickupTransfer *tx, int taking) {
    if (!tx->size) return;
    char *depot = api->depot(tx->carrier);
    if (!depot) return;
    for (int i = 0; i < tx->size; ++i) {
        const auto &change = tx->changes[i];
        auto row = pickup_find(api, depot, change.key);
        if (!row || row->users != change.users || row->reserved < 0 ||
            row->reserved > change.stock) continue;
        if (row->capacity == change.capacity && row->stock == change.stock) continue;
        api->log("B-17: %s key=%p stock/cap=%d/%d -> %d/%d users=%d",
                 taking ? "take" : "drop", change.key, row->stock, row->capacity,
                 change.stock, change.capacity, row->users);
        row->stock = change.stock;
        row->capacity = change.capacity;
    }
}
