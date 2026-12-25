#include "mog93_flow.hpp"
using namespace mog;

int main() try {
    auto doc = xml("basis/spawns/intro.triggers");
    auto bytes = load("basis/spawns/intro.spawn");
    map<string, Record> zones;
    map<string, string> parking;
    // У «Тунгуски» и группы с расчётами ПЗРК одно имя anti_air.
    // Пикапам и пехоте можно преследовать цель, смешанной группе с бронёй нельзя.
    set<string> vehicles, groups;
    auto holdPosition = [](const string& kind, const string& id) {
        return kind == "tanks" || kind == "helicopters" || (kind == "cars" && !starts(id, {"car_toyota_"}));
    };
    for (auto& r : Dta{bytes}.parse()) {
        if (r.kind == "trigger_zones") zones.emplace(r.str("name"), r);
        if (!holdPosition(r.kind, r.sys)) continue;
        auto name = r.text["name"], group = r.text["group_name"];
        if (r.text["behavior_mode"] == "aggressive" || r.text["ai_type"] == "mobile")
            throw runtime_error("Intro: pursuit enabled on " + r.sys + " " + name + " " + group);
        if (!name.empty()) vehicles.insert(name);
        if (!group.empty()) groups.insert(group);
        if (r.sys == "tank_tunguska" || name == "wto_bmp3_105") {
            if (name == "wto_bmp3_105") REQUIRE(r.sys == "tank_bmp3" && group == "wto_aa_100");
            REQUIRE(r.str("behavior_mode") == "normal" && !name.empty());
            REQUIRE(parking.emplace(name, group).second);
        }
    }
    REQUIRE(parking.size() == 5 && parking.count("wto_bmp3_105"));
    vector<Strings> actions;
    set<Strings> initialOrders;
    for (auto& t : doc.children) for (auto& a : t.children) if (a.name == "Action") {
        const auto& c = actions.emplace_back(a.cmd());
        bool unit = c[0] == "a_spawnUnitToZone";
        if (!unit && c[0] != "a_spawnGroupToZone") continue;
        if (!holdPosition(c.at(2) + "s", c.at(3))) continue;
        (unit ? vehicles : groups).insert(c[1]);
        if (c.at(5) == "terrorists")
            initialOrders.insert({unit ? "a_changeUnitBehavior" : "a_changeGroupBehavior", c[1], "normal"});
    }
    // Проверяем все ветви, включая приказы, записанные раньше создания машины.
    for (const auto& c : actions) {
        if (c.size() < 3) continue;
        initialOrders.erase(c);
        if ((c[0] == "a_changeUnitBehavior" && vehicles.count(c[1]) && c[2] == "aggressive") ||
            (c[0] == "a_changeGroupBehavior" && groups.count(c[1]) && c[2] == "aggressive") ||
            (c[0] == "a_changeUnitAiType" && vehicles.count(c[2]) && c[1] == "mobile") ||
            (c[0] == "a_changeGroupAiType" && groups.count(c[2]) && c[1] == "mobile"))
            throw runtime_error("Intro: vehicle pursuit in " + c[0] + " " + c[1] + " " + c[2]);
    }
    REQUIRE(initialOrders.empty());
    Mission start(doc);
    start.fire(4613);
    start.fire(4523, {"king escape_car", "2"});
    start.fire(5404, {}, true);
    Mission late = start;
    start.fire(5404, {"lastatkzone escape_car"});
    late.fire(5404, {"620"});
    REQUIRE(start.effects == late.effects);
    vector<Point> stops;
    for (auto& [name, group] : parking) {
        REQUIRE(start.has({"a_changeGroupAiType","script",group}) || start.has({"a_changeUnitAiType","script",name}));
        REQUIRE(start.has({"a_changeGroupBehavior",group,"normal"}) || start.has({"a_changeUnitBehavior",name,"normal"}));
        int moves = 0;
        for (auto& c : actions) {
            if (!group.empty() && c[0] == "a_moveGroupToZone") REQUIRE(c.at(1) != group);
            if (c[0] != "a_moveUnitToZone" || c.at(1) != name) continue;
            REQUIRE(start.has(c) && ++moves == 1);
            if (name == "wto_bmp3_105") REQUIRE(c[2] == "wto_parking_105");
            auto& target = zones.at(c[2]);
            auto [x,y] = target.xy();
            REQUIRE(target.num("radius") < 4 && x > 570 && x < 610 && y > 320 && y < 370);
            for (auto [u,v] : stops) REQUIRE(hypot(x-u,y-v) > 10);
            stops.emplace_back(x,y);
        }
        REQUIRE(moves == 1);
    }
    auto squads = byid("scripts/species/squads"), humans = byid("scripts/species/humans");
    start.effects.clear();
    start.fire(5415, {"15"});
    int men = 0, seconds = 15;
    map<string,int> waves;
    set<string> moving;
    vector<int> times;
    for (auto& c : start.effects) {
        if (c[0] == "a_waitTime") seconds += stoi(c.at(1));
        if (c[0] == "a_moveGroupToZone") {
            REQUIRE(zones.count(c[2]) && waves.at(c[1]) == 2 && moving.insert(c[1]).second);
            REQUIRE(start.has({"a_changeGroupBehavior",c[1],"aggressive"}));
            times.push_back(seconds);
        }
        if (c[0] != "a_spawnGroupToZone") continue;
        REQUIRE(c[2] == "squad" && !starts(c[3], {"ar_commando"}) && zones.count(c[4]) && c[5] == "terrorists");
        ++waves[c[1]];
        for (auto& [col,id] : squads.at(c[3])) if (col >= 2 && col <= 13 && !id.empty()) {
            ++men;
            for (auto& gun : words(humans.at(id).at(14)))
                REQUIRE(gun == "inf_ak47" || gun == "inf_pk" || gun == "inf_svd" || gun == "inf_hg" || gun == "inf_sg");
        }
    }
    REQUIRE(waves.size() == 3 && men == 22);
    REQUIRE(times == vector<int>({15,60,95}));
    puts("Intro: vehicle behavior, 5 parking positions, 3 infantry waves, 22 fighters OK");
    return 0;
} catch (const exception& e) { cerr << e.what() << '\n'; return 1; }
