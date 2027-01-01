#pragma once
#include "../editor/weapon_mesh.h"
#include "infantry_meshes.h"
#include <sstream>

namespace mesh {
// Координаты пересечений прямой, параллельной оси X или Y, с итоговой
// сеткой в системе крепления. FRAM учитывается целиком.
inline vector<double> weaponSection(const Bytes& data,int axis,Point origin){
    auto matrix=get<array<float,16>>(data,find(data,"FRAM")+16);
    auto p=find(data,"POST")+16,index=find(data,"INDX")+16;
    auto vertex=[&](size_t i){
        auto v=get<V>(data,p+12*get<H>(data,index+2*i));
        Point q{};
        for(int k=0;k<3;k++)q[k]=v[0]*matrix[k]+v[1]*matrix[k+4]+v[2]*matrix[k+8]+matrix[k+12];
        return q;
    };
    vector<double> hits;
    int side=1-axis;
    auto area=[&](Point a,Point b){
        return (a[side]-origin[side])*(b[2]-origin[2])-(a[2]-origin[2])*(b[side]-origin[side]);
    };
    for(size_t i=0;i<get(data,index-4);i+=3){
        auto a=vertex(i),b=vertex(i+1),c=vertex(i+2);
        auto u=area(b,c),v=area(c,a),w=area(a,b),sum=u+v+w;
        if(abs(sum)<1e-12||min({u/sum,v/sum,w/sum})<-.00001)continue;
        hits.push_back((u*a[axis]+v*b[axis]+w*c[axis])/sum);
    }
    return hits;
}
// Луч через центр правой ладони должен пересекать обе стенки рукояти.
inline void checkGrip(const Bytes& data,const string& id){
    bool left=false,right=false;
    for(double y:weaponSection(data,1,{})){
        if(y>.006&&y<.036)left=true;
        if(y<-.006&&y>-.036)right=true;
    }
    require(left&&right,id+" grip misses hand origin");
}
inline void checkHawk(const Bytes& data){
    // Лучи через открытые каморы должны уйти вглубь минимум на 15 мм.
    // На верхней позиции вместо торца каморы виден срез ствола.
    for(int i=0;i<12;i++){
        double a=i*6.283185307179586/12;
        Point p={0,.10263*sin(a),-.03207+.10263*cos(a)};
        auto inner=weaponSection(data,0,p);
        p[1]+=.022*sin(a);
        p[2]+=.022*cos(a);
        auto rim=weaponSection(data,0,p);
        require(!inner.empty() && !rim.empty(),"Hawk chamber");
        auto tip=*max_element(rim.begin(),rim.end());
        require(abs(tip-(i ? .2726 : .5463))<.001 &&
                *max_element(inner.begin(),inner.end())<tip-.015,"Hawk recessed bore");
    }
    require(weaponSection(data,1,{.330,0,0}).empty(),"Hawk foregrip opening");
    require(!weaponSection(data,1,{.372,0,-.020}).empty(),"Hawk foregrip");
    require(weaponSection(data,1,{.195,0,.1005}).empty(),"Hawk bridge opening");
}
inline void checkMiniFix(const Bytes& data){
    // В проекции сбоку видны рамка приклада и просвет перед спуском.
    require(weaponSection(data,1,{-.181,0,.048}).empty(),"Q Mini Fix stock opening");
    require(weaponSection(data,1,{.059,0,.020}).empty(),"Q Mini Fix trigger guard opening");
    // В каждом ряду цевья проверяем перемычку и соседнее сквозное окно.
    for(Point rib:{Point{.292,0,.106},Point{.302,0,.088}}){
        require(!weaponSection(data,1,rib).empty(),"Q Mini Fix handguard rib");
        rib[0]+=.025;
        require(weaponSection(data,1,rib).empty(),"Q Mini Fix handguard slot");
    }
    // По оси оптики обе линзы утоплены относительно краёв тубуса.
    auto glass=weaponSection(data,0,{0,0,.159});
    require(glass.size()>=2,"Q Mini Fix lenses");
    auto [rear,front]=minmax_element(glass.begin(),glass.end());
    require(abs(*rear+.045)<.004 && abs(*front-.248)<.004,"Q Mini Fix recessed lenses");
    auto axis=weaponSection(data,0,{0,0,.097});
    require(!axis.empty() && *max_element(axis.begin(),axis.end())<.721,"Q Mini Fix suppressor opening");
    auto offset=get<V>(data,find(data,"FRAM")+64);
    auto pos=find(data,"POST")+16;
    double back=1,tip=-1;
    for(size_t i=0;i<get(data,pos-4);i++){
        double x=get<float>(data,pos+i*12)+offset[0];
        back=min(back,x);
        tip=max(tip,x);
    }
    require(abs(back+.302)<.002 && abs(tip-.722)<.002,"Q Mini Fix stock and muzzle");
}
// Внешняя привязка сохраняет хват штатного образца. Центр переднего
// сечения проверяется по геометрии, независимо от параметров генератора.
inline void checkSupportBoxes(const fs::path& root,const fs::path& game) {
    auto dir=fs::path("scripts/lboxes/models/other");
    for(auto& [id,anchor]:grips){
        auto data=read(root/"models/other"/(id+".mld"));
        checkGrip(data,id);
        auto box=read(root/dir/(id+".lbox"));
        require(muzzleBox(id,data,box)==box,id+" muzzle");
    }
    for(string id:{"gl","gl_smaw","igla","stinger","rpg29","rpoa"})
        checkGrip(read(root/"models/other"/(id+".mld")),id);
    // ВАЛ раньше использовал шаблон Q Mini Fix. При замене винтовки
    // у ВАЛа и M4 должны сохраниться их собственные крепления и точки огня.
    require(sha(read(root/dir/"ar_val_p.lbox"))=="a91293ab81e63d65921ee4f1dbd60ac09451657d2c1b7298d3b9c5d317c0d449",
            "VAL original LBOX");
    require(sha(read(root/dir/"m4.lbox"))=="12c8a186be195f6163f4c51390fbd4c809ed1e5eda1c12c2be61f6fe392e9c48",
            "M4 original LBOX");
    const map<string,string> donors={{"wto_m60","minimi"},{"wto_m79","gl"},{"wto_m320","gl"},
        {"wto_mm1","gl"},{"mp5a2","hk41"},{"wto_qmf","m4"}};
    for(auto& [id,donor]:donors){
        auto box=read(root/dir/(id+".lbox"));
        auto old=read((id=="wto_qmf"?root:game/"basis")/dir/(donor+".lbox"));
        string marker="sight01\tsight\tpyramid\t";
        auto at=find(box,marker);
        require(box.substr(0,at)==old.substr(0,find(old,marker)),id+" attachment");
        auto data=read(root/"models/other"/(id+".mld"));
        auto base=read(root/"models/other"/(donor+".mld"));
        auto frame=find(data,"FRAM")+16;
        require(data.substr(frame,64)==base.substr(find(base,"FRAM")+16,64),id+" grip frame");
        if(id=="wto_mm1")checkHawk(data);
        if(id=="wto_qmf"){
            checkMiniFix(data);
            require(grips.count(id) && muzzleBox(id,data,old)==box,"Q Mini Fix M4 attachment and sight");
            // Начало ANTR и адреса массивов в FRAT зависят от размера сетки.
            // Сравниваем треки целиком после пересчёта адресов от начала ANTR.
            auto track=[](const Bytes& mld){
                auto start=get(mld,60);
                auto b=mld.substr(start);
                auto row=get(b,24)-start+8;
                put(b,24,row-8);
                for(auto p=row+12;p<row+36;p+=4){
                    auto offset=get(b,p);
                    if(offset!=0xffffffff)put(b,p,offset-start);
                }
                return b;
            };
            require(track(data)==track(base),"Q Mini Fix M4 animation keys");
        }
        auto offset=get<V>(data,frame+48);
        set<V> rim;
        auto pos=find(data,"POST")+16;
        for(size_t i=0;i<get(data,pos-4);++i){
            V p=get<V>(data,pos+i*12);
            if(!rim.empty() && p[0]>rim.begin()->at(0))rim.clear();
            if(rim.empty() || p[0]==rim.begin()->at(0))rim.insert(p);
        }
        require(rim.size()>=8,id+" rim");
        istringstream row(box.substr(at+marker.size()));
        for(int k=0;k<3;k++){
            double centre=offset[k],actual=0;
            for(auto p:rim)centre+=double(p[k])/rim.size();
            require((row>>actual) && abs(centre-actual)<.00001,id+" sight01");
        }
    }
}
// Одинаковый sysname в каталоге оружия и в креплениях. Проверяем отдельно
// запас оружия, боекомплект бойца и сохранение вспомогательного оружия ЧВК.
inline void checkLaunchers(const fs::path& root) {
    auto species=root/"scripts/species";
    set<string> rifles={"wto_inf_m4_d"};
    for(string base:{"inf_m16","inf_m4","inf_hk41","inf_ak101"}){
        rifles.insert(base);
        rifles.insert("wto_"+base+"_opt");
    }
    const set<string> balance={"inf_m60","inf_minimi","inf_minimi_optics","inf_pkm","inf_rpkm74",
        "inf_m21","inf_m16lcu","inf_svdm","inf_osv96","inf_m24","inf_barret","ammo_762x51s","inf_qmf",
        "inf_mortar","inf_mortar_us","rl_shturmb","rl_falanx","gun_d10t2c","t55_main_gun",
        "tank_t55","sw_tank_t55_base","sw_tank_t55a","sw_tank_t55mv",
        "wto_m21","wto_sdmr","wto_svdm","wto_osv96","ammo_556","wto_ammo_m4","inf_m4lcu","wto_m4"};
    auto column=[&](const fs::path& file,int index){
        map<string,string> values;
        for(auto& [key,value]:models(file,index)) {
            if(balance.count(key) || rifles.count(key) || key.rfind("wto_inf_m4_d_",0)==0 ||
               key.find("_m79")!=string::npos || key.find("_m320")!=string::npos || key=="inf_hand_gl" ||
               key.find("_mm1")!=string::npos || key.find("_m72")!=string::npos || key=="us_rangers_01_gl")
                require(values.emplace(key,value).second,"duplicate "+key);
        }
        return values;
    };
    auto mounts=column(species/"gun_mounts.xml",2),points=column(species/"gun_mounts.xml",4);
    auto guns=column(species/"guns.xml",18),burst=column(species/"guns.xml",5);
    auto period=column(species/"guns.xml",3),pause=column(species/"guns.xml",4);
    const string qmf="inf_qmf";
    require(mounts.at(qmf)==qmf && points.at(qmf)=="sight01" && period.at(qmf)=="inf_m24" &&
            burst.at(qmf)=="1" && pause.at(qmf)=="0" && guns.at(qmf)=="wto_ammo_556_qmf:120" &&
            column(species/"guns.xml",23).at(qmf)=="scripts/species/animations_asrifle.txt",
            "Q Mini Fix mount, fire mode, ammunition and animation");
    require(period.at("wto_inf_m79")=="5" && pause.at("wto_inf_m79")=="0","M79 shot interval");
    require(burst.at("inf_m21")=="1" && pause.at("inf_m21")=="0" &&
            guns.at("inf_m21")=="ammo_762x51s:240" &&
            guns.at("inf_m24").find("ammo_762x51s:")!=string::npos &&
            column(species/"ammunition.xml",13).at("ammo_762x51s")=="40","M21 ammunition");
    require(guns.at("inf_barret")=="ammo_50cal_s:100" && guns.at("inf_osv96")==guns.at("inf_barret") &&
            guns.at("inf_mortar")=="inf_mortar:30" && guns.at("inf_mortar_us")==guns.at("inf_mortar") &&
            guns.at("rl_shturmb")=="missile_shturmb:200" && guns.at("rl_falanx")==guns.at("rl_shturmb"),
            "shared ammunition");
    auto turret=column(species/"tanks.xml",38),rack=column(species/"tanks.xml",39);
    require(mounts.at("t55_main_gun")=="gun_d10t2c" &&
            guns.at("gun_d10t2c").find("shell_100frag_he:43")!=string::npos,"T-55 gun");
    for(string id:{"tank_t55","sw_tank_t55_base","sw_tank_t55a","sw_tank_t55mv"})
        require((","+turret.at(id)+",").find(",t55_main_gun,")!=string::npos &&
                rack.at(id).find("shell_100frag_he:18")!=string::npos &&
                rack.at(id).find("heavy_sg:12")!=string::npos,id+" ammunition");
    // У АК-101 остаётся прежняя пауза inf_m4. Только у M4 она сокращена на четверть.
    const string standard[]={"2-4","1.9-3.8","1.7-3.5","1.5-3.1","1.3-2.6","1-2"};
    const string carbine[]={"1.5-3","1.425-2.85","1.275-2.625","1.125-2.325","0.975-1.95","0.75-1.5"};
    for(int col=2;col<=7;++col){
        auto xp=column(species/"exp_levels.xml",col);
        require(xp.at("inf_m16")==standard[col-2] && xp.at("inf_m4")==standard[col-2] &&
                xp.at("wto_m4")==carbine[col-2],"rifle pauses "+to_string(col-1));
        auto interval=[&](string id){return stod(xp.at(period.at(id)));};
        require(interval("wto_inf_m4_d")==5,"Colt Model 723 level "+to_string(col-1));
        require(interval("inf_m21")>interval("inf_m16lcu") &&
                interval("inf_svdm")<interval("inf_m24") &&
                interval("inf_osv96")<interval("inf_barret"),"sniper intervals "+to_string(col-1));
    }
    require(period.at("wto_inf_m320")=="4" && pause.at("wto_inf_m320")=="0","M320 shot interval");
    for(string id:{"inf_m16","wto_inf_m16_opt"})
        require(period.at(id)=="0.075" && burst.at(id)=="1-3" && pause.at(id)=="inf_m16",id+" burst");
    const string colt="wto_inf_m4_d";
    require(mounts.at(colt)==colt && points.at(colt)=="sight01" && period.at(colt)==colt &&
            burst.at(colt)=="1" && pause.at(colt)=="0" && guns.at(colt)=="ammo_556:240" &&
            column(species/"guns.xml",11).at(colt)=="srifle_s" &&
            column(species/"guns.xml",15).at(colt)=="1","Colt Model 723");
    for(string id:{"inf_m4","wto_inf_m4_opt"})
        require(period.at(id)=="0.06" && burst.at(id)=="2-5" && pause.at(id)=="wto_m4",id+" burst");
    for(string id:{"inf_ak101","wto_inf_ak101_opt","inf_m4lcu"})
        require(pause.at(id)=="inf_m4",id+" original pause");
    for(int index:{13,14}){
        auto spread=column(species/"guns.xml",index);
        require(spread.at("inf_m16")=="14" && spread.at("wto_inf_m16_opt")=="11" &&
                spread.at("inf_m4")=="16" && spread.at("wto_inf_m4_opt")=="13" &&
                spread.at(colt)=="0.5" &&
                spread.at("inf_hk41")=="14" && stod(period.at("inf_hk41"))<stod(period.at("inf_m16")),
                "rifle scattering column "+to_string(index));
        for(string id:{"inf_ak101","inf_minimi","inf_minimi_optics","inf_pkm","inf_rpkm74"}){
            string stock=rifles.count(id)?"inf_m16":"inf_m60";
            require(stod(period.at(id))<stod(period.at(stock)) && stod(spread.at(id))<stod(spread.at(stock)),id);
        }
        require(spread.at("wto_inf_m79")=="16" && spread.at("wto_inf_m320")=="8",
                "M320 scattering column "+to_string(index));
    }
    // В 10109470 движок выбирает первое оружие с ненулевым weapon_type.
    const map<string,vector<string>> pickup={
        {"bazooka",{"inf_bazooka","inf_rpg29","inf_m72","inf_atr","inf_metis","inf_rpg7","inf_rpo"}},
        {"sniper_rifle",{"inf_m16lcu","inf_barret","inf_osv96","inf_m24","inf_magnum","inf_qmf",
                         "wto_inf_m4_d","inf_svd","inf_svdm","inf_m21"}},
        {"machinegun",{"inf_minimi","wto_inf_minimi_opt","inf_minimi_optics","wto_inf_minimi_optics_opt",
                       "inf_pk","inf_pkm","wto_inf_pkm_opt","inf_rpkm74","wto_inf_rpkm74_opt","inf_rpk","inf_m60"}},
        {"antiair_missile",{"inf_igla","inf_stinger"}},
        {"hand_grenade_launcher",{"inf_hand_gl","inf_mortar","inf_mortar_us","wto_inf_m79","wto_inf_m320"}}
    };
    map<string,string> expected,actual,labels;
    for(auto& [type,ids]:pickup)for(auto& id:ids)require(expected.emplace(id,type).second,id);
    for(auto& [key,v]:models(species/"guns.xml",24))
        if(!v.empty() && key!="sysname")require(actual.emplace(key,v).second,key);
    require(expected==actual,"pickup inventory");
    for(auto& [key,v]:models(root/"locale/guns.xml",2))labels[key]=v;
    for(auto& [id,type]:expected)
        for(string suffix:{"","_desc","_add"})require(!labels[id+suffix].empty(),id+suffix);
    auto names=column(root/"locale/guns.xml",2);
    require(names.at(colt)=="Colt Model 723" && column(species/"ammunition.xml",13).at("ammo_556")=="0",
            "Colt Model 723 name and minimum range");
    auto men=column(species/"humans.xml",14),ammo=column(species/"humans.xml",15);
    // У стрелков с M4 и снайпера с SDM-R общий боезапас. Старый ID оставлен для сохранений.
    auto distance=column(species/"ammunition.xml",14);
    require(distance.at("ammo_556")=="80" && distance.count("wto_ammo_m4"),"5.56 mm ammunition");
    for(const auto& rifle:rifles)
        require((guns.at(mounts.at(rifle))+" ").rfind("ammo_556:240 ",0)==0,rifle+" ammunition");
    require(guns.at("inf_m4lcu")=="ammo_556:240" &&
            guns.at(mounts.at("inf_m16lcu")).find("ammo_556:240 ")==0,"M4 LCU and SDM-R");
    for(auto& [id,rounds]:models(species/"guns.xml",18))
        require(rounds.find("wto_ammo_m4:")==string::npos,id+" legacy M4 ammunition");
    map<string,string> stock;
    for(auto& [id,rounds]:models(species/"humans.xml",15))stock[id]=rounds;
    for(auto& [id,loadout]:models(species/"humans.xml",14)){
        string list=" "+loadout+" ";
        bool carbine=list.find(" inf_m4 ")!=string::npos || list.find(" wto_inf_m4_opt ")!=string::npos ||
                     list.find(" inf_m4lcu ")!=string::npos || list.find(" wto_inf_m4_d ")!=string::npos;
        require(stock[id].find("wto_ammo_m4:")==string::npos,id+" legacy M4 stock");
        if(carbine || list.find(" inf_m16lcu ")!=string::npos)
            require((" "+stock[id]).find(" ammo_556:")!=string::npos,id+" shared ammunition");
        for(string gun:{"inf_m21","inf_barret","inf_osv96","inf_mortar","inf_mortar_us"})
            if(list.find(" "+gun+" ")!=string::npos){
                // В Могадишо у снайпера увеличен запас патронов.
                const auto& rounds=guns.at(gun);
                require((" "+stock[id]).find(" "+rounds.substr(0,rounds.find(':')+1))!=string::npos,id+" "+gun);
            }
    }
    require(mounts.at("inf_hand_gl")=="inf_hand_gl" && guns.at("inf_hand_gl")=="inf_hand_gl:120","MM-1");
    require(men.at("us_rangers_01_gl")=="inf_hand_gl inf_m16 inf_hg" &&
            ammo.at("us_rangers_01_gl")=="inf_hand_gl:120 ammo_556:240 inf_hg:3","ranger grenadier");
    require(men.at("wto_us_rangers_mm1__v95")==men.at("wto_us_rangers_mm1") &&
            ammo.at("wto_us_rangers_mm1__v95")==ammo.at("wto_us_rangers_mm1"),"legacy ranger grenadier");
    for(string id:{"mm1","m79","m320"}) {
        string gun=id=="mm1"?"inf_hand_gl":"wto_inf_"+id;
        string rounds=id=="mm1"?"inf_hand_gl:120":id=="m79"?"inf_hand_gl:24":"inf_hand_gl:30";
        if(id!="mm1"){
            require(mounts.at(gun)==gun && points.at(gun)=="sight01",gun+" mount");
            require(guns.at(gun)==rounds && burst.at(gun)=="1",gun+" burst");
            for(string suffix:{"","_desc","_add"})require(!names.at(gun+suffix).empty(),gun+suffix);
        }
        for(string family:{"us_infantry","us_rangers","us_delta","uk","pmc","pmc_escort","cia"}){
            string prefix="wto_"+family+"_",man=prefix+id;
            string other=family=="cia"?" inf_beretta9mm":"";
            string reserve=family=="cia"?" ammo_9mm:75":"";
            bool smoke=family=="us_delta" || family=="cia";
            require(men.at(man)==gun+" inf_m16"+other+" inf_hg"+(smoke?" inf_sg":""),man+" loadout");
            string stock=rounds+" ammo_556:240";
            if(family=="pmc" || family=="pmc_escort")
                stock="inf_hand_gl:"+string(id=="mm1"?"102":id=="m79"?"20":"26")+" ammo_556:204";
            require(ammo.at(man)==stock+reserve+" inf_hg:6"+(smoke?" light_sg:3":""),man+" ammo");
            auto slots=[&](const string& key){const auto& m=men.at(key);return 1+count(m.begin(),m.end(),' ');};
            require(slots(man)<=5 && slots(man)==slots(prefix+"m72"),man+" mount count");
        }
    }
}
}
