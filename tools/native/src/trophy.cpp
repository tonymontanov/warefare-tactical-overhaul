// В ходе победы купленный игроком личный состав возвращается в гарнизон.
// Работать только с живым пулом до добавления магазинных поставок.
namespace trophy {
struct Ref { char *unit; void *owner; };
struct List { Ref *begin, *end, *limit; };
struct Unit {
    char name[24];
    int type, counters[8];
    char identity[6 * 24];
    Ref crew;
    List passengers;
    int tail;
};
static_assert(sizeof(Ref) == 8 && sizeof(List) == 12 && sizeof(Unit) == 0xe4);

using Read = int (*)(const void *, unsigned);
using Add = void (*)(void *, char *, int);
using Push = void (*)(void *, void *);
using Drop = void (*)(void *);
using Name = int (*)(const char *, char *, int);

static bool owned(Ref r, Name readName) {
    if (!readName) return true;
    char name[256];
    if (!readName(r.unit, name, sizeof name)) return false;
    int n = 0;
    while (name[n]) ++n;
    return n >= 5 && name[n-5]=='_' && name[n-4]=='_' &&
        name[n-3]=='o' && name[n-2]=='w' && name[n-1]=='n';
}

static int size(const List &v, Read read) {
    if (!v.begin) return v.end || v.limit ? -1 : 0;
    auto b = reinterpret_cast<unsigned>(v.begin), e = reinterpret_cast<unsigned>(v.end);
    auto cap = reinterpret_cast<unsigned>(v.limit);
    if (b > e || e > cap || (e-b)%8 || (cap-b)%8 || (e-b)/8 > 4096 ||
        (b != e && !read(v.begin, e-b))) return -1;
    return (e-b)/8;
}

static bool valid(Ref r, Read read) {
    return read(r.unit, sizeof(Unit)) && read(r.owner, 12);
}

// pop_back удаляет одну ссылку через тот же деструктор logic.dll,
// что и временная запись в UnitPoolFacet::add.
static void pop(List &v, Drop drop) {
    drop(--v.end);
}
static void erase(List &v, int index, Drop drop) {
    Ref *slot = v.begin + index-1;
    drop(slot);
    --v.end;
    for (; slot < v.end; ++slot) *slot = slot[1];
}
}

extern "C" int unload_trophy(void *pool, void *reserve, void *garrison, int index,
                             trophy::Read read, trophy::Add add, trophy::Push push, trophy::Drop drop,
                             trophy::Name marked, int fromHome = 0) {
    using namespace trophy;
    auto &stock = *static_cast<List *>(reserve);
    auto &home = *static_cast<List *>(garrison);
    const int n = size(stock,read), base = size(home,read);
    auto &source = fromHome ? home : stock;
    if (n < 0 || base < 0 || n >= 4096 ||
        index < 1 || index > (fromHome ? base : n) ||
        !valid(source.begin[index-1],read)) return -1;
    auto &vehicle = *reinterpret_cast<Unit *>(source.begin[index-1].unit);
    // Бесплатный отряд переносим целиком, с его опытом и позывным.
    if (vehicle.type == 3 && fromHome && marked) {
        if (owned(source.begin[index-1],marked)) return -1;
        push(&stock,source.begin+index-1);
        if (size(stock,read) != n+1) return -2;
        erase(home,index,drop);
        return 0;
    }
    if (vehicle.type < 0 || vehicle.type > 2) return -1;
    const int count = size(vehicle.passengers,read);
    if (count < 0 || count > 64 || base+count+1 > 4096) return -1;
    Ref *people[65];
    bool leave[64];
    int total = 0;
    bool changeCrew = vehicle.crew.unit && owned(vehicle.crew,marked);
    if (changeCrew) people[total++] = &vehicle.crew;
    for (int i=0; i<count; ++i) {
        leave[i] = owned(vehicle.passengers.begin[i],marked);
        if (leave[i]) people[total++] = vehicle.passengers.begin+i;
    }
    if (!total && !fromHome) return 0;
    for (int i=0; i<total; ++i) {
        Ref r = *people[i];
        if (!valid(r,read) || reinterpret_cast<Unit *>(r.unit)->type != 3) return -1;
        for (int k=0; k<i; ++k) if (people[k]->unit == r.unit) return -1;
        for (int k=0; k<base; ++k) if (home.begin[k].unit == r.unit) return -1;
    }

    // У машины дублируются имя и опыт экипажа. Движок создаёт новую
    // карточку той же модели со штатным экипажем за полную цену.
    // add может переместить массив, поэтому индекс извлекается заново.
    const bool replace = changeCrew || (fromHome && !vehicle.crew.unit);
    if (replace) {
        add(pool, vehicle.name, vehicle.type);
        if (size(stock,read) != n+1) return -2;
        auto *fresh = reinterpret_cast<Unit *>(stock.begin[n].unit);
        if (!valid(stock.begin[n],read) || fresh->type != vehicle.type ||
            !valid(fresh->crew,read) || fresh->counters[0] != 0 ||
            size(fresh->passengers,read) != 0 ||
            reinterpret_cast<Unit *>(fresh->crew.unit)->counters[0] != 0) {
            pop(stock,drop);
            return -2;
        }
    } else if (fromHome) {
        // Штатный экипаж подкрепления остаётся в машине в резерве.
        push(&stock,home.begin+index-1);
        if (size(stock,read) != n+1) return -2;
    }
    // push_back движка копирует shared_ptr, включая увеличение счётчика.
    // До последней успешной вставки старый транспорт не трогаем.
    for (int i=0; i<total; ++i) {
        push(&home,people[i]);
        if (size(home,read) != base+i+1) {
            for (int j=0; j<i; ++j) pop(home,drop);
            if (changeCrew || fromHome) pop(stock,drop);
            return -3;
        }
    }
    // Сохраняем исходную последовательность остальных пассажиров.
    auto &list = vehicle.passengers;
    Ref *dest = list.begin;
    for (int i=0; i<count; ++i) {
        if (leave[i]) drop(list.begin+i);
        else *dest++ = list.begin[i];
    }
    list.end = dest;
    if (replace) {
        auto &fresh = *reinterpret_cast<Unit *>(stock.begin[n].unit);
        List empty = fresh.passengers;
        fresh.passengers = list;
        list = empty;
    }
    if (fromHome) {
        // После push_back адрес записи в гарнизоне мог измениться.
        erase(home,index,drop);
    } else if (changeCrew) {
        Ref old = stock.begin[index-1];
        stock.begin[index-1] = stock.begin[n];
        stock.begin[n] = old;
        pop(stock,drop);
    }
    return total;
}
