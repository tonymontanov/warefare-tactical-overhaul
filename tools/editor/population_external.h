#pragma once
#include "population_view.h"

namespace mesh {
// Полузакрытые диапазоны исходных индексов. У солдата рюкзак и подсумки
// идут вперемешку с оружием в LOD1. Вторичный вес на предплечье не служит
// признаком руки, он встречается и у вершин на ложе.
struct EmbeddedWeapon {
    U first,limit;
    string distantSha;
    vector<pair<U,U>> distant;
};
inline const map<string,EmbeddedWeapon> embeddedWeapons={
    {"ar_infantry_01_rpg",{920,1118,"c0e92d79dc9f53628d0e48df98b41e5086eb9d976db098c0e959d1ca9ba948f1",{{259,365}}}},
    {"ar_mojahed_04_rpg",{910,1108,"8044b0729b10e835cbb4503916229484983b01f57c847a66dc35e62ad5e3ed23",{{313,392}}}},
    {"ar_civil_man_01_ak",{833,1103,"0b975699fd660efa801a788c37a82cc21dbba6d3d232597ff5bc47b4c2a6c4b6",{{227,307}}}},
    {"ar_civil_man_02_ak",{833,1103,"c8d5d01a6ce72d492439e6f550d65a224eeb2fd32c0157b790ea2ca798c264f3",{{227,307}}}},
    {"ar_civil_man_03_ak",{833,1103,"6b328ff63f88768b3151bca8d3de032933075e5b6a4eadce9d65514a8f41cea5",{{227,307}}}},
    {"ar_civil_man_04_ak",{833,1103,"30a686427ca7950ca69ea317b4c6adfe3e2b5291adbe1a770b36324e1406510c",{{227,307}}}},
    {"ar_civil_woman_01_ak",{892,1160,"d98599bdbbb93d0c82e4d4f0b6594d94aef78d46a89ed9d9c36dbe9b7f689534",{{272,352}}}},
    {"ar_civil_woman_02_ak",{892,1160,"edf0ff2382581816ac0d948809ff25991ece8f7b06c38aef4e9e66a7ab04bbd2",{{272,352}}}},
    {"ar_civil_woman_03_ak",{892,1160,"f912875538d15345f03f238ceb0f668225dd697a630579747c29f8ef41ca2cec",{{272,352}}}},
    {"ar_infantry_01_ak",{935,1203,"d229a5122f9eba9a64d15dcaa21632aa7d83ad6a61795d50fdd1dd3a49fbe38b",{{293,371}}}},
    {"ar_infantry_01_pk",{952,1278,"f4500437286b7bdcc4a9325bf832cfb1bf1670db38b595f3812109fde29c784f",{{269,388}}}},
    {"ar_mojahed_01_ak",{900,1196,"ca2e6ac2ad33cd5923b54b4a8ca8a4a4691ea41f2b29a57b788d557be379c665",{{303,365}}}},
    {"ar_mojahed_02_pk",{900,1264,"2ab9b6b86d7316885b07386fb1f63070ee7b938ae045d67cc30bfe2c1e90a26f",{{303,402}}}},
    {"ar_mojahed_05_rpk",{910,1268,"e13ef1cc3a9d25e13783badc998fa9cdb62640dc06a3bf2af6b1b4f69d4055d4",{{313,383}}}},
    {"ar_infantry_01_svd",{920,1218,"a393ff7ae08034efa2f27576499864c8557b415c93489748f77c10fe79dea306",{{269,332},{346,388}}}},
    {"ar_mojahed_03_svd",{910,1204,"a06ae52e6a9963a69f8d2b9143ea3dc83dc6a9f8cf5e53332ee67e4d54212c97",{{313,394}}}}
};

inline Bytes removeWeapon(const Bytes& data,U originalCount,const EmbeddedWeapon& spec,bool distant){
    Skin s(data,true);
    require(get(data,4)==1 && get(data,find(data,"MPMR")+12)==1,"embedded weapon skin format");
    vector<bool> remove(s.p.size());
    auto mark=[&](U first,U limit){
        require(first<limit && limit<=originalCount && originalCount<=s.p.size(),"weapon bounds");
        fill(remove.begin()+first,remove.begin()+limit,true);
    };
    if(distant)for(auto [first,limit]:spec.distant)mark(first,limit);
    else mark(spec.first,spec.limit);
    // Уточнённые точки добавлены в конец массивов. Проверяем, что их
    // компоненты не пересекаются с исходными вершинами бойца.
    bool changed=true;
    while(changed){
        changed=false;
        for(auto f:s.faces)if(remove[f[0]]||remove[f[1]]||remove[f[2]])
            for(H i:f)if(!remove[i]){
                require(i>=originalCount,"weapon touches character");
                remove[i]=true;
                changed=true;
            }
    }
    vector<H> previous,index(s.p.size());
    for(H i=0;i<s.p.size();++i)if(!remove[i]){
        index[i]=H(previous.size());
        previous.push_back(i);
    }
    auto compact=[&](auto& values){
        for(U j=0;j<previous.size();++j)values[j]=values[previous[j]];
        values.resize(previous.size());
    };
    vector<Face> retained;
    for(auto f:s.faces)if(!remove[f[0]])retained.push_back({index[f[0]],index[f[1]],index[f[2]]});
    require(retained.size()<s.faces.size(),"missing embedded weapon");
    compact(s.p);compact(s.n);compact(s.uv);compact(s.bones);compact(s.weights);
    s.faces=std::move(retained);
    auto result=s.encode();
    Skin before(data,true),after(result,true);
    require(after.faces==s.faces && entries<Mat>(result,"LBOM")==entries<Mat>(data,"LBOM"),"skin data");
    for(U i=0;i<previous.size();++i){
        auto j=previous[i];
        require(after.p[i]==before.p[j] && after.n[i]==before.n[j] && after.uv[i]==before.uv[j] &&
                after.weights[i]==before.weights[j] && after.bones[i]==before.bones[j],"body changed");
        require(abs(after.p[i][0])<.90,"barrel remains");
    }
    return result;
}
}
