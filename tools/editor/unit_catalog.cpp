// Срез 0.111. Входные файлы мода фиксируются на момент принятия М-4 и М-16.
#include "mesh_io.h"
#include <sstream>
#include <cctype>
namespace mesh {
using List = set<string>;
using Row = map<string,string>;
using Table = map<string,Row>;
string norm(string s) {
    auto a=s.find_first_not_of(" \t\r\n"), b=s.find_last_not_of(" \t\r\n");
    if(a==string::npos) return "";
    s=s.substr(a,b-a+1);
    for(char& c:s) c=c=='\\'?'/':char(tolower((unsigned char)c));
    return s;
}
List split(string s,string delim=" \t,;\r\n"){
    List out;
    for(size_t p=0,q;p<s.size();p=q+1) {
        q=s.find_first_of(delim,p);
        auto v=norm(s.substr(p,q-p));
        if(!v.empty())out.insert(v);
        if(q==string::npos)break;
    }
    return out;
}
string join(const List& items){
    string s;
    for(auto& v:items)if(!v.empty()){if(s.size())s+=", ";s+=v;}
    return s;
}
void merge(List& into,const List& from){into.insert(from.begin(),from.end());}
string git(string args){
    auto f=_popen(("git "+args).c_str(),"rb");
    require(f!=nullptr,"git");
    char buf[32768];string data;
    while(size_t n=fread(buf,1,sizeof buf,f))data.append(buf,n);
    require(!_pclose(f),"git "+args);
    return data;
}
struct Sources {
    fs::path game;
    map<string,string> tracked;
    List changed,added;
    explicit Sources(fs::path p):game(p) {
        istringstream files(git("ls-tree -r --name-only d35801e -- basis"));
        string path;
        while(getline(files,path)) if(path.rfind("basis/",0)==0)tracked[norm(path.substr(6))]=path;
        changed=split(git("diff --name-only d35801e -- basis"),"\n");
        ifstream manifest(game/"_wto_vanilla/manifest.tsv");
        while(getline(manifest,path)){
            auto tab=path.find('\t');
            if(tab!=string::npos && norm(path.substr(tab+1))=="added")
                added.insert(norm(path.substr(0,tab)));
        }
    }
    fs::path original(string p)const{
        auto f=game/"_wto_vanilla/basis"/p;
        return fs::is_regular_file(f)?f:game/"basis"/p;
    }
    bool has(string p)const{return tracked.count(p)||(!added.count("basis/"+p)&&fs::is_regular_file(original(p)));}
    string load(string p)const{
        if(!tracked.count(p))return read(original(p));
        auto path=tracked.at(p);
        if(!changed.count(norm(path)))return read(path);
        require(path.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_/.-")==string::npos,"git path");
        return git("show d35801e:"+path);
    }
    List files(string dir,const List& extensions)const{
        List names;
        for(auto& [p,_]:tracked)if(p.rfind(dir+"/",0)==0 && extensions.count(fs::path(p).extension().string()))names.insert(p);
        for(auto& f:fs::directory_iterator(game/"basis"/dir)){
            auto p=dir+"/"+norm(f.path().filename().string());
            if(f.is_regular_file() && extensions.count(norm(f.path().extension().string())) && has(p))names.insert(p);
        }
        return names;
    }
};
// Учитываем пропуски столбцов SpreadsheetML. Используем только поля с идентификаторами.
Table table(const Sources& src,string path){
    auto b=src.load(path);
    auto stream=SHCreateMemStream((const BYTE*)b.data(),b.size());
    require(stream!=nullptr);
    IXmlReader* xml=nullptr;
    auto create=reinterpret_cast<decltype(&CreateXmlReader)>(GetProcAddress(
        LoadLibraryExW(L"xmllite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"CreateXmlReader"));
    require(create && create(__uuidof(IXmlReader),(void**)&xml,nullptr)==S_OK);
    require(xml->SetInput(stream)==S_OK);
    stream->Release();
    int col=0;map<int,string> header;
    Table out;Row row;
    bool data=false,first=true;
    XmlNodeType node;HRESULT status;
    while((status=xml->Read(&node))==S_OK) {
        const wchar_t* w=nullptr;
        if(node==XmlNodeType_Element || node==XmlNodeType_EndElement) {
            require(xml->GetLocalName(&w,nullptr)==S_OK);
            wstring tag=w;
            if(node==XmlNodeType_EndElement){
                if(tag==L"Data")data=false;
                if(tag==L"Row"){
                    string id=norm(row["sysname"]);
                    if(!first && id.size() && id[0]!='#')require(out.emplace(id,row).second,"duplicate "+id+" in "+path);
                    first=false;
                }
            } else if(tag==L"Row"){col=0;row.clear();}
            else if(tag==L"Cell"){
                col++;
                if(xml->MoveToAttributeByName(L"Index",L"urn:schemas-microsoft-com:office:spreadsheet")==S_OK) {
                    require(xml->GetValue(&w,nullptr)==S_OK);
                    col=stoi(w);
                    xml->MoveToElement();
                }
            } else if(tag==L"Data")data=!xml->IsEmptyElement();
        } else if(data && (node==XmlNodeType_Text || node==XmlNodeType_CDATA)) {
            require(xml->GetValue(&w,nullptr)==S_OK);
            wstring text=w;
            string value=norm(string(text.begin(),text.end()));
            if(first)header[col]=value;
            else row[header[col]]+=value;
        }
    }
    xml->Release();
    require(status==S_FALSE && out.size(),"invalid table "+path);
    return out;
}
string stem(string path){return fs::path(path).stem().string();}
bool starts(string v,string a){return v.rfind(a,0)==0;}
string family(string id){
    for(auto base:{"ar_civil","ar_mojahed","ar_infantry","civil","girl","ar_tank_crew","saudi_crew","us_tank_crew","us_cia"})
        if(starts(id,string(base)+"_"))return base;
    if(id=="minimi"||id=="wto_m240_opt")return "m240";
    if(id=="wto_pkm_opt")return "pk";
    if(id=="ar_sheih")return id;
    if(id=="m4lcu"||id=="m16lcu")return id.substr(0,id.size()-3);
    for(string tail:{"_base","_arm","_muss","_opt","_ptur","_nurs","_stinger","_bombs"})
        if(id.size()>tail.size()&&id.substr(id.size()-tail.size())==tail)id.resize(id.size()-tail.size());
    if(starts(id,"wto_"))id.erase(0,4);
    if(auto pos=id.find_last_of('_');pos!=string::npos && id.size()==pos+3 && isdigit(id[pos+1]))id.resize(pos);
    return id;
}
string stage(string id,string type){
    if(type=="humans"){
        if(starts(id,"us_")||starts(id,"wt_")||starts(id,"uk_"))return "принято";
        return starts(id,"ar_civil")||starts(id,"civil")||starts(id,"girl")||id=="ar_sheih"?"0.115":"0.114";
    }
    if(type=="guns"){
        if(List{"m4","m4lcu","m16","m16lcu"}.count(id))return "принято";
        return List{"gl_smaw","rpg29","wto_m72","javelin","metis","igla","stinger","gl","podnos","rpoa"}.count(id)?"0.113":"0.112";
    }
    if(starts(id,"pl_"))return "0.119";
    if(type=="helicopters")return "0.118";
    return type=="cars"?"0.116":"0.117";
}
struct Asset{
    List types,users,maps,triggers,lua,mounts,guns,anim,modules,crews;
};
// Ссылки из материалов и из нуль-терминированных имён MLD.
List textures(string data){
    List paths;
    size_t i=0;
    for(size_t j=0;j<data.size();++j){
        auto c=(unsigned char)data[j];
        if(isalnum(c)||c=='_'||c=='.'||c=='\\'||c=='/'||c=='-')continue;
        if(j>=i+5 && data[j-4]=='.'){
            string path=norm(data.substr(i,j-i));
            auto ext=path.substr(path.size()-4);
            if(ext==".tga"||ext==".dds"||ext==".bmp"){
                if(auto n=path.rfind("textures/");n!=string::npos)path=path.substr(n+9);
                paths.insert(path.substr(0,path.size()-4));
            }
        }
        i=j+1;
    }
    return paths;
}
void scan(map<string,List>& index,string data,string file) {
    size_t i=0;
    for(size_t j=0;j<=data.size();++j){
        unsigned char c=j==data.size()?0:data[j];
        if(isalnum(c)||c=='_')continue;
        if(j>=i+2 && j-i<=128){
            auto it=index.find(norm(data.substr(i,j-i)));
            if(it!=index.end())it->second.insert(file);
        }
        i=j+1;
    }
}
// Разбираем только проверяемые пары смежных массивов POST и INDX.
// Не делаем выводов о блоках с другим расположением данных.
pair<size_t,size_t> triangles(const string& b){
    size_t total=0,flat=0;
    for(size_t p=0;(p=b.find("POST",p))!=string::npos;p+=4){
        if(p+16>b.size() || b.compare(p+8,4,"VLAR"))continue;
        size_t n=get(b,p+12);
        if(!n || n>65535)continue;
        auto q=p+16+12*n;
        if(q+16>b.size() || b.compare(q,4,"INDX") || b.compare(q+8,4,"VLAR"))continue;
        size_t k=get(b,q+12);
        if(k%3 || k>(b.size()-q-16)/2)continue;
        for(size_t i=0;i<k;i+=3){
            array<float,3> v[3];
            for(int j=0;j<3;j++){
                auto index=get<H>(b,q+16+2*(i+j));
                require(index<n,"triangle index");
                v[j]=get<array<float,3>>(b,p+16+12*index);
            }
            double area=0;
            for(int j=0;j<3;++j){
                auto l=(j+1)%3;
                double component=(v[1][j]-v[0][j])*(v[2][l]-v[0][l])-(v[2][j]-v[0][j])*(v[1][l]-v[0][l]);
                area+=component*component;
            }
            require(isfinite(area),"invalid vertex");
            ++total;
            if(area<1e-22)++flat;
        }
    }
    return {total,flat};
}
string row(initializer_list<string> items){
    string s;
    for(auto& item:items){if(s.size())s+='\t';s+=item.empty()?"-":item;}
    return s+'\n';
}
int run(const Sources& src,string mode){
    map<string,Table> sheets;
    for(string n:{"humans","guns","tanks","cars","airplanes","helicopters","squads","gun_mounts"})
        sheets[n]=table(src,"scripts/species/"+n+".xml");
    map<string,List> mounts,groups,holders,targets;
    map<string,Asset> assets;
    map<string,string> paths;
    map<string,List> maps,triggers,lua;
    for(auto& [n,t]:sheets)for(auto& [id,r]:t){
        maps[id];triggers[id];lua[id];
        if(n=="squads"){
            for(int i=1;i<=12;++i)for(auto v:split(r["member"+to_string(i)]))groups[v].insert(id);
            continue;
        }
        if(n=="gun_mounts")continue;
        string path=r["mesh"];
        if(n=="humans"&&path.size())path="animations/new/skin/"+path+".mld";
        if(path.size()) {
            auto& m=assets[path];
            paths[id]=path;
            m.types.insert(n);
            m.users.insert(n+"/"+id);
            merge(m.crews,split(r["crew"]));
            merge(m.modules,split(r["modules"]));
            for(auto& [k,v]:r)if(k.find("animation")!=string::npos)merge(m.anim,split(v));
        }
        if(n=="guns")continue;
        for(auto mount:split(r["gun_mounts"])){
            mounts[mount].insert(id);
            auto it=sheets["gun_mounts"].find(mount);
            if(it==sheets["gun_mounts"].end()){cerr<<"missing mount "<<mount<<" in "<<id<<"\n";continue;}
            for(auto gun:split(it->second["gun"])) {
                holders[gun].insert(id);
                targets[gun].insert(mount);
                if(path.size()){assets[path].mounts.insert(mount);assets[path].guns.insert(gun);}
            }
        }
        for(auto gun:split(r["guns"])){
            holders[gun].insert(id);
            if(path.size())assets[path].guns.insert(gun);
        }
    }
    for(auto& [id,r]:sheets["gun_mounts"])for(auto gun:split(r["gun"]))targets[gun].insert(id);
    List all;
    for(auto dir:{"models/vehicles","models/vehicles/ammo","models/other","animations/new/skin"})
        merge(all,src.files(dir,{".mld"}));
    for(auto& path:all){maps[stem(path)];triggers[stem(path)];lua[stem(path)];}
    for(auto p:src.files("spawns",{".spawn",".triggers"}))
        scan(fs::path(p).extension()==".spawn"?maps:triggers,src.load(p),p.substr(7));
    for(auto p:src.files("scripts/lua",{".lua"}))if(stem(p)!="reserves_original")scan(lua,src.load(p),stem(p));
    string noMesh=row({"таблица","sysname","крепления","носители","прямое совпадение в spawn","в triggers","в Lua","MLD носителей"});
    for(auto& [n,t]:sheets)if(n!="squads"&&n!="gun_mounts")for(auto& [id,r]:t){
        if(!r["mesh"].size()){
            List parents;
            for(auto& owner:holders[id])if(paths.count(owner))parents.insert(paths.at(owner));
            noMesh+=row({n,id,join(targets[id]),join(holders[id]),join(maps[id]),join(triggers[id]),join(lua[id]),join(parents)});
            continue;
        }
        auto& m=assets.at(paths.at(id));
        List refs{id,stem(paths.at(id))};
        if(n=="guns")merge(refs,holders[id]);
        List extra;
        for(auto& key:refs)merge(extra,groups[key]);
        merge(refs,extra);
        for(auto& key:refs){
            merge(m.maps,maps[key]);merge(m.triggers,triggers[key]);merge(m.lua,lua[key]);
        }
    }
    string mountsFile=row({"крепление","оружие","носители","узлы","точка","оператор"});
    for(auto& [id,r]:sheets["gun_mounts"])mountsFile+=row({id,r["gun"],join(mounts[id]),r["joints"],r["shot_point"],r["man"]});
    string catalog=row({"этап","семейство","MLD","источник","все sysname","LOD и повреждения","материалы","LBOX","текстуры","анимации","крепления","оружие","экипаж","модули","spawn","triggers","Lua","замечания","сцена проверки","статус","приоритет","треугольники","вырожденные"});
    string clips=row({"таблица","действие","стоя","сидя","лёжа"});
    List seen,known,missing,unbound;
    map<string,int> counts;
    for(auto& [path,m]:assets){
        auto id=stem(path),type=*m.types.begin();
        string phase=stage(id,type);
        counts[phase]++;
        List notes,linked,mats,lbox,tex;
        pair<size_t,size_t> geo{};
        string root=path.substr(0,path.size()-4);
        List models{root};
        for(auto suffix:{"_lod1","_lod2","_lod3","_burn","_destroy","_destroyed"}){
            auto alt=root+suffix;
            if(src.has(alt+".mld")){models.insert(alt);linked.insert(alt+".mld");}
        }
        for(auto& v:models){
            auto model=v+".mld";
            known.insert(model);
            if(!src.has(model)){missing.insert(model);notes.insert("нет "+model);continue;}
            auto data=src.load(model);
            require(starts(data,"MLMS"),model+" header");
            if(model==path)geo=triangles(data);
            auto mat=(type=="humans"?"materials/skin/"+stem(model):"materials/"+v)+".mats";
            auto box=(type=="humans"?"scripts/lboxes/"+stem(model):"scripts/lboxes/"+v)+".lbox";
            if(src.has(box))lbox.insert(box);
            if(src.has(mat))mats.insert(mat);
            for(auto& t:textures(data)){
                bool ok=false;
                for(auto ext:{".dds",".tga",".bmp"}){
                    auto file="textures/"+t+ext;
                    if(src.has(file)){tex.insert(file);ok=true;break;}
                }
                if(!ok)notes.insert("нет текстуры "+t);
            }
        }
        for(auto p:m.anim){
            if(p.size()<4)continue;
            if(p.substr(p.size()-4)==".txt")p.replace(p.size()-4,4,".xml");
            if(!src.has(p)){notes.insert("нет "+p);continue;}
            if(!seen.insert(p).second||fs::path(p).extension()!=".xml")continue;
            for(auto& [action,values]:table(src,p)){
                for(string key:{"stand","sit","lie"}){
                    auto& v=values[key];
                    List names;
                    for(auto& name:split(v))
                        names.insert(name=="wrong_animation" || src.has("animations/new/anim/"+name+".mld")?name:"!"+name);
                    v=join(names);
                }
                clips+=row({p,action,values["stand"],values["sit"],values["lie"]});
            }
        }
        if(type=="humans" && linked.empty())notes.insert("проверить дальний вариант");
        if(geo.second)notes.insert("проверить схлопнутые грани");
        if(type=="guns" && lbox.empty())notes.insert("проверить крепление");
        if(id=="gl"||id=="minimi"||id=="m16lcu"||id=="pl_hawker800")notes.insert("разные роли у одной сетки");
        if(type=="humans")notes.insert("сгибы рук и ног");
        else if(type=="guns")notes.insert("профиль и хват");
        else if(type=="cars"||type=="tanks")notes.insert("стыки ходовой и люков");
        else notes.insert("подвески и силуэт");
        string scene=type=="humans"?"шаг, приседание":type=="guns"?"переноска, прицеливание":
            type=="cars"||type=="tanks"?"поворот, повреждение":"полёт, смена ракурса";
        catalog+=row({phase,family(id),path,missing.count(path)?"отсутствует":src.tracked.count(path)?"мод":"игра",join(m.users),join(linked),
                      join(mats),join(lbox),join(tex),join(m.anim),join(m.mounts),join(m.guns),join(m.crews),
                      join(m.modules),join(m.maps),join(m.triggers),join(m.lua),join(notes),scene,
                      missing.count(path)?"нет файла":phase=="принято"?"принято":"в плане",
                      missing.count(path)?"восстановить":phase=="принято"?"контроль":
                      geo.second || m.users.size()>1 || m.maps.size()>=4?"высокий":"обычный",
                      geo.first?to_string(geo.first):"-",geo.first?to_string(geo.second):"-"});
    }
    for(auto p:all)if(!known.count(p))unbound.insert(p);
    string other=row({"MLD без прямого mesh","spawn","triggers","Lua"});
    for(auto p:unbound)other+=row({p,join(maps[stem(p)]),join(triggers[stem(p)]),join(lua[stem(p)])});
    for(auto [k,v]:counts)cout<<k<<" "<<v<<"\n";
    cout<<"meshes "<<assets.size()<<" incl. variants "<<known.size()<<" missing "<<join(missing)<<"\n";
    require(assets.size()==323 && missing==List{"models/other/ar_val_p.mld","models/vehicles/pl_c130.mld"},"mesh catalog");
    auto output=[&](string name,string data){
        auto p=fs::path("docs/framework/research")/("unit_catalog"+name+".tsv");
        if(mode=="write")save(p,data);
        auto saved=read(p);
        // Git с core.autocrlf может развернуть TSV с CRLF.
        saved.erase(remove(saved.begin(),saved.end(),'\r'),saved.end());
        require(saved==data,"catalog differs: "+p.string());
    };
    output("",catalog);output("_empty",noMesh);output("_clips",clips);
    output("_mounts",mountsFile);output("_other",other);
    return 0;
}
}
int wmain(int argc,wchar_t**argv){
    try{
        mesh::require(argc==3 && (std::wstring(argv[2])==L"write" || std::wstring(argv[2])==L"verify"),"unit_catalog GAME write|verify");
        return mesh::run(mesh::Sources(argv[1]),std::wstring(argv[2])==L"write"?"write":"verify");
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
