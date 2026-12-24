#pragma once
// Сравнение ближних MLD в исходной позе и на первом кадре анимации.
#include "skin.h"
#include <gdiplus.h>
namespace mesh {
using Mat=array<float,16>;
Mat mul(Mat a,Mat b){
    Mat c{};
    for(int i=0;i<4;i++)for(int j=0;j<4;j++)for(int k=0;k<4;k++)
        c[4*i+j]+=a[4*i+k]*b[4*k+j];
    return c;
}
Mat local(const Bytes& b,U offset){
    auto f=[&](U field,int i){return get<float>(b,get(b,offset+field)+8+i*4);};
    float x=f(24,0),y=f(24,1),z=f(24,2),w=f(24,3);
    return {1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w),0,
            2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w),0,
            2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y),0,
            f(16,0),f(16,1),f(16,2),1};
}
string label(const Bytes& data,U pos){
    auto p=get(data,pos+8);
    auto key=data.substr(p,find(data.substr(p),string(1,'\0')));
    // У ar_sniper суффикс 01 дублирует номер скелета.
    if(key.size()>7&&key.substr(key.size()-2)=="01")key.resize(key.size()-2);
    return key;
}
bool reflected(const Bytes& b){
    auto m=get<Mat>(b,find(b,"LBOM")+16);
    double det=m[0]*(m[5]*m[10]-m[6]*m[9])-m[1]*(m[4]*m[10]-m[6]*m[8])
              +m[2]*(m[4]*m[9]-m[5]*m[8]);
    require(abs(det)>.1,"singular binding");
    return det<0;
}
void pose(Skin& s,const Bytes& clip,map<string,Mat>* joints=nullptr){
    map<string,Mat> tracks;
    U start=get(clip,get(clip,60)+24);
    for(U i=0;i<get(clip,start+4);i++){
        auto t=start+8+i*36;
        tracks[label(clip,t)]=local(clip,t);
    }
    auto& b=s.src;
    map<U,Mat> world;
    for(U i=get(b,44)+8;b.compare(i,8,"FRAMSTRF")==0;i+=92){
        U parent=get(b,i+12);
        auto name=label(b,i);
        auto m=tracks.count(name)?tracks.at(name):get<Mat>(b,i+16);
        world[i]=parent==0xffffffff?m:mul(m,world.at(parent));
        if(joints)(*joints)[name]=world[i];
    }
    require(world.size()>=18,"pose hierarchy");
    auto tr=entries<Mat>(b,"LBOM");
    // Перевод из зеркального пространства привязки только для просмотра.
    if(reflected(b))for(auto& m:tr)for(int j=0;j<3;j++)m[j]=-m[j];
    for(U i=0;i<tr.size();i++)tr[i]=mul(tr[i],world.at(get(b,find(b,"LCBN")+20+4*i)));
    for(U i=0;i<s.p.size();i++){
        auto skin=[&](V input,bool point){
            Point r{};
            for(int j=0;j<4;j++)if(s.weights[i][j]>0){
                auto& m=tr.at(s.bones[i][j]);
                for(int k=0;k<3;k++)r[k]+=s.weights[i][j]*(input[0]*m[k]+input[1]*m[4+k]+input[2]*m[8+k]+(point?m[12+k]:0));
            }
            return pack(point?r:unit(r));
        };
        s.p[i]=skin(s.p[i],true);
        s.n[i]=skin(s.n[i],false);
    }
}
inline fs::path populationGame="D:/Games/Warfare";
inline fs::path populationBasis="basis";
struct Texture {
    Bytes b;
    explicit Texture(string name){
        auto path=fs::path("textures/people")/(name+".dds");
        b=read(fs::exists(populationBasis/path)?populationBasis/path:populationGame/"basis"/path);
        require(b.substr(84,4)=="DXT1"||b.substr(84,4)=="DXT5"||b.substr(84,4)=="DXT3",name);
    }
    Point sample(double u,double v)const{
        int w=get(b,16),h=get(b,12),x=int((u-floor(u))*w),y=int((v-floor(v))*h);
        U stride=b[87]=='1'?8:16;
        U p=128+stride*((y/4)*(w/4)+x/4)+stride-8;
        auto rgb=[](H n)->Point{return {(n>>11)*255./31,((n>>5)&63)*255./63,(n&31)*255./31};};
        H a=get<H>(b,p),c=get<H>(b,p+2);
        int i=(get(b,p+4)>>(2*((y%4)*4+x%4)))&3;
        double t=i<2?i:(a>c?(i-1)/3.:.5);
        return rgb(a)*(1-t)+rgb(c)*t;
    }
};
using namespace Gdiplus;
constexpr int W=455,Ht=600;
inline void render(Bitmap& sheet,int col,int row,const Bytes& b,const Bytes& anim,double yaw,
                   double scale=540,Point focus={0,0,1.86-Ht/540.}){
    Skin model(b,get(b,4)==1);
    if(!anim.empty())pose(model,anim);
    vector<Texture> tex;
    for(size_t p=0;(p=b.find("people\\",p))!=string::npos;){
        p+=7;
        tex.emplace_back(b.substr(p,b.find(".tga",p)-p));
    }
    auto mat=entries<H>(b,"MTID");
    constexpr int width=W*2,height=Ht*2;
    vector<float> depth(width*height,-100);
    vector<U> image(width*height,0xff202932);
    auto root=local(anim,get(anim,get(anim,60)+24)+8);
    vector<Point> screen;
    for(auto q:model.p){
        q[0]-=root[12]+focus[0];q[1]-=root[13]+focus[1];
        double x=q[0]*cos(yaw)+q[1]*sin(yaw), y=q[1]*cos(yaw)-q[0]*sin(yaw);
        screen.push_back({width*.5+scale*x,height*.5+scale*(focus[2]-q[2]),-y});
    }
    for(U j=0;j<model.faces.size();j++){
        auto f=model.faces[j];
        Point a=screen[f[0]],d=screen[f[1]]-a,e=screen[f[2]]-a;
        double det=d[0]*e[1]-e[0]*d[1];
        if(det>=-1e-6)continue;
        int xmin=max(0,int(a[0]+min({0.,d[0],e[0]}))),xmax=min(width-1,int(a[0]+max({0.,d[0],e[0]})));
        int ymin=max(0,int(a[1]+min({0.,d[1],e[1]}))),ymax=min(height-1,int(a[1]+max({0.,d[1],e[1]})));
        for(int y=ymin;y<=ymax;y++)for(int x=xmin;x<=xmax;x++){
            double dx=x-a[0],dy=y-a[1],s=(dx*e[1]-dy*e[0])/det,t=(dy*d[0]-dx*d[1])/det;
            int k=y*width+x;
            double z=a[2]+s*d[2]+t*e[2];
            if(s<0||t<0||s+t>1||z<=depth[k])continue;
            depth[k]=z;
            auto at=[&](const auto& values,int i){return values[f[0]][i]*(1-s-t)+values[f[1]][i]*s+values[f[2]][i]*t;};
            auto c=tex.at(mat[j]).sample(at(model.uv,0),at(model.uv,1));
            double l=.72+.59*max(0.,-.30*at(model.n,0)-.66*at(model.n,1)+.68*at(model.n,2));
            U pixel=255;
            for(double value:c)pixel=(pixel<<8)+U(clamp(l*value+3,0.,255.));
            image[k]=pixel;
        }
    }
    Bitmap frame(width,height,4*width,PixelFormat32bppARGB,(BYTE*)image.data());
    Graphics g(&sheet);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.DrawImage(&frame,10+col*(W+10),62+row*(Ht+10),W,Ht);
}

struct Sheet {
    ULONG_PTR token{};
    unique_ptr<Bitmap> image;
    Sheet(int rows){
        GdiplusStartupInput input;
        require(GdiplusStartup(&token,&input,nullptr)==Ok);
        image=make_unique<Bitmap>(2*W+30,rows*(Ht+10)+72);
        Graphics g(image.get());
        g.Clear(Color(16,23,29));
        Gdiplus::Font font(L"Segoe UI",22,FontStyleBold,UnitPixel);
        SolidBrush gray(Color(193,204,215)),green(Color(182,217,155));
        g.DrawString(L"До",-1,&font,PointF(24,15),&gray);
        g.DrawString(L"После",-1,&font,PointF(W+34,15),&green);
    }
    void row(int i,const Bytes& a,const Bytes& b,const Bytes& clip,double yaw){
        render(*image,0,i,a,clip,yaw);
        render(*image,1,i,b,clip,yaw);
    }
    void write(fs::path path){
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        require(image->Save(path.c_str(),&png,nullptr)==Ok);
    }
    ~Sheet(){image.reset();GdiplusShutdown(token);}
};
}
