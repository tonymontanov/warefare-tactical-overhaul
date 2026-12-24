#pragma once
#include "../editor/mog93_io.h"
#include "../editor/raster.h"
#include <iomanip>
namespace mog {
inline double distance(Point a,Point b){return hypot(a.first-b.first,a.second-b.second);}
inline void city(const vector<Record>& records){
    map<string,Point> zones;map<int,Point> points;set<string> kinds;
    int houses=0,roads=0;
    for(auto& r:records){
        if(r.kind=="trigger_zones")zones[r.str("name")]=r.xy();
        if(r.kind=="$spline_point")points[r.num("entity_id")]=r.xy();
        if(r.kind=="buildings"&&starts(r.sys,{"ar_house_city_","ar_chenini_house_","ar_oldbuilding_","ar_cafe_"})){
            kinds.insert(r.sys);++houses;
        }
    }
    auto dist=distance(zones.at("mog104_super61"),zones.at("mog107_stadium"));
    REQUIRE(dist>400 && houses>600 && kinds.size()>20);
    auto grass=load("basis/grassMaps/mog93.grass");
    REQUIRE(get<unsigned>(grass,0)==1030&&grass.size()==4+8*1030*1030);
    vector<Point> tufts;
    for(int i=0;i<1030*1030;++i)if(get<uint64_t>(grass,4+8*i)){
        REQUIRE(i%1030<1024&&i/1030<1024);tufts.emplace_back(i%1030,i/1030);
    }
    REQUIRE(!tufts.empty());
    raster::Image mask(1024,1024);auto& surface=mask.pixels;double nearest=1e9;
    auto segment=[&](Point a,Point b,int width,int value){
        double x=a.first,y=a.second,u=b.first-x,v=b.second-y,len=u*u+v*v;
        auto gap=[&](double tx,double ty){
            double t=len?clamp(((tx-x)*u+(ty-y)*v)/len,0.,1.):0.;
            return hypot(tx-x-t*u,ty-y-t*v);
        };
        if(value)for(auto [tx,ty]:tufts)nearest=min(nearest,gap(tx,ty));
        mask.line({a,b},value,width);
    };
    for(auto& r:records)if(r.kind=="$spline_decal"&&r.str("road_type")!="footway"){
        ++roads;auto tex=r.str("texture");int width=tex.find("/2road")!=string::npos?17:tex.find("offroad")!=string::npos?5:9;
        auto p=words(r.str("points_id"));REQUIRE(p.size()>=2);
        for(size_t i=1;i<p.size();++i)segment(points.at(stoi(p[i-1])),points.at(stoi(p[i])),width,1);
    }
    REQUIRE(nearest>=30);
    cout<<houses<<" urban buildings, "<<roads<<" roads, "<<tufts.size()<<" grass cells, nearest to road axis "<<fixed<<setprecision(1)<<nearest<<" m, stadium approach "<<dist<<" m\n";
    for(auto& r:records){
        if(r.kind=="$fence"||r.kind=="$passblock"){
            string key=r.kind.substr(1)+"_link_id";
            segment(points.at(r.num(key+"1")),points.at(r.num(key+"2")),4,0);
        }else if(r.kind=="buildings"){
            auto& m=r.sys;int width=starts(m,{"ar_house","ar_chenini","ar_mechet","ar_oldbuilding","ar_cafe"})?
                (starts(m,{"ar_oldbuilding","ar_mechet_03_tower"})?10:16):starts(m,{"car_","container_","us_mil_"})?8:3;
            auto [x,y]=r.xy();double radius=width*.5;
            mask.ellipse(x-radius,y-radius,x+radius,y+radius,0);
        }
    }
    const auto goals=words("mog120_k4 mog103_hotel mog119_cross mog104_super61 mog105_super64 mog107_stadium mog102_lz mog111_lz2");
    string missing;
    for(const auto& name:goals)if(!zones.count(name))missing+=" "+name;
    if(!zones.count("mog106_convoy"))missing+=" mog106_convoy";
    if(!missing.empty())throw runtime_error("Missing road test zones:"+missing);
    auto [x,y]=zones.at("mog106_convoy");
    vector<int> todo{int(nearbyint(y))*1024+int(nearbyint(x))};REQUIRE(surface.at(todo.front())==1);
    while(!todo.empty()){
        int i=todo.back();todo.pop_back();if(surface[i]!=1)continue;surface[i]=2;
        for(int j:{i-1,i+1,i-1024,i+1024})if(j>=0&&j<1024*1024&&abs(j%1024-i%1024)<=1&&surface[j]==1)todo.push_back(j);
    }
    for(const auto& goal:goals){
        auto p=zones.at(goal);bool ok=false;
        for(int j=0;j<1024*1024;++j)if(surface[j]==2&&distance(p,{j%1024,j/1024})<=18){ok=true;break;}
        if(!ok)throw runtime_error("Unreachable "+goal);
    }
    puts("mog93 street connectivity OK");
}
}
