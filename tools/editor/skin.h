#pragma once
#include "weapon_mesh.h"
namespace mesh {
constexpr double pi=3.141592653589793;
using Ring=vector<Point>;
using Pair=array<double,2>;
using Bones=array<B,4>;
using Weights=array<float,4>;
using Tex=array<float,2>;
inline Point operator+(Point a,Point b){for(int i=0;i<3;i++)a[i]+=b[i];return a;}
inline Point operator-(Point a,Point b){for(int i=0;i<3;i++)a[i]-=b[i];return a;}
inline Point operator*(Point a,double b){for(double& x:a)x*=b;return a;}
inline double norm(Point a){return sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);}
inline Point unit(Point a){double d=norm(a);require(d>0);for(auto& x:a)x/=d;return a;}
inline Point normal(Point a,Point b){
    return unit({a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]});
}
inline V pack(Point p){return {float(p[0]),float(p[1]),float(p[2])};}
inline Point unpack(V p){return {p[0],p[1],p[2]};}

template<class T> vector<T> entries(const Bytes& data,string tag,U width=1){
    auto start=find(data,tag)+16;
    U count=get(data,start-4);
    require(count%width==0 && start<=data.size() && count/width<=(data.size()-start)/sizeof(T),tag);
    vector<T> result(count/width);
    memcpy(result.data(),data.data()+start,result.size()*sizeof(T));
    return result;
}
struct Skin {
    const Bytes& src;
    bool cap,pmc=false;
    vector<V> p,n;
    vector<Tex> uv;
    vector<Bones> bones;
    vector<Weights> weights;
    vector<Face> faces;
    vector<U> ids;
    map<Point,U> newIds;
    vector<Pair> colors;
    double offset=0;
    Bones bone{};
    explicit Skin(const Bytes& data,bool noId):src(data),cap(noId),
        p(entries<V>(src,"POST")),n(entries<V>(src,"VNRM")),uv(entries<Tex>(src,"UV00")),
        bones(entries<Bones>(src,"BONS",4)),weights(entries<Weights>(src,"BNWT",4)),
        faces(entries<Face>(src,"INDX",3)) {
        if(!cap)ids=entries<U>(src,"IDNT");
        require(!p.empty()&&p.size()==n.size()&&n.size()==uv.size()&&p.size()==bones.size()
             &&p.size()==weights.size()&&(cap||p.size()==ids.size()));
        for(auto tri:faces)for(H i:tri)require(i<p.size());
    }
    Bytes encode() const {
        require(p.size()<=65535 && faces.size()<=65535);
        Bytes out=src;
        map<U,pair<U,Bytes>> edits;
        auto replace=[&](string tag,const auto& values,U width=1){
            auto pos=find(src,tag)+16;
            U old=get(src,pos-4)*sizeof(values[0])/width;
            put(out,pos-4,U(values.size()*width));
            edits[pos]={old,Bytes((const char*)values.data(),values.size()*sizeof(values[0]))};
        };
        replace("POST",p);replace("VNRM",n);replace("UV00",uv);
        replace("BONS",bones,4);replace("BNWT",weights,4);replace("INDX",faces,3);
        if(!cap)replace("IDNT",ids);
        vector<H> material(faces.size(),0);
        bool two=get(src,find(src,"MPMR")+12)==2;
        auto ranges=[&](string tag,U size){
            auto pos=find(src,tag)+8;
            H start=two?get<H>(src,pos):0;
            require(start<=size);
            put(out,pos+(two?10:0),H(size-start));
            if(two&&tag=="MTRG")fill(material.begin()+start,material.end(),1);
        };
        ranges("MTRG",faces.size());
        if(!cap)ranges("MTR2",p.size());
        replace("MTID",material);
        auto trlt=find(src,"TRLT");
        put(out,trlt+4,U(p.size()));
        // Ссылки на массивы и треки анимации абсолютные.
        auto moved=[&](U pos){
            U result=pos;
            for(auto& [addr,change]:edits)if(addr<pos)result+=change.second.size()-change.first;
            return result;
        };
        U dir=get(src,trlt+16);
        expect(src,dir,"RFAR");expect(src,dir+8,"MPEB");
        vector<U> ptr={60,get(src,60)+24};
        for(U j=0;j<get(src,dir+4);j++){
            U slot=dir+12+4*j;
            ptr.push_back(slot);ptr.push_back(get(src,slot)+4);
        }
        U tracks=get(src,ptr[1]);
        for(U i=0;i<get(src,tracks+4);i++){
            U pos=tracks+8+36*i;
            expect(src,pos,"FRAT");
            for(U q=pos+12;q<pos+36;q+=4)if(get(src,q)!=0xffffffff)ptr.push_back(q);
        }
        for(U q:ptr)put(out,q,moved(get(src,q)));
        for(auto it=edits.rbegin();it!=edits.rend();it++)out.replace(it->first,it->second.first,it->second.second);
        for(U q:ptr)expect(out,get(out,moved(q)),src.substr(get(src,q),4));
        auto finite=[](const auto& values){
            for(auto& row:values)for(auto x:row)require(isfinite(x),"non-finite mesh attribute");
        };
        finite(p);finite(n);finite(uv);finite(weights);
        return out;
    }
    void bind(B index){bone={index,255,255,255};}
    void vertex(Point q,Point axis,Pair tex){
        require(p.size()<65535);
        if(!cap)ids.push_back(newIds.emplace(q,p.size()).first->second);
        p.push_back(pack(q));n.push_back(pack(axis));uv.push_back({float(tex[0]),float(tex[1])});
        bones.push_back(bone);weights.push_back({1,0,0,0});
    }
    void triangulate(size_t start){
        for(U i=start+1;i+1<p.size();i++)faces.push_back({H(start),H(i),H(i+1)});
    }
    void face(const Ring& pts,int color,bool fabric=false){
        auto axis=normal(pts[1]-pts[0],pts[2]-pts[0]);
        auto start=p.size();
        Point mean{};
        for(auto q:pts)mean=mean+q;
        for(auto q:pts){
            Pair t=colors.at(color);
            if(fabric){
                t[0]+=pmc?.082*q[0]/320:(q[0]-mean[0]/pts.size())*.072/256;
                t[1]-=pmc?.10*(q[2]-1190)/320:(q[2]-mean[2]/pts.size())*.072/256;
            }
            q[2]-=offset;
            for(auto& v:q)v/=1000;
            vertex(q,axis,t);
        }
        triangulate(start);
    }
    void bridge(const Ring& a,const Ring& b,int color){
        for(U i=0;i<a.size();i++){
            U j=i?i-1:a.size()-1;
            face({a[j],b[j],b[i],a[i]},color);
        }
    }
    void solid(Point center,Point size,int color,double turn=0,double bevel=0,double tilt=0,bool fabric=false){
        auto [x,y,z]=size*.5;
        double a=cos(turn),b=sin(turn),c=cos(tilt),d=sin(tilt),r=min({bevel,x*.8,z*.8});
        // Фиксируем округление синуса для колена микрофона. Разница в
        // один младший бит меняет почти нулевую Z-компоненту нормали.
        if(turn==atan2(-33.,-58.))b=-0.49452424925505922;
        vector<Pair> ring={{-x,-z},{x,-z},{x,z},{-x,z}};
        if(r)ring={{-x+r,-z},{x-r,-z},{x,-z+r},{x,z-r},{x-r,z},{-x+r,z},{-x,z-r},{-x,-z+r}};
        Ring front,back;
        for(auto [i,k]:ring){
            double u=c*i-d*k,v=d*i+c*k;
            front.push_back(Point{a*u+b*y,b*u-a*y,v}+center);
            back.push_back(Point{a*u-b*y,b*u+a*y,v}+center);
        }
        face(front,color,fabric);
        face(Ring(back.rbegin(),back.rend()),color);
        bridge(front,back,color);
    }
    void strap(Point from,Point to,double width,double height,int color){
        auto axis=to-from;
        double length=norm(axis);
        solid((from+to)*.5,{length+(pmc?0:2),width,height},color,atan2(axis[1],axis[0]),pmc?3:0,asin(axis[2]/length));
    }
};
}
