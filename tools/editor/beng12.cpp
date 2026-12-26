#include "beng12_city.h"
#include "beng12_districts.h"
#include "beng12_blocks.h"
#include "beng12_forces.h"
#include "beng12_navigation.h"
#include "beng12_greenhouse.h"

namespace beng {
inline Image lamp(){
    Image out(256,256);
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        double r=hypot(x-127.5,y-127.5)/126;
        double t=max(0.,1-r*r);
        double intensity=t*t*exp(-2*r*r);
        out.pixels[y*256+x]=rgba(255,165+int(51*t),66+int(72*t),int(136*intensity));
    }
    return out;
}

inline void ground(Files& files,const City& city){
    // Движок округляет сторону карты травы вверх до 10 м.
    constexpr int n=(width+9)/10*10;
    auto& out=files["basis/grassMaps/beng12.grass"];out.resize(4+8*n*n);writeAt(out,0,unsigned(n));
    auto data=load(city.base/"grassMaps/region1.grass");
    REQUIRE(get<unsigned>(data,0)==1030&&data.size()==4+1030*1030*8);
    int grassCount=0;
    Image density(256,256);
    for(int y=16;y<width-16;y++)for(int x=16;x<width-16;x++){
        if(city.occupied.pixels[y*width+x]||city.paint.pixels[y*width+x]!=rgb(0))continue;
        int u=x-margin,v=y-margin;
        if((u>170&&u<404&&v>199&&v<460)||(u>444&&u<583&&v>546&&v<658))continue;
        double patch=sin(.045*x+.015*y)+cos(.055*y-.024*x)+sin(.081*y+.07*x);
        if(patch<1.25)continue;
        auto sample=get<uint64_t>(data,4+8*((x%1024)*1030+y%1024));
        if(sample){
            writeAt(out,4+8*(x*n+y),sample);grassCount++;
            density.pixels[y*256/width*256+x*256/width]++;
        }
    }
    cout<<"Grass cells: "<<grassCount<<'\n';
    auto soil=city.plan.resize(256,256);
    Rng rng(20120911);
    for(size_t i=0;i<soil.pixels.size();i++){
        auto tone=rgb(0x958053)+0x010101*rng.range(26);
        soil.pixels[i]=blend(blend(tone,soil.pixels[i],96),rgb(0x747132),min(210u,density.pixels[i]*41));
    }
    files["basis/textures/grassmaps/beng12.tga"]=tga(soil,"WTO Beng12 RGB");
}

inline void City::validate(const vector<Record>& records){
    set<int> ids;
    map<string,int> levels={{"beng12_d",6},{"beng12_m",2},{"beng12_a",6},{"beng12_b1",6}};
    map<int,Point> nodes;
    map<string,Point> names,sites;
    int objects=0,fences=0;
    int west=0,east=0,north=0,south=0,horizon=0;
    for(auto& d:records){
        if(has(d,"entity_id"))REQUIRE(ids.insert(int(d.num("entity_id"))).second);
        if(d.kind=="squads"&&levels.count(opt(d,"name"))){
            auto id=d.str("name");
            REQUIRE(d.num("level")==levels.at(id));
            cout<<id<<" level "<<d.num("level")<<"\n";
            levels.erase(id);
        }
        if(d.kind=="$spline_point")nodes[d.num("entity_id")]=d.xy();
        if(d.kind=="trigger_zones")REQUIRE(names.emplace(d.str("name"),d.xy()).second);
        if(d.kind=="buildings"){
            objects+=facade(d.sys).covers;
            if(sizes.count(starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys)){
                auto [y,x]=d.xy();
                if(!playable(x,y)){
                    ++horizon;
                    west+=x<westEdge;east+=x>eastEdge;north+=y<northEdge;south+=y>southEdge;
                }
            }
            if(!opt(d,"name").empty())sites[d.str("name")]=d.xy();
        }
    }
    for(auto& d:records){
        for(auto& i:words(opt(d,"points_id")))REQUIRE(nodes.count(stoi(i)));
        if(d.kind=="$fence"){
            double len=dist(nodes.at(d.num("fence_link_id1")),nodes.at(d.num("fence_link_id2")));
            int n=0;double segment=1e9;istringstream variants(d.str("fence_name"));
            for(string m;getline(variants,m,';');){
                auto& f=facade(m);REQUIRE(f.width>0);segment=min(segment,f.width);n=max(n,f.covers);
            }
            REQUIRE(segment<1e9);fences+=int(ceil(len/segment))*n;
        }
    }
    REQUIRE(levels.empty());
    size_t expected=0;
    for(auto& [key,q]:areas)if(missionArea(key)){
        REQUIRE(dist(names.at(areaName(key)),{q.y,q.x})<.1);
        ++expected;
    }
    REQUIRE(names.size()==expected&&expected<100);
    double area=0;
    for(size_t i=1;i<perimeter.size();i++){
        auto [x,y]=perimeter[i-1];auto [u,v]=perimeter[i];
        area+=(x*v-y*u)*.5;
    }
    double between=dist(names.at("bg12_base"),names.at("bg12_villa"));
    cout<<"Playable "<<area<<" m2, compounds "<<between<<" m, exterior buildings "
        <<horizon<<" (W/E/N/S "<<west<<"/"<<east<<"/"<<north<<"/"<<south<<")\n";
    REQUIRE(abs(area-339865.5)<.1&&between<360);
    REQUIRE(min({west,east,north,south})>=8);
    for(string k:{"A1","A2","A3","A4","C","B","TOC"}){
        auto a=areas.at(k);
        REQUIRE(dist(sites.at(areaName("HOUSE_"+k)),{a.y,a.x})<2);
    }
    for(auto& [key,h]:map<string,double>{{"C",15.819},{"GATE",17.632}}){
        auto q=areas.at(key);
        cout<<key<<" ("<<q.x<<","<<q.y<<") z="<<z(q.x,q.y)<<'\n';
        REQUIRE(abs(z(q.x,q.y)-h)<.1);
    }
    cout<<records.size()<<" records, "<<ids.size()<<" unique IDs, "<<names.size()<<" zones, "<<houses<<" houses\n";
    cout<<"cover estimate: "<<objects<<" + "<<fences<<" = "<<objects+fences<<" / 32768\n";
    REQUIRE(objects+fences<=30000);
}
}

int wmain(int argc,wchar_t** argv)try{
    using namespace beng;
    REQUIRE(argc>=4);
    fs::path root=fs::absolute(argv[1]),base=fs::absolute(argv[2]),output=fs::absolute(argv[3]),source,rehearsal;
    bool write=false;
    for(int i=4;i<argc;i++){
        if(wstring(argv[i])==L"--write")write=true;
        else if(wstring(argv[i])==L"--source"&&i+1<argc)source=fs::absolute(argv[++i]);
        else if(wstring(argv[i])==L"--rehearsal"&&i+1<argc)rehearsal=fs::absolute(argv[++i]);
        else throw runtime_error("Usage: beng12 ROOT BASE OUTPUT [--write] [--source DIR] [--rehearsal DIR]");
    }
    fs::current_path(root);
    Files files;
    const char* profile="tools/editor/beng12_height.bin";
    auto& raw=files[profile];
    raw=source.empty()?load(profile):importGrid(source/"Terrain/03_level_m.tif");
    Grid heights;REQUIRE(raw.size()==sizeof heights);memcpy(heights.data(),raw.data(),raw.size());
    auto terrain=virtualTerrain(heights);
    City city(terrain,base);
    city.read();city.network();city.sites();city.districts();
    beng12_forces(city,[](const string& id){auto q=areas.at(id);return pair{q.x,q.y};});
    city.courtyards();
    city.nameCenter();
    auto records=Dta{city.binary()}.parse();
    navigation(city,records);
    city.validate(Dta{city.binary()}.parse());
    if(!rehearsal.empty()){
        // Отдельный файл для автопроезда. Сохраняем исходную нумерацию и
        // те же декорации. Зоны камеры добавляем только после расстановки.
        auto saved=city.data;
        int n=city.count;
        for(auto& [key,q]:areas)if(testArea(key))city.zone(key,q);
        city.centerObjects();
        fs::create_directories(rehearsal);
        ofstream test(rehearsal/"beng12_rehearsal.spawn",ios::binary);
        test.write((const char*)city.data.data(),city.data.size());test.close();REQUIRE(test);
        city.data=move(saved);city.count=n;
    }
    city.centerObjects();
    city.centerImages();
    files["tools/editor/beng12_houses.inc"]=city.garrisons;
    greenhouse(files);
    courtyardMaterials(files);
    landscape(files,base,heights,city.paint);
    checkTerrain(files,heights,terrain);
    ground(files,city);
    files["basis/textures/decals/beng12_lamp.tga"]=tga(lamp());
    Image pool(256,256);
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        double wave=sin(x*.28+sin(y*.19))+cos(y*.44+sin(x*.22));
        int light=int(7*wave+36*pow(abs(wave*.5),7));
        int edge=min({x,y,255-x,255-y});
        pool.pixels[y*256+x]=rgba(40+light,117+light,136+light,min(245,edge*100));
    }
    files["basis/textures/decals/beng12_pool.tga"]=tga(pool);
    files["basis/textures/minimaps/beng12.tga"]=tga(city.plan.resize(161,161),"WTO Beng12 map");
    files["basis/textures/minimaps/beng12_s.tga"]=tga(city.plan.resize(321,321),"WTO Beng12 map");
    files["basis/spawns/beng12.spawn"]=move(city.data);
    files["basis/beng12.land.vt"]=move(terrain);
    bool different=false;
    for(auto& [path,bytes]:files){
        auto file=output/path;
        if(write){
            fs::create_directories(file.parent_path());
            ofstream stream(file,ios::binary);
            stream.write((const char*)bytes.data(),bytes.size());stream.close();REQUIRE(stream);
        }
        if(!fs::exists(file)||load(file)!=bytes){
            cerr<<"Mismatch: "<<path.string()<<'\n';different=true;
        }else cout<<path.string()<<' '<<bytes.size()<<'\n';
    }
    return different?1:0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
