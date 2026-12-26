// Сборка и проверка сценария «До рассвета». Запуск через beng12.ps1 из корня проекта.
#include <algorithm>
#include "../editor/beng12_zones.h"
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <vector>
using namespace std;

using Command = vector<string>;
using List = vector<Command>;
struct Rule {
    string name;
    List conditions, actions;
    bool initial, repeat;
};
map<string,int> ids;
vector<Rule> rules;
set<string> variables;
string unit(string code){return "beng12_"+code;}
string zone(string code){return "bg12_"+code;}
Command after(int seconds){return {"c_triggerTimeOut",to_string(seconds)};}
Command check(string key,int value=1,string op="equal"){
    variables.insert(key);
    return {"c_variableOperations",key,op,to_string(value)};
}
Command setVar(string key,int value=1,string op="set"){
    variables.insert(key);
    return {"a_setVariable",key,op,to_string(value)};
}
Command phase(int p){return check("phase",p);}
Command inside(string who,string where,bool yes=true){
    return {"c_unitInZone",zone(where),unit(who),yes?"normal":"invert"};
}
Command team(string who,string where,bool yes=true){
    return {"c_teamInZone",zone(where),who,yes?"normal":"invert"};
}
Command dead(string who,bool yes=true){return {"c_killedUnit",unit(who),yes?"normal":"invert"};}
Command aboard(string who,string car){return {"c_unitLoadToTransport",unit(who),unit(car)};}
Command foot(string who){return check("riding_"+who,0);}
Command toggle(string key,bool on=true){return {"a_switchTriggerState",on?"activate":"deactivate",key};}
Command msg(string key){return {"a_showMessage",unit(key)};}
Command radio(){return {"a_playSound","radio\\beng12"};}
Command logEvent(string key){return {"a_placeLogMessage","wto beng12 "+key};}
Command mark(string where,string icon="usa"){
    return {"a_showZoneIcon","ui\\pictures\\trigger_pic\\"+icon+"_flag",zone(where),unit("flag_"+where)};
}
Command hide(string where){return {"a_hideZoneIcon",zone(where)};}
Command spawn(string who,string type,string proto,string where,string side="royal_family"){
    return {"a_spawnUnitToZone",unit(who),type,proto,zone(where),side,"none","prm=?"};
}
Command moveTo(string who,string where){return {"a_moveUnitToZone",unit(who),zone(where)};}
Command take(string who){return {"a_changeUnitTeam","usa",unit(who)};}
Command stop(string who){return {"a_stopUnit",unit(who)};}
Command waitFor(int n){return {"a_waitTime",to_string(n)};}
Rule& getRule(const string& key){return rules.at(ids.at(key)-100);}
vector<pair<string,string>> pending;
void add(string key,List tests,List actions,string from="",bool repeat=false){
    if(!ids.emplace(key,100+int(rules.size())).second)throw runtime_error("duplicate "+key);
    rules.push_back({key,tests,actions,from.empty(),repeat});
    if(!from.empty()&&from!="-"){
        if(ids.count(from))getRule(from).actions.push_back(toggle(key));
        else pending.emplace_back(from,key);
    }
}
void event(string key,List tests,List actions,string from=""){
    actions.insert(actions.begin(),logEvent(key));
    add(key,tests,actions,from);
}
void timer(string key,string from,int seconds,List actions,List tests={}){
    // Условия, ставшие истинными до истечения таймера, могут запоминаться.
    // Проверяем состояние мира только после окончания отдельного таймера.
    if(tests.empty())event(key,{after(seconds)},actions,from);
    else{
        add(key+"_due",{after(seconds)},{toggle(key)},from);
        event(key,tests,actions,"-");
    }
}
// События с диалогом используют паузу как в missionN2. Приказы, привязанные
// к концу разговора, активируются после a_unpauseCutScene.
bool rehearsalMode=false;
void talk(string key,List tests,List actions,string from="",string line=""){
    if(line.empty())line=key;
    actions.push_back(radio());
    if(rehearsalMode)actions.push_back(msg(line));
    else actions.insert(actions.end(),{{"a_pauseCutScene"},{"a_showDialog",unit(line)},{"a_unpauseCutScene"}});
    event(key,tests,actions,from);
}
const string gun="car_toyota_gun",rifles="ar_mojahed_pk",rpg="ar_mojahed_rpg_squad_01";
const string delta="us_delta_sniper_01__c40__m1__tus_delta_sniper_m16lcu__m2__tus_delta_sniper_m16lcu";

string deltaPost();
void rescue(){
    List start={setVar("phase",1),{"a_stopGroup","beng12_m"},{"a_enterBuildingUnit","beng12_m","bg12_house_b"},
        {"a_stopGroup",unit("d")},{"a_enterBuildingUnit",unit("d"),deltaPost()},
        {"a_setCameraForZone","startpoint","480","28","310"},mark("c1"),radio(),msg("call")};
    for(int i=1;i<=4;i++){
        string n=to_string(i);
        start.push_back({"a_enterBuildingUnit",unit("staff"+n),zone("house_a"+n)});
    }
    // Как в a3_region, захват зоны определяет цвет, активация показывает
    // стрелку на асфальте. Зоны финальной колонны остаются выключенными.
    List hideRoute;
    for(const auto& [key,area]:beng::areas)if(key.find("GUIDE")==0){
        string id=beng::areaName(key);
        start.push_back({"a_setZonesCapture",id,"player"});
        start.push_back({"a_switchZoneState","activate",id});
        hideRoute.push_back({"a_switchZoneState","deactivate",id});
    }
    event("start",{after(0)},start);
    talk("center",{team("usa","center")},{},"start");
    // Условия переменных движок запоминает. На посадке отсекаем пешие
    // проверки до спешивания. У экипажа проверяем сам автомобиль.
    vector<string> travelers={"a","b1","m"};
    for(int i=1;i<=10;i++)travelers.push_back("v"+to_string(i));
    for(auto& who:travelers){
        bool car=who[0]=='v';
        List alive={dead(who,false)};
        if(car)alive.push_back({"c_unitTeam",unit(who),"usa","normal"});
        else{
            string flag="riding_"+who,tick="tick_"+who;
            add(tick,{after(1),check(flag,0,"greater")},{toggle(tick,false),setVar(flag,1,"decrease"),toggle(tick)},"",true);
            for(int i=1;i<=10;++i){
                string v="v"+to_string(i);
                add("ride_"+who+"_"+v,{check(flag,2,"less"),aboard(who,v)},{setVar(flag,2)},"",true);
            }
            alive.push_back(foot(who));
        }
        auto at=[&](string z,bool in=true){List t=alive;t.push_back(inside(who,z,in));return t;};
        auto leaving=[&](string key,string area,string target,string from,List tests){
            string name=key+"_"+who,confirm=name+"_confirm",cancel=name+"_cancel";
            List out={logEvent(name),setVar(target)};
            if(car){add(name,tests,out,from);return;}
            // Пока отряд садится в машину, он пропадает из всех зон.
            // Требуем координаты в городе и три секунды вне двора.
            tests.push_back(inside(who,"town"));
            add(name,tests,{toggle(name,false),toggle(cancel),toggle(confirm)},from,true);
            add(cancel,{inside(who,area)},{toggle(cancel,false),toggle(confirm,false),toggle(name)},"-",true);
            tests.push_back(after(3));
            out.push_back(toggle(cancel,false));out.push_back(toggle(confirm,false));
            add(confirm,tests,out,"-",true);
        };
        if(who!="m"&&who!="v3"&&who!="v8"&&who!="v9"&&who!="v10"){
            leaving("left","base","road","start",at("base",false));
            if(!car)add("meet_"+who,at("inside"),{setVar("contact")},"road");
        }
        // Только съездивший в резиденцию может вызвать подкрепление.
        add("visited_"+who,at("villa"),{setVar("visited_"+who)},"road");
        auto away=at("villa",false);
        away.push_back(check("visited_"+who));
        leaving("away","villa","departure","retreat",away);
        auto home=at("base");
        home.push_back(check("visited_"+who));
        add("back_"+who,home,{logEvent("back_"+who),setVar("home")},"departure");
        if(!car){
            string up="seated_"+who,down="exited_"+who;
            List reset={toggle(up,false),toggle(down)},restart={toggle(down,false),toggle(up)};
            for(string key:{"left_","meet_","visited_","away_","back_"}){
                if(!ids.count(key+who))continue;
                auto& r=getRule(key+who);
                // Переоткрытие не должно разрешать событие раньше его этапа.
                if(key=="meet_"||key=="visited_")r.conditions.push_back(check("road"));
                if(key=="away_")r.conditions.push_back(check("withdraw"));
                if(key=="back_")r.conditions.push_back(check("departure"));
                reset.push_back(toggle(key+who,false));
                if(key=="left_"||key=="away_"){
                    reset.push_back(toggle(key+who+"_cancel",false));
                    reset.push_back(toggle(key+who+"_confirm",false));
                }
                restart.push_back(toggle(key+who,false));restart.push_back(toggle(key+who));
            }
            add(up,{check("riding_"+who,0,"greater")},reset,"",true);
            add(down,{foot(who)},restart,"-",true);
        }
    }
    talk("road",{check("road")},{setVar("phase",2)},"start");
    event("smoke",{team("usa","approach")},{
        hide("c1"),mark("meet"),{"a_smoke","light_sg",zone("smoke")},
        spawn("wreck","car","car_fiat","wreck","abandoned")
    },"road");
    timer("fire","smoke",1,{{"a_killUnit",unit("wreck")}});
    talk("contact",{check("contact")},{
        setVar("phase",3),toggle("smoke",false),toggle("lost0",false),take("m"),hide("meet"),hide("c1"),
        {"a_changeUnitBehavior",unit("m"),"normal"}
    },"road");
    auto& found=getRule("contact").actions;
    found.insert(found.end(),hideRoute.begin(),hideRoute.end());
    talk("departure",{check("departure")},{setVar("phase",4)},"retreat");
    talk("home_all",{check("home")},{setVar("phase",5),
        {"a_changeUnitTeam","royal_family",unit("d")},moveTo("d","gate")},"departure");
    // Если проезд занят транспортом игрока, снайперы передаются у ворот.
    add("d_arrived",{inside("d","gate")},{setVar("reinforcement")},"home_all");
    event("d_stuck",{after(30)},{setVar("reinforcement")},"home_all");
    event("ready",{check("reinforcement"),dead("d",false)},{
        toggle("lost1",false),toggle("d_lost",false),take("d"),setVar("ready"),msg("ready")
    },"home_all");
    event("d_lost",{dead("d")},{toggle("ready",false),setVar("ready"),msg("d_lost")},"home_all");
    add("d_retry",{after(15)},{toggle("d_retry",false),moveTo("d","gate"),toggle("d_retry")},"home_all",true);
    for(string end:{"ready","d_lost"})for(string k:{"d_retry","d_stuck","d_arrived"})
        getRule(end).actions.push_back(toggle(k,false));
    add("defend",{check("ready")},{}, "home_all");
}
#include "beng12_garrisons.hpp"
#include "beng12_windows.hpp"
string xml(){
    ostringstream out;
    out<<"<Root>\n";
    for(auto& name:variables)out<<"    <Variable name=\""<<name<<"\" type=\"int\" default=\"0\" />\n";
    int guid=max(2000,100+int(rules.size()));
    auto write=[&](string type,const List& list){
        for(auto cmd:list){
            if(cmd[0]=="a_switchTriggerState")cmd[2]=to_string(ids.at(cmd[2]));
            out<<"        <"<<type<<" guid=\""<<guid++<<"\"><Name>"<<cmd[0]<<"</Name>";
            for(size_t j=1;j<cmd.size();j++)out<<"<Param>"<<cmd[j]<<"</Param>";
            out<<"</"<<type<<">\n";
        }
    };
    for(auto& r:rules){
        out<<"    <Trigger any=\"0\" active=\""<<r.initial<<"\" cutsceneActive=\"0\" guid=\""<<ids.at(r.name)<<"\">\n"
           <<"        <Name>beng12_"<<r.name<<"</Name>\n        <ExecNumber>"<<(!r.repeat)<<"</ExecNumber>\n";
        write("Condition",r.conditions);
        write("Action",r.actions);
        out<<"    </Trigger>\n";
    }
    out<<"</Root>\n";
    return out.str();
}
string read(string path){
    ifstream in(path);
    if(!in)throw runtime_error(path);
    return string(istreambuf_iterator<char>(in),{});
}
#include "beng12_flow.hpp"
#include "beng12_radio.hpp"
#ifdef WTO_BENG12_REHEARSAL
#include "beng12_orders.hpp"
#else
int main(int argc,char** argv){
    try{
        scenario();
        string file="basis/spawns/beng12.triggers",output=xml();
        bool write=argc==2&&string(argv[1])=="--write";
        radioSound(write);
        if(write){
            ofstream out(file,ios::binary);
            if(!(out<<output))throw runtime_error(file);
        }
        if(read(file)!=output)throw runtime_error("run beng12.ps1 -Write");
        cout<<rules.size()<<" triggers, "<<variables.size()<<" variables\n";
        testMission();
        testGarrisons();
        testReferences();
    }catch(const exception& e){cerr<<e.what()<<"\n";return 1;}
}
#endif
