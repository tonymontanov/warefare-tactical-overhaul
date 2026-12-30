#pragma once
#include "skin.h"
namespace mesh {
// Геометрия жёсткого узла в его локальной системе, единицы — метры.
// Значения MTID — номера общих материалов модели, не индексы внутри узла.
struct Part {
    string name;
    vector<V> p,n;
    vector<Face> faces;
    vector<Tex> uv;
    vector<H> material;
    U slot=0;
    void clear(){p.clear();n.clear();faces.clear();uv.clear();material.clear();}
    void append(const Weapon& w,H mat=0) {
        size_t start=p.size();
        require(start+w.vertices.size()<=65535,name+" vertex limit");
        p.insert(p.end(),w.vertices.begin(),w.vertices.end());
        n.insert(n.end(),w.normals.begin(),w.normals.end());
        uv.insert(uv.end(),w.uv.begin(),w.uv.end());
        for(auto f:w.faces){
            for(auto& i:f)i=H(start+i);
            faces.push_back(f);
            material.push_back(mat);
        }
    }
    void check(U count)const{
        require(!p.empty()&&p.size()<=65535&&n.size()==p.size()&&uv.size()==p.size(),name+" vertex arrays");
        require(!faces.empty()&&faces.size()<=65535&&material.size()==faces.size(),name+" face arrays");
        for(auto& v:p)for(auto x:v)require(isfinite(x),name+" position");
        for(auto& v:n)for(auto x:v)require(isfinite(x),name+" normal");
        for(auto& v:uv)for(auto x:v)require(isfinite(x),name+" UV");
        for(auto& f:faces)for(H i:f)require(i<p.size(),name+" index");
        for(auto i:material)require(i<count,name+" material "+to_string(i));
    }
};
struct Vehicle {
    Bytes src;
    vector<Part> parts;
    U materialCount;
    template<class T>vector<T> arrayAt(U pos,U width=1)const{
        expect(src,pos+8,"VLAR");
        U n=get(src,pos+12);
        require(n%width==0&&n/width<=(src.size()-pos-16)/sizeof(T),"invalid array count");
        vector<T> values(n/width);
        memcpy(values.data(),src.data()+pos+16,values.size()*sizeof(T));
        return values;
    }
    map<string,U> blocks(U slot)const{
        U dir=get(src,slot+28);
        expect(src,dir,"RFAR");expect(src,dir+8,"MPEB");
        map<string,U> result;
        for(U j=0;j<get(src,dir+4);++j){
            U ref=dir+12+j*4;
            auto p=get(src,ref);
            require(get(src,p+4)==p+8,"block pointer");
            require(result.emplace(src.substr(p,4),ref).second,"duplicate block");
        }
        return result;
    }
    string labelAt(U offset)const{
        U pos=get(src,offset);
        require(pos<src.size(),"name offset");
        return src.substr(pos,src.find('\0',pos)-pos);
    }
    explicit Vehicle(const Bytes& data,bool omitHiddenCrew=false):src(data){
        expect(src,0,"MLMS");
        U dir=get(src,48);
        expect(src,dir,"VLAR");
        materialCount=get(src,get(src,52)+4);
        for(U i=0;i<get(src,dir+4);i++){
            U slot=dir+8+i*40;
            expect(src,slot,"MSPCSTRF");expect(src,slot+12,"TRLT");
            Part v;
            v.slot=slot;v.name=labelAt(slot+8);
            // В DPV у отключённых фигур остались массивы при нулевом числе вершин.
            if(omitHiddenCrew&&v.name.rfind("dead_man",0)==0&&get(src,slot+16)==0)continue;
            auto tags=blocks(slot);
            auto pos=[&](string tag){return get(src,tags.at(tag));};
            v.p=arrayAt<V>(pos("POST"));v.n=arrayAt<V>(pos("VNRM"));
            v.faces=arrayAt<Face>(pos("INDX"),3);v.uv=arrayAt<Tex>(pos("UV00"));
            v.material=arrayAt<H>(pos("MTID"));
            require(get(src,slot+16)==v.p.size(),v.name+" vertex count");
            v.check(materialCount);
            parts.push_back(std::move(v));
        }
    }
    Part& at(const string& key){
        for(auto& v:parts)if(v.name==key)return v;
        throw runtime_error("missing mesh "+key);
    }
    Bytes encode()const{
        // Группируем изменённые грани и их вершины по материалам. Диапазоны
        // MTR2 есть только во второй версии формата. Неизменные блоки копируем.
        U start=get(src,60);
        for(auto& part:parts)for(auto& [tag,ref]:blocks(part.slot))start=min(start,get(src,ref));
        Bytes b=src.substr(0,start);
        for(auto& v:parts){
            v.check(materialCount);
            auto tags=blocks(v.slot);
            auto pos=[&](string tag){return get(src,tags.at(tag));};
            if(v.p==arrayAt<V>(pos("POST"))&&v.n==arrayAt<V>(pos("VNRM"))&&v.faces==arrayAt<Face>(pos("INDX"),3)
               &&v.uv==arrayAt<Tex>(pos("UV00"))&&v.material==arrayAt<H>(pos("MTID"))){
                vector<pair<U,U>> source;
                for(auto& [tag,ref]:tags)source.emplace_back(get(src,ref),ref);
                sort(source.begin(),source.end());
                for(auto [p,ref]:source){
                    auto tag=src.substr(p,4);
                    U stride=tag=="INDX"||tag=="MTID"?2:tag=="MPMR"||tag=="MPM2"?10:tag=="UV00"?8:tag=="IDNT"?4:12;
                    U offset=U(b.size());
                    put(b,ref,offset);
                    b+=src.substr(p,16+stride*get(src,p+12));
                    put(b,offset+4,offset+8);
                }
                continue;
            }
            Part q;vector<U> ids;map<V,U> shared;
            Bytes polygons,vertices;
            map<H,vector<U>> groups;
            for(U j=0;j<v.faces.size();j++)groups[v.material[j]].push_back(j);
            for(auto& [m,indices]:groups){
                auto base=q.p.size(),first=q.faces.size();
                map<H,H> remap;
                for(auto j:indices){
                    auto f=v.faces[j];
                    for(auto& k:f){
                        auto [it,added]=remap.emplace(k,H(q.p.size()));
                        if(added){
                            ids.push_back(shared.emplace(v.p[k],U(q.p.size())).first->second);
                            q.p.push_back(v.p[k]);q.n.push_back(v.n[k]);q.uv.push_back(v.uv[k]);
                        }
                        k=it->second;
                    }
                    q.faces.push_back(f);q.material.push_back(m);
                }
                H mat=m;
                auto range=[&](Bytes& list,string tag,size_t a,size_t n){
                    list+=tag;mesh::append(list,mat);mesh::append(list,H(a));mesh::append(list,H(n-a));
                };
                range(polygons,"MTRG",first,q.faces.size());
                range(vertices,"MTR2",base,q.p.size());
            }
            q.check(materialCount);
            put(b,v.slot+16,U(q.p.size()));
            auto block=[&](string tag,U size){
                U slot=tags.at(tag);
                put(b,slot,U(b.size()));
                b+=tag;mesh::append(b,U(b.size()+4));b+="VLAR";mesh::append(b,size);
                tags.erase(tag);
            };
            auto values=[&](string tag,const auto& vec,U width=1){
                block(tag,U(vec.size()*width));
                b.append(reinterpret_cast<const char*>(vec.data()),vec.size()*sizeof(vec[0]));
            };
            values("POST",q.p);values("INDX",q.faces,3);values("MTID",q.material);
            block("MPMR",U(groups.size()));b+=polygons;
            if(tags.count("MPM2")){block("MPM2",U(groups.size()));b+=vertices;}
            values("UV00",q.uv);values("IDNT",ids);values("VNRM",q.n);
            require(tags.empty(),v.name+" unexpected block");
        }
        U old=get(src,60),tail=U(b.size());
        b+=src.substr(old);
        put(b,60,tail);
        auto fix=[&](U slot){
            auto value=get(b,slot);
            if(value!=0xffffffff){
                require(value>=old&&value<src.size(),"animation offset");
                put(b,slot,tail+(value-old));
            }
        };
        expect(b,tail,"VLAR");
        for(U i=0;i<get(b,tail+4);++i){
            U channel=tail+8+20*i;expect(b,channel,"ANTR");
            fix(channel+16);
            U tracks=get(b,channel+16);expect(b,tracks,"VLAR");
            for(U j=0;j<get(b,tracks+4);++j){
                U row=tracks+8+36*j;expect(b,row,"FRAT");
                for(U k=row+12;k<row+36;k+=4)fix(k);
            }
        }
        return b;
    }
};
}
