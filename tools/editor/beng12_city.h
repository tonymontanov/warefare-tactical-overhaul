#pragma once
#include "beng12_land.h"
#include "beng12_zones.h"
#include "mog93_city.h"
#include "mog93_details.h"
#include "beng12_sizes.h"

namespace beng {
// За внешней магистралью оставляем примерно один ряд домов. На северо-
// востоке отсекаем целый клин за изгибом дороги у водонапорной башни.
inline const Path perimeter{{westEdge,240},{474,northEdge},{509,northEdge},
    {555,269},{723,246},{eastEdge,252},{eastEdge,702},
    {127,southEdge},{98,691},{westEdge,490},{westEdge,240}};
inline bool playable(double x,double y){
    if(x<=westEdge||x>=eastEdge||y<=northEdge||y>=southEdge)return false;
    bool inside=false;
    for(size_t i=1;i<perimeter.size();i++){
        auto [a,b]=perimeter[i-1];auto [u,v]=perimeter[i];
        if((b>y)!=(v>y)&&x<a+(u-a)*(y-b)/(v-b))inside=!inside;
    }
    return inside;
}
struct City:Builder {
    Image paint{width,width,rgb(0)},plan{width,width,rgb(0xb69b77)},occupied{width,width};
    Lots lots;
    Rng rng{20120911};
    int houses=0;
    Bytes garrisons;
    // Номер записи сохраняется при переименовании домов в nameCenter.
    map<int,vector<int>> frontage;
    void linkYard(const Record& house,int first){
        for(int i=first;i<count;i++)frontage[house.num("entity_id")].push_back(i);
    }
    map<string,int> seats;
    int capacity(const string& m){
        if(!seats.count(m)){
            ifstream input(base/"scripts/lboxes/models/buildings"/(m+".lbox"));
            int n=0;
            for(string row;getline(input,row);)if(row.find("\tshootingplace\t")!=string::npos)n++;
            seats[m]=n;
        }
        return seats[m];
    }
    City(const Bytes& vt,const fs::path& base):Builder{vt,base}{}
    double z(double x,double y)const{
        int u=int(nearbyint(x))+margin,v=int(nearbyint(y))+margin;
        REQUIRE(u>=0&&u<width&&v>=0&&v<width);
        return get<float>(terrain,8+4*(u*width+v));
    }
    Item pos(double x,double y)const{return xyz(y,x,z(x,y));}
    int node(Point p){
        auto d=anchor;d["entity_id"]=id;d["position"]=pos(p.first,p.second);push(d);
        return id++;
    }
    Item convoyStart,convoyRoute;
    void zone(const string& key,const Area& q){
        // У колонны из a3_region маршрут задан прямоугольниками типа
        // escort. Ориентация задаёт направление движения вдоль полосы.
        bool start=starts(key,{"CONVOY"}),way=starts(key,{"ESCORT","GUIDE"})||key=="END";
        auto d=start?convoyStart:way?convoyRoute:circle;
        d["name"]=areaName(key);d["position"]=pos(q.x,q.y);
        d["team"]="usa";
        if(starts(key,{"GUIDE"}))d["orientation"]=rotation(q.heading);
        else if(start||way)d["orientation"]=rotation(-89);
        else d["radius"]=double(q.r);
        push(d);
    }
    void read(){
        for(string map:{"a3_region","mission_airport","missionN2","region1","mission11a"}){
            auto b=load("basis/spawns/"+map+".spawn");
            for(auto& r:Dta{b}.parse()){
                auto texture=opt(r,"texture"),name=opt(r,"name"),f=opt(r,"fence_name");
                auto copy=[&]{return Item::copy(b,r);};
                auto first=[&](Item& out){if(out.fields.empty())out=copy();};
                if((map!="mission11a"||has(r,"main_building"))&&r.kind=="buildings"&&
                   !has(r,"group_id")&&!has(r,"has_crew")&&!has(r,"health"))models[r.sys]=copy();
                if(map=="mission_airport"&&texture=="decals/vertal0")first(pad);
                if(map=="missionN2"&&r.kind=="squads"&&has(r,"level")&&r.num("level")==6&&starts(r.sys,{"us_delta_01"}))first(squad);
                if(map=="a3_region"&&r.kind=="trigger_zones"){
                    if(name=="spawn_escort_01")first(convoyStart);
                    if(name=="escort_01")first(convoyRoute);
                }
                if(map!="region1")continue;
                if(r.kind=="landscapes"){auto d=copy();d["script_id"]="scripts/species/landscapes.txt#beng12";push(d);}
                if(r.kind=="$setpool")push(copy());
                if(r.kind=="$bloom"){
                    auto d=copy();
                    d["ambient_x"]=.27;d["ambient_y"]=.36;d["ambient_z"]=.53;
                    d["sceneIntensity"]=1.05;
                    push(d);
                }
                if(r.kind=="$water"){auto d=copy();d["position"]=xyz(width/2,width/2,0);push(d);}
                if(r.kind=="$grass"){auto d=copy();d["spawn_name"]="spawns\\beng12.spawn";push(d);}
                if(r.kind=="$spline_point")first(anchor);
                if(r.kind=="$passblock")first(link);
                if(name=="startpoint")first(circle);
                if(starts(texture,{"roads/roads/"}))first(roads[texture.substr(12,texture.find('/',12)-12)]);
                if(starts(f,{"zab_der_set_01_"}))first(wood);
                if(starts(f,{"zab_beton_set_03_"}))first(cement);
                if(r.kind=="$pointsound"&&!name.empty())sounds[name]=copy();
            }
        }
        for(auto t:{&link,&anchor,&circle,&pad,&wood,&cement,&squad,&convoyStart,&convoyRoute})REQUIRE(!t->fields.empty());
        // Мелкая архитектура из штатной таблицы. Для отсутствующих в
        // исходных картах объектов используем обычную запись декорации.
        auto species=byid("scripts/species/buildings");
        for(string key:{"com_flowerbed_01","com_flowerbed_03","com_flowerbed_04","com_tree_bed01",
                        "com_bench01","com_fountain02","com_street_lamp01","com_traffic_lights01",
                        "us_bet_barrier_01","us_mil_barrier","us_penthouse","us_mil_entrance_02",
                        "ar_tent_03","com_telephone_box01"}){
            REQUIRE(fs::exists(base/species.at(key).at(3)));
            if(!models.count(key)){
                auto d=models.at("com_bench03");
                d["script_id"]="scripts/species/buildings.txt#"+key;
                models[key]=move(d);
            }
        }
        for(auto& [key,q]:areas){
            if(key=="WRECK")continue;
            if(missionArea(key))zone(key,q);
            if(q.r<=34&&key!="SMOKE"&&!starts(key,{"GUIDE","BEND","JOIN"})){
                double r=min(10,q.r+1);
                lots.book({double(q.x),double(q.y),r,r},true);
            }
        }
    }
    void street(int w,const Path& p){
        // Длинные касательные сплайна уводят асфальт в соседние дворы.
        // Сохраняем перекрёстки и задаём короткие участки перед поворотами.
        string ids=to_string(node(p.front()));
        for(size_t i=1;i<p.size();i++){
            auto [x,y]=p[i-1];auto [u,v]=p[i];
            int n=int(ceil(dist(p[i-1],p[i])/26.));
            for(int j=1;j<n;j++)
                ids+=" "+to_string(node({x+(u-x)*j/n,y+(v-y)*j/n}));
            ids+=" "+to_string(node(p[i]));
        }
        REQUIRE(ids.size()<256);
        auto d=roads.at(w==18?"2road_set_01":w==10?"road_set_01":"offroad_set_03");
        d["points_id"]=ids;push(d);
        paint.line(p,rgb(0xb8b8b8),w+7);occupied.line(p,1,w+18);
        plan.line(p,rgb(0x675a4f),w+2);plan.line(p,rgb(w==7?0xc7ab85:0x887f73),w);
        for(size_t i=1;i<p.size();i++){
            auto [x,y]=p[i-1];auto [u,v]=p[i];double r=w/2.+.72;
            lots.book({(x+u)/2,(y+v)/2,dist(p[i-1],p[i])/2+r,r,deg(atan2(v-y,u-x))},true);
            streets.push_back({p[i-1],p[i],r});
        }
    }
    void network(){
        // Сквозные проспекты уходят за границу доступного района.
        street(10,{{6,295},{100,268},{217,233},{370,191},{484,151},{671,99},{826,58}});
        street(10,{{444,6},{484,151},{529,335}});
        street(10,{{6,527},{110,502},{262,458},{425,414},{529,335},{706,283},{826,252}});
        street(10,{{700,6},{706,283},{711,665},{714,826}});
        street(18,{{6,685},{128,680},{395,672},{487,668},{711,665},{826,661}});
        street(10,{{87,6},{100,268},{110,502},{128,680},{139,826}});
        street(10,{{395,672},{384,520},{362,429}});
        street(7,{{217,233},{231,280},{234,314},{235,358},{260,447},{262,458}});
        street(7,{{232,280},{260,274},{309,272},{318,309}});
        street(7,{{487,668},{487,624},{512,610},{543,610}});
        // Два коротких пути через жилые кварталы по сторонам центра.
        street(10,{{262,458},{298,576},{319,674}});
        street(10,{{384,520},{452,476},{529,335}});
        street(7,{{6,229},{97,204},{273,155},{466,98},{715,31}});
        street(7,{{189,178},{204,237}});
        street(7,{{367,128},{383,187},{411,282},{425,414}});
        street(7,{{6,390},{105,367},{156,355},{170,485},{197,587},{219,677}});
        street(7,{{411,282},{510,258},{704,192},{826,162}});
        street(7,{{588,6},{618,114},{648,300},{666,403}});
        street(7,{{6,578},{118,570},{196,581},{298,576},{384,520},{557,517},{708,486},{826,474}});
        street(7,{{6,639},{123,622},{307,618},{390,593}});
        street(7,{{566,514},{583,394},{598,315}});
        street(7,{{482,421},{583,394},{708,386},{826,376}});
        street(7,{{763,6},{779,264},{786,501},{791,826}});
        street(7,{{6,759},{133,746},{321,740},{713,727},{826,721}});
        street(7,{{317,674},{328,826}});
        street(7,{{395,672},{406,826}});
        street(7,{{597,667},{610,826}});
        int first=node(perimeter.front()),prev=first;
        for(size_t i=1;i<perimeter.size();i++){
            int next=i+1==perimeter.size()?first:node(perimeter[i]);
            auto d=link;d["passblock_link_id1"]=prev;d["passblock_link_id2"]=next;push(d);prev=next;
        }
    }
    void wall(const Path& path,bool stone=true){
        int prev=node(path.front());
        for(size_t i=1;i<path.size();i++){
            auto d=stone?cement:wood;int next=node(path[i]);d["team"]="civilian";
            d["fence_link_id1"]=prev;d["fence_link_id2"]=next;push(d);prev=next;
        }
        occupied.line(path,1,6);plan.line(path,rgb(0x443c32),3);
    }
    void object(string model,double x,double y,double angle=0,string name=""){
        if(!models.count(model))throw runtime_error("Missing model "+model);
        auto d=models.at(model);
        d["entity_id"]=id++;d["orientation"]=rotation(angle);d["position"]=pos(x,y);
        d["tractor_link_id"]=0;d["trailer_link_id"]=0;d.erase("name");
        if(!name.empty())d["name"]=name;
        d["team"]="civilian";push(d);
        bool palm=starts(model,{"tr_"});
        int r=palm?3:2;
        occupied.ellipse(x-r,y-r,x+r,y+r,1);
        if(palm)plan.ellipse(x-r,y-r,x+r,y+r,rgb(0x70754f));
    }
    void home(string m,double x,double y,double angle,string name=""){
        string key=starts(m,{"ar_house_city_"})?m.substr(14,2):m;
        auto [w,h,a,b]=sizes.at(key);
        double c=cos(rad(angle)),s=sin(rad(angle));
        double u=cents(x-s*a-c*b),v=cents(y-c*a+s*b);
        object(m,u,v,angle,name);
        ++houses;
    }
    void footprint(const Record& d){
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        auto [w,h,a,b]=sizes.at(key);
        auto [v,u]=d.xy();
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w")),c=cos(t),s=sin(t);
        double x=u+s*a+c*b,y=v+c*a-s*b;
        auto name=opt(d,"name");
        Path corners,shadow;
        for(auto [i,j]:Path{{-w,-h},{w,-h},{w,h},{-w,h}}){
            corners.emplace_back(x+s*i+c*j,y+c*i-s*j);
            shadow.emplace_back(x+s*i+c*j+3,y+c*i-s*j+3);
        }
        plan.polygon(shadow,rgb(0x614d39));plan.polygon(corners,rgb(name.empty()?0xd2bd98:0xf9dfaa));
        corners.push_back(corners.front());plan.line(corners,rgb(0x574e44),2);
        occupied.ellipse(x-14,y-14,x+14,y+14,1);paint.ellipse(x-11,y-11,x+11,y+11,rgb(0x929292));
    }
    void sites(){
        lots.book({286,293,104,79,-15});lots.book({253,398,58,66,-15});lots.book({513,601,69,55,-2});
        // Общий двор расчётов 2Б14 за перекрёстком у центра.
        lots.book({432,496,23,14});
        lots.book({644,580,64,50});lots.book({526,682,21,10});
        wall({{211,245},{177,254},{208,460},{254,449}});
        wall({{266,446},{314,434},{299,375},{398,351},{362,205},{229,240}});
        wall({{477,651},{454,652},{450,555},{573,551},{576,648},{497,651}});
        home("ar_house_city_16",260,320,105,"bg12_house_c");
        home("ar_house_city_01",333,305,15,"bg12_house_b");
        home("ar_house_city_08",342,339,15,"bg12_house_toc");
        home("ar_house_city_02",195,272,195,"bg12_house_guard");
        home("ar_house_city_09",181,218,105,"bg12_house_post2");
        home("ar_house_city_01",246,201,105,"bg12_house_post3");
        lots.book({181,218,11,11});lots.book({246,201,11,11});
        home("ar_house_city_08",480,603,188,"bg12_house_a1");
        home("ar_house_city_01",551,587,0,"bg12_house_a2");
        home("ar_house_city_09",510,577,99,"bg12_house_a3");
        home("ar_house_city_02",524,630,-90,"bg12_house_a4");
        home("ar_house_city_02",564,631,0,"bg12_house_shed");
        home("ar_house_city_09",679,544,-90,"bg12_house_family");
        lots.book({679,544,14,13});
        // Ориентиры на восточном и западном маршрутах.
        object("com_water_tower_01",730,306);
        object("ar_firestation_garaj",88,469);
        object("car_fiat_old",96,474);
        object("car_mazda_old",89,456);
        lots.book({730,306,6,6});lots.book({88,468,14,13});
        plan.ellipse(724,300,736,312,rgb(0x474339));
        plan.rectangle(82,460,95,478,rgb(0xf5ebd7));
        for(int x:{397,404,411}){
            object("ar_awning_01",x,160,105);
            object("ar_marketplace_03",x,160,105);
            object("ar_basket_01",x,163);
        }
        lots.book({404,161,14,5});
        for(int x:{397,404,411}){
            object("ar_pot_02",x+1.6,163,10);
            object("ar_basket_01",x-1.6,163,5);
            object("ar_handcart_01",x,157,95);
        }
        wall({{292,327},{287,339}},false);
        for(int x:{205,219,280,292})for(int y:{381,403,425})
            object(x==205&&y==425?"tr_palm03_01":"tr_palm01_01",x,y,(x+y)%90);
        for(auto [x,y]:Path{{196,304},{202,328},{242,256},{264,248},{313,237},{353,246},{372,296},
                            {284,350},{281,370},{460,592},{466,643},{567,574},{534,642},{491,569}})
            object("tr_palm03_01",x,y,45);
        for(auto [x,y]:Path{{208,254},{234,247},{265,281},{341,281},{472,640},{501,645},{539,621},{459,566}}){
            // Штанга com_street_lamp03 вынесена примерно на 1,8 м от опоры.
            int sign=y>596?-1:1;
            object("com_street_lamp03",x,y,sign==1?0:180);
            auto d=pad;d["texture"]="decals/beng12_lamp";
            d["position"]=pos(x,y+1.8*sign);d["orientation"]=rotation(0);
            d["scale"]=xyz(2.4,2.1,0);push(d);
        }
        for(auto [x,y]:Path{{470,620},{468,620},{562,606},{562,608},{562,610}})
            object("us_crate_01",x,y);
        object("com_bench03",241,344,105);
        object("com_bench03",258,360,105);
        for(auto [x,y]:Path{{510,591},{541,610},{503,619},{470,629},{239,335},{267,366},{323,346}})
            paint.ellipse(x-6,y-6,x+6,y+6,rgb(0xe4e4e4));
    }
    void courtyards(){
        // Дополняем готовый город после размещения отрядов, сохраняя порядок
        // записей и их идентификаторы. Обгоревшую машину создаёт сценарий.
        zone("WRECK",areas.at("WRECK"));
        // Живая изгородь с просветами у входа и в саду резиденции.
        for(auto [x,y]:Path{{252,293},{258,291},{264,289},{273,288},{279,286},
                            {212,314},{215,327},{217,341},{221,353},{224,363},
                            {250,367},{254,375},{283,357},{288,364},{294,361},
                            {297,405},{299,410},{226,420},{228,425},{230,430}}){
            object(int(x)%2?"tr_bush02b":"tr_bush04a",x,y,int(x*3+y)%360);
        }
        for(auto [x,y]:Path{{212,318},{219,345},{248,372},{288,358},{227,412},
                            {276,290},{354,289},{368,323},{378,333},{304,249}})
            object("tr_leafstree_02",x,y,int(2*x+y)%360);
        for(auto [x,y]:Path{{245,299},{246,304},{274,345},{279,344},{362,327},{364,334}})
            object("tr_cypress_01",x,y);
        object("com_bench03",220,333,15);
        object("ar_vase_02",245,331,35);
        object("ar_pot_01",247,331,5);
        object("ar_handcart_01",203,342,12);
        object("ar_basket_01",206,343,37);
        object("ar_basket_01",205,345,99);
        object("com_chair_01",259,355,20);
        object("com_chair_01",262,355,155);
        object("ar_pot_02",265,354);
        object("car_fiat_old",204,300,12);
        object("car_plymouth_old_01",347,265,105);
        object("car_minivan_old",360,262,105);
        object("com_refuse_container01",378,311,14);
        object("com_refuse_bin01",379,315,22);
        // База. Восточная стена занята хозяйственной площадкой, у западной
        // стоят легковые машины. Южный выход A3 и полосу к воротам оставляем.
        for(auto [x,y]:Path{{460,586},{461,596},{463,599},{478,557},{485,558},
                            {495,561},{496,565},{527,576},{530,581},{533,581},
                            {566,579},{566,584},{565,590},{540,641},{545,640},
                            {461,642},{469,642},{513,643},{517,643}})
            object(int(y)%2?"tr_bush04a":"tr_bush02b",x,y,int(x+y)%360);
        for(auto [x,y]:Path{{478,585},{494,564},{533,576},{564,593},{543,637}})
            object("tr_palm01_01",x,y,int(x+y)%360);
        object("car_mazda_old",459,606,2);
        object("car_fiat_old",461,614,4);
        object("com_bench03",528,573,2);
        object("com_chair_01",528,569,53);
        object("com_bench03",484,586,98);
        object("ar_vase_03",487,585,11);
        object("com_refuse_container02",567,616);
        object("com_refuse_bin01",567,620,23);
        object("ar_handcart_02",549,627,158);
        object("sack_pale_01",552,628,5);
        object("sack_dark_01",552,630,107);
        object("us_crate_01",553,638,15);
        object("us_crate_02",555,639,5);
        object("us_crate_01",528,639,90);
        object("us_crate_02",531,639,86);
        object("com_refuse_bin02",471,612,87);
        compoundDetails();
    }
    // В расчётах проходимости и дальности оперируем координатами района.
    // Перед записью переносим и геометрию, и растровые слои одной трансляцией.
    void centerObjects(){
        auto records=Dta{binary()}.parse();
        Bytes source=move(data);data.assign(8,0);count=0;
        for(auto& d:records){
            auto item=Item::copy(source,d);
            if(has(d,"position.x")&&d.kind!="$water"){
                auto [y,x]=d.xy();
                REQUIRE(x>=0&&y>=0&&x<districtSize&&y<districtSize);
                item["position"]=xyz(y+margin,x+margin,d.num("position.z"));
            }
            push(item);
        }
        auto world=Dta{binary()}.parse();
        REQUIRE(world.size()==records.size());
        for(size_t i=0;i<world.size();i++)if(has(world[i],"position.x")&&world[i].kind!="$water"){
            auto [y,x]=world[i].xy();auto [v,u]=records[i].xy();
            REQUIRE(abs(x-u-margin)<.001&&abs(y-v-margin)<.001);
        }
    }
    // Для основной карты и прогона используется один комплект растров.
    void centerImages(){
        for(Image* image:{&paint,&plan,&occupied}){
            Image out(width,width,image->pixels.back());
            for(int y=0;y<districtSize;y++)
                copy_n(image->pixels.begin()+y*width,districtSize,out.pixels.begin()+(y+margin)*width+margin);
            *image=move(out);
        }
    }
    void frame(){
        for(int y=0;y<width;y++)for(int x=0;x<width;x++)
            if(!playable(x,y))plan.pixels[y*width+x]=rgb(0x34353a);
        plan.line(perimeter,rgb(0xf4ddae),4);
    }
    // Размеры в метрах вдоль локальных осей объекта.
    void surface(string type,double x,double y,double angle,double length,double breadth){
        auto d=pad;d["texture"]="decals/beng12_"+type;d["position"]=pos(x,y);
        d["orientation"]=rotation(angle);d["scale"]=xyz(length/5.,breadth/5.,0);push(d);
    }
    void compoundDetails();
    void blocks();
    void districts();
    void nameCenter(){
        // Берём ближайший заселяемый городской дом к каждой точке. Новых
        // препятствий не появляется, у записей сохраняются прежние номера.
        auto records=Dta{binary()}.parse();
        map<size_t,string> selected;
        for(int i=2;i<=5;i++){
            auto area=areas.at("MID"+to_string(i));
            const Record* house=nullptr;
            double best=75;
            for(auto& d:records){
                if(d.kind!="buildings"||!starts(d.sys,{"ar_house_city_","ar_oldbuilding","ar_shop","ar_cafe","ar_chenini"})||
                   !opt(d,"name").empty()||selected.count(d.begin)||capacity(d.sys)<7)continue;
                // Гарнизоны не должны смотреть прямо на восточный объезд.
                auto path=areas.at("PATH2");
                if(dist(d.xy(),{path.y,path.x})<76)continue;
                double gap=dist(d.xy(),{area.y,area.x});
                if(gap<best&&!facade(d.sys).doors.empty()){best=gap;house=&d;}
            }
            REQUIRE(house);
            auto name="bg12_house_mid"+to_string(i);selected[house->begin]=name;
            cout<<name<<" "<<house->sys<<" "<<house->xy().second<<","<<house->xy().first<<" gap="<<best<<" m\n";
        }
        Bytes src=move(data);data.assign(8,0);count=0;
        for(auto& d:records){
            if(selected.count(d.begin)){
                auto renamed=Item::copy(src,d);renamed["name"]=selected.at(d.begin);push(renamed);
            }else{
                data.insert(data.end(),src.begin()+d.begin,src.begin()+d.end);count++;
            }
        }
    }
    void validate(const vector<Record>& records);
};
}
