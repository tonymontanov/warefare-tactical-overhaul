#pragma once
#include "../editor/mesh_io.h"
namespace mesh {
// Столбцы SpreadsheetML определяются по локальным именам и пропускам ss:Index.
inline vector<pair<string,string>> models(fs::path p,int column) {
    auto b=read(p);
    auto stream=SHCreateMemStream((const BYTE*)b.data(),b.size());
    require(stream!=nullptr);
    IXmlReader* xml=nullptr;
    auto create=reinterpret_cast<decltype(&CreateXmlReader)>(
        GetProcAddress(LoadLibraryExW(L"xmllite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"CreateXmlReader"));
    require(create && create(__uuidof(IXmlReader),(void**)&xml,nullptr)==S_OK);
    require(xml->SetInput(stream)==S_OK);
    stream->Release();
    int cell=0;
    bool data=false;
    string name,value;
    vector<pair<string,string>> rows;
    XmlNodeType node;
    HRESULT status;
    while((status=xml->Read(&node))==S_OK) {
        const wchar_t* w;
        if(node==XmlNodeType_Element || node==XmlNodeType_EndElement) {
            require(xml->GetLocalName(&w,nullptr)==S_OK);
            wstring tag=w;
            if(node==XmlNodeType_EndElement) {
                if(tag==L"Data") data=false;
                if(tag==L"Cell" && cell==column && !name.empty()) rows.emplace_back(name,value);
                continue;
            }
            if(tag==L"Row") {cell=0;name.clear();}
            else if(tag==L"Cell") {
                value.clear();
                ++cell;
                if(xml->MoveToAttributeByName(L"Index",L"urn:schemas-microsoft-com:office:spreadsheet")==S_OK) {
                    require(xml->GetValue(&w,nullptr)==S_OK);
                    cell=stoi(w);
                    xml->MoveToElement();
                }
                if(cell==column && !name.empty() && xml->IsEmptyElement()) rows.emplace_back(name,"");
            } else if(tag==L"Data") data=!xml->IsEmptyElement();
        } else if(data && (node==XmlNodeType_Text || node==XmlNodeType_CDATA)) {
            require(xml->GetValue(&w,nullptr)==S_OK);
            wstring text=w;
            if(cell==1 || cell==column) (cell==1?name:value).append(text.begin(),text.end());
        }
    }
    xml->Release();
    require(status==S_FALSE,"invalid spreadsheet "+p.string());
    return rows;
}
inline void validate(fs::path root,fs::path game,fs::path path,bool skin) {
    Bytes b=read(path);
    auto u=[&](size_t o){return size_t(get(b,o));};
    auto stem=path.stem().string();
    expect(b,0,"MLMS");
    size_t textures=0;
    for(size_t p=0;(p=b.find("people\\",p))!=string::npos;) {
        p+=7;
        size_t end=p;
        while(end<b.size() && (isalnum((B)b[end]) || b[end]=='_')) ++end;
        if(end==p || b.compare(end,5,".tga\0",5)) continue;
        ++textures;
        auto name=b.substr(p,end-p);
        auto rel=fs::path("textures/people")/(name+".dds");
        auto texture=root/rel;
        if(!fs::exists(texture) && (name=="us_cia_01_high" || name=="us_infantry_01_high"))
            texture=game/"basis"/rel;
        auto dds=read(texture);
        expect(dds,0,"DDS ");
        if(stem=="wto_qmf"){
            require(name=="wto_qmf_finish_0001","Q Mini Fix atlas");
            expect(dds,84,"DXT1");
            require(get(dds,12)==1024 && get(dds,16)==1024 && get(dds,28)==11 &&
                    dds.size()==699192,"Q Mini Fix texture and mip levels");
        }
    }
    require(textures==(stem=="us_sapper_03"?2:1),path.string()+" textures");
    require(u(4)==1 || u(4)==2);
    size_t trlt=find(b,"TRLT"),n=u(trlt+4),dir=u(trlt+16);
    expect(b,dir,"RFAR");
    expect(b,dir+8,"MPEB");
    vector<string> tags={"POST","INDX","MTID","MPMR","MPM2","UV00","IDNT","VNRM"};
    if(u(4)==1) {tags.erase(tags.begin()+6);tags.erase(tags.begin()+4);}
    if(skin) tags.insert(tags.end(),{"LCBN","LBOM","BONS","BNWT"});
    require(u(dir+4)==tags.size());
    map<string,size_t> off;
    for(size_t i=0;i<tags.size();++i) {
        auto tag=tags[i];
        auto pos=u(dir+12+4*i);
        expect(b,pos,tag);
        require(u(pos+4)==pos+8);
        expect(b,pos+8,tag=="LCBN"?"RFAR":"VLAR");
        off[tag]=pos+16;
    }
    auto arrayAt=[&](string tag,size_t count,size_t width,bool floats=false) {
        size_t start=off.at(tag);
        require(u(start-4)==count && start+count*width<=b.size(),path.string()+" "+tag);
        if(floats) for(size_t i=0;i<count*width;i+=4) require(isfinite(get<float>(b,start+i)));
        return start;
    };
    arrayAt("POST",n,12,true); arrayAt("UV00",n,8,true);
    auto norm=arrayAt("VNRM",n,12,true);
    for(size_t i=0;i<n;++i) {
        double d=0;
        for(int j=0;j<3;++j) {double f=get<float>(b,norm+12*i+j*4); d+=f*f;}
        require(abs(sqrt(d)-1)<=0.00011,path.string()+" normal");
    }
    auto f=u(off["MTID"]-4);
    require(f && n);
    auto idx=arrayAt("INDX",3*f,2),mat=arrayAt("MTID",f,2);
    for(size_t i=0;i<3*f;i++) require(get<H>(b,idx+2*i)<n);
    if(stem=="wto_qmf"){
        // При смешении квадратов атласа через грань пройдёт полоса чужого материала.
        auto tile=[&](size_t corner){
            auto vertex=get<H>(b,idx+2*corner);
            auto [x,y]=get<array<float,2>>(b,off["UV00"]+8*vertex);
            require(x>=0 && x<1 && y>=0 && y<1,"Q Mini Fix UV bounds");
            return int(x*4)+4*int(y*4);
        };
        set<int> used;
        for(size_t i=0;i<3*f;i+=3){
            int slot=tile(i);
            require(tile(i+1)==slot && tile(i+2)==slot,"Q Mini Fix mixed atlas tiles");
            used.insert(slot);
        }
        require(used.count(6) && used.count(8),"Q Mini Fix glass and grip textures");
    }
    if(stem>="wt_delta_01" && stem<="wt_delta_04" && stem.size()==11) {
        // Руки и ноги разбиты на новые грани. У головы сохраняются даже
        // порядок обхода и индексы исходных треугольников.
        auto base=read(game/"basis/animations/new/skin"/("us_"+stem.substr(3)+".mld"));
        using Triangle=array<H,3>;
        multiset<Triangle> triangles;
        for(size_t i=0;i<f;i++)triangles.insert(get<Triangle>(b,idx+6*i));
        auto p=find(base,"POST")+16,ix=find(base,"INDX")+16;
        size_t checked=0;
        for(U i=0;i<get(base,ix-4);i+=3){
            auto tri=get<Triangle>(base,ix+i*2);
            if(!all_of(tri.begin(),tri.end(),[&](H v){return get<float>(base,p+12*v+8)>1.53f;}))continue;
            auto it=triangles.find(tri);
            require(it!=triangles.end(),stem+" head triangle");
            triangles.erase(it);
            ++checked;
        }
        require(checked>0,stem+" empty head");
    }
    auto ranges=[&](string tag,string mark,size_t total){
        size_t start=arrayAt(tag,textures,10),cursor=0;
        for(size_t j=0;j<textures;++j,start+=10) {
            expect(b,start,mark);
            auto count=get<H>(b,start+8);
            require(get<H>(b,start+4)==j && get<H>(b,start+6)==cursor && count);
            require(cursor+count<=total);
            if(tag=="MPMR") for(size_t i=cursor;i<cursor+count;++i) require(get<H>(b,mat+2*i)==j);
            cursor+=count;
        }
        require(cursor==total);
    };
    ranges("MPMR","MTRG",f);
    if(u(4)==2) {
        ranges("MPM2","MTR2",n);
        if(textures==2){
            auto boundary=get<H>(b,off["MPM2"]+8);
            for(size_t i=0;i<3*f;i++)
                require((get<H>(b,idx+2*i)>=boundary)==(get<H>(b,mat+2*(i/3))==1),
                        stem+" material vertex range");
        }
        auto ids=arrayAt("IDNT",n,4);
        for(size_t i=0;i<n;i++) {
            auto other=u(ids+4*i);
            require(other<n);
            if(skin) for(size_t j=0;j<12;j+=4)
                require(get<float>(b,off["POST"]+12*i+j)==get<float>(b,off["POST"]+12*other+j),
                        stem+" IDNT position");
        }
    }
    if(skin) {
        auto bones=u(off["LCBN"]-4);
        expect(b,off["LCBN"],"FRAM");
        for(size_t i=0;i<bones;++i) expect(b,u(off["LCBN"]+4+i*4),"FRAM");
        arrayAt("LBOM",bones,64,true);
        auto ids=arrayAt("BONS",4*n,1),weights=arrayAt("BNWT",4*n,4,true);
        for(size_t i=0;i<n;i++) {
            float sum=0;
            for(size_t j=4*i;j<4*i+4;++j) {
                float v=get<float>(b,weights+j*4);
                require(v>=0 && v<=1 && (v==0 || B(b[ids+j])<bones),stem+" bone weight");
                sum+=v;
            }
            require(abs(sum-1)<=1.001e-5);
        }
        if(stem.rfind("us_pmc_",0)==0 && stem.find("_lod")==string::npos){
            // Проверяем обе стороны независимо. Вершины около локтя должны
            // следовать за плечом и предплечьем, а пальцы — за своей кистью.
            vector<string> names;
            for(size_t i=0;i<bones;i++){
                auto name=u(u(off["LCBN"]+4+i*4)+8);
                auto end=b.find(char(0),name);
                require(end!=string::npos,stem+" bone name");
                names.push_back(b.substr(name,end-name));
            }
            for(int side:{-1,1}){
                string arm=side>0?"Bip01_L_":"Bip01_R_";
                size_t elbow=0,hand=0;
                for(size_t i=0;i<n;i++){
                    float x=side*get<float>(b,off["POST"]+12*i);
                    if(x<.38f)continue;
                    double upper=0,lower=0,palm=0;
                    for(size_t j=i*4;j<i*4+4;j++){
                        auto w=get<float>(b,weights+j*4);
                        if(!w)continue;
                        const auto& bone=names.at(B(b[ids+j]));
                        if(bone==arm+"UpperArm")upper+=w;
                        if(bone==arm+"Forearm")lower+=w;
                        if(bone==arm+"Hand" || bone.rfind(arm+"Finger",0)==0)palm+=w;
                    }
                    if(x<.56f && upper>.05 && lower>.05)++elbow;
                    if(x>.78f && palm>.9)++hand;
                }
                require(elbow>=8 && hand>=100,stem+" "+arm+"elbow or hand");
            }
        }
    }
    size_t anim=u(60),tracks=u(anim+24);
    expect(b,anim,"VLAR"); expect(b,anim+8,"ANTR"); expect(b,tracks,"VLAR");
    const set<string> fixed={"us_cia_op_01","wt_delta_01","wt_delta_04","wt_delta_05","wt_delta_06",
        "us_pmc_01","us_pmc_02","us_pmc_03","us_pmc_06"};
    const set<string> staticWeapons={"wto_ak47","wto_rpk","ak74m","wto_ak74m_opt","rpk74","wto_rpk74_opt","sv94","ar_val_p",
        "wto_rpg7","rpg29","metis","podnos","rpoa"};
    size_t count=!skin?!staticWeapons.count(stem):fixed.count(stem)?0:stem.rfind("uk_infantry_",0)==0||stem.rfind("us_sapper_",0)==0?21:29;
    if(!skin)require((count==0)==(u(anim+20)==0),stem+" duration");
    require(u(tracks+4)==count,path.string()+" tracks");
    for(size_t i=0;i<count;++i) {
        size_t p=tracks+8+i*36;
        expect(b,p,"FRATSTRF");
        for(auto j=p+12;j<p+36;j+=4) if(u(j)!=0xffffffff) expect(b,u(j),"VLAR");
        if(!skin) for(auto j:{p+12,p+20}) {
            auto t=u(j);
            require(u(t+4)==2 && !u(t+8) && u(t+12)==u(anim+20));
        }
    }
    cout<<path.filename().string()<<" "<<n<<" "<<f<<" "<<count<<"\n";
}
// WTO.buildName занимает места с конца в порядке mg, gr, sn.
inline void checkPmcTeam(const fs::path& species) {
    map<string,string> skin;
    for(auto& [id,model]:models(species/"humans.xml",13))
        if(id.rfind("us_pmc_",0)==0 || id.rfind("wto_pmc_",0)==0)
            require(skin.emplace(id,model).second,"duplicate "+id);
    vector<string> team;
    for(int col=2;col<=6;++col)
        for(auto& [id,member]:models(species/"squads.xml",col))
            if(id=="us_pmc_team_01" && !member.empty())team.push_back(member);
    require(team.size()==4,"PMC team size");
    set<string> seen;
    int total=0;
    for(string mg:{"","m60","m240","m249","pkm","rpk74m"})
    for(string gr:{"","m79","mm1","m320"})
    for(string sn:{"","m16lcu","m21","m24","m99","svdm","osv96","magnum","qmf"}){
        auto members=team;
        size_t place=members.size();
        for(auto& id:{mg,gr,sn})if(!id.empty())members[--place]="wto_pmc_"+id;
        set<string> unique;
        for(auto& id:members)unique.insert(skin.at(id));
        require(unique.size()==4 && unique.count("us_pmc_02"),"PMC FAST "+mg+"/"+gr+"/"+sn);
        seen.insert(unique.begin(),unique.end());
        ++total;
    }
    require(seen==set<string>{"us_pmc_01","us_pmc_02","us_pmc_03","us_pmc_04","us_pmc_05","us_pmc_06"},"PMC skins");
    cout<<"PMC FAST: "<<total<<" loadouts, 4 distinct skins per team, 6 overall\n";
}
// У ближней модели рабочего ar_civil_03_man_01 начало координат смещено
// на 1,43 м. В окне здания это разрывает руки, хотя первый кадр клипа исправен.
inline void checkStaffSkin(const fs::path& path) {
    auto b=read(path);
    auto pos=find(b,"POST")+16;
    auto n=get(b,pos-4);
    require(n>0 && n<=(b.size()-pos)/12,path.string());
    float low=10,high=-10;
    for(size_t i=0;i<n;++i) {
        float z=get<float>(b,pos+12*i+8);
        require(isfinite(z),path.string());
        low=min(low,z);
        high=max(high,z);
    }
    require(abs(low)<.05f && high>1.65f && high<1.95f,path.string()+" staff origin");
    require(get(b,find(b,"LBOM")+12)==20,path.string()+" staff skeleton");
}
inline void check(fs::path root,fs::path game) {
    auto species=root/"scripts/species";
    checkPmcTeam(species);
    map<string,string> guns;
    for(auto& row:models(species/"guns.xml",22)) guns[row.first]=row.second;
    const map<string,string> expected={{"inf_m4","m4"},{"wto_inf_m4_opt","m4lcu"},{"inf_m4lcu","m4lcu"},
        {"wto_inf_m4_d","wto_colt_model_723"},
        {"inf_m16","m16"},{"wto_inf_m16_opt","wto_m16_acog"},{"inf_m16lcu","wto_sdmr"},{"inf_minimi","minimi"},
        {"wto_inf_minimi_opt","wto_m240_opt"},{"inf_minimi_optics","wto_m249"},
        {"wto_inf_minimi_optics_opt","wto_m249_opt"},{"inf_m60","wto_m60"},{"inf_m21","wto_m21"},
        {"wto_inf_m79","wto_m79"},{"wto_inf_m320","wto_m320"},
        {"inf_bazooka","gl_smaw"},{"inf_rpg7","wto_rpg7"},{"inf_rpg29","rpg29"},{"inf_m72","wto_m72"},{"inf_atr","javelin"},
        {"inf_metis","metis"},{"inf_igla","igla"},{"inf_stinger","stinger"},{"inf_hand_gl","wto_mm1"},
        {"inf_striker","gl"},{"inf_mortar","podnos"},{"inf_mortar_us","podnos"},{"inf_rpo","rpoa"},
        {"inf_barret","barret"},{"inf_osv96","sv94"},{"inf_hk41","hk41"},{"wto_inf_hk41_opt","wto_hk41_opt"},
        {"inf_mp5a2","mp5a2"},{"inf_m24","m24"},{"inf_magnum","wto_magnum"},{"inf_qmf","wto_qmf"},
        {"inf_ak101","ak74m"},{"wto_inf_ak101_opt","wto_ak74m_opt"},{"inf_val","ar_val_p"},
        {"inf_svd","wto_svd"},{"inf_svdm","svd"},{"inf_hkmp5","hkmp5"},{"inf_shotgun","shotgun"},{"inf_aksu74","aksu"},
        {"inf_ak47","wto_ak47"},{"inf_pk","wto_pk"},{"inf_rpk","wto_rpk"},
        {"inf_pkm","pk"},{"wto_inf_pkm_opt","wto_pkm_opt"},{"inf_rpkm74","rpk74"},{"wto_inf_rpkm74_opt","wto_rpk74_opt"}};
    for(auto& [key,file]:guns)if(!file.empty() && file!="mesh")require(expected.count(key),key+" untested weapon");
    set<string> weapons,skins,wanted;
    for(auto& [key,id]:expected) {
        require(guns[key]=="models/other/"+id+".mld",key);
        weapons.insert(id);
    }
    cout<<"MLD / vertices / triangles / tracks\n";
    require(weapons.size()==49 && expected.size()==51,"weapon inventory");
    for(auto& id:weapons){
        validate(root,game,root/"models/other"/(id+".mld"),false);
        auto rel=fs::path("scripts/lboxes/models/other")/(id+".lbox");
        auto box=read(fs::exists(root/rel)?root/rel:game/"basis"/rel);
        require(box.find("sight01")!=string::npos,id+" sight01");
    }
    map<string,string> staff={{"wto_beng12_staff_01","ar_bodyguard_01"},
        {"wto_beng12_staff_02","ar_bodyguard_02"},{"wto_beng12_staff_03","ar_bodyguard_02"}};
    const map<int,string> loadout={{14,"inf_beretta9mm"},{15,"ammo_9mm:120"},
        {21,"scripts/species/animations_beng12_staff.txt"}};
    for(auto& [col,expectedValue]:loadout) {
        set<string> linked;
        for(auto& [key,value]:models(species/"humans.xml",col)) if(staff.count(key)) {
            require(value==expectedValue && linked.insert(key).second,key+" staff loadout");
        }
        require(linked.size()==staff.size(),"incomplete staff loadout");
    }
    for(auto& [col,clip]:map<int,string>{{2,"st_shoot_9mm"},{3,"sit_shoot_m16"},{4,"lay_shoot_m16"}}) {
        auto anim=models(species/"animations_beng12_staff.xml",col);
        require(find(anim.begin(),anim.end(),make_pair(string("shoot"),clip))!=anim.end(),"staff shoot "+clip);
        auto path=fs::path("animations/new/anim")/(clip+".mld");
        expect(read(fs::exists(root/path)?root/path:game/"basis"/path),0,"MLMS");
    }
    for(auto& [key,id]:models(species/"humans.xml",13)) {
        if(staff.count(key)) {
            require(id==staff.at(key),key+" staff mesh");
            auto dir=fs::path("animations/new/skin");
            checkStaffSkin(root/dir/(id+".mld"));
            checkStaffSkin(game/"basis"/dir/(id+"_lod1.mld"));
            staff.erase(key);
            continue;
        }
        // The Saudi guard mesh is checked by the population model suite.
        if(key=="wto_guard_colt723") {
            require(id=="ar_guardian_04","Colt guard mesh");
            expect(read(root/"animations/new/skin"/(id+".mld")),0,"MLMS");
            continue;
        }
        if(!key.rfind("us_",0)||!key.rfind("sw_",0)||!key.rfind("wto_",0)) skins.insert(id);
    }
    require(staff.empty(),"missing staff profile");
    for(auto& [key,n]:groups) for(int i=1;i<=n;++i) wanted.insert(numbered(key,i));
    for(int i=1;i<=6;++i) wanted.insert(numbered("us_pmc",i));
    wanted.insert("wt_snip_01");
    require(skins==wanted,"humans.xml mesh list");
    for(auto& id:skins) {
        auto dir=root/"animations/new/skin";
        validate(root,game,dir/(id+".mld"),true);
        if(id=="us_pmc_04" || id=="us_pmc_05" || id=="wt_snip_01") validate(root,game,dir/(id+"_lod1.mld"),true);
    }
}
}
