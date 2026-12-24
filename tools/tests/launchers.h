#pragma once
#include "../editor/weapon_mesh.h"
#include "infantry_meshes.h"
#include <sstream>

namespace mesh {
// Внешняя привязка сохраняет хват штатного образца. Центр переднего
// сечения проверяется по геометрии, независимо от параметров генератора.
inline void checkSupportBoxes(const fs::path& root,const fs::path& game) {
    auto dir=fs::path("scripts/lboxes/models/other");
    for(string id:{"wto_m60","wto_m79","wto_m320","wto_mm1","mp5a2"}){
        string donor=id=="mp5a2"?"hk41":id=="wto_m60"?"minimi":"gl";
        auto box=read(root/dir/(id+".lbox")),old=read(game/"basis"/dir/(donor+".lbox"));
        string marker="sight01\tsight\tpyramid\t";
        auto at=find(box,marker);
        require(box.substr(0,at)==old.substr(0,find(old,marker)),id+" attachment");
        auto data=read(root/"models/other"/(id+".mld"));
        auto base=read(root/"models/other"/(donor+".mld"));
        auto frame=find(data,"FRAM")+16;
        require(data.substr(frame,64)==base.substr(find(base,"FRAM")+16,64),id+" grip frame");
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
    set<string> rifles;
    for(string base:{"inf_m16","inf_m4","inf_hk41","inf_ak101"}){
        rifles.insert(base);
        rifles.insert("wto_"+base+"_opt");
    }
    const set<string> balance={"inf_m60","inf_minimi","inf_minimi_optics","inf_pkm","inf_rpkm74",
        "inf_m21","inf_m16lcu","inf_svdm","inf_osv96","inf_m24","inf_barret","wto_ammo_m21",
        "wto_m21","wto_sdmr","wto_svdm","wto_osv96","ammo_556","wto_ammo_m4","inf_m4lcu"};
    auto column=[&](const fs::path& file,int index){
        map<string,string> values;
        for(auto& [key,value]:models(file,index)) {
            if(balance.count(key) || rifles.count(key) || key.find("_m79")!=string::npos || key.find("_m320")!=string::npos || key=="inf_hand_gl" ||
               key.find("_mm1")!=string::npos || key.find("_m72")!=string::npos || key=="us_rangers_01_gl")
                require(values.emplace(key,value).second,"duplicate "+key);
        }
        return values;
    };
    auto mounts=column(species/"gun_mounts.xml",2),points=column(species/"gun_mounts.xml",4);
    auto guns=column(species/"guns.xml",18),burst=column(species/"guns.xml",5);
    auto period=column(species/"guns.xml",3),pause=column(species/"guns.xml",4);
    require(period.at("wto_inf_m79")=="5" && pause.at("wto_inf_m79")=="0","M79 shot interval");
    require(burst.at("inf_m21")=="1" && pause.at("inf_m21")=="0" &&
            guns.at("inf_m21")=="wto_ammo_m21:240" &&
            column(species/"ammunition.xml",4).at("wto_ammo_m21")=="ammo_556","M21 ammunition");
    for(int col=2;col<=7;++col){
        auto xp=column(species/"exp_levels.xml",col);
        auto interval=[&](string id){return stod(xp.at(period.at(id)));};
        require(interval("inf_m21")>interval("inf_m16lcu") &&
                interval("inf_svdm")<interval("inf_m24") &&
                interval("inf_osv96")<interval("inf_barret"),"sniper intervals "+to_string(col-1));
    }
    require(period.at("wto_inf_m320")=="4" && pause.at("wto_inf_m320")=="0","M320 shot interval");
    for(int index:{13,14}){
        auto spread=column(species/"guns.xml",index);
        for(string id:{"inf_m4","inf_ak101","inf_hk41","inf_minimi","inf_minimi_optics","inf_pkm","inf_rpkm74"}){
            string stock=rifles.count(id)?"inf_m16":"inf_m60";
            require(stod(period.at(id))<stod(period.at(stock)) && stod(spread.at(id))<stod(spread.at(stock)),id);
        }
        require(spread.at("wto_inf_m79")=="16" && spread.at("wto_inf_m320")=="8",
                "M320 scattering column "+to_string(index));
    }
    auto names=column(root/"locale/guns.xml",2);
    auto men=column(species/"humans.xml",14),ammo=column(species/"humans.xml",15);
    // Оптика сохраняет дальность. У M4 свой тип патрона с тем же уроном.
    auto distance=column(species/"ammunition.xml",14),damage=column(species/"ammunition.xml",4);
    require(damage.at("wto_ammo_m4")==damage.at("ammo_556") &&
            distance.at("ammo_556")=="80" && distance.at("wto_ammo_m4")=="70","M16 vs M4");
    for(const auto& rifle:rifles){
        string kind=rifle=="inf_m4" || rifle=="wto_inf_m4_opt"?"wto_ammo_m4":"ammo_556";
        require((guns.at(mounts.at(rifle))+" ").rfind(kind+":240 ",0)==0,rifle+" ammunition");
    }
    require(guns.at("inf_m4lcu")=="wto_ammo_m4:240","M4 LCU");
    map<string,string> stock;
    for(auto& [id,rounds]:models(species/"humans.xml",15))stock[id]=rounds;
    for(auto& [id,loadout]:models(species/"humans.xml",14)){
        string list=" "+loadout+" ";
        bool carbine=list.find(" inf_m4 ")!=string::npos || list.find(" wto_inf_m4_opt ")!=string::npos ||
                     list.find(" inf_m4lcu ")!=string::npos;
        require(carbine==(stock[id].find("wto_ammo_m4:")!=string::npos),id+" M4 ammunition");
    }
    require(mounts.at("inf_hand_gl")=="inf_hand_gl" && guns.at("inf_hand_gl")=="inf_hand_gl:120","MM-1");
    require(men.at("us_rangers_01_gl")=="inf_hand_gl inf_m16 inf_hg inf_sg" &&
            ammo.at("us_rangers_01_gl")=="inf_hand_gl:120 ammo_556:240 light_sg:3 inf_hg:3","ranger grenadier");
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
        auto loadout=[&](string prefix,string suffix,string aux){
            string man=prefix+id+suffix;
            string other=aux=="m9"?" inf_beretta9mm":aux=="mp5"?" inf_hkmp5":aux=="hk"?" inf_hk41":"";
            // У HK41 и M16 общий запас, как у бойца с М72.
            string reserve=aux=="m9"?" ammo_9mm:75":aux=="mp5"?" ammo_9mm:225":"";
            require(men.at(man)==gun+" inf_m16"+other+" inf_hg inf_sg",man+" loadout");
            require(ammo.at(man)==rounds+" ammo_556:240"+reserve+" inf_hg:6 light_sg:3",man+" ammo");
            auto slots=[&](const string& key){const auto& m=men.at(key);return 1+count(m.begin(),m.end(),' ');};
            require(slots(man)<=5 && slots(man)==slots(prefix+"m72"+suffix),man+" mount count");
        };
        for(string family:{"us_infantry","us_rangers","us_delta","uk","pmc","pmc_escort","cia"}){
            loadout("wto_"+family+"_","",family=="cia"?"m9":"");
        }
        for(string aux:{"m9","mp5","hk"}){
            loadout("wto_pmcfs_","_"+aux,aux);
            if(id=="mm1")loadout("wto_fs_","_"+aux,aux);
        }
    }
}
}
