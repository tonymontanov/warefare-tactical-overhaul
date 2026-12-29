#include "mog93_flow.hpp"
#include "mog93_terrain.hpp"
#include <regex>
using namespace mog;
static void check_audio(fs::path p){
    auto b=load(p);
    REQUIRE(get<unsigned>(b,0)==0x46464952 && get<unsigned>(b,8)==0x45564157);
    bool fmt=false,audio=false;
    for(size_t a=12;a<b.size();){
        auto id=get<unsigned>(b,a),size=get<unsigned>(b,a+4);a+=8;
        REQUIRE(size<=b.size()-a);
        if(id==0x20746d66){
            REQUIRE(size>=16 && get<unsigned>(b,a)==65537 && get<unsigned>(b,a+4)==22050 && get<unsigned short>(b,a+14)==16);
            fmt=true;
        }
        if(id==0x61746164){REQUIRE(fmt&&size%2==0&&size>22050);audio=true;}
        a+=size+(size&1);
    }
    REQUIRE(audio);
}
static void check_map(const Node& doc,const vector<Record>& records){
    auto levels=byid("scripts/species/spawns"),brief=byid("locale/global_map_missions");
    auto lua=load("basis/scripts/lua/spawns.lua");
    string code(lua.begin(),lua.end());code=code.substr(0,code.find("HiddenMissions"));
    regex item("\\[[0-9]+\\] = \"(\\w+)\"");
    Strings missions;
    for(sregex_iterator it(code.begin(),code.end(),item),end;it!=end;++it)missions.push_back((*it)[1]);
    REQUIRE(missions==words("intro mission_camp a3_region mission3a region1 mission11a missionN2 mission_airport missionN3 mission3c mission3c2 mission_xxx"));
    missions.push_back("mog93");
    set<string> keys;
    for(auto& id:missions){
        REQUIRE(brief.count(id)&&keys.insert(levels.at(id).at(9)).second);
        for(string ext:{".spawn",".triggers"})REQUIRE(fs::is_regular_file("basis/spawns/"+id+ext));
    }
    for(auto& [id,r]:levels)REQUIRE((r[9]=="sword16")==(id=="mog93"));
    for(int col:{3,4}){
        istringstream in(levels.at("mog93").at(col));string s;int n=0;
        while(getline(in,s,',')){REQUIRE(s.size()>=2&&s.substr(s.size()-2)==":0");++n;}
        REQUIRE(n==7);
    }
    bool news=false;for(auto& r:rows("locale/global_map_news"))news|=r[3]=="mog93";REQUIRE(news);
    auto messages=byid("locale/messages"),strings=byid("locale/strres");
    auto dialogs=rows("locale/dialogs");
    map<string,map<string,Row>> proto;
    for(string k:{"squad","car","tank","helicopter"})proto[k]=byid("scripts/species/"+k+"s");
    set<string> ids,triggers,shown,resumed,units,hawks,fuel;
    set<fs::path> files,sounds;
    Strings rewards;
    set<Strings> cmds;
    auto guid=[&](const Node& n){string id=n.attr("guid");REQUIRE(stoi(id)>=100&&ids.insert(id).second);};
    for(auto& t:doc.children)if(t.name=="Trigger"){guid(t);triggers.insert(t.attr("guid"));}
    for(auto& t:doc.children)for(auto& c:t.children)if(c.name=="Action"||c.name=="Condition"){
        guid(c);auto a=c.cmd();cmds.insert(a);auto op=a.at(0);REQUIRE(op!="a_callReinforcement");
        if(op=="a_switchTriggerState")REQUIRE(triggers.count(a.at(2)));
        if(op=="a_spawnUnitToZone"||op=="a_spawnGroupToZone"){
            REQUIRE(a.size()==8&&proto.at(a[2]).count(a[3]));
            if(op=="a_spawnUnitToZone"){REQUIRE(units.insert(a[1]).second);if(a[2]=="helicopter")hawks.insert(a[1]);}
            if(a[6]=="reserve"){REQUIRE(a[5]=="usa");rewards.push_back(a[3]);}
        }
        if(op=="a_showDialog"){
            string key=a.at(1)+"$";shown.insert(a.at(1));Strings parts;
            for(auto& r:dialogs)if(r[1].find(key)==0){
                parts.push_back(r[1]);
                if(key=="mog93_irene$")REQUIRE(r[2]==u8"Айрин.");
                auto path=fs::canonical(fs::path("basis/sounds")/r.at(4));
                REQUIRE(files.insert(path).second);check_audio(path);
            }
            REQUIRE(!parts.empty());
            if(parts!=Strings{key})for(size_t i=0;i<parts.size();++i)REQUIRE(parts[i]==key+to_string(i+1));
        }
        if(op=="a_setUnitFuelQuantity"&&t.child("ExecNumber")=="0")fuel.insert(a.at(1));
        if(op=="c_showDialogEnd")resumed.insert(a.at(1));
        if(op=="a_showMessage")REQUIRE(messages.count(a.at(1)+"$"));
        if(op=="a_showUnitIcon"||op=="a_showZoneIcon")for(auto suffix:{"","_desc","_add"})REQUIRE(strings.count(a.back()+suffix));
    }
    for(auto& p:fs::directory_iterator("basis/sounds/dialogs/Mission_Mog93"))if(p.path().extension()==".wav")sounds.insert(fs::canonical(p.path()));
    REQUIRE(files==sounds&&shown==resumed&&shown.size()==7&&rewards==words("us_delta_01 us_delta_sniper_01"));
    cout<<"mog93 OK: "<<triggers.size()<<" triggers, "<<files.size()<<" voices, 12 campaign missions\n";
    for(string id:{"un1","un2"}){
        REQUIRE(cmds.count({"a_spawnUnitToZone",id,"car","car_condor","mog107_stadium","royal_family","none","prm=?"}));
        REQUIRE(cmds.count({"a_moveUnitToZone",id,"mog104_super61"}));
        for(string team:{"usa","royal_family"})REQUIRE(cmds.count({"a_changeUnitTeam",team,id}));
    }
    REQUIRE(hawks.size()==4);
    for(auto& h:hawks)REQUIRE(cmds.count({"a_changeUnitAiType","patrol",h})&&!cmds.count({"a_changeUnitTeam","usa",h})&&fuel.count(h));
    REQUIRE(cmds.count({"a_moveUnitToBuilding","eversmann","mog114_roof"})&&cmds.count({"a_moveUnitToBuilding","chalk2","mog115_roof"}));
    bool water=false,land=false;
    map<string,const Record*> named;
    for(auto& r:records){
        water|=r.kind=="$water";land|=r.kind=="landscapes"&&_stricmp(r.sys.c_str(),"mog93")==0;
        if(r.kind=="squads")named[r.str("name")]=&r;
    }
    REQUIRE(water&&land);
    auto humans=byid("scripts/species/humans");auto& squads=proto["squad"];
    for(auto& [name,key]:map<string,string>{{"assault","mog93_delta"},{"gordon","mog93_gordon"},{"shughart","mog93_shughart"}}){
        auto& squad=*named.at(name);REQUIRE(squad.sys==key&&squad.num("level")==6);
        Strings actual,want;
        for(auto& r:records)if(r.kind=="humans"&&r.num("squad_id")==squad.num("squad_id"))actual.push_back(r.sys);
        for(int i=2;i<=13;++i)if(!squads[key][i].empty())want.push_back(squads[key][i]);
        REQUIRE(actual==want&&actual.size()==(name=="assault"?6:1));
        for(auto& m:actual){
            REQUIRE(humans[m][4]=="mog93_vest");
            if(name=="gordon"||m=="mog93_delta_4"){
                REQUIRE(humans[m][14]=="wto_inf_m4_d inf_hg inf_sg");
                REQUIRE(humans[m][15]=="ammo_556:264 inf_hg:6 light_sg:3");
                REQUIRE(humans[m][21]=="scripts/species/animations_asrifle.txt");
            }else if(name=="assault")REQUIRE(humans[m][14]=="wto_inf_m4_opt inf_hg inf_sg");
        }
    }
    REQUIRE(humans.at(squads.at("mog93_blackburn").at(2))[14].empty());
    REQUIRE(squads["mog93_rangers"][7]=="wto_us_rangers_m240"&&squads["mog93_mg"][2]=="wto_us_rangers_m240"&&squads["mog93_mg"][3]=="wto_us_rangers_m60");
    auto gun=[&](string id,string name){auto v=words(humans.at(id).at(14));REQUIRE(find(v.begin(),v.end(),"inf_"+name)!=v.end());};
    for(auto& stem:words("us_delta_sniper_ us_rangers_sniper_ us_seal_ wto_us_delta_ wto_pmc_ wto_cia_ wto_pmc_escort_ wto_uk_ wto_us_rangers_ wto_us_infantry_")){
        gun(stem+"m21","m21");if(starts(stem,{"wto_"}))gun(stem+"m60","m60");
    }
    puts("mog93: map, roster, customisation and helicopters OK");
}
int wmain(int argc,wchar_t**argv)try{
    if(argc>1)fs::current_path(argv[1]);
    auto doc=xml("basis/spawns/mog93.triggers");
    flow(doc);auto records=spawn();check_map(doc,records);
    city(records);terrain(records);
    return 0;
}catch(const exception& e){cerr<<e.what()<<'\n';return 1;}
