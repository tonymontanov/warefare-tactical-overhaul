#include "mog93_flow.hpp"
using namespace mog;

static void checkCamp() {
    auto doc = xml("basis/spawns/mission_camp.triggers");
    map<int,set<Strings>> orders;
    for (auto& t : doc.children) if (t.name == "Trigger") {
        int id = stoi(t.attr("guid"));
        REQUIRE(!starts(t.child("Name"), {"wto_parcel"}));
        for (auto& a : t.children) if (a.name == "Action" || a.name == "Condition") {
            auto c = a.cmd();
            for (auto& p : c) REQUIRE(p != "supp32" && !starts(p, {"wto_parcel"}));
            if (c[0] == "a_switchTriggerState") REQUIRE(stoi(c.at(2)) < 5300 || stoi(c.at(2)) > 5309);
            if (a.name == "Action") orders[id].insert(c);
        }
    }
    // В обеих версиях наземной колонны остаются две группы ЧВК и машина снабжения.
    for (int id : {2439, 2909}) {
        auto& branch = orders.at(id);
        string team = id == 2439 ? "royal_family" : "usa";
        REQUIRE(branch.count({"a_spawnGroupToZone","supp3","squad","us_pmc_team_01","zone_spawnsupp34",team,"reserve","prm=?"}));
        REQUIRE(branch.count({"a_spawnGroupToZone","supp31","squad","us_pmc_team_01","zone_spawnsupp3",team,"reserve","prm=?"}));
        REQUIRE(branch.count({"a_spawnGroupToZone","supp4","car","car_hummer_woodland","zone_spawnsupp34",team,"reserve","prm=?"}));
        REQUIRE(branch.count({"a_spawnGroupToZone","supp4","car","car_landrover110","zone_spawnsupp3",team,"reserve","prm=?"}));
        REQUIRE(branch.count({"a_spawnUnitToZone","us_ammos","car","car_m817_truck","zone_spawnsupp3",team,"reserve","prm=?"}));
        REQUIRE(branch.count({"a_moveUnitToZone","us_ammos","zone_esc1"}));
        for (auto& c : branch) if (c[0] == "a_spawnGroupToZone") REQUIRE(c.at(3) != "us_pmc_atgm_01");
    }
    REQUIRE(orders.at(2371).count({"a_spawnGroupToZone","supp1b","squad","us_pmc_atgm_01","zone_spawn_heli","royal_family","reserve","prm=?"}));
    REQUIRE(orders.at(2371).count({"a_enterGroupToTech","supp1b","heli1"}));
    REQUIRE(orders.at(2891).count({"a_changeGroupTeam","usa","supp1b"}));
    for (auto table : {"locale/strres","locale/messages"})
        for (auto& row : rows(table)) REQUIRE(!starts(row[1], {"wto_parcel"}));
    puts("Camp: ground reinforcements, helicopter ATGM and parcel removal OK");
}

static void checkSnake() {
    auto start = byid("scripts/species/spawns").at("a3_region");
    auto waves = byid("scripts/species/reinforcements");
    // Проверяем unit_class_counts и unit_class_counts_easy.
    for (int col : {2,3}) {
        REQUIRE(start.at(col+1) == "artillery:0,infantry:4,tank:0,helicopter:0,light_vehicle:2,armored_transport:1,combat_vehicle:0");
        REQUIRE(waves.at("a3r_reinf1").at(col) == "artillery:0,infantry:4,tank:1,helicopter:0,light_vehicle:0,armored_transport:1,combat_vehicle:1");
    }
    auto doc = xml("basis/spawns/a3_region.triggers");
    Mission mission(doc);
    int calls = 0, notices = 0;
    for (auto& [id,t] : mission.triggers) for (auto& a : t->children) if (a.name == "Action") {
        auto c = a.cmd();
        if (c[0] == "a_callReinforcement") ++calls;
        if (c == Strings({"a_showText","reinforcement"})) ++notices;
    }
    REQUIRE(calls == 1 && notices == 1);
    mission.on.insert(1604);
    mission.fire(1604, {"5"});
    REQUIRE(mission.has({"a_showText","reinforcement"}));
    REQUIRE(mission.has({"a_callReinforcement","a3r_reinf1","spawn_start"}));
    REQUIRE(mission.on.count(2035) && mission.on.count(1452));
    // После второй колонны по-прежнему вылетают оба «Апача».
    mission.on.insert(1484);
    mission.fire(1484, {"31"});
    mission.fire(1927, {"30"});
    REQUIRE(mission.has({"a_attackZone","usheli1","atk1"}) && mission.has({"a_attackZone","usheli2","atk2"}));
    puts("Snake: deployment, single reinforcement wave and helicopter attack OK");
}

static void checkOasis() {
    auto start = byid("scripts/species/spawns").at("mission3a");
    auto waves = byid("scripts/species/reinforcements");
    for (int col : {2,3}) {
        REQUIRE(start.at(col+1) == "artillery:0,infantry:4,tank:0,helicopter:0,light_vehicle:1,armored_transport:1,combat_vehicle:0");
        REQUIRE(waves.at("mission3a_police").at(col) == "artillery:0,infantry:2,tank:1,helicopter:0,light_vehicle:0,armored_transport:0,combat_vehicle:0");
        REQUIRE(waves.at("mission3a_school").at(col) == "artillery:0,infantry:2,tank:1,helicopter:0,light_vehicle:0,armored_transport:1,combat_vehicle:0");
        REQUIRE(waves.at("mission3a_judge").at(col) == "artillery:0,infantry:3,tank:0,helicopter:0,light_vehicle:0,armored_transport:0,combat_vehicle:1");
    }
    auto doc = xml("basis/spawns/mission3a.triggers");
    map<string,string> zones = {{"mission3a_police","spawn_zone_policestation"},
                               {"mission3a_school","spawn_zone_school"}, {"mission3a_judge","spawn_zone_judge"}};
    for (auto& t : doc.children) for (auto& a : t.children)
        if (a.name == "Action" && a.child("Name") == "a_callReinforcement") {
            auto c = a.cmd();
            REQUIRE(t.attr("active") == "0" && zones.at(c.at(1)) == c.at(2));
            zones.erase(c[1]);
        }
    REQUIRE(zones.empty());
    puts("Oasis: deployment and three reinforcement zones OK");
}

static void checkPilgrim() {
    auto doc = xml("basis/spawns/region1.triggers");
    vector<Strings> orders;
    for (auto& t : doc.children) for (auto& a : t.children) if (a.name == "Action") {
        auto c = a.cmd();
        if (find(c.begin(),c.end(),"chinookdes") != c.end() ||
            c == Strings({"a_unloadFromTransport","chinook"})) orders.push_back(c);
    }
    const Strings marines{"a_spawnGroupToZone","chinookdes","squad","us_infantry_01","zonehelidel","royal_family","reserve","prm=?"};
    REQUIRE(orders == vector<Strings>({marines,marines,{"a_enterGroupToTech","chinookdes","chinook"},
        {"a_unloadFromTransport","chinook"},{"a_changeGroupTeam","usa","chinookdes"}}));
    puts("Pilgrim: two Marine squads in the evacuation Chinook OK");
}

static void checkDeltaPairs(const string& mission, const vector<Record>& records) {
    const string proto = "us_delta_sniper_01__c80__m2__tus_delta_sniper_colt723";
    auto squad = byid("scripts/species/squads").at(proto);
    auto humans = byid("scripts/species/humans");
    REQUIRE(squad.at(2) == "us_delta_sniper_m21" && squad.at(3) == "us_delta_sniper_colt723");
    REQUIRE(words(humans.at(squad.at(2)).at(14)).at(0) == "inf_m21");
    REQUIRE(words(humans.at(squad.at(3)).at(14)).at(0) == "wto_inf_m4_d");
    bool rain = mission == "mission11a";
    set<string> names;
    int pairs = 0;
    for (auto& s : records) if (s.kind == "squads" && s.sys == proto) {
        REQUIRE(s.str("group_name") == (rain ? "deltaheli1" : "scouts"));
        REQUIRE(s.str("team") == (rain ? "abandoned" : "usa") && s.str("reserve") == "reserve");
        REQUIRE(s.num("level") == (rain ? 6 : 0));
        if (rain) names.insert(s.str("name"));
        Strings men;
        for (auto& r : records) if (r.kind == "humans" && r.num("squad_id") == s.num("squad_id"))
            men.push_back(r.sys);
        REQUIRE(men == Strings({squad.at(2),squad.at(3)}));
        ++pairs;
    }
    REQUIRE(pairs == 2);
    if (rain) REQUIRE(names == set<string>({"delta11","delta12"}));
    cout << mission << ": two Delta pairs with M21 and Colt Model 723 OK\n";
}

static void checkLampSnipers(const vector<Record>& records) {
    const string proto = "us_rangers_sniper_01__v95__c200__b2__m1__tus_rangers_sniper_qmf__m2__tus_rangers_sniper_qmf";
    const string man = "us_rangers_sniper_qmf__v95";
    auto squad = byid("scripts/species/squads").at(proto);
    REQUIRE(squad.at(2) == man && squad.at(3) == man);
    REQUIRE(squad.at(19) == "bomber" && squad.at(23) == "500");
    auto human = byid("scripts/species/humans").at(man);
    REQUIRE(words(human.at(14)).at(0) == "inf_qmf");
    REQUIRE(words(human.at(15)).at(0) == "wto_ammo_556_qmf:120");
    int pairs = 0;
    for (auto& s : records) {
        REQUIRE(s.sys.find("us_seal_") == string::npos);
        if (s.kind != "squads" || s.sys != proto) continue;
        REQUIRE(s.str("team") == "usa" && s.str("reserve") == "reserve");
        REQUIRE(s.str("group_name") == "scouts" && s.num("level") == 3); // Ур. 2 в игре
        Strings men;
        for (auto& r : records) if (r.kind == "humans" && r.num("squad_id") == s.num("squad_id"))
            men.push_back(r.sys);
        REQUIRE(men == Strings({man,man}));
        ++pairs;
    }
    REQUIRE(pairs == 2);
    puts("Lamp: two level 2 sniper pairs with Q Mini Fix and radios OK");
}

static void checkCampaign() {
    auto points = byid("scripts/species/spawns");
    const vector<int> budget{600,500,1500,2500,2000,4000,750,1250,1500,1250,1250,3000};
    size_t index = 0, placed = 0, spawned = 0;
    string lua = "WTO.TROPHIES = {\n";
    string reinforcements = "WTO.REINFORCEMENTS = {\n";
    for (auto mission : words("intro mission_camp a3_region mission3a region1 mission11a missionN2 mission_airport missionN3 mission3c mission3c2 mission_xxx")) {
        for (int col : {5,6}) REQUIRE(points.at(mission).at(col) == to_string(budget.at(index)));
        ++index;
        auto doc = xml("basis/spawns/" + mission + ".triggers");
        set<string> ids, freeUnits, units, groups;
        for (auto& t : doc.children) for (auto& a : t.children) if (a.name == "Action") {
            auto c = a.cmd();
            if (c[0] == "a_changeUnitTeam" && c.at(1) == "usa") units.insert(c.at(2));
            if (c[0] == "a_changeGroupTeam" && c.at(1) == "usa") groups.insert(c.at(2));
        }
        // Стартовый гарнизон «Нити судьбы» остаётся у игрока. В «Спасти рядового Али»
        // полиция из гарнизона переходит к игроку по команде сценария.
        auto reinforcement = [&](string team, string id, string pool, bool squad, bool transferred) {
            bool allied = team == "usa" || team == "royal_family" || (squad && team == "abandoned");
            if ((pool == "reserve" && (allied || transferred)) || (pool == "garrison" && transferred))
                freeUnits.insert(id.substr(0,id.find("__")));
        };
        auto trophy = [&](string team, string id, string pool) {
            if (team != "abandoned" && team != "terrorists" && team != "enemy" && team != "taliban") return false;
            if (id == "car_baggagetrolley" || id == "car_ural_trailer") return false;
            if (pool != "reserve") throw runtime_error(mission + ": wrong pool for " + id);
            ids.insert(id);
            return true;
        };
        auto b = load("basis/spawns/" + mission + ".spawn");
        auto records = Dta{b}.parse();
        if (mission == "mission11a" || mission == "missionN2") checkDeltaPairs(mission,records);
        if (mission == "missionN3") checkLampSnipers(records);
        for (auto& r : records) {
            bool vehicle = r.kind == "cars" || r.kind == "tanks" || r.kind == "helicopters";
            if (!vehicle && r.kind != "squads") continue;
            if (vehicle) placed += trophy(r.str("team"),r.sys,r.text["reserve"]);
            reinforcement(r.str("team"),r.sys,r.text["reserve"],!vehicle,
                          units.count(r.text["name"]) || groups.count(r.text["group_name"]));
        }
        for (auto& t : doc.children) for (auto& a : t.children) if (a.name == "Action") {
            auto c = a.cmd();
            if (c[0] != "a_spawnUnitToZone" && c[0] != "a_spawnGroupToZone") continue;
            if (c.at(2) != "squad") spawned += trophy(c.at(5),c.at(3),c.at(6));
            reinforcement(c.at(5),c.at(3),c.at(6),c.at(2) == "squad",
                          (c[0] == "a_spawnUnitToZone" ? units : groups).count(c.at(1)));
        }
        if (mission == "region1") REQUIRE(ids.count("car_ural_truck"));
        lua += "    " + mission + " = {\n";
        for (auto& id : ids) lua += "        " + id + " = true,\n";
        lua += "    },\n";
        reinforcements += "    " + mission + " = {\n";
        for (auto& id : freeUnits) reinforcements += "        " + id + " = true,\n";
        reinforcements += "    },\n";
    }
    ifstream file("basis/scripts/lua/wto_trophies.lua");
    ostringstream contents;
    contents << file.rdbuf();
    REQUIRE(words(contents.str()) == words(lua + "}"));
    ifstream supplies("basis/scripts/lua/wto_reinforcements.lua");
    ostringstream actual;
    actual << supplies.rdbuf();
    REQUIRE(words(actual.str()) == words(reinforcements + "}"));
    cout << "Campaign: 12 budgets and reinforcement lists, trophy pools for " << placed << " vehicles and " << spawned << " spawn actions OK\n";
}

int main() try {
    checkCampaign();
    checkCamp();
    checkSnake();
    checkOasis();
    checkPilgrim();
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
    int m60 = 0, teams = 0;
    for (auto& r : Dta{bytes}.parse()) {
        if (r.sys == "wto_pmc_m60__v95__ginf_c4__rinf_m16__tinf_ak101") ++m60;
        if (r.sys == "us_pmc_team_01__v95__c130__b1__ginf_c4__rinf_m16__tinf_ak101__m4__twto_pmc_m60") ++teams;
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
    REQUIRE(m60 == 1 && teams == 1);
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
