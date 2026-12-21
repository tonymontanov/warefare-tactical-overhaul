#pragma once
#include "skin.h"
namespace mesh {
// Приподнятый ПНВ. Обе трубки вращаются вокруг общей оси у основания.
inline Bytes helmet(const Bytes& data,bool low){
    auto directory=get(data,find(data,"TRLT")+16);
    const vector<string> tags={"POST","INDX","MTID","MPMR","MPM2","UV00","IDNT","VNRM","LCBN","LBOM","BONS","BNWT"};
    require(get(data,directory+4)==tags.size(),"unexpected mesh directory");
    for(U i=0;i<tags.size();i++)require(get(data,directory+12+4*i)==find(data,tags[i]),"bad entry "+tags[i]);
    Skin model(data,false);
    auto top=max_element(model.p.begin(),model.p.end(),[](auto a,auto b){return a[2]<b[2];})-model.p.begin();
    require(model.weights[top]==Weights{1,0,0,0},"unexpected head weights");
    model.bone=model.bones[top];
    size_t base=model.p.size(),triangles=model.faces.size();
    require(get<H>(data,find(data,"MTRG")+8)==triangles && get<H>(data,find(data,"MTR2")+8)==base);
    constexpr Pair palette[]={{84,268},{130,205},{118,386},{386,257},{493,205}};
    auto tilt=[](Point p,double cy,double cz){
        auto [x,y,z]=p;
        y-=cy;z-=cz;
        return Point{x,cy+y*cos(.30)+z*sin(.30),cz+z*cos(.30)-y*sin(.30)};
    };
    auto face=[&](Ring pts,Point axis,int color){
        auto start=model.p.size();
        auto [u,v]=palette[color];
        if(start>=base+48)axis=tilt(axis,0,0);
        for(auto q:pts){
            if(start>=base+48)q=tilt(q,-.162,1.742);
            model.vertex(q,axis,{(u+.5)/512,(v+.5)/512});
        }
        model.triangulate(start);
    };
    auto solid=[&](double x,double y,double z,double end,double w,double h,int count,int color,int lid){
        vector<Pair> ring;
        if(count==4)ring={{-w,-h},{w,-h},{w,h},{-w,h}};
        else for(int i=0;i<count;i++)ring.push_back({w*cos(2*pi*i/count),w*sin(2*pi*i/count)});
        Ring a,b;
        for(auto [u,v]:ring){
            a.push_back({x+u,y+v,z});b.push_back({x+u,y+v,end});
        }
        for(int i=0;i<count;i++){
            int j=i?i-1:count-1;
            auto [dx,dy,dz]=a[i]-a[j];
            face({a[j],a[i],b[i],b[j]},unit({dy,-dx,0}),color);
        }
        face(b,{0,0,1},lid);
        reverse(a.begin(),a.end());face(a,{0,0,-1},0);
    };
    solid(0,-.110,1.711,1.766,.026,.043,4,1,2);
    solid(0,-.149,1.741,1.772,.049,.019,4,0,1);
    for(double x:{-.033,.033}){
        solid(x,-.162,1.73,1.821,.024,0,low?6:8,1,3);
        if(!low){
            solid(x,-.162,1.795,1.814,.027,0,8,0,2);
            solid(x,-.162,1.821,1.823,.017,0,8,3,4);
        }
    }
    Bytes out=model.encode();
    for(auto [tag,stride]:map<string,U>{{"POST",12},{"INDX",2},{"MTID",2},{"UV00",8},{"IDNT",4},{"VNRM",12},{"BONS",1},{"BNWT",4}}){
        auto pos=find(data,tag)+16;
        expect(out,find(out,tag)+16,data.substr(pos,get(data,pos-4)*stride));
    }
    return out;
}
}
