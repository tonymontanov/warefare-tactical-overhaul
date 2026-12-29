#pragma once
#include "mesh_io.h"
#include "grain.h"
namespace mesh {
using RGB=array<int,3>;
using Image=vector<RGB>;
inline Image grain(bool wood) {
    constexpr RGB walnut[]={{139,81,44},{83,48,31},{49,55,59},{29,34,41},{90,95,96},{19,22,25},{30,40,36},{30,40,36}};
    constexpr RGB metal[]={{23,26,28},{41,43,43},{59,65,68},{88,93,94},{79,79,56},{118,107,79},{31,54,55},{39,45,49}};
    Grain rng(wood?21:16);
    Image out;
    for(int y=0;y<256;y++)for(int x=0;x<512;x++) {
        int band=y/32;
        RGB pixel=wood?walnut[band]:metal[band];
        double d,noise=rng.normal()*(wood?7:4);
        if(wood){
            double t=y+3*sin(x*.021+y*.08)+1.8*cos(x*.033-y*.04);
            d=y<64?8*cos(t*.65)+6*sin(t*1.6)+4*cos(t*2.7)+noise:noise*.62;
            d+=y%32<3?17:y%32>28?-15:0;
            if(y>=192)d=int(13*exp(-((x-251)*(x-251)+(y-205)*(y-205))/24.)+noise*.12);
        } else {
            d=band==4||band==5?((x+y)%4-2)*3+(y%2)*5:sin(.23*y)*2;
            d+=y%32<5?14:y%32>26?-14:0;
            d+=noise+3*sin(.048*x+.23*y);
            if(band==6)d=6*sin(x*.027+y*.09)+32*exp(-((x-234)*(x-234)/90.+(y-202)*(y-202)/9.));
        }
        for(int& v:pixel)v=clamp(int(v+d),0,255);
        out.push_back(pixel);
    }
    return out;
}
// Горизонтальная и вертикальная свёртка Lanczos-3, коэффициенты Q22.
inline Image resizeAxis(const Image& src,int in,int out,int lines,bool vertical){
    if(in==out)return src;
    Image dst(out*lines);
    double scale=double(in)/out;
    constexpr int one=1<<22;
    auto sinc=[](double t){
        t*=3.141592653589793;
        return t==0?1:sin(t)/t;
    };
    for(int i=0;i<out;i++){
        double center=(i+.5)*scale;
        int left=max(0,int(center-3*scale+.5)),right=min(in,int(center+3*scale+.5));
        vector<double> weights;
        double total=0;
        for(int k=left;k<right;k++){
            double t=(k+.5-center)/scale;
            double w=sinc(t)*sinc(t/3);
            weights.push_back(w);total+=w;
        }
        for(auto& w:weights)w=round(w/total*one);
        for(int j=0;j<lines;j++){
            auto& p=dst[vertical?i*lines+j:j*out+i];
            for(int k=left;k<right;k++){
                auto& q=src[vertical?k*lines+j:j*in+k];
                for(int c=0;c<3;c++)p[c]+=q[c]*int(weights[k-left]);
            }
            for(int& v:p)v=clamp((v+one/2)>>22,0,255);
        }
    }
    return dst;
}
inline RGB from565(H v) {
    int r=v>>11,g=(v>>5)&63,b=v&31;
    return {(r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2)};
}
inline void dxt1(Bytes& out,const Image& img,int w,int h){
    for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4){
        RGB block[16]{};
        H low=65535,high=0;
        for(int k=0;k<16;k++){
            int i=x+k%4,j=y+k/4;
            if(i>=w||j>=h)continue;
            auto [r,g,b]=block[k]=img[j*w+i];
            H v=((r>>3)<<11)|((g>>2)<<5)|(b>>3);
            low=min(low,v);high=max(high,v);
        }
        RGB a=from565(low),b=from565(high);
        U indices=0;
        for(int k=0;k<16;k++){
            float distance=0;
            int count=0;
            for(int c=0;c<3;c++)if(a[c]!=b[c]){
                distance+=float(abs(block[k][c]-a[c]))/abs(a[c]-b[c]);
                count++;
            }
            if(count){
                distance*=6/count;
                U index=distance<1?1:distance<3?3:distance<5?2:0;
                indices|=index<<(k*2);
            }
        }
        append(out,high);append(out,low);append(out,indices);
    }
}
inline Bytes atlas(bool wood,bool delta=false) {
    Bytes out(128,0);
    out.replace(0,4,"DDS ");
    put(out,4,124);put(out,8,0xa1007);put(out,12,256);put(out,16,512);
    put(out,20,65536);put(out,28,10);put(out,76,32);put(out,80,4);
    out.replace(84,4,"DXT1");put(out,88,24);put(out,108,0x401008);
    auto src=grain(wood);
    if(delta){
        constexpr RGB patches[]={{44,39,33},{87,86,59},{158,133,91}};
        for(int y=0;y<256;y++)for(int x=0;x<512;x++){
            int band=y/32;
            if(band==0||band==6)continue;
            double v=sin(.139*x+.18*y)+.65*cos(.24*x-.13*y)+.41*sin(.37*x+.25*y);
            RGB paint=patches[v<-.62?0:v>.32?2:1];
            auto& px=src[y*512+x];
            for(int i=0;i<3;i++)px[i]=(px[i]+paint[i]*(band==7?1:2))/(band==7?2:3);
        }
    }
    for(int level=0;level<10;level++){
        int w=512>>level,h=max(1,256>>level);
        auto pixels=resizeAxis(resizeAxis(src,512,w,256,false),256,h,w,true);
        dxt1(out,pixels,w,h);
    }
    return out;
}
}
