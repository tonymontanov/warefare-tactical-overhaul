#pragma once
#include "mog93_builder.h"
namespace mog::builder {
inline void Builder::check(const vector<Record>& records){
    set<int> ids,poles;map<int,Point> points;map<string,Point> names,buildings;
    Strings grass;int objects=0,fences=0;
    for(auto& d:records){
        if(d.kind=="$grass")grass.push_back(d.str("spawn_name"));
        if(has(d,"entity_id"))REQUIRE(ids.insert(d.num("entity_id")).second);
        if(d.kind=="$spline_point")points[d.num("entity_id")]=d.xy();
        if(d.kind=="trigger_zones")names[d.str("name")]=d.xy();
        if(d.kind=="buildings"){
            poles.insert(d.num("entity_id"));objects+=facade(d.sys).covers;
            if(!opt(d,"name").empty())buildings[d.str("name")]=d.xy();
        }
    }
    REQUIRE(grass==Strings{"spawns\\mog93.spawn"});
    REQUIRE(dist(names.at("mog104_super61"),names.at("mog107_stadium"))>400);
    for(auto& d:records){
        for(auto& i:words(opt(d,"points_id")))REQUIRE(points.count(stoi(i)));
        if(d.kind=="$power_line")for(auto k:{"power_line_link_id1","power_line_link_id2"})REQUIRE(poles.count(d.num(k)));
        for(auto k:{"passblock_link_id1","passblock_link_id2","fence_link_id1","fence_link_id2"})if(has(d,k))REQUIRE(points.count(d.num(k)));
        if(d.kind=="$passblock"){
            auto [x,y]=points.at(d.num("passblock_link_id1"));auto [u,v]=points.at(d.num("passblock_link_id2"));
            int n=int(ceil(hypot(x-u,y-v)));
            for(int i=0;i<=n;i++){
                double t=double(i)/max(1,n),a=x+(u-x)*t,b=y+(v-y)*t;
                REQUIRE(!(243<a&&a<684&&255<b&&b<902));
                REQUIRE(!(345<a&&a<669&&154<b&&b<=255));
            }
        }
        if(d.kind=="$fence"){
            double len=dist(points.at(d.num("fence_link_id1")),points.at(d.num("fence_link_id2")));
            int n=0;double width=1e9;istringstream variants(d.str("fence_name"));
            for(string m;getline(variants,m,';');){
                auto& f=facade(m);REQUIRE(f.width>0);width=min(width,f.width);n=max(n,f.covers);
            }
            REQUIRE(width<1e9);fences+=int(ceil(len/width))*n;
        }
    }
    set<string> expected,references;
    REQUIRE(names.size()==zones.size());
    map<string,string> landings{{"mog102_lz","mog114_roof"},{"mog111_lz2","mog115_roof"},{"mog103_hotel","mog112_olympic"}};
    for(auto& q:zones){
        REQUIRE(names.count(q.name));if(q.name!="startpoint")expected.insert(q.name);
        if(landings.count(q.name))REQUIRE(dist(names.at(q.name),buildings.at(landings.at(q.name)))<q.r);
    }
    for(auto& p:buildings)expected.insert(p.first);
    function<void(const Node&)> visit=[&](auto& n){
        if(n.name=="Param"){
            istringstream args(n.text);
            for(string s;getline(args,s,',');){
                s.erase(0,s.find_first_not_of(" \n\r\t"));s.erase(s.find_last_not_of(" \n\r\t")+1);
                if(starts(s,{"mog1"}))references.insert(s);
            }
        }
        for(auto& c:n.children)visit(c);
    };
    visit(xml("basis/spawns/mog93.triggers"));REQUIRE(expected==references);
    cout<<records.size()<<" records, "<<ids.size()<<" unique IDs, "<<names.size()<<" zones\n";
    cout<<"cover estimate: "<<objects<<" + "<<fences<<" = "<<objects+fences<<" / 32768\n";
    REQUIRE(objects+fences<=28000);
}
}
