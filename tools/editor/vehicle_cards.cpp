// Сборка из корня проекта с C++17 и GDI+. Запуск с ключом write обновляет карточки.
#include "ground_view.h"
namespace mesh {
constexpr int width=170,height=110;
bool writeCards=false;
using Layer=array<U,width*height>;
Layer stockLayer(fs::path rel){
    auto file=populationGame/"_wto_vanilla/basis/textures/ui/pictures"/rel;
    auto bytes=read(fs::exists(file)?file:populationGame/"basis/textures/ui/pictures"/rel);
    require(bytes.size()>=18+sizeof(Layer)&&bytes[2]==2&&get<H>(bytes,12)==width&&
        get<H>(bytes,14)==height&&bytes[16]==32&&bytes[17]==8,rel.string());
    Layer layer{};
    for(int y=0;y<height;y++)memcpy(&layer[y*width],bytes.data()+18+(height-1-y)*width*4,width*4);
    return layer;
}
void writeLayer(fs::path p,const Layer& pixels){
    Bytes tga(18,0);
    tga[2]=2;tga[12]=char(width);tga[14]=height;tga[16]=32;tga[17]=8;
    for(int y=height-1;y>=0;y--) tga.append((const char*)&pixels[y*width],width*4);
    tga.append(8,0);tga+=string("TRUEVISION-XFILE.\0",18);
    if(writeCards)save(p,tga);
    require(read(p)==tga,"card mismatch "+p.string());
}
void card(string name,string model,fs::path out,bool portraitOnly=false){
    bool air=name.find("vertolet_")==0;
    bool t55=name=="sw_tank_t55a" || name=="sw_tank_t55mv";
    bool condor=name=="car_condor";
    vector<GroundHit> hits;
    // Калибровка по внешнему контуру и колёсам оригинальных M240 каждого уровня.
    // Woodland использует базовое шасси. Камера не зависит от высоты крыши.
    const CardCamera base{.704059,.324756,-.00371038,79.1485,48.7781,18.0661,.216346};
    const CardCamera arm{.649648,.407501,-.0496872,81.8721,48.8823,18.2045,.158577};
    const CardCamera arm2{.643903,.323964,.00809467,80.0438,48.3764,17.8484,.213274};
    const CardCamera rover{.704955,.458759,-.0334621,79.0312,47.3929,17.0793,.200889};
    const CardCamera* camera=nullptr;
    if(!portraitOnly && name.find("car_hummer_")==0)
        camera=name=="car_hummer_m134_arm2"?&arm2:name=="car_hummer_m134_arm"?&arm:&base;
    if(name=="car_landrover110")camera=&rover;
    auto rel=fs::path("models/vehicles")/(model+".mld");
    Vehicle v(read(fs::exists(populationBasis/rel)?populationBasis/rel:populationGame/"basis"/rel));
    for(auto& part:v.parts)if(part.name.find("dead_man")==0)part.clear();
    // На портрете, как и в штатном интерфейсе, диск винта скрыт.
    if(air)for(auto& part:v.parts)if(part.name.find("blade")!=string::npos)part.clear();
    auto render=[&](const set<string>* visible=nullptr){
        Layer raw{};
        Bitmap frame(width,height,width*4,PixelFormat32bppARGB,(BYTE*)raw.data());
        Graphics g(&frame);
        drawGround(g,v,0,0,width,height,air?.55:.60,.29,.84,visible,camera,(t55||condor)?&hits:nullptr);
        g.Flush(FlushIntentionSync);
        return raw;
    };
    auto raw=render();
    auto portrait=raw;
    // Мягкая подсветка на тёмном фоне магазина.
    for(int y=0;y<height;y++)for(int x=0;x<width;x++){
        int i=y*width+x;
        if(raw[i]>>24)continue;
        int sum=0;
        for(int dy=-10;dy<=10;dy++)for(int dx=-10;dx<=10;dx++){
            if(x+dx<0||x+dx>=width||y+dy<0||y+dy>=height)continue;
            sum+=int(raw[i+dy*width+dx]>>24)*max(0,100-dx*dx-dy*dy);
        }
        auto a=U(sum/40000);
        if(a)portrait[i]=(a<<24)|0xffe6ad;
    }
    require(count_if(raw.begin(),raw.end(),[](U p){return (p>>24)>128;})>500,"empty portrait "+name);
    writeLayer(out/"tech_pic"/(name+".tga"),portrait);
    if(portraitOnly)return;
    auto overlay=[&](string key,const Layer& mask){
        Layer pixels{};
        int count=0;
        auto inside=[&](int i){return (mask[i]>>24)>=(camera?32:65) && (raw[i]>>24)>=65;};
        for(int i=width;i<width*(height-1);i++){
            if(!inside(i))continue;
            bool edge=false;
            for(int j:{-1,1,-width,width})if(!inside(i+j))edge=true;
            pixels[i]=edge?0xff000000u:0x3c000000u;
            count++;
        }
        require(count>5,name+" empty "+key);
        for(string suffix:{"","_red","_black"}){
            auto copy=pixels;
            U color=suffix=="_red"?0xff0000:suffix=="_black"?0:0xffd200;
            for(auto& q:copy)if(q)q|=color;
            writeLayer(out/"ots"/(name+"_"+key+suffix+".tga"),copy);
        }
    };
    if(air){overlay("ekipazh",raw);return;}
    if(t55||condor){
        // Граница моторного отделения по передней стенке korpus.engine из LBOX.
        const double engineFront=name=="sw_tank_t55a"?-.97804:-1.139665;
        const array<string,5> labels={"shassi","engine","ekipazh",condor?"gruz":"bash","gun"};
        vector<Layer> layers(labels.size());
        for(int y=0;y<height;y++)for(int x=0;x<width;x++){
            array<int,5> votes{};
            for(int dy:{0,1})for(int dx:{0,1}){
                auto& hit=hits[(2*y+dy)*2*width+2*x+dx];
                if(!hit.part)continue;
                auto& part=hit.part->name;
                if(condor){
                    auto [a,b,z]=hit.position;
                    if(part.find("wheel")!=string::npos)votes[0]++;
                    else if(part=="bashnya"||part.find("turret")==0)votes[4]++;
                    else if(a<-.65)votes[3]++;
                    else if(a>1&&b<0)votes[1]++;
                    else votes[2]++;
                }
                else if(part.rfind("track",0)==0 || part.rfind("st_wheel",0)==0)votes[0]++;
                else if(part=="korpus")votes[hit.position[0]<engineFront?1:2]++;
                else if(part=="turret01" && hit.position[2]<2.2)votes[4]++;
                else votes[3]++;
            }
            auto winner=max_element(votes.begin(),votes.end());
            if(*winner)layers[winner-votes.begin()][y*width+x]=0xff000000;
        }
        for(size_t i=0;i<labels.size();i++)overlay(labels[i],layers[i]);
        return;
    }
    set<string> gun={"turret01","bashnya"},wheels;
    auto frames=locations(v);
    for(auto& p:v.parts)if(p.name.find("wheel")!=string::npos && frames.at(p.name)[13]<0)
        wheels.insert(p.name);
    overlay("gun",render(&gun));
    overlay("shassi",render(&wheels));
    if(camera){
        string donor="car_hummer_m240";
        if(camera==&arm)donor+="_arm";
        if(camera==&arm2)donor+="_arm2";
        if(camera==&rover)donor=name;
        auto reference=stockLayer(fs::path("tech_pic")/(donor+".tga"));
        int common=0,total=0;
        for(size_t i=0;i<raw.size();i++){
            bool a=(raw[i]>>24)>158,b=(reference[i]>>24)>158;
            common+=a&&b;total+=a||b;
        }
        cout<<name<<" silhouette "<<100.*common/total<<"%"<<endl;
        require(common*100>=total*(camera==&rover?80:90),"card alignment "+name);
        for(string key:{"ekipazh","engine"})
            overlay(key,stockLayer(fs::path("ots")/(donor+"_"+key+".tga")));
        return;
    }
    // Мотор, десант и экипаж входят в одну сетку корпуса. Разделяем их
    // в проекции карточки, ограничивая маску силуэтом машины.
    auto zone=[&](string key,int x0,int x1,int y0,int y1){
        Layer layer{};
        for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++){
            int offset=min(x-x0,x1-x);
            int top=y0+max(0,7-offset)/2;
            if(y<top || y>y1-max(0,4-offset))continue;
            int i=(y+(x-x0)/5)*width+x;
            layer[i]=raw[i];
        }
        overlay(key,layer);
    };
    if(name=="car_btr60"){
        zone("engine",24,58,27,45);zone("gruz",58,99,36,60);zone("ekipazh",100,130,44,66);
    }else if(name.find("tank_")==0){
        zone("gruz",25,70,30,58);zone("ekipazh",73,103,34,53);zone("engine",106,137,45,68);
    }else require(false,"unknown card "+name);
}
void preview(const fs::path& out){
    Bitmap page(1240,1330);
    Graphics g(&page);
    g.Clear(Color(30,40,47));
    SolidBrush ink(Color(230,235,237));
    Gdiplus::Font text(L"Segoe UI",22,FontStyleBold,UnitPixel);
    int x=25;
    for(auto label:{L"Машина",L"Исходная карточка",L"Новая карточка",L"Подсветка узлов"}){
        g.DrawString(label,-1,&text,PointF(float(x),18),&ink);
        x+=x==25?235:340;
    }
    int y=60;
    auto draw=[&](int left,Layer pixels){
        Bitmap frame(width,height,width*4,PixelFormat32bppARGB,(BYTE*)pixels.data());
        g.DrawImage(&frame,left,y,340,220);
    };
    auto layer=[&](fs::path file){
        auto b=read(out/file);
        Layer pixels{};
        require(b.size()>=18+sizeof pixels,file.string());
        for(int i=0;i<height;i++)memcpy(&pixels[i*width],b.data()+18+(height-1-i)*width*4,width*4);
        return pixels;
    };
    for(auto [id,stock,label]:vector<tuple<string,string,wstring>>{
        {"car_hummer_m134","car_hummer_m240",L"Humvee M134"},
        {"car_hummer_m134_arm","car_hummer_m240_arm",L"Humvee M134 Мк.1"},
        {"car_hummer_m134_arm2","car_hummer_m240_arm2",L"Humvee M134 Мк.2"},
        {"car_hummer_woodland","car_hummer_m240",L"Humvee Woodland"},
        {"car_landrover110","car_landrover110",L"Land Rover 110"},
        {"car_condor","car_brdm",L"Condor 4×4"}}){
        g.DrawString(label.c_str(),-1,&text,PointF(24,float(y+90)),&ink);
        draw(220,stockLayer(fs::path("tech_pic")/(stock+".tga")));
        auto base=layer(fs::path("tech_pic")/(id+".tga"));
        draw(560,base);
        draw(900,base);
        for(string key:{"ekipazh","engine","shassi","gun"})
            draw(900,layer(fs::path("ots")/(id+"_"+key+".tga")));
        if(id=="car_condor")draw(900,layer(fs::path("ots")/"car_condor_gruz.tga"));
        y+=210;
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    fs::create_directories(".wto-local/vehicles");
    require(page.Save(L".wto-local/vehicles/vehicle_cards.png",&png,nullptr)==Ok,"preview");
}
int run(int argc,char** argv){
    if(argc==2 && string(argv[1])=="preview"){preview("basis/textures/ui/pictures");return 0;}
    bool cars=argc==3 && string(argv[2])=="cars";
    bool t55=argc==3 && string(argv[2])=="t55";
    bool huey=argc==3 && string(argv[2])=="huey";
    require((argc==2 || cars || t55 || huey) && (string(argv[1])=="write" || string(argv[1])=="verify"),"vehicle_cards write|verify [cars|t55|huey]");
    writeCards=string(argv[1])=="write";
    fs::path out="basis/textures/ui/pictures";
    auto hueyCards=[&](){
        // У транспортных машин общая карточка и контур экипажа.
        for(string id:{"uh1h","uh1v"})card("vertolet_"+id,"vertolet_uh1h",out);
        for(string id:{"m61","m40"})card("vertolet_huey_"+id,"wto_uh1h_"+id,out);
    };
    if(huey){hueyCards();return 0;}
    if(!cars){
        for(string id:{"sw_tank_t55a","sw_tank_t55mv"})card(id,id,out);
        if(t55){cout<<"T-55 cards OK"<<endl;return 0;}
    }
    // Магазин ищет карточку по sysname. В бою у этих машин остаются общие
    // схемы повреждений car_bus и car_civilian из столбца tech_pic.
    if(cars || !writeCards){
        for(string id:{"ambulancecar","baggage","baggagetrolley","bus_01","bus_02","bus_03",
                      "concretemixer","crane","fiat","firetanker","honda","mazda","mitsubishi",
                      "nissan","plymouth","police_01","police_02","renault","streetsweeper",
                      "tractor","tractor02","tractor03","trap","truck_01","truck_02","truck_03","willis"})
            card("car_"+id,"car_"+id,out,true);
        card("car_hummer_h2","car_hummer_sedan",out,true);
        card("car_toyota_shahid","car_toyota_detpak",out,true);
        card("car_ural_shahid","car_ural_demopack",out,true);
        if(cars){cout<<"Car portraits OK"<<endl;return 0;}
    }
    for(string suffix:{"","_arm","_arm2"})for(string id:{"tank_m113_m134","car_hummer_m134"})
        card(id+suffix,id+suffix,out);
    for(string id:{"car_landrover110","car_btr60","car_hummer_woodland","car_condor"})card(id,id,out);
    for(string id:{"sdmr","m249"})card("vertolet_kiowa_"+id,"wto_kiowa_"+id,out);
    hueyCards();
    card("vertolet_oh6_base","wto_oh6_transport",out);
    card("vertolet_oh6_mg","wto_oh6_mg",out);
    card("vertolet_oh6_nurs","wto_oh6_attack",out);
    cout<<"Vehicle cards OK"<<endl;
    return 0;
}
}
int main(int argc,char** argv){
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 1;
    int result=1;
    try{result=mesh::run(argc,argv);}catch(const std::exception& e){std::cerr<<e.what()<<std::endl;}
    Gdiplus::GdiplusShutdown(token);
    return result;
}
