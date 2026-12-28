#include "allied_skin.h"
#include "delta_helmet.h"
#include "pmc_skin.h"
#include "weapon_atlas.h"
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
    void arms(bool sniper) const {
        if(!sniper)for(auto& [id,spec]:firearms)
            verify("models/other/"+id+".mld",Firearm().make(id,spec));
        for(auto id:weapons)if(sniper==(id=="wto_m21"))
            verify("models/other/"+id+".mld",Weapon(sniper).encode(id));
        verify(sniper?"textures/people/wto_m21_woodgrain01.dds":"textures/people/wto_infantry_metal1.dds",atlas(sniper));
        if(sniper)verify("scripts/lboxes/models/other/wto_m21.lbox",read(basis/"scripts/lboxes/models/other/wto_m16_acog.lbox"));
        else {
            verify("scripts/lboxes/models/other/wto_sdmr.lbox",read(basis/"scripts/lboxes/models/other/wto_m16_acog.lbox"));
            verify("scripts/lboxes/models/other/wto_svd.lbox",read(game/"basis/scripts/lboxes/models/other/svd.lbox"));
        }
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
            auto offset=get<V>(b,find(b,"FRAM")+64);
            auto p=find(b,"POST")+16;
            float front=-1;
            for(U i=0;i<get(b,p-4);++i)front=max(front,get<float>(b,p+12*i));
            auto box=read(game/"basis"/rel/(belt?"minimi.lbox":"gl.lbox"));
            string marker="sight01\tsight\tpyramid\t";
            auto start=find(box,marker)+marker.size(),end=box.find('\t',start);
            require(end!=string::npos && box.find("attachment01\t")!=string::npos,id+" template");
            box.replace(start,end-start,to_string(front+offset[0])+" "+to_string(offset[1])+" "+
                        to_string(offset[2]+(belt?.069f:.047f)));
            generated[rel/(id+".lbox")]=box;
            generated["models/other/"+id+".mld"]=b;
        }
        for(auto& [path,b]:generated)verify(path,b);
    }
    void missingBoxes() const {
        const fs::path rel="scripts/lboxes/models/other";
        verify(rel/"ar_val_p.lbox",read(basis/rel/"wto_qmf.lbox"));
        verify(rel/"wto_ak47.lbox",read(basis/rel/"ak74m.lbox"));
        verify(rel/"wto_pk.lbox",read(game/"basis"/rel/"pk.lbox"));
        verify(rel/"wto_rpk.lbox",read(basis/rel/"rpk74.lbox"));
        // У обеих винтовок animations_rifle. В штатном magnum.lbox есть только точка выстрела.
        auto magnum=read(game/"basis"/rel/"magnum.lbox");
        auto m24=read(game/"basis"/rel/"m24.lbox");
        const auto mount=find(m24,"attachment01\tattachment\tcustom\t");
        const auto end=find(m24,"sight01\tsight\tpyramid\t");
        require(mount<end && magnum.find("\tattachment\t")==string::npos,"Magnum attachment template");
        magnum.insert(find(magnum,"sight01\tsight\tpyramid\t"),m24,mount,end-mount);
        verify(rel/"wto_magnum.lbox",magnum);
        auto mp=read(game/"basis"/rel/"hk41.lbox");
        string sight="0.60788 0.00317742 0.126049";
        mp.replace(find(mp,sight),sight.size(),"0.421398 0.002568 0.126724");
        verify(rel/"mp5a2.lbox",mp);
        auto box=read(game/"basis"/rel/"hkmp5.lbox");
        string previous="0.296796 0.000918451 0.127753";
        box.replace(find(box,previous),previous.size(),"0.297518 0.000628 0.155553");
        verify(rel/"shotgun.lbox",box);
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
                if(model.cap){
                    auto lod="animations/new/skin/"+id+"_lod1.mld";
                    verify(lod,Contractor(raw,i,true).encode(),!write||read(basis/lod)==raw);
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
