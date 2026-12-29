#pragma once
#include "weapon_atlas.h"
namespace mesh {
// Независимый атлас Q Mini Fix. В каждом квадрате свой масштаб зерна.
// Верхние два ряда сохраняют нумерацию Shade, нижние задают отделку узлов.
inline Bytes miniFixAtlas(){
    constexpr RGB base[]={
        {18,20,22},{42,43,47},{94,92,89},{163,160,151},
        {137,138,135},{178,132,79},{28,58,66},{57,59,61},
        {51,55,61},{98,104,104},{93,89,82},{106,102,95},
        {130,120,105},{40,43,47},{103,92,79},{120,116,110}
    };
    Image img;
    for(int y=0;y<1024;y++)for(int x=0;x<1024;x++){
        int i=x%256,j=y%256,band=y/256*4+x/256;
        auto rgb=base[band];
        auto noise=[](int a,int b){
            U value=U(a)*73856093u ^ U(b)*19349663u;
            value=(value^(value>>13))*1274126177u;
            return (int(value%1001)-500)*.002;
        };
        double u=(i-128)/120.,v=(j-128)/120.;
        double n=noise(x,y),patch=sin(i*.042+j*.068)+cos(i*.071-j*.014)+sin(i*.187+j*.052);
        double brushed=noise(i/36,j);
        double d=4*n+1.7*patch+4*brushed;
        if(band==8){ // Рельеф полимерной рукояти.
            int a=(i+j)%9,b=(i-j+270)%9;
            d=7*n+((a<2||b<2)?-14:(a<4||b<4)?8:1);
        }else if(band==6){
            double r=hypot(u,v),shine=exp(-19*((u+.29)*(u+.29)+(v+.47)*(v+.47)));
            double flare=exp(-180*pow(v+.36-.26*u,2));
            double edge=clamp((.97-r)*6,0.,1.);
            rgb={int(14+edge*(24+74*shine+39*flare)),
                 int(18+edge*(49+107*shine+66*flare)),
                 int(23+edge*(63+121*shine+71*flare))};
            d=-8*v;
        }else if(band==9){
            d+=9*noise(i/12,j/31)+10*u-17*abs(v);
        }else if(band==10){
            d+=8*noise(i,j/25)+5*sin(j*.092+i*.007);
            if((i+2*j)%101<2&&n>.22)d+=25;
        }else if(band==11||band==12||band==15){
            d+=8*brushed-10*v;
            if(j%53==0&&noise(i/21,j)>.23)d+=19;
        }else if(band==13){
            d=4*n+4*brushed+5*patch+4*sin(i*1.3);
        }else if(band==5)d+=18*brushed+14*sin(.018*i+.061*j);
        else if(band==1)d=8*n+4*noise(i/3,j/3);
        if(band!=6){
            int edge=min({i,j,255-i,255-j});
            if(edge<12)d+=(12-edge)*(noise(i/4,j/4)>.33?2.5:.85);
            if(edge<6)d-=22;
        }
        for(auto& c:rgb)c=clamp(int(c+d),4,238);
        img.push_back(rgb);
    }
    Bytes out(128,0);
    out.replace(0,4,"DDS ");
    put(out,4,124);put(out,8,0xa1007);put(out,12,1024);put(out,16,1024);
    put(out,20,524288);put(out,28,11);put(out,76,32);put(out,80,4);
    out.replace(84,4,"DXT1");put(out,108,0x401008);
    for(int w=1024;w;w/=2){
        dxt1(out,img,w,w);
        if(w==1)break;
        Image next;
        for(int y=0;y<w;y+=2)for(int x=0;x<w;x+=2){
            RGB p{};
            for(int j:{0,1})for(int i:{0,1})for(int k=0;k<3;k++)p[k]+=img[(y+j)*w+x+i][k];
            for(auto& c:p)c=(c+2)/4;
            next.push_back(p);
        }
        img=std::move(next);
    }
    return out;
}
}
