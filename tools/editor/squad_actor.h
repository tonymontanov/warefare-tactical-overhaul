#pragma once
#include "population_view.h"
#include "../tests/infantry_meshes.h"
#include <sstream>
namespace mesh {
inline Bytes asset(const fs::path& rel){
    return read(fs::exists(populationBasis/rel)?populationBasis/rel:populationGame/"basis"/rel);
}
struct Actor {
    string skin,clip,gun;
    double angle,x,ground;
};
template<int ss> struct ActorCanvas {
    static constexpr int w=170*ss,h=110*ss;
    vector<U> image=vector<U>(w*h);
    vector<float> depth=vector<float>(w*h);
    double scale=53*ss;
    vector<array<double,3>> shadows;
    void actor(Actor a){
        auto path=fs::path("animations/new/skin")/(a.skin+".mld");
        auto data=asset(path);
        auto rel=fs::path("animations/new/anim")/(a.clip+".mld");
        auto clip=asset(rel);
        Skin body(data,get(data,4)==1);
        map<string,Mat> joints;
        pose(body,clip,&joints);
        double co=cos(a.angle),si=sin(a.angle),lo=10,hi=-10,zmin=10;
        for(auto q:body.p){
            double x=q[0]*co+q[1]*si;
            lo=min(lo,x);hi=max(hi,x);zmin=min(zmin,double(q[2]));
        }
        double center=(lo+hi)/2;
        shadows.push_back({a.x,a.ground-1,max(18.,(hi-lo)*scale/(1.9*ss))});
        auto project=[&](Point q)->Point{
            double x=q[0]*co+q[1]*si,y=q[1]*co-q[0]*si;
            return {ss*a.x+scale*(x-center),ss*a.ground-scale*(q[2]-zmin),-y};
        };
        fill(depth.begin(),depth.end(),-100);
        auto draw=[&](const Bytes& b,const vector<V>& positions,const vector<V>& normals,
                      const vector<Tex>& uv,const vector<Face>& faces,bool gun){
            vector<Texture> tex;
            for(size_t p=0;(p=b.find("people\\",p))!=string::npos;){
                p+=7;
                tex.emplace_back(b.substr(p,b.find(".tga",p)-p));
            }
            vector<H> mat(faces.size());
            if(tex.size()>1)mat=entries<H>(b,"MTID");
            vector<Point> screen;
            for(auto q:positions)screen.push_back(project({q[0],q[1],q[2]}));
            for(U j=0;j<faces.size();j++){
                auto f=faces[j];
                Point p=screen.at(f[0]),d=screen.at(f[1])-p,e=screen.at(f[2])-p;
                double det=d[0]*e[1]-e[0]*d[1];
                if(abs(det)<1e-6)continue;
                int x0=int(p[0]+min({0.,d[0],e[0]})),x1=int(p[0]+max({0.,d[0],e[0]}));
                int y0=int(p[1]+min({0.,d[1],e[1]})),y1=int(p[1]+max({0.,d[1],e[1]}));
                require(x0>=0&&x1<w&&y0>=0&&y1<h,a.skin+" "+a.clip+" "+to_string(x0)+","+to_string(y0)+".."+to_string(x1)+","+to_string(y1));
                for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                    double dx=x-p[0],dy=y-p[1],s=(dx*e[1]-dy*e[0])/det,t=(dy*d[0]-dx*d[1])/det;
                    int k=y*w+x;
                    double z=p[2]+s*d[2]+t*e[2];
                    if(s<0||t<0||s+t>1||z<=depth[k])continue;
                    depth[k]=z;
                    auto at=[&](const auto& v,int i){return v[f[0]][i]*(1-s-t)+v[f[1]][i]*s+v[f[2]][i]*t;};
                    auto c=tex.at(mat.at(j)).sample(at(uv,0),at(uv,1));
                    double nx=at(normals,0),ny=at(normals,1),nz=at(normals,2);
                    double light=(gun?.79:.79)+.59*max(0.,-.30*(nx*co+ny*si)-.58*(ny*co-nx*si)+.75*nz);
                    U pixel=255;
                    for(double value:c)pixel=(pixel<<8)+U(clamp(light*value+4,0.,255.));
                    image[k]=pixel;
                }
            }
        };
        draw(data,body.p,body.n,body.uv,body.faces,false);
        if(a.gun.empty())return;
        auto model=asset(fs::path("models/other")/(a.gun+".mld"));
        auto pos=entries<V>(model,"POST"),n=entries<V>(model,"VNRM");
        auto hand=[&](string side)->Point{
            auto m=joints.at("Bip01_"+side+"_Hand");
            return {m[12],m[13],m[14]};
        };
        // В кадрах стрельбы ось прицеливания совпадает с X. В походной позе её задают кисти.
        auto r=hand("R"),l=hand("L");
        auto front=unit(l-r);
        front=unit({front[0],front[1],front[2]*.37});
        Point up={0,0,1};
        if(a.gun=="metis"||a.gun=="podnos"){
            // У «Метиса» наклон POST компенсируется поворотом FRAM.
            front=a.gun=="metis"?unit({.401168,0,-.773867}):Point{1,0,0};
            r={r[0]+(a.gun=="metis"?.35:.12),0,zmin+(a.gun=="metis"?.268:.33)};
        }else if(a.gun=="igla"||a.gun=="stinger"){
            front=unit({1,0,.21});r=r+Point{.018,.04,-.04};
        }else if(a.gun=="javelin"||a.gun=="wto_rpg7"||a.gun=="rpoa"){
            front={1,0,0};
            r=r+Point{a.gun=="javelin"?-.12:.01,.065,a.gun=="wto_rpg7"?.125:.09};
        }else {
            if(a.clip!="st_stay_calm_m16")front={1,0,0};
            // После seatWeapon центр хвата находится в начале координат FRAM.
            if(grips.count(a.gun)){
                auto frame=find(model,"FRAM")+16;
                auto offset=get<V>(model,frame+48);
                for(auto& q:pos)q=pack(unpack(q)*get<float>(model,frame)+unpack(offset));
                r=r+front*.036+Point{0,.07,.032};
            }else r=r+front*.26+Point{0,.07,.07};
        }
        auto side=normal(up,front);
        up=normal(front,side);
        auto rotate=[&](V q){return front*q[0]+side*q[1]+up*q[2];};
        for(auto& q:pos)q=pack(rotate(q)+r);
        for(auto& q:n)q=pack(rotate(q));
        draw(model,pos,n,entries<Tex>(model,"UV00"),entries<Face>(model,"INDX",3),true);
    }
};
}
