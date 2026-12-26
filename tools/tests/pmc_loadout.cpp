#include "../editor/mog93_io.h"
#include <iostream>
using namespace mog;

// Редактор читает готовые строки XML, игра строит тот же состав по тегам.
struct Fighter {
    string base, weapons, ammo;
};

int main() try {
    auto squads = byid("scripts/species/squads");
    auto humans = byid("scripts/species/humans");
    auto mounts = byid("scripts/species/gun_mounts");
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
            REQUIRE(human[14] == f.weapons + " inf_hg inf_sg");
            REQUIRE(human[15] == f.ammo);
        }
        for (; slot <= 13; ++slot) REQUIRE(row[slot].empty());
    };
    const string pmc = "us_pmc_team_01";
    const string mp5 = "__rinf_m16__tinf_mp5a2__k225_ammo_9mm";
    const string m4 = "__rinf_m16__twto_inf_m4_opt";
    const string grenades = " inf_hg:6 light_sg:3";
    const string nine = "ammo_9mm:225" + grenades;
    const string rifle = "ammo_556:240" + grenades;
    const string heavy = "ammo_556:264" + grenades;
    check(pmc + mp5, 180, mp5, {
        {"us_pmc_02", "inf_mp5a2", nine}, {"us_pmc_01", "inf_mp5a2", nine},
        {"us_pmc_03", "inf_mp5a2", nine}, {"us_pmc_04", "inf_mp5a2", nine}});
    check(pmc + "__h121__v81__c300__b0__x200" + m4 + "__m4__twto_pmc_m249",
          480, "__h121__v81__x200" + m4, {
        {"us_pmc_02", "wto_inf_m4_opt", rifle}, {"us_pmc_01", "wto_inf_m4_opt", rifle},
        {"us_pmc_03", "wto_inf_m4_opt", rifle}, {"wto_pmc_m249", "inf_minimi_optics", "ammo_556:1000" + grenades}});
    check(pmc + "__v86__a110__c325" + m4 + "__m3__twto_pmc_m16lcu__m4__twto_pmc_m320",
          505, "__v86__a110" + m4, {
        {"us_pmc_02", "wto_inf_m4_opt", heavy}, {"us_pmc_01", "wto_inf_m4_opt", heavy},
        {"wto_pmc_m16lcu", "inf_m16lcu", heavy}, {"wto_pmc_m320", "wto_inf_m320 wto_inf_m4_opt", "inf_hand_gl:33 " + rifle}});
    const Fighter delta{"us_delta_sniper_m16lcu", "inf_m16lcu inf_hkmp5", rifle + " ammo_9mm:225"};
    check("us_delta_sniper_01__c40__m1__tus_delta_sniper_m16lcu__m2__tus_delta_sniper_m16lcu",
          340, "", {delta, delta});
    cout << "PMC and Delta loadouts OK\n";
    return 0;
} catch (const exception& e) {
    cerr << e.what() << '\n';
    return 1;
}
