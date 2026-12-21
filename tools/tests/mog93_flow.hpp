#pragma once
#include "../editor/mog93_io.h"
namespace mog {
struct Mission {
    map<int,const Node*> triggers;
    set<int> on;
    map<string,int> vars;
    vector<Strings> effects;
    set<string> dead;
    Mission(const Node& doc){
        for(auto& n:doc.children){
            if(n.name=="Trigger"){
                int id=stoi(n.attr("guid"));triggers[id]=&n;
                if(n.attr("active")=="1")on.insert(id);
            }else if(n.name=="Variable")vars[n.attr("name")]=stoi(n.attr("default"));
        }
    }
    bool has(Strings c)const{return find(effects.begin(),effects.end(),c)!=effects.end();}
    void fire(int key,Strings events={},bool blocked=false){
        auto& t=*triggers.at(key);
        auto event=[&](string v){return find(events.begin(),events.end(),v)!=events.end();};
        auto test=[&](Strings a)->bool{
            string op=a.at(0),who=a.at(1);
            if(op=="c_variableOperations"){REQUIRE(a.at(2)=="equal");return vars.at(who)==stoi(a.at(3));}
            if(op=="c_killedUnit")return bool(dead.count(who))==(a.at(2)=="normal");
            if(op=="c_teamInZone"||op=="c_unitInZone")return event(who+" "+a.at(2))==(a.at(3)=="normal");
            if(op=="c_unitLoadToTransport")return event(who+" "+a.at(2));
            if(op=="c_showDialogEnd")return has({"a_showDialog",who});
            if(op=="c_triggerTimeOut")return stoi(who)==0||event(who);
            throw runtime_error(op);
        };
        bool any=t.attr("any")=="1",ready=!any;
        for(auto& c:t.children)if(c.name=="Condition")ready=any?(ready||test(c.cmd())):(ready&&test(c.cmd()));
        if((ready&&on.count(key))==blocked)throw runtime_error("Wrong state "+to_string(key));
        if(blocked)return;
        on.erase(key);
        for(auto& c:t.children)if(c.name=="Action"){
            auto a=c.cmd();effects.push_back(a);
            if(a[0]=="a_switchTriggerState"){
                int id=stoi(a.at(2));if(a.at(1)=="activate")on.insert(id);else on.erase(id);
            }
            if(a[0]=="a_setVariable"){
                REQUIRE(a.at(2)=="set"||a.at(2)=="increase");
                auto& v=vars.at(a.at(1));v=stoi(a.at(3))+(a[2]=="increase"?v:0);
            }
            if(a[0]=="a_killUnit")dead.insert(a.at(1));
        }
    }
};
inline void flow(const Node& doc){
    Mission start(doc);
    auto run=[&](int i,Strings e={},bool b=false){start.fire(i,e,b);};
    run(100);run(101);run(103,{"mog102_lz hawk61"});run(105,{},true);run(104,{"mog111_lz2 hawk64"});
    run(105);run(205);run(107,{"mog103_hotel eversmann"},true);
    Strings hotel{"mog103_hotel eversmann","mog103_hotel blackburn"};
    run(107,hotel);run(207);run(120,{"mog120_k4 mcknight"});run(121,{"mog103_hotel medevac"});
    run(124,hotel,true);run(122,{"mog103_hotel prisonbus"});run(124,hotel);
    run(108,{"mog104_super61 hawk61"});run(208);run(139);
    for(auto& [loss,key]:map<string,int>{{"medevac",126},{"eversmann",125},{"detained1",130}}){
        auto m=start;m.dead.insert(loss);m.fire(key);REQUIRE(m.has({"a_endMission","failed"}));
    }
    for(bool optional:{false,true}){
        auto m=start;
        auto f=[&](int i,Strings e={},bool b=false){m.fire(i,e,b);};
        f(131,{"16"});
        if(optional){m.dead.insert("forgotten");f(135);}else f(134,{"mog118_mg usa"});
        f(129,{"mog119_cross usa","mog119_cross terrorists"},true);f(129,{"mog119_cross usa"});
        f(146,{},true);f(140,{"detained1 prisonbus"});f(143,{"45"},true);
        if(optional)f(144,{"45"});
        f(141,{"detained2 prisonbus"},optional);f(146,{},true);f(142,{"assault prisonbus"});f(146);
        f(133,{"mog119_cross prisonbus"});f(138,{"mog106_convoy prisonbus"});
        f(109,{"mog104_super61 eversmann"});f(111,{"mog105_super64 hawk64"});f(211);
        if(optional){m.dead.insert("shughart");f(137);}else f(136,{"mog105_super64 usa"});
        f(112);f(113,{"mog104_super61 usa"});f(213);f(114,{"mog107_stadium rescue"},true);
        f(127,{"blackburn mcknight"},true);f(127,{"blackburn medevac"});f(132,{"mog100_base medevac"});
        f(128,{"mog100_base medevac","mog100_base blackburn"});f(114,{"mog107_stadium rescue"});f(214);
        set<string> forbidden{"mcknight","rear","transport","prisonbus","hawk61","hawk64","hawk62","hawk68"};
        int ends=0;
        for(auto& a:m.effects){
            if(a[0]=="a_endMission"){++ends;REQUIRE(a.at(1)=="victory");}
            REQUIRE(!(a[0]=="a_changeUnitTeam"&&a.at(1)=="usa"&&forbidden.count(a.at(2))));
        }
        REQUIRE(ends==1);
    }
    puts("mog93: 5 event sequences OK");
    int order[]={0,1,2,3};
    Strings riders{"detained1","detained2","assault"};
    do{
        for(int mask=0;mask<8;++mask){
            auto m=start;
            for(int p:order){
                m.fire(146,{},true);
                if(p==3){m.fire(129,{"mog119_cross usa"});continue;}
                bool timeout=mask&(1<<p);
                for(bool blocked:{false,true}){
                    bool alt=timeout!=blocked;
                    m.fire((alt?143:140)+p,{alt?"45":riders[p]+" prisonbus"},blocked);
                }
            }
            m.fire(146);m.fire(146,{},true);REQUIRE(m.vars.at("departed")==1);
        }
    }while(next_permutation(begin(order),end(order)));
    puts("mog93: 192 boarding sequences OK");
}
}
