// Проверка обмена на x86 с тем же объектным файлом, который использует DLL.
#include "../native/src/pickup_balance.h"
namespace pickup_test {
struct Vec { void *begin, *end; };
struct Entry { char *info; Vec rounds; };
struct Model { char pad[0xc0]; Vec rounds; };
struct Row { void *key; int cap, stock, reserved, users; int other[4]; };
struct Depot { int pad[2]; Vec rows; };
static_assert(sizeof(Row)==36 && sizeof(void*)==4);
int valid(const void *p, unsigned) { return p!=nullptr; }
int rows(void *vec, int stride, unsigned max, char **data) {
    auto v=static_cast<Vec *>(vec);
    *data=static_cast<char *>(v->begin);
    auto bytes=unsigned(static_cast<char *>(v->end)-*data);
    return bytes%stride || bytes/stride>max ? -1 : int(bytes/stride);
}
char *depot(char *ptr) { return ptr; }
void log(const char *, ...) {}

bool check() {
    const PickupAccess api{valid, rows, depot, log};
    int rifle, rpk;
    PickupPair model{&rifle,1000}, item=model;
    Model info{{},{&model,&model+1}};
    Entry ground{reinterpret_cast<char *>(&info),{&item,&item+1}};
    Row a{&rifle,720,720,0,3}, b[2]{{&rpk,360,360,0,1}};
    Depot pool{{},{&a,&a+1}};
    PickupTransfer tx{reinterpret_cast<char *>(&pool)};
    if (!pickup_prepare(&api,tx.carrier,&ground.rounds)) return false;
    // Реальные числа из «Нити судьбы». При добавлении движок перенёс
    // таблицу, изменил число бойцов и ёмкость, но не зачислил патроны.
    for (int n=0;n<40;++n) {
        const int load=n<2 ? 1000 : (n==2 ? 776 : (n==3 ? 0 : 895));
        item.count=load;
        pickup_plan(&api,&tx,ground.info,&ground.rounds,1);
        b[1]={&rifle,1720,n==4 ? -1 : 720,0,4};
        pool.rows={b,b+2};
        pickup_commit(&api,&tx,1);
        if (b[1].stock!=720+load || b[1].cap!=1720 || b[0].stock!=360) return false;
        const int shots=load && n>3 ? 55 : 0;
        b[1].stock-=shots;
        item.count=b[1].stock<1000 ? b[1].stock : 1000;
        pickup_plan(&api,&tx,ground.info,&ground.rounds,0);
        if (item.count!=load-shots) return false;
        a={&rifle,1290,b[1].stock*3/4,0,3};
        pool.rows={&a,&a+1};
        pickup_commit(&api,&tx,0);
        if (a.cap!=720 || a.stock!=720 || item.count+a.stock!=720+load-shots) return false;
    }
    // Отказ при неизвестном ключе, пустом векторе и незавершённой операции.
    item.key=&rpk;
    if (pickup_prepare(&api,tx.carrier,&ground.rounds)) return false;
    item.key=&rifle;
    ground.rounds.end=&item;
    if (pickup_prepare(&api,tx.carrier,&ground.rounds)) return false;
    ground.rounds.end=&item+1;
    pickup_plan(&api,&tx,ground.info,&ground.rounds,1);
    pickup_commit(&api,&tx,1);
    return a.cap==720 && a.stock==720 && model.count==1000;
}
}
