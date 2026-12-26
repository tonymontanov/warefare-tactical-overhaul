#pragma once
#include "mog93_builder.h"

namespace mog::builder {
// Для отряда с заданным опытом нужен level в карте. Снайперы ждут
// в укрытии у ворот и становятся союзниками лишь при возвращении.
template<class Map, class XY>
inline void beng12_forces(Map& b, XY xy) {
    auto squads = byid("scripts/species/squads");
    auto humans = byid("scripts/species/humans");
    auto cars = byid("scripts/species/cars");
    REQUIRE(!b.squad.fields.empty());

    auto infantry = [&](string proto, string name, string team, string zone, int dx, int dy, int size, int level=0) {
        auto [x,y] = xy(zone);
        x += dx;
        y += dy;
        auto& row = squads.at(proto);
        int sid = b.id++;
        REQUIRE(sid >= 100);
        int n = 0;
        for (int col = 2; col <= 13; ++col) {
            if (row[col].empty()) continue;
            auto member = row[col].substr(0, row[col].find(':'));
            // У штатной группы ЦРУ вооружённый состав. В этих корпусах
            // работают сотрудники с М-9, с общей карточкой ЦРУ.
            if(proto=="us_cia_team_01")member="wto_beng12_staff_0"+to_string(n+1);
            REQUIRE(humans.count(member));
            Item h;
            h["script_id"] = "scripts/species/humans.txt#" + member;
            h["position"] = b.pos(x + 2*(n%2) - (size > 1 ? 1 : 0), y + 2*(n/2) - (size == 4 ? 1 : 0));
            h["is_passable"] = "true";
            h["orientation"] = rotation(0);
            h["squad_id"] = sid;
            h["team"] = team;
            b.push(h);
            ++n;
        }
        REQUIRE(n == size);
        auto d = b.squad;
        d["script_id"] = "scripts/species/squads.txt#" + proto;
        d["position"] = b.pos(x,y);
        d["orientation"] = rotation(0);
        d["squad_id"] = sid;
        d["tractor_link_id"] = 0;
        d["trailer_link_id"] = 0;
        d["name"] = name;
        d["group_name"] = name;
        d["team"] = team;
        d["ai_type"] = "script";
        d["behavior_mode"] = "normal";
        d["patrol_zones"] = "";
        d["reserve"] = "none";
        d["level"] = level;
        b.push(d);
    };
    // Имена комплектаций берём из штатной панели вооружения.
    infantry("us_pmc_team_01__h121__v81__c300__b0__x200__rinf_m16__twto_inf_m4_opt__m4__twto_pmc_m249",
             "beng12_a", "usa", "PARK_A", -7, 0, 4, 6);
    infantry("us_pmc_team_01__v86__a110__c325__rinf_m16__twto_inf_m4_opt__m3__twto_pmc_m16lcu__m4__twto_pmc_m320",
             "beng12_b1", "usa", "PARK_B", -4, -5, 4, 6);
    infantry("us_pmc_team_01__rinf_m16__tinf_mp5a2__k225_ammo_9mm",
             "beng12_m", "abandoned", "B", -15, 3, 4, 2);
    infantry("us_delta_sniper_01__c40__m1__tus_delta_sniper_m16lcu__m2__tus_delta_sniper_m16lcu",
             "beng12_d", "abandoned", "D_PARK", 0, 2, 2, 6);
    // Сотрудники ЦРУ распределяются по четырём корпусам.
    infantry("us_cia_team_01", "beng12_staff1", "royal_family", "A1", -16, 0, 3);
    infantry("us_cia_team_01", "beng12_staff2", "royal_family", "A2", -16, 0, 3);
    infantry("us_cia_team_01", "beng12_staff3", "royal_family", "A3", -17, 0, 3);
    infantry("us_cia_team_01", "beng12_staff4", "royal_family", "A4",  16, 0, 3);

    // У оставленной машины нет штатного экипажа. За руль садится сам отряд.
    // Пустая строка crew в записях редактора допускает автоматический экипаж.
    auto transport = [&](string proto, string name, pair<int,int> location, double angle, int seats) {
        auto& row = cars.at(proto);
        REQUIRE(stoi(row.at(28)) == seats && row.at(45) == "vehicle");
        auto [x,y] = location;
        Item d;
        d["script_id"] = "scripts/species/cars.txt#" + proto;
        d["position"] = b.pos(x,y);
        d["orientation"] = rotation(angle);
        d["team"] = "abandoned";
        d["name"] = name;
        d["group_name"] = name;
        d["entity_id"] = b.id++;
        d["squad_id"] = b.id++;
        d["tractor_link_id"] = 0;
        d["trailer_link_id"] = 0;
        d["ai_type"] = "script";
        d["behavior_mode"] = "normal";
        d["patrol_zones"] = "";
        d["passive_recharge"] = "true";
        d["reserve"] = "none";
        d["level"] = 0;
        d["ammoQuantity"] = 100;
        d["fuelQuantity"] = 100;
        b.push(d);
    };
    transport("car_hummer_truck", "beng12_v1", xy("PARK_A"), -90, 7);
    transport("car_hummer_truck", "beng12_v2", xy("PARK_B"), -90, 7);
    transport("car_hummer_truck", "beng12_v4", {510,631}, -90, 7);
    transport("car_hummer_h2", "beng12_v5", {508,639}, -90, 3);
    transport("car_minivan", "beng12_v6", {498,623}, -90, 8);
    transport("car_minivan", "beng12_v7", {495,629}, -90, 8);
    // Резиденция. V3 по-прежнему стоит у дома B.
    transport("car_hummer_h2", "beng12_v3", xy("VAN"), 180, 3);
    transport("car_hummer_h2", "beng12_v8", {290,314}, -90, 3);
    transport("car_minivan", "beng12_v9", {302,297}, -90, 8);
    transport("car_minivan", "beng12_v10", {290,306}, -90, 8);
}
}
