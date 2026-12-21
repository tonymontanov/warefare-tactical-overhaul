#pragma once
#include "mog93_city.h"
namespace mog::builder {
inline map<string,Strings> roster(string name){
    auto doc=xml("basis/scripts/species/"+name+".xml");map<string,Strings> roster;
    function<void(const Node&)> visit=[&](auto& n){
        if(n.name=="Row"){
            int column=0;string key;Strings members;
            for(auto& cell:n.children)if(cell.name=="Cell"){
                column=stoi(cell.attr("Index",to_string(column+1)));if(column>13)break;
                auto s=cell.child("Data");
                if(column==1)key=s;
                else if(!s.empty())members.push_back(s.substr(0,s.find(':')));
            }
            if(!key.empty())roster[key]=members;
        }else for(auto& child:n.children)visit(child);
    };
    visit(doc);return roster;
}
inline void Builder::squads(){
    auto prototypes=roster("squads"),humans=roster("humans");
    auto add=[&](string proto,string name,int x,int y,string team){
        auto& members=prototypes.at(proto);int sid=id++;REQUIRE(sid>=100&&!members.empty());
        int i=0;
        for(auto& member:members){
            REQUIRE(humans.count(member));
            int dx=members.size()>1?(i%3-1)*2:0,dy=i/3*2;i++;
            Item h;h["script_id"]="scripts/species/humans.txt#"+member;h["position"]=pos(x+dx,y+dy);
            h["is_passable"]="true";h["orientation"]=squad["orientation"];h["squad_id"]=sid;h["team"]=team;push(h);
        }
        auto d=squad;d["script_id"]="scripts/species/squads.txt#"+proto;d["position"]=pos(x,y);
        d["trailer_link_id"]=0;d["squad_id"]=sid;d["team"]=team;d["name"]=name;
        d["group_name"]="";d["level"]=6;d["reserve"]="none";push(d);
    };
    add("mog93_delta","assault",339,338,"royal_family");
    add("mog93_gordon","gordon",547,482,"abandoned");
    add("mog93_shughart","shughart",595,498,"abandoned");
}
inline void Builder::build(){
    REQUIRE(get<unsigned>(terrain,0)==1024&&get<unsigned>(terrain,4)==1024);
    vector<pair<Item,Record>> ports,ambient;
    for(string map:{"mission_airport","missionN2","region1","mission11a"}){
        auto b=load("basis/spawns/"+map+".spawn");
        for(auto& r:Dta{b}.parse()){
            auto texture=opt(r,"texture"),name=opt(r,"name"),f=opt(r,"fence_name");
            auto copy=[&]{return Item::copy(b,r);};
            auto first=[&](Item& out){if(out.fields.empty())out=copy();};
            if((map!="mission11a"||has(r,"main_building"))&&r.kind=="buildings"&&
               !has(r,"group_id")&&!has(r,"has_crew")&&!has(r,"health"))models[r.sys]=copy();
            if(map=="mission_airport"&&texture=="decals/vertal0")first(pad);
            if(map=="missionN2"&&r.kind=="squads"&&has(r,"level")&&r.num("level")==6&&starts(r.sys,{"us_delta_01"}))first(squad);
            if(map!="region1")continue;
            if(r.kind=="landscapes"){auto d=copy();d["script_id"]="scripts/species/landscapes.txt#mog93";push(d);}
            if(r.kind=="$water"||r.kind=="$bloom"||r.kind=="$setpool"){
                data.insert(data.end(),b.begin()+r.begin,b.begin()+r.end);count++;
            }
            if(r.kind=="$grass"){auto d=copy();d["spawn_name"]="spawns\\mog93.spawn";push(d);}
            if(r.kind=="$spline_point")first(anchor);
            if(r.kind=="$passblock")first(link);
            if(r.kind=="$power_line")first(wire);
            if(name=="startpoint")first(circle);
            if(starts(texture,{"roads/roads/"}))first(roads[texture.substr(12,texture.find('/',12)-12)]);
            if(starts(f,{"zab_der_set_01_"}))first(wood);
            if(starts(f,{"zab_beton_set_03_"}))first(cement);
            if(opt(r,"road_type")=="footway")first(border);
            if(r.kind=="buildings"&&starts(r.sys,{"port_","kran_port","ar_mayak"}))ports.emplace_back(copy(),r);
            if(r.kind=="$pointsound"&&!name.empty()){
                sounds[name]=copy();
                if(starts(name,{"wind\\","birds\\","insects\\","natural\\","water\\"}))ambient.emplace_back(copy(),r);
            }
        }
    }
    for(auto t:{&anchor,&link,&circle,&pad,&wood,&cement,&border,&wire,&squad})REQUIRE(!t->fields.empty());
    int last=0;
    for(int i=0;i<=1024;i+=8){
        int y=min(i,1023),x=720;while(x<1000&&z(x,y)>12.02)x++;
        REQUIRE(x<1000);int ref=point({x-2,y});
        if(last){auto d=link;d["passblock_link_id1"]=last;d["passblock_link_id2"]=ref;push(d);}
        last=ref;
    }
    for(auto& q:zones){
        auto d=circle;d["name"]=q.name;d["position"]=pos(q.x,q.y);d["team"]="usa";d["radius"]=q.r;push(d);
    }
    avenues();
    road("2road_set_01",{{680,15},{680,35},{680,275},{680,300}});
    for(int y=50;y<270;y+=15)decal("parking_line_decal_01",680,y,1.2,1.8,90);
    for(int y:{30,284})for(int off:{-6,-4,-2,2,4,6})decal("parking_line_decal_01",680+off,y,1.6,3.2,90);
    for(int y:{90,130,170,210}){auto d=pad;d["position"]=pos(640,y);push(d);}
    place("airport_visor",637,260);place("airport_radar_03",618,231);place("airport_radar_02",638,52);
    for(int y:{56,258})place("us_mil_hangar_02",595,y,90);
    for(int y:{85,100,115,130,164,179,194,209}){
        place("us_mil_tent_01",594,y,90);place("us_crate_01",601,y+3);
        place("us_crate_02",601,y+5);place("us_pm_barrier",581,y);
    }
    for(int y=75;y<235;y+=13)if(y<=135||y>=160)place("us_mil_container_02",613,y,90);
    for(int y:{70,111,150,191,230})for(int x:{622,658})place("com_street_lamp03",x,y);
    place("ar_house_city_15",340,322,198,"mog112_olympic");
    place("ar_house_city_01",central(52,-122),18,"mog114_roof");
    place("ar_house_city_02",central(52,18),18,"mog115_roof");
    squads();
    // Торговые ряды Бакары и мечеть на National Street.
    for(int u=-62;u<=-20;u+=7)for(int v:{-59,-52,-28,-21}){
        auto p=central(u,v);if(dist(p,{340,322})<16)continue;
        place("ar_awning_0"+to_string(1+(u+v+125)%5),p,v<-40?108:-72);
        place("ar_marketplace_03",p,18);place("ar_marketplace_02",central(u,v+2),18);
        place(Strings{"ar_handcart_01","ar_vase_01","ar_basket_01"}[(u+63)%3],central(u+2,v),18);
    }
    for(int u:{-64,-14})for(int v:{-44,-34})place("tr_palm01_01",central(u,v));
    for(int u:{-57,-43,-32})place(u==-43?"tr_leafstree_03":"tr_leafstree_02",central(u,-14));
    Frame mosque{{333,523},18};place("ar_mechet_03",333,523,18);
    for(int u:{-13,13})for(double v:{-10.5,10.5})place("ar_mechet_03_tower",mosque(u,v),u>0?108:-72);
    for(auto& [d,r]:ports){
        d["entity_id"]=id++;d["tractor_link_id"]=0;d["trailer_link_id"]=0;
        if(!starts(r.sys,{"port_"}))d["position"]=pos(r.xy().first,r.xy().second);
        d.erase("name");push(d);
    }
    Rng rng(19931003);
    for(int x:{766,787,810,823})for(int y=632;y<732;y+=4)
        if(abs(y-698)>10&&rng.random()>.15)place(rng.choice({"container_red","container_yellow"}),x,y,180);
    decal("mog93_pitch",220,905,3.8,3.8);
    for(int x:{176,264})for(int y:{878,932})place("com_street_lamp04",x,y);
    for(int x=185;x<258;x+=4)for(int y:{880,883,926,929})if(abs(x-221)>5)place("com_bench03",x,y,y>900?180:0);
    for(int x:{180,260})for(int y=886;y<926;y+=8)place("us_pm_barrier",x,y,90);
    for(int x:{189,204,219}){
        place("us_mil_tent_02",x,841,-90);place("us_crate_02",x,848);place("us_mil_tent_01",x,820);
    }
    decal("mog93_un",205,830,2.4,2.4);
    for(int x:{181,198,213,230,255})place("tr_palm03_01",x,872);
    for(int y:{875,935})for(int x:{175,228})fence({x,y},{x+37,y},true);
    for(int x:{173,267})fence({x,876},{x,934},true);
    houses();decorate();
    for(auto& [d,r]:ambient){
        auto [x,y]=r.xy();d["entity_id"]=id++;d["position"]=xyz(x,y,max(z(x,y),12.02)+4);push(d);
    }
}
}
