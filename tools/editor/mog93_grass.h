#pragma once
#include "mog93_textures.h"
namespace mog::builder {
inline Image ground_map(fs::path p){
    auto b=load(p);
    REQUIRE(b.size()>=18&&b[1]==0&&b[2]==2&&get<uint16_t>(b,12)==256&&get<uint16_t>(b,14)==256&&b[16]==32);
    REQUIRE((b[17]&0xd0)==0);
    Image im(256,256);
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        int row=(b[17]&32)?y:255-y;
        im.pixels[y*256+x]=bgra(get<uint32_t>(b,18+b[0]+4*(row*256+x)));
    }
    return im;
}
inline uint32_t blend(uint32_t a,uint32_t b,int t){
    uint32_t out=0;
    for(int i=0;i<32;i+=8){
        unsigned n=((a>>i)&255)*(255-t)+((b>>i)&255)*t;
        out|=((n+127)/255)<<i;
    }
    return out;
}
inline void grass(Files& files,fs::path base,const vector<Record>& records,const Image& plan,const Bytes& terrain){
    auto data=load(base/"grassMaps/region1.grass");
    REQUIRE(get<unsigned>(data,0)==1030&&data.size()==4+1030*1030*8&&plan.w==1024&&plan.h==1024);
    Image mask(1024,1024),occupied(256,256);
    auto point=[](const Record& d){auto [x,y]=d.xy();return Point{nearbyint(y),nearbyint(x)};};
    auto clear=[&](Point p,int r){auto [y,x]=p;mask.ellipse(y-r,x-r,y+r,x+r,255);};
    map<int,Point> anchors;
    for(auto& d:records)if(d.kind=="$spline_point")anchors[d.num("entity_id")]=point(d);
    for(auto& d:records){
        if(d.kind=="$spline_decal"){
            Path path;for(auto id:words(d.str("points_id")))path.push_back(anchors.at(stoi(id)));
            mask.line(path,255,81);for(auto p:path)clear(p,40);
        }else if(d.kind=="buildings"&&!starts(d.sys,{"tr_"}))clear(point(d),32);
    }
    mask.rectangle(0,514,300,729,255);mask.rectangle(800,164,959,283,255);mask.rectangle(592,744,759,875,255);
    // В .grass младшая координата X, у плана и тона грунта горизонтальная ось Y.
    auto& out=files["basis/grassMaps/mog93.grass"];out.resize(data.size());copy_n(data.begin(),4,out.begin());
    for(int x=0;x<1024;x++)for(int y=0;y<1024;y++){
        int offset=4+8*(y*1030+x),i=x*1024+y;
        auto c=plan.pixels[i];
        if(!mask.pixels[i]&&(c&255)>((c>>16)&255)&&get<uint64_t>(data,offset)){
            copy_n(data.begin()+offset,8,out.begin()+offset);
            occupied.pixels[(x/4)*256+y/4]=255;
        }
    }
    auto ground=ground_map(base/"textures/grassmaps/region1.tga");
    Image soil(256,256);Rng rng(19931003);
    for(int row=-6;row<256;row+=18)for(int col=-6;col<256;col+=18){
        int start=rng.range(233),turns=rng.range(4);
        for(int i=0;i<24;i++)for(int j=0;j<24;j++){
            int y=row+i,x=col+j;if(x<0||x>=256||y<0||y>=256)continue;
            int u=j,v=i;
            for(int t=0;t<turns;t++){int last=u;u=23-v;v=last;}
            auto& texel=soil.pixels[256*y+x];
            texel=blend(texel,ground.pixels[256*v+start+u],min(255,51*min(i,j)));
        }
    }
    double sea=sea_level(records);
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        bool keep=height(terrain,4*x+2,4*y+2)<sea;
        for(int i=max(0,x-1);i<=min(255,x+1);i++)for(int j=max(0,y-1);j<=min(255,y+1);j++)
            if(occupied.pixels[256*i+j])keep=true;
        if(keep)soil.pixels[256*x+y]=ground.pixels[256*x+y];
    }
    files["basis/textures/grassmaps/mog93.tga"]=tga(soil,"WTO Mog93 RGB");
}
}
