// Сборка ресурсов «Могадишо 93». Запуск и проверка описаны в mog93.md.
#include "mog93_details.h"
#include "mog93_spawn.h"
#include "mog93_validate.h"
#include "mog93_grass.h"
#include "mog93_land.h"

using namespace mog;
using namespace mog::builder;
int wmain(int argc,wchar_t** argv)try{
    if(argc!=4&&(argc!=5||wstring(argv[4])!=L"--write"))
        throw runtime_error("Usage: mog93 ROOT BASE OUTPUT [--write]");
    fs::path root=fs::absolute(argv[1]),base=fs::absolute(argv[2]),output=fs::absolute(argv[3]);
    fs::current_path(root);
    auto heights=grid();
    auto terrain=vt(heights);
    Builder builder{terrain,base};builder.build();
    auto records=Dta{builder.binary()}.parse();builder.check(records);
    auto files=compile_land(base,records,heights);
    markings(files);
    auto plan=minimap(records,terrain);
    grass(files,base,records,plan,terrain);
    files["basis/textures/minimaps/mog93.tga"]=tga(plan.resize(161,161),"WTO Mog93 map");
    files["basis/textures/minimaps/mog93_s.tga"]=tga(plan.resize(321,321),"WTO Mog93 map");
    files["basis/spawns/mog93.spawn"]=move(builder.data);
    files["basis/mog93.land.vt"]=move(terrain);
    bool different=false;
    for(auto& [path,bytes]:files){
        auto file=output/path;
        if(argc==5){
            fs::create_directories(file.parent_path());
            ofstream stream(file,ios::binary);
            stream.write((const char*)bytes.data(),bytes.size());stream.close();REQUIRE(stream);
        }
        if(!fs::exists(file)||load(file)!=bytes){
            cerr<<"Mismatch: "<<path.string()<<'\n';different=true;
        }else cout<<path.string()<<' '<<bytes.size()<<'\n';
    }
    return different?1:0;
}catch(const exception& e){cerr<<e.what()<<'\n';return 1;}
