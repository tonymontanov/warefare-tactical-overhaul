#pragma once
#include "mog93_city.hpp"
namespace mog {
inline void terrain(const vector<Record>& records){
    int matches=0;
    for(auto& row:rows("scripts/species/landscapes"))if(row[1]=="mog93"&&row[2]=="mog93.land")++matches;
    REQUIRE(matches==1);
    auto land=load("basis/mog93.land"),data=load("basis/mog93.land.data"),opt=load("basis/mog93.land.opt"),
        phys=load("basis/mog93.land.physx"),vt=load("basis/mog93.land.vt");
    REQUIRE(vt.size()==8+4*1024*1024);
    constexpr double step=1024./126,scale=256./65535;
    array<unsigned,129*129> grid{};
    auto coordinate=[](double x,double y){
        REQUIRE(x>=-.001&&x<=1041&&y>=-.001&&y<=1041);
        return int(nearbyint(y/step))*129+int(nearbyint(x/step));
    };
    auto vertex=[&](const Bytes& file,size_t at,bool fill=false){
        auto index=coordinate(get<float>(file,at),get<float>(file,at+4));
        double h=get<float>(file,at+8);REQUIRE(isfinite(h)&&h>=0&&h<=256);
        if(fill)grid.at(index)=nearbyint(h/scale);
        REQUIRE(abs(h-grid.at(index)*scale)<.001);
    };
    for(int i=0;i<3969;++i)for(int j=0;j<9;++j)vertex(data,248+560*i+40*j,true);
    auto check=[&](int p,int x,int y){REQUIRE(get<unsigned short>(land,p)==grid.at(y*129+x));};
    auto visit=[&](auto& recurse,int first,int x,int y,int stride)->void{
        for(int i=0;i<4;++i){
            int p=229424+(first-1+i)*22,u=x+i%2*2*stride,v=y+i/2*2*stride;
            check(p,u,v+stride);check(p+6,u+stride,v);check(p+12,u+stride,v+stride);
            if(stride>1){
                auto child=get<unsigned>(land,p+18);REQUIRE(child>=5&&child<=5457);
                recurse(recurse,child,u,v,stride/2);
            }
        }
    };
    visit(visit,1,0,0,32);
    for(int i=0;i<4;++i)check(349588+i*6,i/2*64,i%2*64);
    auto raw=[&](int x,int y){REQUIRE(x>=0&&y>=0&&x<1024&&y<1024);return double(get<float>(vt,8+4*(1024*y+x)));};
    for(int j=0;j<1024;++j)for(int i=0;i<1024;++i){
        int x=i/step,y=j/step,k=y*129+x;double a=i/step-x,b=j/step-y;
        double z=grid[k],dx=grid[k+1]-z,dy=grid[k+129]-z,cross=grid[k+130]-z-dx-dy;
        REQUIRE(abs(raw(i,j)-scale*(z+a*dx+b*dy+cross*((x+y)%2?max(0.,a+b-1):min(a,b))))<.001);
    }
    int sums[4096][5]{};
    for(int i=0;i<2048*2048;++i){
        int sum=0;
        for(int layer=0;layer<5;++layer){
            auto a=land.at(349624+layer*2048*2048+i);
            sums[i/(2048*32)*64+i%2048/32][layer]+=a;sum+=a;
        }
        REQUIRE(sum==255);
    }
    for(int i=0;i<3969;++i){
        int k=i/63*64+i%63;
        for(int j=0;j<9;++j)vertex(data,248+560*i+40*j);
        for(int j=0;j<5;++j){
            REQUIRE(get<int>(data,108+560*i+j*4)==sums[k][j]);
            int m=get<int>(land,48+56*k+j*4),types[]={4,11,18,40,42};
            REQUIRE(m==types[j]||(j==4&&m==71));
        }
    }
    size_t off=8;
    for(unsigned blocks=get<unsigned>(opt,4);blocks;--blocks){
        size_t n=get<unsigned>(opt,off+8),m=get<unsigned>(opt,off+12);
        off+=44+m*4;REQUIRE(n>0);
        for(;n;--n,off+=68){
            vertex(opt,off);double norm=0;
            for(int j=3;j<6;++j){double v=get<float>(opt,off+j*4);norm+=v*v;}
            REQUIRE(abs(sqrt(norm)-1)<.0000101);
        }
    }
    REQUIRE(off==opt.size());
    for(int i=0;i<14161;++i)vertex(phys,36+12*i);
    for(int i=0;i<27848;++i){
        double center[3]{};
        for(int j=0;j<3;++j){
            auto v=get<unsigned short>(phys,169968+6*i+j*2);REQUIRE(v<14161);
            for(int d=0;d<3;++d)center[d]+=get<float>(phys,36+12*v+4*d)/3.;
        }
        int x=center[0],y=center[1];double a=center[0]-x,b=center[1]-y;
        REQUIRE(abs(center[2]-(1-b)*((1-a)*raw(x,y)+a*raw(x+1,y))-b*((1-a)*raw(x,y+1)+a*raw(x+1,y+1)))<.01);
    }
    auto span=[&](int x,int y,int r,int t){
        double lo=1e9,hi=-1e9;
        for(int j=y;j<t;++j)for(int i=x;i<r;++i){double h=raw(i,j);lo=min(lo,h);hi=max(hi,h);}
        return hi-lo;
    };
    REQUIRE(span(585,60,695,280)<.01&&span(175,876,265,934)<.01&&span(773,618,840,726)<.03);
    vector<Point> homes;vector<double> spacing,spans;
    for(auto& r:records)if(r.kind=="buildings"&&starts(r.sys,{"ar_house_city_","ar_oldbuilding_","ar_chenini_house_","ar_shop_","ar_cafe_"})){
        homes.push_back(r.xy());auto [a,b]=r.xy();int x=nearbyint(a),y=nearbyint(b);
        REQUIRE(abs(r.num("position.z")-raw(x,y))<.001);
        spans.push_back(span(x-8,y-8,x+9,y+9));
    }
    for(auto& p:homes){
        double best=1e9;for(auto& q:homes)if(&p!=&q)best=min(best,distance(p,q));spacing.push_back(best);
    }
    auto median=[](vector<double>& v){sort(v.begin(),v.end());return (v[v.size()/2]+v[(v.size()-1)/2])/2;};
    REQUIRE(homes.size()>1300&&median(spacing)<15&&*max_element(spans.begin(),spans.end())<1.6);
    cout<<fixed<<setprecision(2)<<"Terrain OK, "<<homes.size()<<" houses, median spacing "<<median(spacing)
        <<" m, median / max relief per lot "<<median(spans)<<" / "<<spans.back()<<" m\n";
}
}
