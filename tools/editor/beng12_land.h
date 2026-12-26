#pragma once
#include "mog93_land.h"
#include "mog93_grass.h"
#include <wincodec.h>

namespace beng {
using namespace mog;
using namespace mog::builder;
using relief93::writeAt;
// Для движка сохраняем начальную сетку region1. Район в локальных
// координатах 0..832 м размещается симметрично в середине поверхности.
constexpr int width=1024, districtSize=832, margin=(width-districtSize)/2;
constexpr double factor=width/1024., step=width/126.;
constexpr int westEdge=76,eastEdge=750,northEdge=118,southEdge=713;

inline void checkSource(const fs::path& terrain,const Bytes& tif){
    REQUIRE(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)));
    struct Finish {~Finish(){CoUninitialize();}} finish;
    Com<IWICImagingFactory> factory;
    Com<IWICBitmapDecoder> decoder;
    Com<IWICBitmapFrameDecode> frame;
    REQUIRE(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory.p))));
    REQUIRE(SUCCEEDED(factory->CreateDecoderFromFilename((terrain/"03_level_u16.png").c_str(),nullptr,
        GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder.p)));
    REQUIRE(SUCCEEDED(decoder->GetFrame(0,&frame.p)));
    UINT w=0,h=0;WICPixelFormatGUID fmt;
    REQUIRE(SUCCEEDED(frame->GetSize(&w,&h))&&w==1025&&h==1025);
    REQUIRE(SUCCEEDED(frame->GetPixelFormat(&fmt))&&fmt==GUID_WICPixelFormat16bppGray);
    Bytes png(2*w*h);
    REQUIRE(SUCCEEDED(frame->CopyPixels(nullptr,2*w,UINT(png.size()),png.data())));
    REQUIRE(load(terrain/"03_level_u16le.raw")==png);
    double error=0;
    for(unsigned i=0;i<w*h;i++)
        error=max(error,abs(get<float>(tif,384+4*i)-get<uint16_t>(png,2*i)*(128./65535)));
    REQUIRE(error<=.001);
    cout<<"TIFF / PNG / RAW: "<<w*h<<" samples, max. difference "<<error<<" m\n";
}

// Однополосный TIFF из комплекта проекта, 1025 отсчётов через каждые 1,5 м.
// X движка растёт вниз на миникарте, Y вправо. Здесь же меняем оси.
inline Bytes importGrid(const fs::path& file){
    auto src=load(file);
    REQUIRE(src.size()==384+4*1025*1025&&!memcmp(src.data(),"II*\0",4));
    REQUIRE(get<unsigned>(src,18)==1025&&get<unsigned>(src,30)==1025&&
            get<unsigned>(src,42)==32&&get<unsigned>(src,54)==1&&get<unsigned>(src,78)==384);
    checkSource(file.parent_path(),src);
    auto at=[&](int i,int j){return get<float>(src,384+4*(min(i,1024)*1025+min(j,1024)));};
    // Участки вокруг двух дворов остаются в натуральном масштабе.
    // Смешиваем два участка исходной поверхности по диагонали между ними.
    auto sample=[&](double u,double v){
        u/=1.5;v/=1.5;
        int i=int(u),j=int(v);u-=i;v-=j;
        return ((1-u)*at(i,j)+u*at(i+1,j))*(1-v)+((1-u)*at(i,j+1)+u*at(i+1,j+1))*v;
    };
    Bytes out(sizeof(Grid));
    for(int y=0;y<129;y++)for(int x=0;x<129;x++){
        double u=min(x,126)*step-margin,v=min(y,126)*step-margin;
        double t=clamp((u+v-744.)/246.,0.,1.);
        t=t*t*(3.-2.*t);
        double h=(1.-t)*sample(u+200,v+200)+t*sample(u+404,v+571);
        REQUIRE(h>13&&h<20);
        writeAt(out,2*relief93::index(x,y),uint16_t(nearbyint(h/relief93::scale)));
    }
    return out;
}

inline Bytes virtualTerrain(const Grid& g){
    Bytes out(8+4*width*width);
    writeAt(out,0,unsigned(width));writeAt(out,4,unsigned(width));
    for(int y=0;y<width;y++)for(int x=0;x<width;x++){
        const double u=x/step,v=y/step;
        int i=int(u),j=int(v),k=relief93::index(i,j);
        const double a=u-i,b=v-j,t=(i+j)%2?max(0.,a+b-1):min(a,b);
        float h=float(relief93::scale*((1-a-b+t)*g[k]+(a-t)*g[k+1]+(b-t)*g[k+129]+t*g[k+130]));
        writeAt(out,8+4*(y*width+x),h);
    }
    return out;
}

// Общий компилятор подготавливает деревья, высоты и таблицы текстур.
// Высоты и материалы пересчитываются на всей поверхности, включая окраины.
inline void landscape(Files& files,const fs::path& base,const Grid& heights,const Image& paint){
    for(auto& [p,b]:compile_land(base,{},heights)){
        auto name=p.generic_string();
        name.replace(name.find("mog93"),5,"beng12");
        files[name]=move(b);
    }
    auto& land=files.at("basis/beng12.land");auto& data=files.at("basis/beng12.land.data");
    auto& ao=files.at("basis/beng12.land.ao");auto& opt=files.at("basis/beng12.land.opt");
    auto& phys=files.at("basis/beng12.land.physx");
    auto scaleXY=[](Bytes& b,size_t p){
        for(int i:{0,4})writeAt(b,p+i,float(get<float>(b,p+i)*factor));
    };
    scaleXY(land,20);
    REQUIRE(get<float>(land,20)==width);
    // Низкий источник света по образцу mission3, холодные сумерки и дымка.
    // Параметры находятся в конце LAND, после таблицы материалов переменной длины.
    auto light=land.size()-60;
    writeAt(land,light,-.590627f);writeAt(land,light+4,-.633371f);writeAt(land,light+8,-.5f);
    writeAt(land,light+36,.48f);writeAt(land,light+40,.58f);writeAt(land,light+44,.80f);
    writeAt(land,light+48,0xff384b66u);
    // Границы камеры и игры. Полоса за рамкой нужна для дальнего вида.
    // X движка соответствует местной координате Y.
    writeAt(land,light+16,float(northEdge+margin));writeAt(land,light+20,float(westEdge+margin));
    writeAt(land,light+24,float(southEdge+margin));writeAt(land,light+28,float(eastEdge+margin));
    auto box=[&](Bytes& b,size_t p){scaleXY(b,p);scaleXY(b,p+12);};
    auto vertex=[&](Bytes& b,size_t p,size_t n){
        scaleXY(b,p);
        double x=get<float>(b,n)/factor,y=get<float>(b,n+4)/factor,z=get<float>(b,n+8);
        double len=sqrt(x*x+y*y+z*z);
        writeAt(b,n,float(x/len));writeAt(b,n+4,float(y/len));writeAt(b,n+8,float(z/len));
    };
    box(data,8);
    for(int i=0;i<3969;i++){
        int p=36+i*560;
        box(data,p+20);
        for(int k=0;k<9;k++){
            vertex(data,p+212+k*40,p+200+k*40);
            writeAt(ao,36*i+4*k,get<float>(data,p+208+k*40)*.99f);
        }
    }
    size_t off=8;
    for(auto count=get<unsigned>(opt,4);count;count--){
        size_t n=get<unsigned>(opt,off+8),m=get<unsigned>(opt,off+12),start=off+44+4*m;
        box(opt,off+20);
        for(size_t i=0;i<n;i++)vertex(opt,start+i*68,start+i*68+12);
        off=start+n*68;
    }
    REQUIRE(off==opt.size());
    for(int i=0;i<14161;i++)scaleXY(phys,36+i*12);
    // Дерево OPC хранит квантизованные центры и полуразмеры.
    for(int i:{558228,558240,574660,574676,574688})scaleXY(phys,i);
    writeAt(phys,574672,float(681*factor));
    // Полностью заменяем маски материалов, включая все береговые тайлы шаблона.
    using namespace relief93;
    REQUIRE(paint.w==width&&paint.h==width);
    auto mask=paint.resize(2016,2016);
    mesh::Grain rng(20120911);
    auto grain=noise(rng,80),detail=noise(rng,520);
    for(int y=0;y<63;y++)for(int x=0;x<63;x++){
        unsigned total[5]={},ids[]={4,11,18,40,42};
        for(int j=y*32;j<(y+1)*32;j++)for(int i=x*32;i<(x+1)*32;i++){
            int p=j*N+i;
            auto shade=mask.pixels[i*2016+j];
            float w=(shade&255)/255.f,g=grain[p]*.055f+detail[p]*.04f;
            int b=int(255*clamp(.24f+g-.16f*w,.04f,.4f));
            int c=int(255*clamp(.27f-g*.8f-.18f*w,.04f,.36f));
            int d=int((254-b-c)*clamp(.22f+g*.6f+w*.65f,.04f,.96f));
            int v[]={255-b-c-d,b,c,d,0};
            for(int k=0;k<5;k++){land[349624+k*N*N+p]=uint8_t(v[k]);total[k]+=v[k];}
        }
        for(int k=0;k<5;k++){
            writeAt(land,48+56*(y*64+x)+4*k,ids[k]);
            writeAt(data,108+560*(y*63+x)+4*k,total[k]);
        }
    }
}

inline void checkTerrain(const Files& files,const Grid& heights,const Bytes& vt){
    auto& land=files.at("basis/beng12.land");auto& data=files.at("basis/beng12.land.data");
    auto& phys=files.at("basis/beng12.land.physx");auto& opt=files.at("basis/beng12.land.opt");
    REQUIRE(get<float>(land,20)==width&&abs(get<float>(land,24)*1024-step*2)<.0001);
    auto light=land.size()-60;
    REQUIRE(get<float>(land,light+16)==northEdge+margin&&get<float>(land,light+20)==westEdge+margin);
    REQUIRE(get<float>(land,light+24)==southEdge+margin&&get<float>(land,light+28)==eastEdge+margin);
    REQUIRE(get<float>(data,20)==width&&get<float>(data,24)==width);
    REQUIRE(get<unsigned>(vt,0)==width&&get<unsigned>(vt,4)==width&&vt.size()==8+4*width*width);
    auto verify=[&](const Bytes& b,size_t p){
        double u=get<float>(b,p)/step,v=get<float>(b,p+4)/step,h=get<float>(b,p+8);
        int i=int(nearbyint(u)),j=int(nearbyint(v));
        REQUIRE(abs(u-i)<.0001&&abs(v-j)<.0001);
        REQUIRE(abs(heights[relief93::index(i,j)]*relief93::scale-h)<.001);
    };
    for(int i=0;i<3969;i++){
        for(int j=0;j<9;j++)verify(data,248+560*i+40*j);
        unsigned total=0;
        for(int k=0;k<5;k++)total+=get<unsigned>(data,108+560*i+4*k);
        REQUIRE(total==255*1024);
    }
    size_t off=8;
    for(auto count=get<unsigned>(opt,4);count;count--){
        size_t n=get<unsigned>(opt,off+8),m=get<unsigned>(opt,off+12);
        off+=44+m*4;
        for(size_t j=0;j<n;j++,off+=68)verify(opt,off);
    }
    for(int i=0;i<14161;i++)verify(phys,36+12*i);
    // Проверяем не только узлы, но и направление диагонали каждой ячейки.
    auto z=[&](int x,int y){return double(get<float>(vt,8+4*(y*width+x)));};
    double worst=0;
    for(int i=0;i<27848;i++){
        double p[3]{};
        for(int j=0;j<3;j++){
            auto k=get<uint16_t>(phys,169968+6*i+j*2);REQUIRE(k<14161);
            for(int n=0;n<3;n++)p[n]+=get<float>(phys,36+12*k+4*n)/3.;
        }
        int x=int(p[0]),y=int(p[1]);double u=p[0]-x,v=p[1]-y;
        double h=((1-u)*z(x,y)+u*z(x+1,y))*(1-v)+((1-u)*z(x,y+1)+u*z(x+1,y+1))*v;
        worst=max(worst,abs(h-p[2]));
    }
    cout<<"PhysX / VT: 27848 triangles, max. difference "<<worst<<" m\n";
    REQUIRE(worst<.001);
}
}
