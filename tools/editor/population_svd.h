#pragma once
#include "population_view.h"

namespace mesh {
// Полузакрытые диапазоны исходных индексов. У солдата рюкзак и подсумки
// идут вперемешку с оружием в LOD1. Вторичный вес на предплечье не служит
// признаком руки, он встречается и у вершин на ложе.
struct EmbeddedSvd {
    U first,limit;
    string distantSha;
    vector<pair<U,U>> distant;
};
inline const map<string,EmbeddedSvd> embeddedSvd={
    {"ar_infantry_01_svd",{920,1218,"a393ff7ae08034efa2f27576499864c8557b415c93489748f77c10fe79dea306",{{269,332},{346,388}}}},
    {"ar_mojahed_03_svd",{910,1204,"a06ae52e6a9963a69f8d2b9143ea3dc83dc6a9f8cf5e53332ee67e4d54212c97",{{313,394}}}}
};

inline Bytes removeSvd(const Bytes& data,U originalCount,const EmbeddedSvd& spec,bool distant){
    Skin s(data,true);
    require(get(data,4)==1 && get(data,find(data,"MPMR")+12)==1,"SVD skin format");
    vector<bool> remove(s.p.size());
    auto mark=[&](U first,U limit){
        require(first<limit && limit<=originalCount && originalCount<=s.p.size(),"SVD bounds");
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
                require(i>=originalCount,"SVD touches character");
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
    require(retained.size()<s.faces.size(),"missing SVD");
    compact(s.p);compact(s.n);compact(s.uv);compact(s.bones);compact(s.weights);
    s.faces=std::move(retained);
    auto result=s.encode();
    Skin before(data,true),after(result,true);
    require(after.faces==s.faces && entries<Mat>(result,"LBOM")==entries<Mat>(data,"LBOM"),"SVD skin data");
    for(U i=0;i<previous.size();++i){
        auto j=previous[i];
        require(after.p[i]==before.p[j] && after.n[i]==before.n[j] && after.uv[i]==before.uv[j] &&
                after.weights[i]==before.weights[j] && after.bones[i]==before.bones[j],"SVD body changed");
        require(abs(after.p[i][0])<.90,"SVD barrel remains");
    }
    return result;
}
}
