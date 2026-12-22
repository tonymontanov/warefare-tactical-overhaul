#pragma once
#include "skin.h"
namespace mesh {
// Границы отдельных жёстких оболочек по индексам исходных MLD.
// Перед вызовом сверяется SHA-256 всего файла. У СВД и РПГ части
// с дополнительной привязкой к предплечью в список не входят.
inline vector<pair<H,H>> sections(string id){
    if(id.find("ar_civil_man_")==0&&id.find("_ak")!=string::npos)return {{1023,20},{1043,20},{1063,20}};
    if(id.find("ar_civil_woman_")==0&&id.find("_ak")!=string::npos)return {{1080,20},{1100,20},{1120,20}};
    if(id=="ar_infantry_01_rpg")return {{920,76}};
    if(id=="ar_mojahed_04_rpg")return {{910,76}};
    if(id=="ar_infantry_01_svd")return {{1018,34},{1052,34},{1152,20},{1176,34}};
    if(id=="ar_mojahed_03_svd")return {{1008,34},{1042,34},{1138,20},{1162,34}};
    H first=id=="ar_infantry_01_ak"?1123:id=="ar_infantry_01_pk"?1064:
            id=="ar_mojahed_01_ak"?1092:id=="ar_mojahed_02_pk"?1022:
            id=="ar_mojahed_05_rpk"?1032:0;
    if(!first)return {};
    return {{first,20},{H(first+20),20},{H(first+40),20}};
}

inline void roundRigid(Skin& m,string id,B hand){
    for(auto range:sections(id)){
        H first=range.first,count=range.second;
        require(m.cap&&first+count<=m.p.size(),"rigid range");
        map<float,set<V>> rings;
        auto inside=[&](H i){return i>=first&&i<first+count;};
        auto ring=[&](V q){
            auto it=rings.lower_bound(q[0]-.002f);
            return it==rings.end()||it->first>q[0]+.002f?q[0]:it->first;
        };
        for(H i=first;i<first+count;i++){
            require(m.bones[i][0]==hand&&m.weights[i][0]==1,"non-rigid component");
            rings[ring(m.p[i])].insert(m.p[i]);
        }
        require(rings.size()==(count==76?5:2),"cross sections "+to_string(first));
        map<float,Point> centres;
        for(auto& [x,points]:rings){
            Point sum{};
            require(points.size()==4||points.size()==6||points.size()==8,"ring size "+to_string(first));
            for(auto p:points)sum=sum+unpack(p);
            centres[x]=sum*(1./points.size());
        }
        map<pair<H,H>,H> cache;
        auto mid=[&](H i,H j){
            if(i>j)swap(i,j);
            H& result=cache[{i,j}];
            if(result)return result;
            auto a=unpack(m.p[i]),b=unpack(m.p[j]);
            auto x=ring(m.p[i]),y=ring(m.p[j]);
            auto u=a-centres.at(x),v=b-centres.at(y);
            u[0]=v[0]=0;
            auto p=(a+b)*.5;
            // Промежуточная точка идёт по дуге, но диагональ крышки
            // остаётся прямой. Геометрия на старых швах совпадает.
            double cosine=(u[1]*v[1]+u[2]*v[2])/(norm(u)*norm(v));
            if(cosine>-.1&&cosine<.95&&
               (x!=y||rings.at(x).size()<8||cosine>.3)){
                auto off=unit(unit(u)+unit(v))*((norm(u)+norm(v))*.5);
                p=p+off-(u+v)*.5;
            }
            auto normal=unpack(m.n[i])+unpack(m.n[j]);
            require(m.p.size()<65535&&norm(normal)>1e-8,"rigid normal");
            result=H(m.p.size());
            m.bind(hand);
            m.vertex(p,unit(normal),{(m.uv[i][0]+m.uv[j][0])*.5,(m.uv[i][1]+m.uv[j][1])*.5});
            return result;
        };
        vector<Face> old;
        old.swap(m.faces);
        for(auto [a,b,c]:old){
            require(inside(a)==inside(b)&&inside(a)==inside(c),"connected component "+to_string(first));
            if(!inside(a)){m.faces.push_back({a,b,c});continue;}
            H ab=mid(a,b),bc=mid(b,c),ca=mid(c,a);
            m.faces.insert(m.faces.end(),{{a,ab,ca},{ab,b,bc},{ca,bc,c},{ab,bc,ca}});
        }
        require(!cache.empty(),"empty component");
    }
}
}
