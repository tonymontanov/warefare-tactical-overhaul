#include "mog93_io.h"
#include "mog93_sizes.h"
#include "raster.h"
#include <gdiplus.h>
#include <wincrypt.h>
#include <iomanip>
#include <tuple>

namespace art {
using namespace mog;
using raster::Image;
using raster::Points;
using Color=uint32_t;
constexpr Color rgb(Color x){return 0xff000000|((x>>16)&255)|(x&0xff00)|((x&255)<<16);}
constexpr Color ink=rgb(0x183843),paper=rgb(0xfff2cf),white=rgb(0xfff3d4);

// Маски подписей Arial Bold. Смещения заданы относительно точки привязки.
struct Mask {
    double length;
    int x,y,w,h;
    Bytes alpha;
};
using Key=tuple<int,string,int>;
map<Key,Mask> labels;
void readLabels(const fs::path& path) {
    auto data=load(path);
    size_t i=0;
    auto next=[&](){int v=get<int>(data,i);i+=4;return v;};
    while(i<data.size()){
        int size=next(),stroke=next(),n=next();
        Mask m{next()/64.,next(),next(),next(),next(),{}};
        REQUIRE(n>0 && n<=256 && m.w>=0 && m.w<=1024 && m.h>=0 && m.h<=128);
        REQUIRE(i+n+m.w*m.h<=data.size());
        string s((const char*)&data[i],n); i+=n;
        m.alpha.assign(data.begin()+i,data.begin()+i+m.w*m.h);
        i+=m.w*m.h;
        labels[{size,s,stroke}]=move(m);
    }
}
void text(Image& im,int x,int y,int size,string s,Color c,int stroke=0){
    auto& m=labels.at({size,s,stroke});
    x+=m.x; y+=m.y;
    for(int j=0;j<m.h;++j)for(int i=0;i<m.w;++i){
        if(unsigned(x+i)>=unsigned(im.w)||unsigned(y+j)>=unsigned(im.h)) continue;
        int a=m.alpha[j*m.w+i];
        auto& dst=im.pixels[(y+j)*im.w+x+i];
        Color p=0xff000000;
        for(int b:{0,8,16})p|=((((c>>b)&255)*a+((dst>>b)&255)*(255-a)+127)/255)<<b;
        dst=p;
    }
}
void rounded(Image& im,int x,int y,int u,int v,int r,Color color){
    im.rectangle(x+r,y,u-r,v,color);
    im.rectangle(x,y+r,u,v-r,color);
    for(int i:{x,u-2*r})for(int j:{y,v-2*r}) im.ellipse(i,j,i+2*r,j+2*r,color);
}
Image briefing(const vector<Record>& records,const Bytes& terrain,bool overview){
    map<int,Point> points;
    map<string,Point> locations;
    double sea=0;
    bool water=false;
    for(auto& r:records){
        if(r.kind=="$water"&&!water){sea=r.num("position.z");water=true;}
        if(r.kind=="$spline_point") points[r.num("entity_id")]={r.xy().second,r.xy().first};
        if((r.kind=="trigger_zones"||r.kind=="buildings")&&r.text.count("name"))
            locations[r.str("name")]={r.xy().second,r.xy().first};
    }
    REQUIRE(water);
    Image im(1024,1024);
    for(int y=0;y<1024;++y)for(int x=0;x<1024;++x){
        double z=get<float>(terrain,8+4*(y*1024+x));
        REQUIRE(isfinite(z));
        im.pixels[x*1024+y]=z<=sea?rgb(0x5a9aa3)-0x010101*int(min(36.,4*(sea-z))):
            z<=sea+2?rgb(0xefd8a3):rgb(0xd8bd8c)-0x010101*int(clamp(z-25,-8.,42.));
    }
    for(auto& r:records){
        if(r.kind=="$fence")im.line({points.at(r.num("fence_link_id1")),points.at(r.num("fence_link_id2"))},rgb(0x8f7353));
        if(r.kind!="$spline_decal")continue;
        Points path;
        for(auto& id:words(r.str("points_id")))path.push_back(points.at(stoi(id)));
        auto texture=r.str("texture");
        bool wide=texture.find("/2road")!=string::npos;
        if(r.text.count("road_type")&&r.str("road_type")=="footway")im.line(path,rgb(0xb19974));
        else if(texture.find("offroad")!=string::npos)im.line(path,rgb(0xc19d68),5);
        else {im.line(path,rgb(0x9d805c),wide?18:10);im.line(path,rgb(0xf5deaa),wide?14:7);}
    }
    for(auto& r:records)if(r.kind=="buildings"){
        auto [v,u]=r.xy();
        auto& m=r.sys;
        if(starts(m,{"tr_"})) im.ellipse(u-3,v-3,u+3,v+3,rgb(0x8f854f));
        else if(starts(m,{"ar_house","ar_cafe","ar_shop","ar_oldbuilding","ar_chenini","us_mil","ar_market",
                          "ar_mechet","airport_","container_","port_","kran_port"})){
            double size=starts(m,{"ar_house","ar_mechet","ar_chenini"})?7:4;
            double angle=2*atan2(r.num("orientation.z"),r.num("orientation.w")),a=cos(angle),b=sin(angle);
            auto key=starts(m,{"ar_house_city_"})?m.substr(14,2):m;
            auto [w,h,dx,dy]=builder::sizes.count(key)?builder::sizes.at(key):array<double,4>{size,size-1,0,0};
            Points box,shadow;
            for(auto [x,y]:Points{{-w,-h},{w,-h},{w,h},{-w,h}}){
                double i=u+b*(dx+x)+a*(dy+y),j=v+a*(dx+x)-b*(dy+y);
                box.emplace_back(i,j);shadow.emplace_back(i+2,j+2);
            }
            im.polygon(shadow,rgb(0x765539));
            im.polygon(box,rgb(starts(m,{"ar_chenini"})?0xc59d72:starts(m,{"ar_market","ar_cafe"})?0xb57142:
                               starts(m,{"us_","airport_"})?0x85825f:0xe2c092));
            box.push_back(box.front()); im.line(box,rgb(0x876346));
        }
    }
    im.rectangle(15,669,300,691,rgb(0x544d40));
    for(double x=27;x<290;x+=19)im.line({{x,680},{x+10,680}},rgb(0xf3db9c),3);
    for(int x:{90,130,170,210}){
        im.ellipse(x-13,627,x+13,653,rgb(0x7b7162));
        im.ellipse(x-13,627,x+13,653,rgb(0xfff3c4),2);
    }
    auto rim=rgb(0xfaf3c6);
    rounded(im,876,173,934,267,21,rgb(0xa26b4c));
    Image edge(43,43);
    edge.ellipse(0,0,42,42,rim,2);
    for(int y=0;y<43;++y)for(int x=0;x<43;++x)
        if(edge.pixels[y*43+x])im.pixels[(y+(y<21?173:225))*1024+x+(x<21?876:892)]=rim;
    for(int x:{876,933})im.rectangle(x,194,x+1,246,rim);
    for(int y:{173,266})im.rectangle(897,y,913,y+1,rim);
    im.rectangle(884,181,926,259,rgb(0x788054));im.rectangle(884,181,926,259,rim,2);
    im.line({{884,220},{926,220}},rim,2);im.ellipse(897,212,913,228,rim,2);
    im.ellipse(249,540,275,566,rgb(0xf3db9c));im.ellipse(249,540,275,566,rgb(0x765b3c),2);
    im.ellipse(256,547,268,559,rgb(0x8f854f));
    int bold=overview?24:34,small=overview?22:28;
    auto mark=[&](string key,string s,double l,int t,Color c){
        if(!locations.count(key))throw runtime_error("Missing briefing zone: "+key);
        auto [x,y]=locations.at(key);
        double end=l+labels.at({bold,s,0}).length+28;
        int h=overview?39:52,r=overview?9:12;
        im.line({{x,y},{clamp(x,l,end),double(t+h/2)}},c,overview?3:5);
        im.ellipse(x-r,y-r,x+r,y+r,c);im.ellipse(x-r,y-r,x+r,y+r,paper,3);
        rounded(im,l,t,end,t+h,5,c);text(im,l+14,t+h/2-1,bold,s,paper);
    };
    mark("mog108_market","Рынок Бакара",30,190,rgb(0x79442b));
    mark("mog112_olympic","«Олимпик»",379,374,rgb(0x86332a));
    mark("mog100_base","Аэропорт",25,490,ink);
    mark("mog107_stadium","Стадион ООН",705,70,ink);
    mark("mog120_k4","К4",295,585,rgb(0x644e36));
    if(overview){
        mark("mog104_super61","Супер 6-1",514,174,rgb(0x942f22));
        mark("mog105_super64","Супер 6-4",538,630,rgb(0x942f22));
        mark("mog102_lz","Высадка",46,376,rgb(0x275861));
        mark("mog111_lz2","Высадка",450,470,rgb(0x275861));
        im.line({{461,268},{865,244}},ink,2);
        text(im,663,253,small,"405 м",paper,4);text(im,663,253,small,"405 м",ink);
    }
    text(im,649,845,small,"ПОРТ",ink,3);text(im,649,845,small,"ПОРТ",paper);
    im.rectangle(25,27,509,106,ink);
    text(im,48,65,36,"МОГАДИШО",paper);text(im,308,65,28,"03.10.1993",rgb(0xefcb86));
    text(im,54,920,bold,"ИНДИЙСКИЙ ОКЕАН",rgb(0xedf4e5));
    im.line({{686,969},{886,969}},paper,5);
    for(double x:{686,786,886})im.line({{x,958},{x,980}},paper,4);
    text(im,901,969,small,"200 м",paper);
    im.rectangle(1,1,1022,1022,rgb(0x614928),8);
    return im;
}

Image relief(const Bytes& data){
    REQUIRE(data.size()==8+4*1024*1024);
    vector<float> z(1024*1024);
    for(int y=0;y<1024;++y)for(int x=0;x<1024;++x){
        z[y*1024+x]=get<float>(data,8+4*(x*1024+y))-12.02f;
        REQUIRE(isfinite(z[y*1024+x]));
    }
    const double levels[]={-9,-3,-.01,0,2,6,9,12,16,19};
    const Color colors[]={0x195369,0x388a93,0x84c4b8,0xf6e8be,0xedd39c,0xdbc086,0xca995e,0xad6e46,0x774030,0x53312c};
    Image im(1024,1024);
    for(int i=0;i<1024*1024;++i){
        bool line=false;
        auto gradient=[&](int j,int step){
            float a=z[j?i-step:i],b=z[j<1023?i+step:i];
            line|=floor(a/2)!=floor(b/2);
            return (b-a)/(j&&j<1023?2:1);
        };
        float dx=gradient(i%1024,1),dy=gradient(i/1024,1024);
        float slope=clamp(1+2.7f*dx+3.5f*dy,.74f,1.2f);
        if(line&&z[i]>0)slope*=.82f;
        double h=clamp(double(z[i]),-9.,19.);
        int j=1;while(h>levels[j])++j;
        Color p=0;
        for(int b:{0,8,16}){
            double a=(colors[j-1]>>b)&255,c=(colors[j]>>b)&255;
            double v=a+(c-a)/(levels[j]-levels[j-1])*(h-levels[j-1]);
            p|=Color(clamp(v*slope,0.,255.))<<b;
        }
        im.pixels[i]=rgb(p);
    }
    im.rectangle(0,0,1024,67,ink);
    text(im,24,16,30,"МОГАДИШО   /   РЕЛЬЕФ",white);
    text(im,560,23,19,"Игровые высоты над морем  ·  шаг 2 м",white);
    auto mark=[&](int x,int y,string name){
        ostringstream stream;stream<<fixed<<setprecision(1)<<z[x*1024+y];
        auto h=stream.str();replace(h.begin(),h.end(),'.',',');
        string label=name+"   "+h+" м";
        Strings parts{name," "," "," "};
        for(char c:h)parts.emplace_back(1,c);
        parts.push_back(" ");parts.push_back("м");
        double width=10;
        bool whole=labels.count({19,label,0});
        if(whole)width+=labels.at({19,label,0}).length/2;
        else for(auto& part:parts)width+=labels.at({19,part,0}).length/2;
        im.ellipse(y-5,x-5,y+5,x+5,white);im.ellipse(y-5,x-5,y+5,x+5,ink,2);
        rounded(im,nearbyint(y-width),x-43,nearbyint(y+width),x-10,4,ink);
        if(whole)text(im,y,x-27,19,label,white);
        else {
            double left=y-width+10;
            for(auto& part:parts){text(im,round(left),x-27,19,part,white);left+=labels.at({19,part,0}).length;}
        }
    };
    mark(309,266,"Бакара");mark(220,905,"Стадион ООН");mark(420,730,"Бондере");mark(553,262,"К4");
    mark(640,129,"Аэропорт");mark(635,550,"Хамар-Джаджаб");mark(800,673,"Порт");
    text(im,25,937,30,"ИНДИЙСКИЙ ОКЕАН",white);
    for(int j=3;j<=8;++j){
        int u=534+77*(j-3);im.rectangle(u,937,u+76,953,rgb(colors[j]));
        text(im,u+38,974,19,to_string(int(levels[j]))+" м",white);
    }
    return im;
}
void png(Image im,fs::path path,bool write,const char* expected){
    for(auto& c:im.pixels)c=rgb(c);
    using namespace Gdiplus;
    if(write){
        fs::create_directories(path.parent_path());
        Bitmap bm(im.w,im.h,4*im.w,PixelFormat32bppARGB,(BYTE*)im.pixels.data());
        CLSID encoder={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        REQUIRE(bm.Save(path.c_str(),&encoder,nullptr)==Ok);
    }
    // Сверяем пиксели эталона независимо от кодировщика PNG и локальных превью.
    REQUIRE(im.w==1024&&im.h==1024);
    BYTE digest[32];
    DWORD size=sizeof digest;
    REQUIRE(CryptHashCertificate2(L"SHA256",0,nullptr,(const BYTE*)im.pixels.data(),
                                 DWORD(im.pixels.size()*sizeof(Color)),digest,&size));
    ostringstream hash;
    for(DWORD i=0;i<size;++i)hash<<hex<<setw(2)<<setfill('0')<<int(digest[i]);
    cout<<path.filename()<<" SHA256="<<hash.str()<<endl;
    if(!write){REQUIRE(hash.str()==expected);return;}
    Bitmap ref(path.c_str());
    REQUIRE(ref.GetWidth()==im.w&&ref.GetHeight()==im.h);
    Rect rect(0,0,im.w,im.h);BitmapData b{};
    REQUIRE(ref.LockBits(&rect,ImageLockModeRead,PixelFormat32bppARGB,&b)==Ok);
    int diff=0;
    for(int y=0;y<im.h;++y)for(int x=0;x<im.w;++x){
        auto a=im.pixels[y*im.w+x],c=((uint32_t*)((BYTE*)b.Scan0+y*b.Stride))[x];
        if(a!=c && ++diff<=5)cerr<<x<<","<<y<<" "<<hex<<a<<" expected "<<c<<dec<<"\n";
    }
    ref.UnlockBits(&b);
    cout<<path<<" pixel differences="<<diff<<endl;
    REQUIRE(!diff);
}
void tga(const Image& im,fs::path path,bool write){
    Bytes bytes{0,0,2,0,0,0,0,0,0,0,0,0,65,1,65,1,32,8};
    for(int y=320;y>=0;--y)for(int x=0;x<=320;++x){
        auto c=im.pixels[y*321+x];
        for(int b:{16,8,0,24})bytes.push_back(c>>b);
    }
    if(write){
        fs::create_directories(path.parent_path());
        ofstream out(path,ios::binary);REQUIRE(out.write((char*)bytes.data(),bytes.size()));
    }
    auto ref=load(path); REQUIRE(ref.size()==bytes.size());
    int diff=0;
    for(size_t i=0;i<ref.size();++i)if(bytes[i]!=ref[i]&&++diff<=5)cerr<<"byte "<<i<<": "<<int(bytes[i])<<" expected "<<int(ref[i])<<endl;
    cout<<path<<" byte differences="<<diff<<endl;
    REQUIRE(!diff);
}
void run(int argc,wchar_t**argv){
    REQUIRE(argc==6);
    readLabels(argv[1]);fs::current_path(argv[2]);
    auto terrain=load(argv[3]);
    wstring mode=argv[4];bool write=wstring(argv[5])==L"write";
    if(mode!=L"Briefing")png(relief(terrain),".wto-local/maps/mog93_relief.png",write,"230d328538b4230606316c6b37842b4b2964b2970e0bdf0df15f9036974cc67c");
    if(mode!=L"Relief"){
        auto records=spawn();
        png(briefing(records,terrain,true),".wto-local/maps/mog93.png",write,"db626ae6bc1c77a48bc46fb4914426e61a9da960e5076b77688857dae35faf94");
        tga(briefing(records,terrain,false).resize(321,321),"basis/textures/ui/pictures/BriefingMaps/mog93.tga",write);
    }
}
}
int wmain(int argc,wchar_t**argv){
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    int code=0;
    try{art::run(argc,argv);}catch(const std::exception& e){std::cerr<<e.what()<<'\n';code=1;}
    Gdiplus::GdiplusShutdown(token);return code;
}
