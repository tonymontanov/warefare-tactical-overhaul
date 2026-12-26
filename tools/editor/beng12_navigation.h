#pragma once
#include "beng12_city.h"
#include <queue>

namespace beng {
// Проверяем статическую геометрию уже сериализованной карты. Габариты домов
// взяты из lbox, для малых объектов используются приближённые радиусы.
// Проверка не моделирует водителя, динамические препятствия и бой.
inline void navigation(City& city,const vector<Record>& records){
    vector<float> room(width*width,20.f);
    auto block=[&](Lot r){
        int n=int(hypot(r.w,r.h))+8;
        for(int y=max(0,int(r.y)-n);y<=min(width-1,int(r.y)+n);y++)
            for(int x=max(0,int(r.x)-n);x<=min(width-1,int(r.x)+n);x++){
                double dx=x-r.x,dy=y-r.y;
                float d=float(hypot(max(0.,abs(dx*r.c+dy*r.s)-r.w),max(0.,abs(dx*r.s-dy*r.c)-r.h)));
                room[y*width+x]=min(room[y*width+x],d);
            }
    };
    map<int,Point> nodes;
    map<string,Path> doors;
    for(auto& d:records){
        if(d.kind=="$spline_point")nodes[d.num("entity_id")]={d.xy().second,d.xy().first};
        if(d.kind=="$fence"){
            auto a=nodes.at(d.num("fence_link_id1")),b=nodes.at(d.num("fence_link_id2"));
            auto [x,y]=a;auto [u,v]=b;
            block({(x+u)/2,(y+v)/2,dist(a,b)/2,.4,deg(atan2(v-y,u-x))});
        }
        if(d.kind!="buildings")continue;
        auto [y,x]=d.xy();
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w")),s=sin(t),c=cos(t);
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        if(sizes.count(key)){
            auto [w,h,a,b]=sizes.at(key);
            block({x+s*a+c*b,y+c*a-s*b,w,h,90-deg(t)});
            auto name=opt(d,"name");
            if(starts(name,{"bg12_house_"})){
                if(starts(name,{"bg12_house_a"}))REQUIRE(city.capacity(d.sys)>=10);
                if(name=="bg12_house_c")REQUIRE(city.capacity(d.sys)>=7);
                for(auto [i,j]:city.facade(d.sys).doors)doors[name].emplace_back(x+s*i+c*j,y+c*i-s*j);
            }
        }else if(key=="ar_pool_01")block({x,y,4.7,6.6,90-deg(t)});
        else if(key=="beng12_greenhouse")block({x,y,9,3,90-deg(t)});
        else if(key=="us_mil_tent_01")block({x,y,7.5,4.6,90-deg(t)});
        else if(key=="us_mil_tent_02")block({x,y,4.6,7.5,90-deg(t)});
        else if(starts(key,{"us_mil_container_"}))block({x,y,3.8,1.6,90-deg(t)});
        else if(key=="us_penthouse")block({x,y,2.7,1.25,90-deg(t)});
        else if(key=="com_flowerbed_03")block({x,y,.65,1.55,90-deg(t)});
        else if(key=="ar_handcart_01")block({x,y,1.15,.6,90-deg(t)});
        else if(key=="ar_tent_03")block({x,y,.3,.3});
        else if(key=="us_watchtower_03"||key=="loc_blockpost_house")block({x,y,2.4,2.4});
        else{
            double r=starts(d.sys,{"car_","com_water_tower"})?2.8:starts(d.sys,{"ar_firestation"})?10.:.9;
            block({x,y,r,r});
        }
    }
    auto cell=[](double x,double y){
        int i=int(nearbyint(x)),j=int(nearbyint(y));
        REQUIRE(i>=0&&j>=0&&i<width&&j<width);return j*width+i;
    };
    auto route=[&](string name,const Path& path,double clearance){
        double length=0,space=100;Point tight{};
        for(size_t i=1;i<path.size();i++){
            auto [x,y]=path[i-1];auto [u,v]=path[i];double len=dist(path[i-1],path[i]);length+=len;
            int n=int(ceil(2*len));
            for(int j=0;j<=n;j++){
                double a=x+(u-x)*j/n,b=y+(v-y)*j/n;
                if(!playable(a,b))throw runtime_error("Off map: "+name+" at "+to_string(a)+", "+to_string(b));
                double available=room[cell(a,b)];
                if(available<space){space=available;tight={a,b};}
            }
        }
        cout<<name<<" length "<<length<<" m, min. clearance "<<space<<" m at "<<tight.first<<", "<<tight.second<<"\n";
        REQUIRE(space>=clearance);
    };
    route("SHORT",{{487,624},{487,668},{395,672},{128,680},{110,502},{100,268},{217,233},{220,242},{231,280}},2.5);
    route("RELIEF",{{487,624},{487,668},{395,672},{384,520},{452,476},{529,335},{484,151},{370,191},{217,233},{220,242},{231,280}},2.5);
    route("OUTER",{{487,624},{487,668},{711,665},{706,283},{529,335},{484,151},{370,191},{217,233},{220,242},{231,280}},2.5);
    route("DIVERT",{{484,151},{529,335},{425,414},{362,429},{384,520},{395,672},{487,668}},2.5);
    route("ON_FOOT",{{234,285},{234,314},{235,358},{260,447},{262,458},{362,429},{384,520},{395,672},{487,668},{487,624}},.8);
    route("C3",{{487,624},{487,668},{395,672},{319,674},{298,576},{262,458},{260,447},{235,358},{234,314}},2.5);
    route("LMI",{{741,664},{487,668}},5);
    route("LMI_ALT",{{230,677},{487,668}},5);
    route("D_PARK",{{741,664},{522,668},{522,681}},2.5);
    Path convoy;
    for(string key:{"CONVOY4","CONVOY3","CONVOY2","CONVOY1","ESCORT1","ESCORT2","ESCORT3","ESCORT4","END"}){
        auto a=areas.at(key);
        convoy.emplace_back(a.x,a.y);
    }
    route("CONVOY",convoy,2.5);
    int number=0;
    for(string target:mortarTargets){
        auto a=areas.at("MORTAR"+to_string(++number)),b=areas.at(target);
        double range=hypot(a.x-b.x,a.y-b.y);
        cout<<"MORTAR"<<number<<" -> "<<target<<" "<<range<<" m\n";
        REQUIRE(range-a.r>=70&&range+a.r<=170&&room[cell(a.x,a.y)]>=a.r);
        for(int i=1;i<number;i++){
            auto p=areas.at("MORTAR"+to_string(i));
            double gap=hypot(a.x-p.x,a.y-p.y);
            REQUIRE(gap>=a.r+p.r+1&&gap<=32);
        }
    }
    // Из каждого парковочного места должен быть выход к своим воротам,
    // даже если остальные девять машин остались на исходных местах.
    map<string,int> parked;
    for(auto& d:records)if(d.kind=="cars")
        parked.emplace(d.str("name"),cell(d.xy().second,d.xy().first));
    REQUIRE(parked.size()==10);
    for(auto& [name,start]:parked){
        const bool villa=name=="beng12_v3"||name=="beng12_v8"||name=="beng12_v9"||name=="beng12_v10";
        auto gate=areas.at(villa?"C1":"GATE");
        int end=cell(gate.x,gate.y);
        vector<bool> closed(room.size());
        for(auto& [other,p]:parked)if(p!=start)
            for(int j=-4;j<=4;j++)for(int i=-4;i<=4;i++)if(i*i+j*j<=16)
                closed[p+j*width+i]=true;
        queue<int> drive;
        REQUIRE(!closed[start]&&!closed[end]);
        drive.push(start);closed[start]=true;
        while(!drive.empty()&&!closed[end]){
            int k=drive.front();drive.pop();
            for(int n:{k-width,k+width,k-1,k+1}){
                if(closed[n]||room[n]<2.0)continue;
                int x=n%width,y=n/width;
                if(!playable(x,y)||abs(x-gate.x)>130||abs(y-gate.y)>130)continue;
                closed[n]=true;drive.push(n);
            }
        }
        if(!closed[end])throw runtime_error("No access to gate: "+name);
    }
    cout<<"Vehicle access OK: "<<parked.size()<<" parking spaces\n";
    // Пешеходная связность зон и дверей с главным двором.
    vector<bool> seen(room.size());
    queue<int> q;
    q.push(cell(areas.at("YARD").x,areas.at("YARD").y));seen[q.front()]=true;
    while(!q.empty()){
        int i=q.front();q.pop();
        for(int k:{i-width,i+width,i-1,i+1}){
            int x=k%width,y=k/width;
            if(!playable(x,y)||seen[k]||room[k]<.75)continue;
            seen[k]=true;q.push(k);
        }
    }
    auto wreck=areas.at("WRECK");
    REQUIRE(room[cell(wreck.x,wreck.y)]>8);
    for(auto& [key,area]:areas){
        if(!missionArea(key)&&!testArea(key))continue;
        bool pass=false;
        for(int j=-area.r;j<=area.r&&!pass;j++)for(int i=-area.r;i<=area.r;i++){
            int x=area.x+i,y=area.y+j;
            if(x<0||x>=width||y<0||y>=width||i*i+j*j>area.r*area.r)continue;
            if(seen[cell(x,y)]){pass=true;break;}
        }
        if(!pass&&key!="HIT2"&&key!="INSIDE")throw runtime_error("Unreachable zone: "+key);
    }
    for(string k:{"a1","a2","a3","a4","c","b","toc","guard","post2","post3","mid2","mid3","mid4","mid5"}){
        auto& exits=doors["bg12_house_"+k];
        if(none_of(exits.begin(),exits.end(),[&](Point p){return seen[cell(p.first,p.second)];}))
            throw runtime_error("Unreachable exits: "+k);
    }
    for(auto& r:records)if(r.kind=="humans"||r.kind=="cars"){
        int k=cell(r.xy().second,r.xy().first);
        if(!seen[k]||room[k]<(r.kind=="cars"?2.:.8))
            throw runtime_error("Blocked "+r.sys+" "+to_string(k%width)+","+to_string(k/width));
    }
    // Список целей сценария строится из фактической расстановки после
    // обхода карты. Включаем только дома с доступным входом и местами.
    map<size_t,string> selected;
    ostringstream table;
    int serial=0,eligible=0,inside=0;
    set<size_t> closedLots;
    for(auto& d:records){
        if(d.kind!="buildings")continue;
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        auto [y,x]=d.xy();
        if(!sizes.count(key))continue;
        if(!playable(x,y)){city.footprint(d);continue;}
        inside++;
        auto name=opt(d,"name");
        if(!name.empty()&&name!="bg12_house_family"&&name!="bg12_house_toc"&&name!="bg12_house_shed"){city.footprint(d);continue;}
        int n=city.capacity(d.sys);
        REQUIRE(n>0);
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w")),s=sin(t),c=cos(t);
        bool access=false;
        for(auto [i,j]:city.facade(d.sys).doors)
            if(seen[cell(x+s*i+c*j,y+c*i-s*j)])access=true;
        if(!access){
            if(!name.empty())throw runtime_error("Blocked garrison "+name);
            closedLots.insert(d.begin);
            continue;
        }
        city.footprint(d);
        if(name.empty()){
            name="bg12_g"+to_string(10000+(++serial)).substr(1);
            selected.emplace(d.begin,name);
        }
        table<<"{\""<<name<<"\","<<lround(x)<<","<<lround(y)<<","<<n<<"},\n";
        eligible++;
    }
    // Если вход в дом оказался недоступен после благоустройства, оставляем
    // просвет в застройке. Удаление препятствия не закрывает другие входы.
    city.frame();
    city.houses-=int(closedLots.size());
    inside-=int(closedLots.size());
    cout<<"Final houses "<<city.houses<<", reopened yards "<<closedLots.size()<<"\n";
    cout<<"Inside "<<inside<<", garrisons "<<eligible<<", generated names "<<serial<<"\n";
    REQUIRE(inside>=750&&inside==eligible+13);
    // С убранным зданием убираем только его подход и обстановку двора.
    // Соседние участки не затрагиваем.
    for(auto& d:records)if(d.kind=="buildings"&&closedLots.count(d.begin)){
        auto yard=city.frontage.find(d.num("entity_id"));
        if(yard!=city.frontage.end())for(int k:yard->second)closedLots.insert(records.at(k).begin);
    }
    auto rows=table.str();city.garrisons.assign(rows.begin(),rows.end());
    Bytes source=move(city.data);city.data.assign(8,0);city.count=0;
    for(auto& d:records){
        if(closedLots.count(d.begin))continue;
        if(selected.count(d.begin)){
            auto named=Item::copy(source,d);named["name"]=selected.at(d.begin);city.push(named);
        }else{
            city.data.insert(city.data.end(),source.begin()+d.begin,source.begin()+d.end);
            city.count++;
        }
    }
    city.binary();
    auto finished=Dta{city.data}.parse();
    REQUIRE(finished.size()+closedLots.size()==records.size());
    // Контроль уже записанных координат. Палатки, контейнеры и чаша
    // бассейна отдельные препятствия, их нельзя засаживать растениями.
    vector<Lot> houses,service,props;
    vector<string> propNames;
    int shops=0,cafes=0;
    for(auto& d:finished){
        if(d.kind!="buildings")continue;
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        auto [y,x]=d.xy();
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w"));
        if(!sizes.count(key)){
            if(key=="ar_pool_01")service.emplace_back(x,y,4.7,6.6,90-deg(t));
            else if(key=="us_mil_tent_01")service.emplace_back(x,y,7.5,4.6,90-deg(t));
            else if(key=="us_mil_tent_02")service.emplace_back(x,y,4.6,7.5,90-deg(t));
            else if(starts(key,{"us_mil_container_"}))service.emplace_back(x,y,3.8,1.6,90-deg(t));
            else{
                double r=starts(key,{"tr_"})?.6:starts(key,{"car_"})?1.1:.36;
                props.emplace_back(x,y,r,r);
                propNames.push_back(key);
            }
            continue;
        }
        auto [w,h,a,b]=sizes.at(key);
        Lot body(x+sin(t)*a+cos(t)*b,y+cos(t)*a-sin(t)*b,w,h,90-deg(t));
        for(auto& other:houses)if(other.overlaps(body,0))
            throw runtime_error("Overlapping buildings: "+d.sys+" "+to_string(x)+","+to_string(y));
        houses.push_back(body);
        if(playable(x,y)){
            shops+=starts(key,{"ar_shop_"});
            cafes+=starts(key,{"ar_cafe_"});
        }
    }
    for(size_t i=0;i<props.size();i++)for(auto* boxes:{&houses,&service})
        for(auto& box:*boxes)if(box.overlaps(props[i],0))
            throw runtime_error("Prop in building: "+propNames[i]+" "+to_string(props[i].x)+","+to_string(props[i].y));
    cout<<"Checked props "<<props.size()<<" against "<<houses.size()+service.size()<<" footprints\n";
    REQUIRE(int(houses.size())==city.houses&&(shops+cafes)*100<=inside*12);
    cout<<"Inside shops "<<shops<<", cafes "<<cafes<<", building pairs checked "<<houses.size()*(houses.size()-1)/2<<"\n";
    cout<<"Yard access OK: "<<count_if(areas.begin(),areas.end(),[](auto& p){return missionArea(p.first);})-1<<" exterior zones, 14 buildings and all starting positions\n";
}
}
