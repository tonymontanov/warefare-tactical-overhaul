// Стенд x86. Компилировать тем же Zig C++17, что и runtime.cpp, линковать TinyCC.
#include "../native/src/trophy.cpp"

namespace {
using namespace trophy;
struct Record {
    Unit data;
    int refs;
    Ref create(int type, int xp, const char *name) {
        int i = 0;
        do { data.name[i] = name[i]; } while (name[i++]);
        data.type = type;
        data.counters[0] = xp;
        refs = 1;
        return {data.name,this};
    }
};
int read(const void *p, unsigned) { return p != nullptr; }
int name(const char *p, char *out, int) {
    do { *out++ = *p; } while (*p++);
    return 1;
}
void push(void *to, void *from) {
    auto &list = *static_cast<List *>(to);
    if (list.end == list.limit) return;
    auto &ref = *static_cast<Ref *>(from);
    ++static_cast<Record *>(ref.owner)->refs;
    *list.end++ = ref;
}
void drop(void *slot) {
    auto &record = *static_cast<Record *>(static_cast<Ref *>(slot)->owner);
    if (--record.refs) return;
    auto &unit = record.data;
    if (unit.crew.unit) drop(&unit.crew);
    while (unit.passengers.end != unit.passengers.begin) pop(unit.passengers,drop);
}
struct Fixture {
    Record vehicle, crew, passenger, ally, fresh, driver;
    Ref stock[1], larger[2], seats[2], home[6];
    List reserve, garrison;
};
void add(void *pool, char *model, int type) {
    auto &f = *static_cast<Fixture *>(pool);
    f.larger[0] = f.stock[0];
    f.larger[1] = f.fresh.create(type,0,model);
    f.fresh.data.crew = f.driver.create(3,0,"driver");
    f.reserve = {f.larger,f.larger+2,f.larger+2};
}
int fromGarrison(int limit, int people) {
    Fixture f{};
    Record other{}, before{}, after{};
    f.stock[0] = other.create(0,0,"tank");
    f.reserve = {f.stock,f.stock+1,f.stock+1};
    f.home[0] = before.create(3,50,"before");
    f.home[1] = f.vehicle.create(2,320,"car_ural_truck");
    f.home[2] = after.create(3,120,"after");
    f.garrison = {f.home,f.home+3,f.home+limit};
    if (people) f.vehicle.data.crew = f.crew.create(3,320,"us_btr_crew_01");
    if (people == 3) {
        f.seats[0] = f.passenger.create(3,570,"squad__own");
        f.seats[1] = f.ally.create(3,30,"support");
        f.vehicle.data.passengers = {f.seats,f.seats+2,f.seats+2};
    }
    int n = unload_trophy(&f,&f.reserve,&f.garrison,2,read,add,push,drop,nullptr,1);
    if (f.reserve.begin[0].owner != &other || f.home[0].owner != &before ||
        (people && f.crew.refs != 1) || (people == 3 && (f.ally.refs != 1 || f.passenger.refs != 1))) return 1;
    if (limit < 3+people) return n == -3 && f.garrison.end == f.home+3 &&
        f.home[1].owner == &f.vehicle && f.home[2].owner == &after &&
        f.vehicle.refs == 1 && f.vehicle.data.passengers.end == f.seats+2 &&
        !f.driver.refs && !f.fresh.refs && size(f.reserve,read)==1 ? 0 : 2;
    if (n != people || size(f.reserve,read)!=2 || f.vehicle.refs ||
        f.reserve.begin[1].owner != &f.fresh || f.fresh.data.crew.owner != &f.driver ||
        f.fresh.data.counters[0] || f.driver.refs != 1 || f.home[1].owner != &after ||
        size(f.garrison,read)!=2+people) return 3;
    if (people && (f.home[2].owner != &f.crew || f.crew.data.counters[0]!=320)) return 4;
    if (people == 3 && (f.home[3].owner != &f.passenger || f.home[4].owner != &f.ally)) return 5;
    return 0;
}
int reinforcements(int type, bool paid, bool failure) {
    Fixture f{};
    f.reserve = {f.larger,f.larger+1,f.larger+2};
    f.home[0] = f.vehicle.create(type,300,type==3 ? "infantry" : "vehicle");
    f.garrison = {f.home,f.home+1,f.home+(failure ? 1 : 6)};
    if (type != 3) {
        f.vehicle.data.crew = f.crew.create(3,300,paid ? "squad__own" : "driver");
        f.seats[0] = f.passenger.create(3,570,"squad__own");
        f.seats[1] = f.ally.create(3,30,"support");
        f.vehicle.data.passengers = {f.seats,f.seats+2,f.seats+2};
    }
    int n = unload_trophy(&f,&f.reserve,&f.garrison,1,read,add,push,drop,name,1);
    if (failure) return n == -3 && size(f.reserve,read)==1 && size(f.garrison,read)==1 &&
        f.vehicle.refs==1 && f.passenger.refs==1 && f.crew.refs==1 && !f.driver.refs ? 0 : 1;
    if (size(f.reserve,read)!=2 || size(f.garrison,read)!=n) return 2;
    if (type==3) return !n && f.larger[1].owner==&f.vehicle && f.vehicle.refs==1 ? 0 : 3;
    if (n!=1+paid || f.home[paid].owner!=&f.passenger || f.passenger.refs!=1 ||
        f.crew.refs!=1 || f.ally.refs!=1) return 4;
    if (paid && (f.home[0].owner!=&f.crew || f.vehicle.refs || f.driver.refs!=1)) return 5;
    auto &car = static_cast<Record *>(f.larger[1].owner)->data;
    if (size(car.passengers,read)!=1 || car.passengers.begin->owner!=&f.ally ||
        car.crew.owner!=(paid ? &f.driver : &f.crew)) return 6;
    return 0;
}
int check(bool filtered, bool crew, bool failure) {
    Fixture f{};
    f.stock[0] = f.vehicle.create(0,320,"tank");
    f.vehicle.data.crew = f.crew.create(3,320,crew ? "driver__own" : "driver");
    f.seats[0] = f.passenger.create(3,570,"squad__own");
    f.seats[1] = f.ally.create(3,30,"support");
    f.vehicle.data.passengers = {f.seats,f.seats+2,f.seats+2};
    f.reserve = {f.stock,f.stock+1,f.stock+1};
    f.garrison = {f.home,f.home,f.home+(failure ? 1 : 3)};
    const int n = unload_trophy(&f,&f.reserve,&f.garrison,1,read,add,push,drop,filtered ? name : nullptr);
    if (f.reserve.end != f.reserve.begin+1 || f.crew.refs != 1 || f.passenger.refs != 1 ||
        f.ally.refs != 1) return 1;
    if (failure) return n == -3 && f.garrison.end == f.home && f.vehicle.refs == 1 &&
        !f.driver.refs && !f.fresh.refs && f.vehicle.data.passengers.end == f.seats+2 ? 0 : 2;
    const int moved = crew || !filtered;
    if (n != moved+1+!filtered || f.garrison.end != f.home+n ||
        f.home[moved].owner != &f.passenger || f.passenger.data.counters[0] != 570) return 3;
    auto &car = static_cast<Record *>(f.reserve.begin->owner)->data;
    if (moved && (f.home[0].owner != &f.crew || f.crew.data.counters[0] != 320 ||
        car.crew.owner != &f.driver || car.counters[0] || f.vehicle.refs)) return 4;
    if (!moved && (car.crew.owner != &f.crew || car.counters[0] != 320)) return 5;
    if (size(car.passengers,read) != int(filtered) ||
        (filtered && car.passengers.begin->owner != &f.ally)) return 6;
    if (filtered && unload_trophy(&f,&f.reserve,&f.garrison,1,read,add,push,drop,name) != 0) return 7;
    return 0;
}
}

extern "C" int main() {
    if (reinforcements(3,false,false)) return 80;
    for (int type=0; type<3; ++type) for (int i=0; i<4; ++i) {
        int code = reinforcements(type,i%2,i>=2);
        if (code) return 100+code;
    }
    for (int i=0; i<4; ++i) {
        int code = check(i!=0, i>=2, i==3);
        if (code) return 10*i+code;
        code = fromGarrison(i==2 ? 5 : 6,i>=2 ? 3 : i);
        if (code) return 40+10*i+code;
    }
    return 0;
}
