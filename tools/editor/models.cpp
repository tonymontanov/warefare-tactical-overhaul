#include "allied_skin.h"
#include "delta_helmet.h"
#include "pmc_skin.h"
#include "weapon_atlas.h"
#include "mini_fix_atlas.h"
#include "firearms.h"
#include "ordnance.h"
#include "support_variants.h"
#include "../tests/infantry_meshes.h"
#include "../tests/launchers.h"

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
    void firearmBox(const string& id,const Bytes& data) const {
        const fs::path rel="scripts/lboxes/models/other";
        static const map<string,string> donors={
            {"wto_qmf","m4"},{"wto_ak47","ak74m"},{"wto_pk","pk"},{"wto_rpk","rpk74"},
            {"mp5a2","hk41"},{"shotgun","hkmp5"},{"wto_svd","svd"},
            {"wto_m21","wto_m16_acog"},{"wto_sdmr","wto_m16_acog"},{"wto_colt_model_723","m4"}
        };
        auto source=rel/((donors.count(id)?donors.at(id):id)+".lbox");
        auto box=read(fs::exists(basis/source)?basis/source:game/"basis"/source);
        if(id=="ar_val_p")require(sha(box)=="a91293ab81e63d65921ee4f1dbd60ac09451657d2c1b7298d3b9c5d317c0d449","VAL mount");
        if(id=="wto_magnum"){
            box=read(game/"basis"/rel/"magnum.lbox");
            auto m24=read(game/"basis"/rel/"m24.lbox");
            const auto mount=find(m24,"attachment01\tattachment\tcustom\t");
            const auto end=find(m24,"sight01\tsight\tpyramid\t");
            require(mount<end && box.find("\tattachment\t")==string::npos,"Magnum attachment template");
            box.insert(find(box,"sight01\tsight\tpyramid\t"),m24,mount,end-mount);
        }
        verify(rel/(id+".lbox"),muzzleBox(id,data,box));
    }
    void arms(bool sniper) const {
        auto held=[&](const string& id,const Bytes& data){
            firearmBox(id,data);
            verify("models/other/"+id+".mld",data);
        };
        if(!sniper)for(auto& [id,spec]:firearms)held(id,Firearm().make(id,spec));
        for(auto id:weapons)if(sniper==(id=="wto_m21"))held(id,Weapon(sniper).encode(id));
        verify(sniper?"textures/people/wto_m21_woodgrain01.dds":"textures/people/wto_infantry_metal1.dds",atlas(sniper));
        if(!sniper)verify("textures/people/wto_delta93_camo001.dds",atlas(false,true));
        if(!sniper)verify("textures/people/wto_qmf_finish_0001.dds",miniFixAtlas());
    }
    void launchers() const {
        map<string,Bytes> generated;
        for(auto& [id,hash]:ordnanceSources)
            generated[id]=Ordnance().build(id,ordnanceSource(id,game));
        for(auto& [id,data]:generated)verify("models/other/"+id+".mld",data);
    }
    void variants() const {
        map<fs::path,Bytes> generated;
        const fs::path rel="scripts/lboxes/models/other";
        for(string id:{"wto_m60","wto_m79","wto_m320","wto_mm1"}){
            const bool belt=id=="wto_m60";
            auto b=SupportVariant().build(id);
            auto box=read(game/"basis"/rel/(belt?"minimi.lbox":"gl.lbox"));
            require(box.find("attachment01\t")!=string::npos,id+" template");
            generated[rel/(id+".lbox")]=muzzleBox(id,b,box);
            generated["models/other/"+id+".mld"]=b;
        }
        for(auto& [path,b]:generated)verify(path,b);
    }
    void missingBoxes() const {
        for(auto& [id,spec]:firearms)firearmBox(id,read(basis/"models/other"/(id+".mld")));
        for(auto& id:weapons)firearmBox(id,read(basis/"models/other"/(id+".mld")));
    }
    void uniforms(bool pmc) const {
        map<string,Bytes> generated;
        const Bytes donor=pmc?source("us_pmc_03",game):Bytes{};
        auto create=[&](string group,int i){
            string id=numbered(group,i);
            string file=id+".mld",rel="animations/new/skin/"+file;
            auto raw=source(id,game);
            Bytes out;
            if(pmc){
                Contractor model(raw,i,donor);
                out=model.encode();
                if(model.cap){
                    auto lod="animations/new/skin/"+id+"_lod1.mld";
                    verify(lod,Contractor(raw,i,donor,true).encode(),!write||read(basis/lod)==raw);
                }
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
        {4,5,"","b0b82125d94bba928605cd8554574fc5132f2facdbf479231627e7aafd76a2a1"},
        {4,5,"_lod1","115f3429fea8dd856b6aa018a4522ad8d3e7e13700b6a17577bda6a48ca0613c"},
        {1,6,"","c61c3dbf17db572eb3753dfd9915227a4a7d65a97acd74fee3888dc30d719e64"},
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
        if(want(L"ordnance"))run.launchers();
        if(want(L"support_variants"))run.variants();
        if(want(L"weapon_boxes"))run.missingBoxes();
        if(want(L"pmc_skin"))run.uniforms(true);
        if(want(L"allied_skin"))run.uniforms(false);
        if(want(L"delta_helmet"))run.delta();
        if(want(L"infantry_meshes")){
            check(run.basis,run.game);
            checkLaunchers(run.basis);
            checkSupportBoxes(run.basis,run.game);
        }
        require(known,"unknown mode");
    }catch(const exception& error){
        cerr<<"models: "<<error.what()<<"\n";
        return 1;
    }
    return 0;
}
