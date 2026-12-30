#pragma once
#include "vehicle_mesh.h"
#include "population_view.h"
#include "weapon_atlas.h"
namespace mesh {
inline vector<string> paint(const Vehicle& v){
    auto& b=v.src;
    vector<string> result;
    for(U i=0;i<v.materialCount;i++){
        U mat=get(b,get(b,52)+8+24*i+12);
        expect(b,mat+8,"MSASSMPL");
        auto key=get(b,get(b,mat+20)+20);
        auto x=v.labelAt(key+8);
        replace(x.begin(),x.end(),'\\','/');
        if(x.rfind("w:/textures/",0)==0)x.erase(0,12);
        result.push_back(x.substr(0,x.size()-4));
    }
    return result;
}
inline map<string,Mat> locations(const Vehicle& v,map<U,Mat>* bySlot=nullptr) {
    auto& b=v.src;
    map<U,Mat> matrices;
    map<string,Mat> r;
    for(U j=get(b,44)+8;b.compare(j,8,"FRAMSTRF")==0;j+=92){
        auto parent=get(b,j+12);
        auto m=get<Mat>(b,j+16);
        auto world=matrices[j]=parent==0xffffffff?m:mul(m,matrices.at(parent));
        auto parts=get(b,j+80);
        if(parts==0xffffffff)continue;
        for(U k=0;k<get(b,parts+4);k++){
            U slot=get(b,parts+12+4*k);
            r[v.labelAt(slot+8)]=world;
            if(bySlot)(*bySlot)[slot]=world;
        }
    }
    return r;
}
inline Point worldPoint(Mat m,V q,bool normal=false){
    Point p{};
    for(int i=0;i<3;i++)p[i]=q[0]*m[i]+q[1]*m[i+4]+q[2]*m[i+8]+(normal?0:m[i+12]);
    return p;
}
// Для карточек координаты центра заданы в пикселях при размере 170x110.
struct CardCamera {
    double yaw,tilt,roll,x,y,scale,perspective;
};
struct GroundHit { const Part* part=nullptr; Point position{}; };
inline void drawGround(Graphics& g,const Vehicle& v,int left,int top,int w,int h,double angle,double tilt,double margin=.94,
                       const set<string>* visible=nullptr,const CardCamera* camera=nullptr,vector<GroundHit>* hits=nullptr,bool useSlots=false) {
    vector<Texture> tex;
    for(auto name:paint(v))tex.emplace_back("../"+name);
    // У Т-55 ствол пушки и пулемёт названы одинаково (turret01).
    map<U,Mat> slots;
    useSlots=useSlots||hits;
    auto world=locations(v,useSlots?&slots:nullptr);
    auto matrix=[&](const Part& part){return useSlots?slots.at(part.slot):world.at(part.name);};
    if(camera){angle=camera->yaw;tilt=camera->tilt;}
    double c=cos(angle),s=sin(angle),ct=cos(tilt),st=sin(tilt);
    double cr=camera?cos(camera->roll):1,sr=camera?sin(camera->roll):0;
    auto project=[&](Point p){
        auto [x,y,z]=p;
        double u=x*c+y*s,d=-s*x+c*y;
        if(camera){
            z-=1;
            double v=-ct*z-st*d,den=1+camera->perspective*(ct*d-st*z);
            require(den>.1,"card camera clipping");
            double k=camera->scale/den;
            return Point{camera->x+k*(u*cr-v*sr),camera->y+k*(u*sr+v*cr),-1/den};
        }
        return Point{u,-ct*z-st*d,ct*d-st*z};
    };
    double x0=1e6,x1=-x0,y0=x0,y1=-x0;
    for(auto& part:v.parts)for(auto& p:part.p){
        auto [x,y,d]=project(worldPoint(matrix(part),p));
        x0=min(x0,x);y0=min(y0,y);x1=max(x1,x);y1=max(y1,y);
    }
    int W=2*w,Ht=2*h;
    if(hits)hits->assign(W*Ht,GroundHit{});
    vector<U> pixels(W*Ht,0);
    vector<float> depth(W*Ht,1e6);
    double scale=margin*min(W/(x1-x0),Ht/(y1-y0));
    for(auto& part:v.parts){
        if(visible && !visible->count(part.name))continue;
        Mat m=matrix(part);
        vector<Point> screen;
        vector<double> light;
        for(auto& p:part.p){
            auto [x,y,d]=project(worldPoint(m,p));
            if(camera)screen.push_back({2*x+.5,2*y+.5,d});
            else screen.push_back({W*.5+(x-(x1+x0)*.5)*scale,Ht*.5+(y-(y1+y0)*.5)*scale,d});
        }
        for(auto n:part.n){
            auto [x,y,z]=worldPoint(m,n,true);
            light.push_back(.74+.59*max(0.,-.25*x-.55*y+.79*z));
        }
        for(size_t j=0;j<part.faces.size();j++){
            H i=part.faces[j][0],r=part.faces[j][1],l=part.faces[j][2];
            auto p=screen[i],a=screen[r]-p,b=screen[l]-p;
            double det=a[0]*b[1]-a[1]*b[0];if(abs(det)<1e-8)continue;
            for(int y=max(0,int(p[1]+min({0.,a[1],b[1]})));y<Ht&&y<=p[1]+max({0.,a[1],b[1]});y++)
            for(int x=max(0,int(p[0]+min({0.,a[0],b[0]})));x<W&&x<=p[0]+max({0.,a[0],b[0]});x++){
                double dx=x-p[0],dy=y-p[1],f=(dx*b[1]-dy*b[0])/det,t=(dy*a[0]-dx*a[1])/det;
                if(f<0||t<0||f+t>1)continue;
                double z=p[2]+a[2]*f+b[2]*t;
                int at=y*W+x;
                if(z>=depth[at])continue;
                if(camera){f*=screen[r][2]/z;t*=screen[l][2]/z;}
                auto uv=[&](int k){return part.uv[i][k]*(1-f-t)+part.uv[r][k]*f+part.uv[l][k]*t;};
                auto color=tex.at(part.material[j]).sample(uv(0),uv(1));
                auto brightness=light[i]*(1-f-t)+light[r]*f+light[l]*t;
                U pixel=255;
                for(auto channel:color)pixel=pixel*256+U(clamp(channel*brightness+4,0.,255.));
                pixels[at]=pixel;depth[at]=float(z);
                if(hits)(*hits)[at]={&part,worldPoint(m,part.p[i])*(1-f-t)+worldPoint(m,part.p[r])*f+worldPoint(m,part.p[l])*t};
            }
        }
    }
    Bitmap frame(W,Ht,W*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.DrawImage(&frame,left,top,w,h);
}
}
