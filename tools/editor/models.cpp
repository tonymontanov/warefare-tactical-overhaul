#include "allied_skin.h"
#include "delta_helmet.h"
#include "pmc_skin.h"
#include "weapon_atlas.h"
#include "../tests/infantry_meshes.h"

namespace mesh {

inline Bytes source(string id,fs::path game){
    string rel="basis/animations/new/skin/"+id+".mld";
    if(originals.count(id)){
        auto file=game/"_wto_vanilla"/rel;
        auto raw=read(fs::exists(file)?file:game/rel);
        require(sha(raw)==originals.at(id),"unexpected stock model "+id);
        return raw;
    }
    // Идентификаторы для git берутся только из встроенного списка моделей.
    string cmd="git show 83ec1e5ad558f1527f71c3b20e37bf762f171b8d:"+rel;
    FILE* pipe=_popen(cmd.c_str(),"rb");
    require(pipe!=nullptr,"git show failed");
    Bytes raw;
    char buf[8192];
    while(auto n=fread(buf,1,sizeof buf,pipe))raw.append(buf,n);
    require(_pclose(pipe)==0,"missing original "+id+" in git");
    return raw;
}
struct Models {
    fs::path basis,game;
    bool write;
    void verify(fs::path rel,const Bytes& data,bool allow=true) const {
        auto path=basis/rel;
        if(write && allow)save(path,data);
        require(read(path)==data,"mismatch: "+path.string());
    }
    void arms(bool sniper) const {
        for(auto id:weapons)if(sniper==(id=="wto_m21"))
            verify("models/other/"+id+".mld",Weapon(sniper).encode(id));
        verify(sniper?"textures/people/wto_m21_woodgrain01.dds":"textures/people/wto_infantry_metal1.dds",atlas(sniper));
        if(sniper)verify("scripts/lboxes/models/other/wto_m21.lbox",read(game/"basis/scripts/lboxes/models/other/m16lcu.lbox"));
    }
    void uniforms(bool pmc) const {
        map<string,Bytes> generated;
        auto create=[&](string group,int i){
            string id=numbered(group,i);
            string file=id+".mld",rel="animations/new/skin/"+file;
            auto raw=source(id,game);
            Bytes out;
            if(pmc){
                Contractor model(raw,i);
                out=model.encode();
            }else if(group=="wt_delta"&&i>=5){
                out=helmet(generated.at(numbered(group,i==5?4:1)),false);
            }else{
                Uniform model(raw,group);
                model.customize(group,i);
                out=model.encode();
                if(group=="wt_delta")generated[id]=out;
            }
            // Чужие изменения не затираем. ЧВК собираются только поверх
            // исходника, остальные модели также можно создать с нуля.
            verify(rel,out,!write||(!pmc&&!fs::exists(basis/rel))||read(basis/rel)==raw);
            if(pmc)cout<<file<<" "<<get(out,find(out,"TRLT")+4)<<" "<<get(out,find(out,"MTID")+12)<<"\n";
            else cout<<id<<" "<<sha(out)<<"\n";
        };
        if(pmc)for(int i=1;i<=6;i++)create("us_pmc",i);
        else for(auto [group,count]:groups)for(int i=1;i<=count;i++)create(group,i);
    }
    void delta() const {
        struct Variant {int from,to;string suffix,digest;};
        const Variant variants[]={
        {4,5,"","cffc2ad6067c301e5cec2b25d4b52b2273771b2e1c3be0e79e77eed984af9362"},
        {4,5,"_lod1","115f3429fea8dd856b6aa018a4522ad8d3e7e13700b6a17577bda6a48ca0613c"},
        {1,6,"","5fab7ef42d824853a5fdbd2415a0f6242aa0de707603f0d1f30afa9cd5de8287"},
        {1,6,"_lod1","ff576e345fe7dece1f9a09e55231646286207872736dad7df460bf083bf69d31"},
        };
        for(auto [from,to,suffix,digest]:variants){
            string dir="animations/new/skin/";
            auto raw=read(basis/(dir+numbered("wt_delta",from)+suffix+".mld"));
            require(sha(raw)==digest,"review updated Delta source before regenerating");
            string file=numbered("wt_delta",to)+suffix+".mld";
            auto out=helmet(raw,!suffix.empty());
            verify(dir+file,out);
            auto added=[&](string tag){return get(out,find(out,tag)+12)-get(raw,find(raw,tag)+12);};
            cout<<file<<" OK (+"<<added("POST")<<" vertices, +"<<added("MTID")<<" triangles)\n";
        }
    }
};
}
int wmain(int argc,wchar_t** argv){
    using namespace mesh;
    try{
        require(argc==5,"models MODE BASIS GAME verify|write");
        wstring mode=argv[1],action=argv[4];
        require(action==L"verify"||action==L"write","unknown action");
        Models run{argv[2],argv[3],action==L"write"};
        bool known=false;
        auto want=[&](wstring name){
            if(mode!=L"all"&&mode!=name)return false;
            known=true;
            return true;
        };
        if(want(L"m21"))run.arms(true);
        if(want(L"infantry_models"))run.arms(false);
        if(want(L"pmc_skin"))run.uniforms(true);
        if(want(L"allied_skin"))run.uniforms(false);
        if(want(L"delta_helmet"))run.delta();
        if(want(L"infantry_meshes"))check(run.basis,run.game);
        require(known,"unknown mode");
    }catch(const exception& error){
        cerr<<"models: "<<error.what()<<"\n";
        return 1;
    }
    return 0;
}
