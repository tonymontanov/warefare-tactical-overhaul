#include "../editor/mog93_io.h"
#include <iostream>
using namespace mog;

// Редактор читает готовые строки XML, игра строит тот же состав по тегам.
struct Fighter {
    string base, weapons, ammo;
};

static void checkEnemies(const map<string, Row>& squads, const map<string, Row>& humans,
                         const map<string, Row>& mounts) {
    using Weapons = map<string, int>;
    struct Squad { string id; int size; Weapons expected; };
    const Squad teams[] = {
        {"ar_infantry_01", 12, {{"inf_ak47",10}, {"inf_pk",2}}},
        {"ar_infantry_light_01", 12, {{"inf_ak47",12}}},
        {"ar_infantry_medium_01", 12, {{"inf_ak47",11}, {"inf_pk",1}}},
        {"ar_infantry_heavy_01", 12, {{"inf_ak47",9}, {"inf_pk",2}, {"inf_svd",1}}},
        {"ar_mojahed_01", 12, {{"inf_ak47",10}, {"inf_rpk",2}}},
        {"ar_sniper_squad_01", 3, {{"inf_ak47",1}, {"inf_svd",2}}},
        {"ar_mojahed_sniper", 2, {{"inf_svd",2}}},
        {"ar_infantry_pk", 5, {{"inf_ak47",2}, {"inf_pk",3}}},
        {"ar_mojahed_pk", 3, {{"inf_ak47",1}, {"inf_pk",2}}},
        {"ar_infantry_rpg_squad_01", 6, {{"inf_ak47",2}, {"inf_rpg7",4}}},
        {"ar_mojahed_rpg_squad_01", 6, {{"inf_ak47",2}, {"inf_rpg7",3}, {"inf_rpk",1}}},
        {"ar_mercenary_01",7,{}}, {"ar_commando_01",7,{}}, {"ar_infantry_small_01",3,{}},
        {"ar_merc_ptur_squad_01",3,{}}, {"ar_mortar_team_01",3,{}},
        {"ar_mojahed_pzrk_squad_01",6,{}}, {"ar_merc_pzrk_squad_01",3,{}}
    };
    // Порядок бойцов и разные модели с одинаковым оружием не отличают отряды.
    map<Weapons, string> seen;
    for (const auto& [id, size, expected] : teams) {
        const auto& row = squads.at(id);
        Weapons weapons;
        int members = 0;
        for (int slot = 2; slot <= 13; ++slot) {
            auto member = row.find(slot);
            if (member == row.end() || member->second.empty()) continue;
            string primary;
            istringstream(humans.at(member->second).at(14)) >> primary;
            ++weapons[mounts.at(primary).at(2)];
            ++members;
        }
        if (members != size) throw runtime_error(id + ": unexpected squad size");
        if (!expected.empty() && weapons != expected) throw runtime_error(id + ": unexpected primary weapons");
        auto [it, unique] = seen.emplace(weapons, id);
        if (!unique) throw runtime_error(id + ": same primary weapons as " + it->second);
    }
    cout << seen.size() << " enemy squad sizes and distinct loadouts OK\n";
}

int main() try {
    auto squads = byid("scripts/species/squads");
    auto humans = byid("scripts/species/humans");
    const auto guns = byid("scripts/species/guns");
    for (int col : {8, 9, 10})
        REQUIRE(guns.at("wto_inf_m4_d").at(col) == guns.at("inf_qmf").at(col));
    int suppressed = 0;
    for (auto& [id, man] : humans) {
        if (man[14].find("wto_inf_m4_d") == string::npos) continue;
        const double stay = stod(man[28]);
        // У вариантов без SDM-R берём исходный радиус штатного стрелка.
        const auto sdm = humans.find(id.substr(0, id.rfind("colt723")) + "m16lcu");
        const double loud = sdm != humans.end() ? stod(sdm->second.at(30)) :
                            id == "mog93_delta_4" ? 100 : 120;
        REQUIRE(abs(stod(man[30]) - (stay + 0.4 * (loud - stay))) < 0.001);
        ++suppressed;
    }
    REQUIRE(suppressed == 16);
    for (string prefix : {"wto_us_infantry_", "wto_us_rangers_", "wto_us_delta_", "wto_uk_", "wto_pmc_",
                          "wto_pmc_escort_", "wto_cia_", "us_rangers_sniper_", "us_delta_sniper_", "us_seal_"}) {
        auto& colt = humans.at(prefix + "colt723");
        auto& sdm = humans.at(prefix + "m16lcu");
        REQUIRE(colt[14] == "wto_inf_m4_d" + sdm[14].substr(string("inf_m16lcu").size()));
        for (int col : {13,15,21}) REQUIRE(colt[col] == sdm[col]);
    }
    REQUIRE(humans.at("wto_guard_colt723").at(14)=="wto_inf_m4_d inf_hkmp5 inf_hg inf_sg");
    REQUIRE(humans.at("wto_beret_colt723").at(15)=="ammo_556:360");
    REQUIRE(humans.at("wto_assault_colt723").at(14)=="wto_inf_m4_d inf_mp5a2 inf_hg inf_sg");
    REQUIRE(humans.at("mog93_ss_colt723").at(15)=="ammo_556:264 inf_hg:6 light_sg:3 ammo_9mm:225");
    int barrett = 0;
    for (const auto& [id, row] : humans) {
        if (id.rfind("us_delta_01_barret", 0) != 0) continue;
        REQUIRE(row.at(14).find("inf_barret inf_mp5a2 ") == 0);
        REQUIRE(row.at(15).find("ammo_9mm:225") != string::npos);
        REQUIRE(row.at(15).find("ammo_556") == string::npos);
        ++barrett;
    }
    REQUIRE(barrett == 3);
    auto levels = byid("scripts/species/exp_levels");
    for (int col = 2; col <= 7; ++col) {
        // В игре у стрелка health_us даёт 100 на каждом уровне.
        REQUIRE(stod(levels.at("wto_health_pmc").at(col)) == 85);
        REQUIRE(stod(levels.at("wto_health_metis").at(col))*100 == stod(levels.at("health_spec_squad").at(col))*85);
    }
    for (auto& [id, man] : humans) {
        if (id.rfind("us_pmc_",0) && id.rfind("wto_pmc_",0)) continue;
        const bool metis = id == "us_pmc_metis";
        const bool quiet = man[14].find("inf_qmf") != string::npos || man[14].find("wto_inf_m4_d") != string::npos;
        REQUIRE(man[2] == (metis ? "wto_health_metis" : "wto_health_pmc"));
        REQUIRE(man[27] == "120" && man[28] == (metis ? "69" : "57.5"));
        REQUIRE(man[29] == (metis ? "103.5" : "80.5"));
        REQUIRE(man[30] == (metis ? "287.5" : quiet ? "80.5" : "115"));
    }
    REQUIRE(humans.at("us_pmc_metis").at(15) == "inf_atr:4 ammo_556:102");
    auto mounts = byid("scripts/species/gun_mounts");
    checkEnemies(squads, humans, mounts);
    REQUIRE(mounts.at("inf_mp5a2").at(2) == "inf_mp5a2");
    auto check = [&](string name, int cost, string tags, initializer_list<Fighter> team) {
        REQUIRE(squads.count(name));
        auto& row = squads.at(name);
        auto& stock = squads.at(name.substr(0, name.find("__")));
        REQUIRE(row[23] == to_string(cost));
        for (int i = 14; i <= 22; ++i) REQUIRE(row[i] == stock[i]);
        int slot = 2;
        for (auto& f : team) {
            string id = f.base + tags;
            REQUIRE(row[slot++] == id);
            auto& human = humans.at(id);
            REQUIRE(human[13] == humans.at(f.base).at(13));
            REQUIRE(human[14] == f.weapons + " inf_hg" + (f.base.find("us_delta_")==0 ? " inf_sg" : ""));
            REQUIRE(human[15] == f.ammo);
        }
        for (; slot <= 13; ++slot) REQUIRE(row[slot].empty());
    };
    const string pmc = "us_pmc_team_01";
    const string mp5 = "__rinf_m16__tinf_mp5a2__k225_ammo_9mm";
    const string m4 = "__rinf_m16__twto_inf_m4_opt";
    const string grenades = " inf_hg:6";
    const string nine = "ammo_9mm:191" + grenades;
    const string rifle = "ammo_556:204" + grenades;
    const string heavy = "ammo_556:224" + grenades;
    for (string prefix : {"wto_pmc_", "wto_pmc_escort_"}) {
        REQUIRE(humans.at(prefix+"m21").at(15) == "ammo_762x51s:204"+grenades);
        REQUIRE(humans.at(prefix+"m60").at(15) == "ammo_762x51:425"+grenades);
        REQUIRE(humans.at(prefix+"rpk74m").at(15) == "sw_ammo_545_rpk:306"+grenades);
        REQUIRE(humans.at(prefix+"m72").at(15) == "wto_m72_heat:5 "+rifle);
    }
    auto& start = squads.at("us_pmc_team_01__v95__c130__b1__ginf_c4__rinf_m16__tinf_ak101__m4__twto_pmc_m60");
    REQUIRE(start[23]=="310" && start[5]=="wto_pmc_m60__v95__ginf_c4__rinf_m16__tinf_ak101");
    REQUIRE(humans.at(start[5]).at(15)=="ammo_762x51:425"+grenades+" inf_c4:1");
    check(pmc + mp5, 180, mp5, {
        {"us_pmc_02", "inf_mp5a2", nine}, {"us_pmc_01", "inf_mp5a2", nine},
        {"us_pmc_03", "inf_mp5a2", nine}, {"us_pmc_04", "inf_mp5a2", nine}});
    check(pmc + "__h121__v81__c300__b0__x200" + m4 + "__m4__twto_pmc_m249",
          480, "__h121__v81__x200" + m4, {
        {"us_pmc_02", "wto_inf_m4_opt", rifle}, {"us_pmc_01", "wto_inf_m4_opt", rifle},
        {"us_pmc_03", "wto_inf_m4_opt", rifle}, {"wto_pmc_m249", "inf_minimi_optics", "ammo_556:850" + grenades}});
    check(pmc + "__v86__a110__c325" + m4 + "__m3__twto_pmc_m16lcu__m4__twto_pmc_m320",
          505, "__v86__a110" + m4, {
        {"us_pmc_02", "wto_inf_m4_opt", heavy}, {"us_pmc_01", "wto_inf_m4_opt", heavy},
        {"wto_pmc_m16lcu", "inf_m16lcu", heavy}, {"wto_pmc_m320", "wto_inf_m320 wto_inf_m4_opt", "inf_hand_gl:28 " + rifle}});
    const Fighter delta{"us_delta_sniper_m16lcu", "inf_m16lcu inf_hkmp5", "ammo_556:240 inf_hg:6 light_sg:3 ammo_9mm:225"};
    check("us_delta_sniper_01__c40__m1__tus_delta_sniper_m16lcu__m2__tus_delta_sniper_m16lcu",
          340, "", {delta, delta});
    cout << "PMC and Delta loadouts OK\n";
    return 0;
} catch (const exception& e) {
    cerr << e.what() << '\n';
    return 1;
}
