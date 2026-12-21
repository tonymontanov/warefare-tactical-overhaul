#pragma once
#include "mog93_builder.h"
#include "raster.h"
namespace mog::builder {
using raster::Image;
using Files=map<fs::path,Bytes>;
inline uint32_t rgba(int r,int g,int b,int a=255){
    return uint32_t(r)|(uint32_t(g)<<8)|(uint32_t(b)<<16)|(uint32_t(a)<<24);
}
inline uint32_t rgb(unsigned v){return rgba(v>>16,(v>>8)&255,v&255);}
inline uint32_t bgra(uint32_t c){return (c&0xff00ff00)|((c&255)<<16)|((c>>16)&255);}
inline Bytes tga(const Image& im,string id=""){
    bool top=!id.empty();Bytes bytes(18,0);bytes.reserve(18+id.size()+4*im.pixels.size());
    bytes[0]=id.size();bytes[2]=2;bytes[12]=im.w;bytes[13]=im.w>>8;
    bytes[14]=im.h;bytes[15]=im.h>>8;bytes[16]=32;bytes[17]=top?40:8;
    bytes.insert(bytes.end(),id.begin(),id.end());
    for(int y=0;y<im.h;y++)for(int x=0;x<im.w;x++)word(bytes,bgra(im.pixels[(top?y:im.h-1-y)*im.w+x]));
    return bytes;
}
inline Image circle_asset(){
    Image im(512,512);Rng rng(1993);
    for(int row=0;row<512;row++)for(int col=0;col<512;col++){
        double x=col-255.5,y=row-255.5,r=hypot(x,y),phi=atan2(y,x);
        double edge=r+2.2*cos(9*phi)+sin(15*phi);
        int tone=rng.range(37)-18+int(5*sin(r*.22+3*sin(phi))),alpha;array<int,3> c;
        if(edge<77){c={173,145,105};alpha=210;}
        else if(edge<89){c=int((phi+pi)*24/pi)%2?array<int,3>{94,85,66}:array<int,3>{205,192,154};alpha=234;}
        else if(edge<97){c={63,54,46};alpha=160;}
        else{
            c={110,102,87};alpha=clamp(int(nearbyint((244-edge)*3)),0,171);
            if((edge>106&&edge<111)||(edge>161&&edge<165&&cos(20*phi)>.3))c={214,202,167};
            if((129<r&&r<135)||(154<r&&r<158))tone-=12;
        }
        im.pixels[row*512+col]=rgba(c[0]+tone,c[1]+tone,c[2]+tone,alpha);
    }
    return im;
}
inline void markings(Files& files){
    Image p(1024,512),un(512,256);auto white=rgba(246,235,208,236);
    for(int x=8;x<1016;x+=72)p.rectangle(x,6,min(x+71,1016),506,rgba(106+x/72%2*7,119,68,182));
    p.rectangle(28,22,996,490,white,4);p.line({{512,22},{512,490}},white,4);
    p.ellipse(433,177,591,335,white,4);p.ellipse(507,251,517,261,white);
    for(int x:{28,996}){
        int sign=x==28?1:-1;
        for(int depth:{135,51}){
            int end=x+sign*depth,edge=depth==135?95:178;
            p.rectangle(min(x,end),edge,max(x,end),512-edge,white,4);
        }
        int spot=x+sign*93;p.ellipse(spot-4,252,spot+4,260,white);
    }
    un.rectangle(6,6,506,250,rgba(54,112,149,210));un.rectangle(6,6,506,250,white,6);
    auto letter=[&](Path path){
        un.line(path,white,28);
        for(size_t i=1;i+1<path.size();i++){
            auto [x,y]=path[i];
            un.ellipse(x-13,y-13,x+13,y+13,white);
            auto normal=[&](Point a,Point b){
                double angle=atan2(b.first-a.first,a.second-b.second);
                return Point{cos(angle),sin(angle)};
            };
            auto [u,v]=normal(path[i-1],path[i]);auto [s,t]=normal(path[i],path[i+1]);
            int r=u*t<v*s?13:-13;
            un.line({{x+trunc(r*u),y+trunc(r*v)},{x,y},{x+trunc(r*s),y+trunc(r*t)}},white,3);
        }
    };
    letter({{74,49},{74,185},{98,207},{176,207},{200,185},{200,49}});
    letter({{295,211},{295,49},{435,211},{435,49}});
    files["basis/textures/decals/mog93_pitch.tga"]=tga(p);
    files["basis/textures/decals/mog93_un.tga"]=tga(un);
    files["basis/textures/decals/mog93_k4.tga"]=tga(circle_asset());
}
inline double sea_level(const vector<Record>& records){
    for(auto& d:records)if(d.kind=="$water")return d.num("position.z");
    throw runtime_error("Missing $water");
}
inline Image minimap(const vector<Record>& records,const Bytes& terrain){
    Image im(1024,1024);double sea=sea_level(records);
    for(int x=0;x<1024;x++)for(int y=0;y<1024;y++){
        double h=height(terrain,x,y);int k=int(h*3),v=clamp(int(h)-25,-5,40);
        im.pixels[x*1024+y]=h<sea?rgba(54+k,91+k,99+k):h<sea+3?rgba(206,181,133):rgba(184-v,152-v,101-int(floor(v/2.)));
    }
    map<int,Point> points;
    for(auto& d:records)if(d.kind=="$spline_point")points[d.num("entity_id")]={d.xy().second,d.xy().first};
    for(auto& d:records){
        if(d.kind=="$spline_decal"){
            Path path;for(auto id:words(d.str("points_id")))path.push_back(points.at(stoi(id)));
            if(opt(d,"road_type")=="footway")im.line(path,rgb(0xa58b6d),2);
            else if(d.str("texture").find("offroad")!=string::npos)im.line(path,rgb(0xc8aa79),7);
            else im.line(path,rgb(0x786e60),d.str("texture").find("/2road")!=string::npos?17:10);
        }else if(d.kind=="$fence")im.line({points.at(d.num("fence_link_id1")),points.at(d.num("fence_link_id2"))},rgb(0x786449));
    }
    im.rectangle(66,572,236,664,rgb(0x948572));im.rectangle(15,670,300,690,rgb(0x5b5750));
    for(int y=24;y<288;y+=16)im.line({{y,680},{y+8,680}},rgb(0xeee8d7),3);
    im.rectangle(884,181,925,259,rgb(0x787953));im.rectangle(884,181,925,259,rgb(0xe7d4a0),2);
    im.line({{884,220},{925,220}},rgb(0xe7d4a0),2);im.ellipse(897,213,911,227,rgb(0xe7d4a0),2);
    im.rectangle(813,181,849,226,rgb(0x728d9b));im.rectangle(614,753,737,844,rgb(0x998a72));
    im.rectangle(627,842,723,865,rgb(0x6f665b));
    for(auto& d:records)if(d.kind=="buildings"){
        auto [x,y]=d.xy();auto& m=d.sys;
        if(starts(m,{"tr_"}))im.ellipse(y-3,x-3,y+3,x+3,rgb(0x676438));
        else if(starts(m,{"container_"}))im.rectangle(y-1,x-5,y+1,x+5,rgb(m.find("red")!=string::npos?0x855747:0xbc914d));
        else if(has(d,"main_building")||starts(m,{"ar_house_city","us_mil_","ar_awning","ar_chenini"})){
            double r=has(d,"main_building")?8:4;
            int color=starts(m,{"us_"})?0x868058:0xcbaa7d;
            if(opt(d,"name")=="mog112_olympic"){color=0xe5be82;r=11;}
            if(starts(m,{"ar_chenini"})){color=0xb8946b;r=7;}
            if(starts(m,{"ar_oldbuilding"})){color=0xad8963;r=m.substr(m.size()-2)=="08"?4:6;}
            if(starts(m,{"ar_mechet_03"})){color=0xe2d4b8;r=m.find("tower")!=string::npos?3:11;}
            double a=2*atan2(d.num("orientation.z"),d.num("orientation.w")),s=sin(a),c=cos(a);
            Path corners,shadow;
            for(auto [i,j]:Path{{-r,-r},{-r,r},{r,r},{r,-r}}){
                double u=y+i*s+j*c,v=x+i*c-j*s;corners.emplace_back(u,v);shadow.emplace_back(u+2,v+2);
            }
            im.polygon(shadow,rgb(0x514334));im.polygon(corners,rgb(color));corners.push_back(corners.front());
            im.line(corners,rgb(0x70563c));
        }
    }
    for(int y:{90,130,170,210}){
        im.ellipse(y-12,628,y+12,652,rgb(0x655f52));im.ellipse(y-12,628,y+12,652,rgb(0xede0ac),2);
        for(int i:{-4,4})im.line({{y+i,634},{y+i,646}},rgb(0xfff6c4),3);
        im.line({{y-4,640},{y+4,640}},rgb(0xfff6c4),3);
    }
    return im;
}
}
