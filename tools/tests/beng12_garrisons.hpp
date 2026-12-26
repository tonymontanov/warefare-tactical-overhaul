#pragma once
#include <cctype>
#include <cmath>
#include "../editor/beng12_zones.h"

namespace district {
struct House {const char* name; int x,y,seats;};
const House buildings[]={
#include "../editor/beng12_houses.inc"
};
double range(const House& p,const string& name){
    auto b=beng::areas.at(name);
    return hypot(p.x-b.x,p.y-b.y);
}
// Расстояние от дома до ближайшего участка конкретного маршрута.
double road(const House& p,const vector<beng::Area>& path){
    double best=1e6;
    for(size_t i=1;i<path.size();++i){
        auto a=path[i-1],b=path[i];
        double x=b.x-a.x,y=b.y-a.y;
        double t=clamp(((p.x-a.x)*x+(p.y-a.y)*y)/(x*x+y*y),0.,1.);
        best=min(best,hypot(p.x-a.x-x*t,p.y-a.y-y*t));
    }
    return best;
}
// Граница проходит по осям улиц. Учитываем ещё и запас от окон
// домов с противоположной стороны, включая срез на юго-востоке.
double villaBlock(const House& p){
    static const vector<beng::Area> edge{
        {100,268,0},{217,233,0},{370,191,0},{484,151,0},{529,335,0},
        {425,414,0},{262,458,0},{110,502,0},{100,268,0}
    };
    bool inside=false;
    for(size_t i=1;i<edge.size();++i){
        auto a=edge[i-1],b=edge[i];
        if((a.y>p.y)!=(b.y>p.y)&&p.x<a.x+(b.x-a.x)*double(p.y-a.y)/(b.y-a.y))
            inside=!inside;
    }
    return inside?0:road(p,edge);
}
// Делим застройку на кварталы только при расчёте её плотности.
// В игровой карте ячейки этой сетки не нужны.
pair<int,int> cell(const House& p){return {(p.x-76)/52,(p.y-76)/52};}
}

// Вызов a_spawnUnitToZone не задаёт опыт. До возвращения игрока
// нейтральная пара снайперов ждёт в здании за дорогой, вне штаба.
string deltaPost(){
    double best=45;
    string name;
    for(const auto& h:district::buildings)if(h.y>=680&&h.seats>=2){
        double d=district::range(h,"D_STEP");
        if(d<best){best=d;name=h.name;}
    }
    if(name.empty())throw runtime_error("No staging house for Delta");
    return name;
}

void populate(){
    using namespace district;
    // Гарнизоны держатся в стороне от пути через запад. Посты у ворот
    // и на дорогах задаются отдельно в city().
    map<pair<string,string>,List> blocks;
    map<pair<int,int>,int> density;
    int i=0,center=0;
    for(auto& h:buildings){
        string id="post_"+to_string(++i);
        if(villaBlock(h)<52||range(h,"BASE")<132||road(h,beng::evacuation)<125)continue;
        bool late=road(h,beng::outbound)<150;
        if(late&&(h.x<500||h.y>550))continue;
        string proto="ar_infantry_small_01";
        // Опорный пункт открывается только при заезде на внутренний перекрёсток.
        bool stronghold=!late&&range(h,"CENTER")<70;
        if(stronghold&&(range(h,"CENTER")>beng::areas.at("CENTER").r||h.seats<7||center==3))continue;
        string where=late?(range(h,"HILLS")<range(h,"DOCKS")?"hills":"docks"):"center";
        auto& actions=blocks[{late?"contact":"road",where}];
        if(stronghold){
            proto=center++==1?"ar_commando_01":"ar_mercenary_01";
        }else{
            if(density[cell(h)]++>=(late?2:1))continue;
            if(late&&road(h,beng::evacuation)>210&&h.seats>=6&&i%4==0)proto=rpg;
            else if(late&&i%3==0)proto=rifles;
        }
        actions.push_back(spawn(id,"squad",proto,"n04","terrorists"));
        actions.push_back({"a_enterBuildingUnit",unit(id),h.name});
        actions.push_back({"a_changeUnitBehavior",unit(id),"defensive"});
    }
    for(auto& [key,actions]:blocks){
        auto& [stage,where]=key;
        add("houses_"+stage+"_"+where,{team("usa",where)},actions,stage);
    }
}

void testGarrisons(){
    using namespace district;
    map<string,House> houses;
    for(auto& h:buildings)houses.emplace(h.name,h);
    map<string,string> expected={{zone("house_b"),unit("m")},{deltaPost(),unit("d")}};
    for(int i=1;i<=4;++i)expected.emplace(zone("house_a"+to_string(i)),unit("staff"+to_string(i)));
    for(int k:{2,3})expected.emplace(zone("house_post"+to_string(k)),unit("picket"+to_string(k-1)));
    set<string> occupied;
    int rpgTeams=0,late=0,center=0;
    double out=1e6,back=1e6;
    for(auto& r:rules){
        map<string,string> enemy;
        for(auto& a:r.actions){
            if(a[0]=="a_spawnUnitToZone"||a[0]=="a_spawnGroupToZone"){
                if(a[3]=="tank_bmp1_base"||a[3].find("us_pmc")==0)
                    throw runtime_error("Unexpected reinforcements "+a[1]);
                if(a[5]=="terrorists")enemy[a[1]]=a[3];
                if(r.name=="ambush"){
                    string k=a.at(4).substr(5);
                    for(char& c:k)c=char(toupper(c));
                    auto q=beng::areas.at(k);
                    House post{"",q.x,q.y,0};
                    if(road(post,beng::evacuation)-q.r<200||range(post,"MEET")<200)
                        throw runtime_error("Unsafe roadblock "+k);
                }
            }
            if(a[0]!="a_enterBuildingUnit")continue;
            if(expected.count(a[2])&&expected.at(a[2])==a[1]){expected.erase(a[2]);continue;}
            if(!houses.count(a[2])||!occupied.insert(a[2]).second||!enemy.count(a[1]))
                throw runtime_error("Unexpected garrison "+a[2]);
            auto& h=houses.at(a[2]);
            double e=road(h,beng::outbound),w=road(h,beng::evacuation);
            bool arrival=r.name.find("houses_contact_")==0;
            auto proto=enemy.at(a[1]);
            if(!arrival)out=min(out,e);
            back=min(back,w);
            late+=arrival;
            rpgTeams+=proto==rpg;
            bool stronghold=proto=="ar_mercenary_01"||proto=="ar_commando_01";
            if(stronghold&&r.conditions!=List{team("usa","center")})
                throw runtime_error("Wrong activation zone "+a[2]);
            center+=stronghold;
            int seats=stronghold?7:proto==rpg?6:3;
            if(h.seats<seats||villaBlock(h)<52||range(h,"BASE")<132||(!arrival&&e<150)||
               w<125||(proto==rpg&&(!arrival||w<210)))throw runtime_error("Unsafe garrison "+a[2]);
        }
    }
    if(!expected.empty()||rpgTeams<6||late<40||center!=3)throw runtime_error("Missing garrisons");
    cout<<occupied.size()<<" hostile houses, "<<late<<" east on return including "<<rpgTeams
        <<" RPG squads, "<<center<<" at center, min route distances "<<out<<"/"<<back<<" m\n";
}
