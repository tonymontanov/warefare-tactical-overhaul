#pragma once
// Проверка первых кадров из таблиц, назначенных реальным бойцам.
// Движок отдельно рассчитывает положение внешнего оружия по LBOX.
#include "../editor/allied_skin.h"
#include "../editor/population_view.h"
#include "infantry_meshes.h"

namespace mesh {
inline void crewPoses(fs::path basis,fs::path game){
    auto species=basis/"scripts/species";
    map<string,string> units;
    for(auto& [key,id]:models(species/"humans.xml",13))units[key]=id;
    map<string,set<string>> teams;
    for(auto& [key,path]:models(species/"humans.xml",21)){
        for(string family:{"hmgun","ptur","metis","mortar","rpg"})
            if(path=="scripts/species/animations_"+family+".txt")
                teams[family].insert(units.at(key));
    }
    for(string id:{"hmgun","ptur","metis","mortar"})
        require(!teams[id].empty(),id+" missing crew");
    const set<string> actions={"stay","move","run","shoot","switch_to_sit",
                               "switch_to_stand","switch_to_lie"};
    for(auto& [family,skins]:teams){
        auto table=species/("animations_"+family+".xml");
        set<string> clips;
        for(int col:{2,3,4})for(auto& [action,clip]:models(table,col))
            if(actions.count(action)&&!clip.empty()&&clip!="wrong_animation")clips.insert(clip);
        require(!clips.empty(),family+" empty animation set");
        for(auto& clip:clips){
            auto path=fs::path("animations/new/anim")/(clip+".mld");
            auto data=read(fs::exists(basis/path)?basis/path:game/"basis"/path);
            U tracks=get(data,get(data,60)+24);
            set<string> names;
            for(U i=0;i<get(data,tracks+4);i++)names.insert(label(data,tracks+8+i*36));
            for(auto& id:skins){
                string where=id+" "+clip;
                for(auto name:{"Bip01","Bip01_R_Hand","Bip01_L_Hand"})
                    require(names.count(name),where+" missing "+name);
                auto b=read(basis/"animations/new/skin"/(id+".mld"));
                Skin body(b,get(b,4)==1);
                pose(body,data);
                for(auto& v:body.p)for(auto x:v)
                    require(isfinite(x)&&abs(x)<5,where+" vertex outside pose");
                for(auto& v:body.n)for(auto x:v)require(isfinite(x),where+" invalid normal");
            }
        }
        cout<<family<<" "<<skins.size()<<" skins x "<<clips.size()<<" clips\n";
    }
}
}
