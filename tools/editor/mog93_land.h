#pragma once
#include "mog93_io.h"
#include "grain.h"
#include "raster.h"
namespace mog {
using Grid=std::array<uint16_t,129*129>;
namespace relief93 {
constexpr double spacing=1024./126, scale=256./65535;
using Vec=vector<double>;
// Монотонная кусочно-кубическая интерполяция профилей и береговой линии.
struct Pchip {
    Vec x,y,d;
    Pchip(Vec xx,Vec yy):x(xx),y(yy),d(x.size()){
        int n=x.size();
        Vec h(n-1),s(n-1);
        for(int i=0;i<n-1;i++){h[i]=x[i+1]-x[i];s[i]=(y[i+1]-y[i])/h[i];}
        for(int i=1;i<n-1;i++)if(s[i-1]*s[i]>0){
            double a=2*h[i]+h[i-1],b=h[i]+2*h[i-1];
            d[i]=(a+b)/(a/s[i-1]+b/s[i]);
        }
        auto end=[&](int i,int j){
            double m=((2*h[i]+h[j])*s[i]-h[i]*s[j])/(h[i]+h[j]);
            if(m*s[i]<=0)return 0.;
            if(s[i]*s[j]<=0&&abs(m)>3*abs(s[i]))return 3*s[i];
            return m;
        };
        d[0]=end(0,1);d[n-1]=end(n-2,n-3);
    }
    double operator()(double t)const{
        int i=clamp(int(upper_bound(x.begin(),x.end(),t)-x.begin())-1,0,int(x.size())-2);
        double h=x[i+1]-x[i],a=t-x[i],s=(y[i+1]-y[i])/h;
        return y[i]+a*(d[i]+a*((3*s-2*d[i]-d[i+1])/h+a*(d[i]+d[i+1]-2*s)/(h*h)));
    }
};
inline const Pchip shore({0,65,135,178,240,310,383,475,540,580,616,645,712,742,790,840,922,978,1030},
                         {834,829,815,834,822,816,811,843,860,867,856,856,856,864,882,870,853,831,812});
template<class T> void blur(vector<T>&data,int size,int sigma){
    int radius=sigma*4;
    Vec w(radius+1);double norm=0;
    for(int k=0;k<=radius;k++){w[k]=exp(-.5*k*k/(sigma*sigma));norm+=w[k]*(k?2:1);}
    for(auto &v:w)v/=norm;
    vector<T> tmp(data.size());
    auto mirror=[&](int i){return i<0?-1-i:i<size?i:2*size-i-1;};
    for(int stride:{size,1}){
        for(int y=0;y<size;y++)for(int x=0;x<size;x++){
            int i=y*size+x,p=stride==1?x:y,start=i-stride*p;
            double sum=data[i]*w[0];
            for(int k=radius;k>0;k--)sum+=w[k]*(double(data[start+stride*mirror(p-k)])+data[start+stride*mirror(p+k)]);
            tmp[i]=T(sum);
        }
        data.swap(tmp);
    }
}
template<class T> void writeAt(Bytes &b,size_t off,T v){
    REQUIRE(off<=b.size()&&sizeof(T)<=b.size()-off);memcpy(b.data()+off,&v,sizeof v);
}
inline int index(int x,int y){REQUIRE(x>=0&&x<129&&y>=0&&y<129);return y*129+x;}
inline int coord(double x){return int(nearbyint(x/spacing));}
}
inline Grid grid(){
    using namespace relief93;
    vector<Pchip> rows;
    for(auto &p:vector<Vec>{
        {16,16,16,16,15,15,14,14,13,14},{15,15,15,14,14,13,13,12,12,13},
        {13,13,13,13,12,12,11,11,11,11},{12,12,12,12,11,10,10,10,10,10},
        {10,10,10,10,10,9,8,8,8,8},{7,7,8,8,8,8,8,8,7,6},
        {6,6,6,6,7,8,8,7,6,5},{5,5,5,5,5,6,6,5,4,4},{4,4,4,4,4,4,4,4,3,3}})
        rows.emplace_back(Vec{0,130,270,390,510,610,700,810,920,1030},p);
    Grid heights{};
    Vec noise(heights.size());mesh::Grain rng(19931003);
    for(auto&v:noise)v=rng.normal();
    blur(noise,129,2);
    auto smooth=[](double t){t=clamp(t,0.,1.);return t*t*(3-2*t);};
    for(int j=0;j<=126;j++){
        double y=j*spacing;
        Vec slices;for(auto&r:rows)slices.push_back(r(y));
        Pchip profile({0,135,250,365,470,555,635,735,900},slices);
        for(int i=0;i<=126;i++){
            double x=i*spacing,z=profile(x);
            auto hill=[&](double a,double b,double rx,double ry,double slope=0.){
                double u=(x-a+slope*(y-b))/rx,v=(y-b)/ry;return exp(-u*u-v*v);
            };
            z+=1.25*hill(175,442,100,220,.28)-.85*hill(480,414,75,186,.26);
            z+=1.35*hill(632,556,85,110,.4)-1.2*hill(358,703,90,110);
            z+=.9*hill(420,862,66,92)+.55*hill(290,205,96,142);
            z+=noise[index(i,j)]*.28;
            auto platform=[&](double a,double b,double dx,double dy,double h,double blend){
                z+=(h-z)*(1-smooth((abs(x-a)-dx)/blend))*(1-smooth((abs(y-b)-dy)/blend));
            };
            platform(641,144,72,168,6.18,96);platform(220,882,62,81,11,82);
            platform(345,339,33,38,12.32,54);platform(800,673,47,76,5.48,73);
            double d=shore(y)-x,port=smooth((94-abs(y-670))/26),u=(d-34)/10;
            double surf=clamp(d/11,-9.,6.)+.4*sin(d/6)*smooth(-d/28);
            surf+=(1-port)*(.64+.32*sin(y/17))*exp(-u*u);
            surf+=port*smooth((d+91)/78)*(clamp(d*.72,-8.,5.48)-surf);
            z+=(surf-z)*(1-smooth((d-24+17*port)/(46-37*port)));
            heights[index(i,j)]=uint16_t(nearbyint((z+12.02)/scale));
        }
    }
    return heights;
}
inline Bytes vt(const Grid&g){
    using namespace relief93;
    Bytes b(8+4*1024*1024);
    writeAt(b,0,1024u);writeAt(b,4,1024u);
    for(int j=0;j<1024;j++)for(int i=0;i<1024;i++){
        double u=i/spacing,v=j/spacing;int x=int(u),y=int(v),k=index(x,y);
        double a=u-x,c=v-y,z=g[k]*scale,dx=g[k+1]*scale-z,dy=g[k+129]*scale-z,cross=g[k+130]*scale-z-dx-dy;
        double t=(x+y)%2?max(0.,a+c-1):min(a,c);
        writeAt(b,8+4*(j*1024+i),float(z+a*dx+c*dy+t*cross));
    }
    return b;
}
namespace relief93 {
constexpr int N=2048;
using Plane=vector<float>;
// Отдельные проходы бикубического фильтра с промежуточным округлением до float.
inline Plane noise(mesh::Grain& rng,int n){
    Plane src(n*n),tmp(n*N),out(N*N);
    for(auto&v:src)v=float(rng.normal());
    struct Filter{int a,b;double w[4];};
    vector<Filter> kernels(N);
    for(int i=0;i<N;i++){
        double c=(i+.5)*n/N;
        auto&f=kernels[i];
        f.a=max(0,int(c-1.5));f.b=min(n,int(c+2.5));
        double sum=0;
        for(int j=f.a;j<f.b;j++){
            double x=abs(j-c+.5);
            double w=x<1?((1.5*x-2.5)*x*x+1):(((-.5*x+2.5)*x-4)*x+2);
            f.w[j-f.a]=w;sum+=w;
        }
        for(int j=f.a;j<f.b;j++)f.w[j-f.a]/=sum;
    }
    for(int y=0;y<n;y++)for(int x=0;x<N;x++){
        auto &f=kernels[x];double v=0;
        for(int j=f.a;j<f.b;j++)v+=src[y*n+j]*f.w[j-f.a];
        tmp[y*N+x]=float(v);
    }
    for(int y=0;y<N;y++)for(int x=0;x<N;x++){
        auto &f=kernels[y];double v=0;
        for(int j=f.a;j<f.b;j++)v+=tmp[j*N+x]*f.w[j-f.a];
        out[y*N+x]=float(v);
    }
    return out;
}
using Bounds=array<int,4>;
inline const Bounds concrete[]={{35,3,43,18},{47,37,53,46}};
inline Plane worn(const vector<Record>&records){
    raster::Image mask(N,N);
    auto px=[](double v){return nearbyint(v*16/spacing);};
    map<int,Point> pts;
    for(auto&r:records)if(r.kind=="$spline_point"||(r.kind=="buildings"&&starts(r.sys,{"ar_"}))){
        auto [x,y]=r.xy();double a=px(x),b=px(y);
        if(r.kind=="$spline_point")pts[int(r.num("entity_id"))]={a,b};
        else mask.ellipse(a-18,b-18,a+18,b+18,118);
    }
    for(auto&r:records)if(r.kind=="$spline_decal"){
        raster::Points p;
        for(auto&v:words(r.str("points_id")))p.push_back(pts.at(stoi(v)));
        mask.line(p,215,r.text.count("road_type")&&r.str("road_type")=="footway"?6:26);
    }
    for(auto [a,b,c,d]:{Bounds{568,52,697,282},Bounds{766,607,850,738},Bounds{169,875,271,935}})
        mask.rectangle(px(a),px(b),px(c),px(d),200);
    Plane w(mask.pixels.begin(),mask.pixels.end());
    blur(w,N,4);
    for(auto &v:w)v/=255;
    return w;
}
inline void layers(Bytes &land,Bytes &data,const vector<Record>&records){
    for(int y=0;y<63;y++)for(int x=0;x<63;x++){
        unsigned ids[]={4,11,18,40,42};
        for(auto [l,t,r,b]:concrete)if(x>=l&&x<r&&y>=t&&y<b)ids[4]=71;
        for(int k=0;k<5;k++)writeAt(land,48+56*(y*64+x)+4*k,ids[k]);
    }
    auto wear=worn(records);
    mesh::Grain rng(1993);
    auto grain=noise(rng,65);
    for(auto &v:grain)v*=.069f;
    for(auto [n,mul]:{pair{312,.045f},pair{1024,.025f}}){
        auto extra=noise(rng,n);
        for(int i=0;i<N*N;i++)grain[i]+=extra[i]*mul;
    }
    auto small=noise(rng,34);
    vector<array<unsigned,5>> sums(4096);
    REQUIRE(land.size()>21321144);
    for(int y=0;y<N;y++){
        double edge=shore(y*spacing/16);
        for(int x=0;x<N;x++){
            int i=y*N+x;
            float w=wear[i],g=grain[i],sand=float(clamp((65-(edge-x*spacing/16))/48,0.,1.))*(1-w);
            float a=clamp(.34f+g+.22f*w,.1f,.6f)*(1-sand);
            float b=clamp(.26f-g*.7f-.19f*w,.04f,.39f)+sand;
            float c=clamp(.23f+small[i]*.063f,.1f,.32f)*(1-sand);
            float d=(.13f+.48f*w+g*.36f)*(1-sand);
            for(auto [l,t,r,bottom]:concrete){
                int dist=min({x-l*32,r*32-1-x,y-t*32,bottom*32-1-y});
                d=float((dist>=0?3.2f+g:d)*min(abs(dist)/9.,1.));
            }
            float sum=a+b+c+d;
            int values[]={0,int(b/sum*255),int(c/sum*255),int(d/sum*255),0};
            values[0]=255-values[1]-values[2]-values[3];
            for(int k=0;k<5;k++){
                land[349624+k*N*N+i]=uint8_t(values[k]);
                sums[y/32*64+x/32][k]+=values[k];
            }
        }
    }
    for(int i=0;i<3969;i++)for(int k=0;k<5;k++)writeAt(data,108+i*560+k*4,sums[i/63*64+i%63][k]);
}
inline void tree(Bytes &land,const Grid& heights){
    auto put=[&](size_t p,int x,int y){writeAt(land,p,heights[index(x,y)]);};
    auto visit=[&](auto &self,int first,int x,int y,int step)->void{
        for(int i=0;i<4;i++){
            int p=229424+(first-1+i)*22,u=x+i%2*2*step,v=y+i/2*2*step;
            put(p,u,v+step);put(p+6,u+step,v);put(p+12,u+step,v+step);
            if(step>1){
                auto child=get<unsigned>(land,p+18);REQUIRE(child>=5&&child<=5457);
                self(self,child,u,v,step/2);
            }
        }
    };
    visit(visit,1,0,0,32);
    for(int i=0;i<4;i++)put(349588+i*6,i/2*64,i%2*64);
}
inline int vertex(const Bytes&b,size_t p){
    double x=get<float>(b,p),y=get<float>(b,p+4);
    REQUIRE(x>=-.001&&x<=1041&&y>=-.001&&y<=1041);
    return index(coord(x),coord(y));
}
inline void physics(Bytes&b,const Vec&z,float peak){
    REQUIRE(b.size()>=574700&&!memcmp(b.data(),"NXS\1MESH",8)&&!memcmp(b.data()+476312,"OPC\1",4));
    REQUIRE(get<unsigned>(b,28)==14161&&get<unsigned>(b,32)==27848);
    for(int i=0;i<14161;i++){
        int p=36+i*12;writeAt(b,p+8,float(z[vertex(b,p)]));
    }
    double s[6];
    for(int i=0;i<6;i++){s[i]=get<float>(b,558228+4*i);REQUIRE(s[i]>0&&isfinite(s[i]));}
    for(int i=0;i<4095;i++){
        int p=476328+i*20,lo[2],hi[2];
        for(int j=0;j<2;j++){
            double c=get<uint16_t>(b,p+2*j)*s[j],d=get<uint16_t>(b,p+6+2*j)*s[j+3];
            lo[j]=coord(c-d);hi[j]=coord(c+d);
            REQUIRE(lo[j]>=0&&hi[j]<=126&&hi[j]>=lo[j]);
        }
        double a=256,bottom=0;
        for(int y=lo[1];y<=hi[1];y++)for(int x=lo[0];x<=hi[0];x++){
            double h=z[index(x,y)];a=min(a,h);bottom=max(bottom,h);
        }
        writeAt(b,p+4,uint16_t(nearbyint((a+bottom)*.5/s[2])));
        writeAt(b,p+10,uint16_t(int(((bottom-a)*.5+.01)/s[5])+1));
    }
    writeAt(b,574668,peak/2);writeAt(b,574672,681.f);writeAt(b,574696,peak);
}
}
inline map<fs::path,Bytes> compile_land(const fs::path& base,const vector<Record>& records,const Grid& heights){
    using namespace relief93;
    map<fs::path,Bytes> files;
    auto original=[&](string ext)->Bytes&{
        auto&b=files["basis/mog93.land"+ext];
        b=load(base/("region1.land"+ext));return b;
    };
    auto &land=original(""),&data=original(".data"),&ao=original(".ao"),&opt=original(".opt"),&phys=original(".physx");
    REQUIRE(land.size()>21321208&&!memcmp(land.data(),"TERR\11\0\0\0",8));
    tree(land,heights);
    Vec z;for(auto h:heights)z.push_back(h*scale);
    float peak=float(*max_element(z.begin(),z.end()));
    vector<array<float,3>> normals(z.size());
    auto at=[&](int x,int y){return z[index(min(x,126),min(y,126))];};
    for(int y=0;y<129;y++)for(int x=0;x<129;x++){
        // На горизонтальных участках отрицание производной сохраняет знак нуля.
        double dx=-(at(x+1,y)-at(max(0,x-1),y))/(x?spacing*2:spacing);
        double dy=-(at(x,y+1)-at(x,max(0,y-1)))/(y?spacing*2:spacing);
        double r=sqrt(dx*dx+dy*dy+1);
        normals[index(x,y)]={float(dx/r),float(dy/r),float(1/r)};
    }
    auto ref=load(base/"mission11a.land");
    REQUIRE(ref.size()>21321208);
    auto cursor=ref.begin()+21321148;
    for(int i=0;i<11;i++){cursor=find(cursor,ref.end(),0);REQUIRE(cursor!=ref.end());++cursor;}
    REQUIRE(string(cursor,find(cursor,ref.end(),0))=="tiles/ground_09hi");
    land.erase(land.begin()+21321144,land.end()-60);
    land.insert(land.end()-60,ref.begin()+21321144,ref.end()-60);
    layers(land,data,records);
    auto project=[&](Bytes& b,size_t pos,size_t normal,size_t box,size_t count,size_t stride){
        REQUIRE(pos<=b.size()&&count<=(b.size()-pos+stride-12)/stride);
        float lo=256,hi=0;
        for(size_t i=0;i<count;i++,pos+=stride,normal+=stride){
            int k=vertex(b,pos);float h=float(z[k]);
            writeAt(b,pos+8,h);lo=min(lo,h);hi=max(hi,h);
            for(int j=0;j<3;j++)writeAt(b,normal+4*j,normals[k][j]);
        }
        writeAt(b,box+8,lo);writeAt(b,box+20,hi);
    };
    writeAt(data,28,peak);
    for(int i=0;i<3969;i++){
        int j=36+i*560;
        project(data,j+212,j+200,j+20,9,40);
        for(int k=0;k<9;k++)writeAt(ao,36*i+4*k,clamp(get<float>(data,j+208+k*40)*.99f,.87f,1.f));
    }
    size_t off=8;
    for(auto count=get<unsigned>(opt,4);count;count--){
        size_t n=get<unsigned>(opt,off+8),m=get<unsigned>(opt,off+12),start=off+44+4*m;
        REQUIRE(start<=opt.size()&&n<=(opt.size()-start)/68);
        project(opt,start,start+12,off+20,n,68);
        for(size_t i=0;i<n;i++)for(size_t k=0;k<3;k++)
            memcpy(opt.data()+start+i*68+32+k*8,opt.data()+start+i*68+24,8);
        off=start+n*68;
    }
    REQUIRE(off==opt.size());
    physics(phys,z,peak);
    return files;
}
}
