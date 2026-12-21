#pragma once
#include "mog93_builder.h"
#include "mog93_sizes.h"
namespace mog::builder {
// План по карте 3 из The U.S. Army in Somalia, 1992–1994. X направлен к югу.
inline void Builder::avenues(){
    string street="road_set_01",avenue="2road_set_01",lane="offroad_set_03";
    auto a=central,b=east;
    road(street,{{416,52}, {413,153}, a(0,-140), a(0,-70), a(0,0), a(0,70), a(0,140), a(0,210), b(0,140), b(0,280)});
    road(street,{{249,272}, a(-140,0), a(-140,70), {185,477}, {174,536}, {176,610}, {157,776}, {142,987}});
    road(street,{{553,262}, a(140,-70), a(140,0), a(140,140), a(140,210), b(140,140), b(140,280), b(140,440)});
    road(street,{{680,321}, {618,355}, a(210,0), a(210,70), a(210,210), b(210,140), b(210,280), b(210,440)});
    road(avenue,{{550,12}, {553,90}, {553,140}, {553,262}, {553,305}, {562,368}, a(210,0)});
    road(street,{{304,179}, {362,191}, a(0,-140), a(70,-140), {553,262}, {612,280}, {680,321}});
    road(lane,{{451,21}, {462,114}, {468,169}, a(70,-140)});
    road(lane,{{521,31}, {525,140}, {553,140}, {605,140}, {640,150}});
    road(avenue,{{184,298}, a(-140,0), a(-70,0), a(0,0), a(140,0), a(210,0), a(280,0), a(350,0), {773,482}});
    for(int v:{-70,70,140,210}){
        Path path;
        for(int u=v<0?-70:-140;u<=280;u+=70)path.push_back(a(u,v));
        if(v==70||v==140){path.push_back(a(350,v));path.push_back(a(420,v));}
        road(v==70||v==210?street:lane,path);
    }
    road(lane,{{282,234}, a(-70,-70), a(-70,0), a(-70,70), a(-70,140), a(-70,210), b(-70,140), b(-70,280)});
    road(lane,{a(70,-140), a(70,-70), a(70,0), a(70,70), a(70,140), a(70,210), b(70,140), b(70,280), b(70,450)});
    road(lane,{{620,285}, a(280,-70), a(280,0), a(280,70), a(280,140), a(280,210), b(280,140), b(280,280), b(280,420)});
    for(int v:{70,140,210,280,350,420}){
        Path path;
        for(int u=v>=350?70:-70;u<=350;u+=70)path.push_back(b(u,v));
        road(v==140||v==280?street:lane,path);
    }
    road(street,{b(0,280), {244,865}, {282,894}, {289,943}, {296,1002}});
    road(lane,{{175,828}, {180,846}, {210,857}, {244,865}});
    road(street,{{733,352}, {716,406}, a(350,0), a(350,70), a(350,140), a(350,210), b(350,140), b(350,280), b(350,410)});
    road(street,{{746,357}, {761,438}, a(420,70), a(420,140), {737,699}, {747,825}, {771,983}});
    road(street,{a(280,210), a(350,210), {677,683}, {736,697}, {801,698}});
    for(int v:{70,140,210,280})road(lane,{shore(-70,v),shore(0,v),shore(70,v),shore(140,v)});
    road(lane,{shore(0,0), shore(0,70), shore(0,140), shore(0,280)});
    road(lane,{shore(70,0), shore(70,70), shore(70,140), shore(70,280)});
}
struct Lot {
    double x,y,w,h,c,s;
    Lot(double x,double y,double w,double h,double angle=0):x(x),y(y),w(w),h(h),c(cos(rad(angle))),s(sin(rad(angle))){}
    bool overlaps(const Lot& b,double gap)const{
        double dx=b.x-x,dy=b.y-y,dot=abs(c*b.c+s*b.s),cross=abs(c*b.s-s*b.c);
        return abs(dx*c+dy*s)<w+gap+b.w*dot+b.h*cross &&
               abs(dx*s-dy*c)<h+gap+b.h*dot+b.w*cross &&
               abs(dx*b.c+dy*b.s)<b.w+gap+w*dot+h*cross &&
               abs(dx*b.s-dy*b.c)<b.h+gap+h*dot+w*cross;
    }
};
struct Lots {
    map<pair<int,int>,vector<pair<Lot,bool>>> cells;
    template<class F> bool visit(const Lot& r,F test){
        double dx=abs(r.c)*r.w+abs(r.s)*r.h+2,dy=abs(r.s)*r.w+abs(r.c)*r.h+2;
        for(int i=int(floor((r.x-dx)/32));i<=floor((r.x+dx)/32);i++)
            for(int j=int(floor((r.y-dy)/32));j<=floor((r.y+dy)/32);j++)
                if(!test(cells[{i,j}]))return false;
        return true;
    }
    void book(const Lot& r,bool access=false){visit(r,[&](auto& cell){cell.emplace_back(r,access);return true;});}
    bool clear(const Lot& r,double gap,bool door=false){
        return visit(r,[&](auto& cell){
            for(auto& [b,access]:cell)if(!(access&&door)&&r.overlaps(b,gap))return false;
            return true;
        });
    }
};
inline void Builder::houses(){
    Rng rng(19931003);map<string,Strings> urban;Strings low,variants,small;
    auto series=[](string m){return starts(m,{"ar_house_city_"})?m.substr(14,2):m;};
    for(auto& [m,d]:models)if(sizes.count(series(m))){
        if(starts(m,{"ar_house_city_"})&&std::count(m.begin(),m.end(),'_')<=4&&
            m.find_first_not_of("0123456789",m.rfind('_')+1)==string::npos)urban[series(m)].push_back(m);
        if(starts(m,{"ar_chenini_house_"}))low.push_back(m);
    }
    for(auto m:words("01 02 04 06 06 07 08 08 09 11 12 13 14 17"))if(urban.count(m))variants.push_back(m);
    for(auto m:words("ar_oldbuilding_01 ar_oldbuilding_05 ar_cafe_01 ar_shop_05"))if(models.count(m))small.push_back(m);
    REQUIRE(small.size()>=2);
    Lots lots;
    for(auto [a,b,c,d]:vector<array<double,4>>{{539,731,0,295},{166,276,854,940},{180,228,811,852},
            {745,878,591,759},{768,855,153,196},{813,866,553,598}})lots.book({(a+b)/2,(c+d)/2,(b-a)/2,(d-c)/2});
    for(auto r:vector<Lot>{{340,322,11,10,18},{333,523,20,19,18},{547,482,5,5},{595,498,5,5},{339,338,6,6}})lots.book(r);
    for(auto [u,v,w,h]:vector<array<double,4>>{{52,-122,9,11},{52,18,9,9},{-40,-39,28,29}}){
        auto [x,y]=central(u,v);lots.book({x,y,w,h,18});
    }
    for(auto& q:zones)lots.book({q.x,q.y,10,10},true);
    for(auto [p,q,w]:streets){
        auto [x,y]=p;auto [a,b]=q;
        lots.book({(x+a)/2,(y+b)/2,dist(p,q)/2+1,w,deg(atan2(b-y,a-x))},true);
    }
    auto level=[&](double x,double y,double r){
        auto [lo,hi]=minmax({z(x,y),z(x-r,y-r),z(x-r,y+r),z(x+r,y-r),z(x+r,y+r)});
        return lo>14.5&&hi-lo<1.05;
    };
    int houses=0,walls=0;
    auto add=[&](double x,double y,double angle,const Strings& options){
        if(x<36||y<28||x>851||y>993||(x>786&&y<390)||!lots.clear({x,y,3,3},.6)||!level(x,y,5))return;
        for(auto& m:options){
            auto [w,h,u,v]=sizes.at(series(m));Lot r(x,y,w,h,angle);
            if(!lots.clear(r,.5)||!level(x,y,8))continue;
            double c=r.c,s=r.s,X=cents(x-c*u+s*v),Y=cents(y-s*u-c*v);
            vector<Lot> doors;
            for(auto [i,j]:facade(m).doors)doors.emplace_back(X+c*i-s*j,Y+s*i+c*j,.8,.8,angle);
            if(any_of(doors.begin(),doors.end(),[&](auto& door){return !lots.clear(door,.05,true);}))continue;
            place(m,X,Y,angle);lots.book(r);
            for(auto& door:doors)lots.book(door,true);
            houses++;return;
        }
    };
    struct Block{Frame f;int u0,u1,v0,v1;};
    vector<Block> blocks{{central,-4,7,-3,3},{east,-4,6,0,7},{shore,-1,4,-2,4},{west,-7,2,-3,1}};
    auto house=[&]{return rng.choice(urban.at(rng.choice(variants)));};
    for(auto [f,u0,u1,v0,v1]:blocks)for(int i=u0;i<u1;i++)for(int j=v0;j<v1;j++){
        if(f.angle==18&&i==-1&&j==-1)continue;
        auto [a,b]=f(70*i+35,70*j+35);if(a<=0||a>=888||b<=-3||b>=1020)continue;
        bool dense=175<a&&a<663&&164<b&&b<909;
        vector<double> rows=dense||rng.random()<.61?vector<double>{14.75,28.25,41.75,55.25}:vector<double>{16,35,54};
        int axis=rng.range(2);bool court=rng.random()<(dense?.21:.52);
        for(size_t k=0;k<rows.size();k++)for(double v:{18.5,35.,51.5}){
            if(court&&v==35&&k>0&&k+1<rows.size())continue;
            double u=rows[k];auto [x,y]=f(70*i+(axis?v:u),70*j+(axis?u:v));
            auto group=rng.choice(variants);
            auto first=rng.choice(!dense&&rng.random()<.46?low:urban.at(group));
            add(x,y,f.angle+(axis?0:-90)+(k%2?180:0),{first,house(),rng.choice(urban.at("08")),rng.choice(urban.at("02")),small[rng.range(2)]});
        }
    }
    for(auto [p,q,w]:streets){
        auto [x,y]=p;auto [a,b]=q;double len=dist(p,q);if(len<18)continue;
        double u=(a-x)/len,v=(b-y)/len,direction=deg(atan2(v,u)),d=w+7.5;
        for(int side:{-1,1})for(int t=10;t<int(len)-4;t+=6)
            add(x+t*u-side*v*d,y+t*v+side*u*d,direction+(side<0?180:0),{house(),rng.choice(urban.at("02")),rng.choice(small)});
    }
    for(int k=0;k<22000;k++){
        int x=70+rng.range(754),y=45+rng.range(934);
        if(x<146&&rng.random()<.7)continue;
        Strings options{house(),rng.choice(low),small[rng.range(2)]};
        add(x,y,(x>605&&y>641?26:y>550?8:18)+90*rng.range(4),options);
    }
    for(auto [f,u0,u1,v0,v1]:blocks)for(int i=u0;i<u1;i++)for(int j=v0;j<v1;j++)for(int side=0;side<4;side++){
        if(rng.random()>.24)continue;
        Frame site{f(70*i+35,70*j+35),f.angle+90*side};
        for(int start:{-26,4}){
            vector<Path> segments(1);
            for(int t=start;t<=start+22;t+=2){
                auto [x,y]=site(t,-28);
                if(36<x&&x<846&&28<y&&y<991&&lots.clear({x,y,.5,.5},.25))segments.back().emplace_back(x,y);
                else if(!segments.back().empty())segments.emplace_back();
            }
            for(auto& s:segments)if(s.size()>=6){
                double lo=1e6,hi=-1e6;
                for(auto [x,y]:s){lo=min(lo,z(x,y));hi=max(hi,z(x,y));}
                if(lo<14.5||hi-lo>1.3)continue;
                fence(s.front(),s.back());walls++;
                for(auto [x,y]:s)lots.book({x,y,.6,.6});
            }
        }
    }
    cout<<houses<<" houses, "<<walls<<" courtyard walls\n";
}
}
