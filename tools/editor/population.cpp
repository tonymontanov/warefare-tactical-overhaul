// Модели за пределами первой серии союзной пехоты. Запуск из корня проекта.
#include "allied_skin.h"
#include "population_sources.h"
#include "population_view.h"
#include "population_rigid.h"
#include "population_external.h"
#include "../tests/crew_poses.h"

namespace mesh {
Bytes original(const string& id){
    auto path=fs::path("basis/animations/new/skin")/(id+".mld");
    auto backup=populationGame/"_wto_vanilla"/path;
    auto b=read(fs::exists(backup)?backup:populationGame/path);
    require(sha(b)==populationSources.at(id),"unexpected original "+id);
    return b;
}

bool reach(const string& id){
    return id=="ar_mojahed_01_ak"||(id.find("ar_civil_")==0&&id.find("_ak")!=string::npos);
}
bool neck(const string& id){return id=="girl_01_skinned"||id=="girl_02_skinned";}
// Плавная поправка левой руки от локтя к ладони, независимо от руки с АК.
// Нормаль переносится обратной транспонированной матрицей деформации.
// Наклон усредняется по ширине манжеты для устойчивости на крупных гранях.
inline void alignHand(Skin& s){
    auto ramp=[](double t){
        t=clamp(t,0.,1.);
        return t*t*(3-2*t);
    };
    auto deformation=[&](double x){
        Point sleeve={-.002,-.025,-.004},palm={.009,.030,-.051};
        return sleeve*ramp((x-.53)/.19)+(palm-sleeve)*ramp((x-.73)/.1);
    };
    for(U i=0;i<s.p.size();i++){
        auto v=unpack(s.p[i]),n=unpack(s.n[i]);
        if(v[0]<=.53)continue;
        auto d=(deformation(v[0]+0.055)-deformation(v[0]-0.055))*(1/.11);
        n[0]=(n[0]-d[1]*n[1]-d[2]*n[2])/(1+d[0]);
        s.n[i]=pack(unit(n));
        s.p[i]=pack(v+deformation(v[0]));
    }
}
struct Figure:Uniform {
    vector<Mat> inverse;
    map<string,B> joint;
    U adjusted=0;
    Figure(const Bytes& data,string id):Uniform(data),inverse(entries<Mat>(data,"LBOM")){
        for(U j=0;j<inverse.size();j++)
            joint[label(data,get(data,find(data,"LCBN")+20+4*j))]=B(j);
        if(reflected(data))for(auto& m:inverse)for(int j=0;j<3;j++)m[j]=-m[j];
        double ground=(*min_element(p.begin(),p.end(),[](V a,V b){return a[2]<b[2];}))[2];
        double centre=0;
        for(auto side:{"L","R"})centre+=pivot(joint.at(string("Bip01_")+side+"_Forearm"))[0]*.5;
        if(neck(id)){
            // Участок затылка двигался с тазом и выступал за волосы.
            U count=0;
            for(U i=0;i<p.size();i++)if(p[i][2]>.12&&bones[i][0]==joint.at("Bip01_Pelvis")){
                bones[i]={joint.at("Bip01_Neck"),joint.at("Bip01_Head"),255,255};
                weights[i]={.72f,.28f,0,0};
                ++count;
            }
            require(count==11,"neck patch");
        }
        // Высота начала координат у разных скелетов отличается до 1,43 м.
        for(U i=0;i<p.size();i++){
            auto q=p[i];
            // Жёсткая привязка к кисти включает встроенное оружие.
            // Такие вершины исключаем из маски скругления рёбер.
            bool rigid=false;
            for(int j=0;j<4;j++)if(weights[i][j]>.9999f)
                rigid=bones[i][j]==joint.at("Bip01_L_Hand")||bones[i][j]==joint.at("Bip01_R_Hand");
            original.push_back({1000*(q[0]-centre),1000*q[1],rigid?5000.:1000*(q[2]-ground)});
        }
        for(auto side:{"L","R"}){
            string prefix=string("Bip01_")+side+"_";
            soften(prefix,"UpperArm","Forearm","Hand",.072,.62);
            soften(prefix,"Forearm","Hand",nullptr,.035,.28);
            soften(prefix,"Thigh","Calf","Foot",.084,.50);
        }
        refine(true);
        if(reach(id))alignHand(*this);
        roundRigid(*this,id,joint.at("Bip01_R_Hand"));
        // У saudi_crew_02/03 часть исходных ссылок ведёт на другие точки.
        // Сохраняем корректные и восстанавливаем только ошибочные ссылки.
        map<V,U> same;
        for(U i=0;i<ids.size();i++){
            auto first=same.emplace(p[i],i).first->second;
            if(p.at(ids[i])!=p[i])ids[i]=first;
        }
    }
    Point pivot(B j) const {
        auto m=inverse[j];
        Point q{};
        for(int r=0;r<3;r++) {
            double length=0;
            for(int i=0;i<3;i++){
                q[r]-=m[12+i]*m[4*r+i];
                length+=m[4*r+i]*m[4*r+i];
            }
            require(length>.1);
            q[r]/=length;
        }
        return q;
    }
    void soften(string prefix,string first,string second,const char* next,double width,double amount){
        // На сгибе сохраняем часть исходного веса, а остальное распределяем
        // вдоль оси конечности. Оружие, пальцы и детали других костей вне зоны.
        B a=joint.at(prefix+first),b=joint.at(prefix+second);
        Point origin=pivot(b),axis=unit(next?pivot(joint.at(prefix+next))-origin:origin-pivot(a));
        for(U i=0;i<p.size();i++){
            Point v=unpack(p[i])-origin;
            if(norm(v)>width*1.65)continue;
            double t=0;
            for(int k=0;k<3;k++)t+=v[k]*axis[k];
            if(abs(t)>=width)continue;
            float w=0,total=0;
            for(int k=0;k<4;k++){
                if(bones[i][k]==b)w+=weights[i][k];
                if(bones[i][k]==a||bones[i][k]==b)total+=weights[i][k];
            }
            if(total<.99999f||(!next&&w>.9999f))continue;
            double u=.5+.5*t/width;
            float blend=w+amount*(u*u*(3-2*u)-w)*(1-abs(t/width));
            if(abs(blend-w)<.004)continue;
            bones[i]={a,b,255,255};
            weights[i]={1-blend,blend,0,0};
            ++adjusted;
        }
    }
};

U reversed(const Skin& m){
    U result=0;
    for(auto [i,j,k]:m.faces){
        require(max({i,j,k})<m.p.size());
        Point d=unpack(m.p[j])-unpack(m.p[i]),e=unpack(m.p[k])-unpack(m.p[i]);
        Point cross={d[1]*e[2]-d[2]*e[1],d[2]*e[0]-d[0]*e[2],d[0]*e[1]-d[1]*e[0]};
        auto n=unpack(m.n[i])+unpack(m.n[j])+unpack(m.n[k]);
        if(cross[0]*n[0]+cross[1]*n[1]+cross[2]*n[2]<-1e-10)++result;
    }
    return result;
}
bool civilian(string id){
    return id.find("civil")!=string::npos||id.find("girl")==0||id=="ar_sheih";
}
Bytes animation(const string& id,int n){
    string clip=civilian(id)&&!reach(id)?(n?"civil_st_walk":"civil_sit_fear_stay"):
                (n==2?"lay_shoot_m16":n?"sit_shoot_m16":"st_shoot_on_move_m16");
    if(id.find("_rpg")!=string::npos)clip=n?"sit_shoot_rpg":"st_shoot_rpg";
    if(id.find("_pk")!=string::npos||id.find("_rpk")!=string::npos)clip=n?"sit_shoot_minimi":"st_shoot_minimi";
    return read(populationGame/"basis/animations/new/anim"/(clip+".mld"));
}
void checkModel(const Bytes& src,const Bytes& out,const string& id){
    Skin old(src,get(src,4)==1),now(out,get(out,4)==1);
    require(now.p.size()>old.p.size()&&now.faces.size()>old.faces.size(),"no refinement");
    require(reversed(now)<=reversed(old),"reversed faces");
    require(entries<Mat>(out,"LBOM")==entries<Mat>(src,"LBOM"));
    require(out.substr(0,60)==src.substr(0,60));
    U boundary=get(src,find(src,"MPMR")+12)==2?get<H>(src,find(src,"MTR2")+8):old.p.size();
    if(boundary<old.p.size()){
        U first=get<H>(out,find(out,"MTR2")+8);
        auto material=entries<H>(out,"MTID");
        for(U i=0;i<now.faces.size();i++)for(H q:now.faces[i])
            require((q>=first)==(material[i]==1),"material split");
    }
    auto index=[&](U i){return i<boundary?i:i+now.p.size()-old.p.size();};
    for(U i=0;i<old.p.size();i++){
        require(old.uv[i]==now.uv[index(i)],"source UV");
        if(reach(id)&&old.p[i][0]>.53){
            require(norm(unpack(old.p[i])-unpack(now.p[index(i)]))<.061,"arm shift");
            continue;
        }
        require(old.n[i]==now.n[index(i)],"source surface");
        require(old.p[i]==now.p[index(i)],"source geometry");
    }
    for(U i=0;i<now.p.size();i++){
        if(!now.cap)require(now.p.at(now.ids[i])==now.p[i],"IDNT");
        double sum=0;
        for(int j=0;j<4;j++){
            auto w=now.weights[i][j];
            require(w>=0&&w<=1&&(!w||now.bones[i][j]<get(out,find(out,"LCBN")+12)));
            sum+=w;
        }
        require(abs(sum-1)<.00002);
    }
    for(int k=0;k<(reach(id)?3:2);k++){
        auto a=old,b=now;
        auto clip=animation(id,k);
        pose(a,clip);pose(b,clip);
        double maxDelta=0;
        for(U i=0;i<a.p.size();i++){
            double change=norm(unpack(a.p[i])-unpack(b.p[index(i)]));
            if(neck(id)&&old.p[i][2]>.12&&old.bones[i][0]==0){
                require(change<.55&&now.bones[i][0]==19,"neck binding");
            }else maxDelta=max(maxDelta,change);
        }
        cout<<" "<<int(1000*maxDelta);
        require(maxDelta<.080,"excess joint displacement");
    }
}
}
int wmain(int argc,wchar_t** argv){
    using namespace mesh;
    string id;
    try{
        require(argc<=4,"population [MODE [BASIS [GAME]]]");
        string mode=argc>1?fs::path(argv[1]).string():"verify";
        if(argc>2)populationBasis=argv[2];
        if(argc>3)populationGame=argv[3];
        auto dir=populationBasis/"animations/new/skin";
        if(mode=="crew_poses"){
            crewPoses(populationBasis,populationGame);
            return 0;
        }
        bool compare=mode=="svd_preview"||mode=="external_preview";
        require(mode=="verify"||mode=="sample"||mode=="write"||mode=="preview"||mode=="audit"||compare);
        set<string> names;
        for(auto& row:models(populationBasis/"scripts/species/humans.xml",13))
            if(!row.second.empty()&&row.second!="mesh")names.insert(row.second);
        for(auto [family,n]:groups)for(int i=1;i<=n;i++)names.erase(numbered(family,i));
        for(int i=1;i<=6;i++)names.erase(numbered("us_pmc",i));
        // Отдельный генератор ranger_snipers.cpp, проверка в infantry_meshes.
        names.erase("wt_snip_01");
        require(names.size()==populationSources.size()&&names.size()==80,"unexpected model inventory");
        map<string,Bytes> pending;
        map<string,string> expected;
        auto stage=[&](string key,const Bytes& src,const Bytes& out,const Bytes& previous){
            auto path=dir/(key+".mld");
            if(mode=="write"){
                if(fs::exists(path)){
                    auto current=read(path);
                    if(current==out)return;
                    require(current==src||current==previous,"local edits "+key);
                    expected[key]=sha(current);
                }
                pending.emplace(key,out);
            }else if(mode!="sample"&&mode!="audit"&&!compare)require(read(path)==out,"mismatch "+key);
        };
        unique_ptr<Sheet> svd;
        if(mode=="svd_preview")svd=make_unique<Sheet>(4);
        int line=0;
        for(auto& name:names){
            id=name;
            if(compare&&(!embeddedWeapons.count(id)||(svd&&id.find("_svd")==string::npos)))continue;
            if(mode=="sample"&&id!="ar_infantry_01_ak"&&id!="ar_mojahed_01_ak"&&
               id!="civil_01_skinned"&&id!="girl_01_skinned"&&id!="saudi_crew_01")continue;
            auto src=original(id);
            Figure model(src,id);
            require(model.adjusted>0,"joint not found");
            Bytes out=model.encode();
            cout<<id<<" "<<model.faces.size()<<" "<<model.adjusted;
            checkModel(src,out,id);
            cout<<endl;
            if(!embeddedWeapons.count(id)){stage(id,src,out,src);continue;}
            auto& spec=embeddedWeapons.at(id);
            auto lod=id+"_lod1";
            auto rel=fs::path("basis/animations/new/skin")/(lod+".mld");
            auto backup=populationGame/"_wto_vanilla"/rel;
            auto low=read(fs::exists(backup)?backup:populationGame/rel);
            require(sha(low)==spec.distantSha,"unexpected original "+lod);
            auto nearOut=removeWeapon(out,get(src,find(src,"POST")+12),spec,false);
            auto farOut=removeWeapon(low,get(low,find(low,"POST")+12),spec,true);
            for(int level=0;level<2;level++)for(int k=0;k<2;k++){
                Skin body(level?farOut:nearOut,true);
                pose(body,animation(id,k));
                for(auto& q:body.p)for(float x:q)require(isfinite(x)&&abs(x)<5,"weapon pose");
            }
            stage(id,src,nearOut,out);
            stage(lod,low,farOut,low);
            if(compare){
                unique_ptr<Sheet> pair;
                if(!svd)pair=make_unique<Sheet>(2);
                auto& view=svd?*svd:*pair;
                auto clip=animation(id,0);
                for(int level=0;level<=1;level++,line++)for(int col=0;col<=1;col++)
                    render(*view.image,col,svd?line:level,level?(col?farOut:low):(col?nearOut:out),clip,.65,574,{.41,0,1.18});
                if(pair)pair->write(fs::temp_directory_path()/("population_"+id+".png"));
            }
        }
        if(svd)svd->write(fs::temp_directory_path()/"population_svd.png");
        for(auto& [key,bytes]:pending){
            auto path=dir/(key+".mld");
            require(expected.count(key)?fs::exists(path)&&sha(read(path))==expected.at(key):!fs::exists(path),"local edits "+key);
            save(path,bytes);
            require(read(path)==bytes,"write verification "+key);
        }
        if(mode=="sample"||mode=="preview"){
            fs::create_directories(".wto-local/people");
            for(int civ=0;civ<2;civ++){
                Sheet sheet(2);
                for(int i=0;i<2;i++){
                    id=civ?(i?"girl_01_skinned":"civil_01_skinned"):(i?"ar_mojahed_01_ak":"ar_infantry_01_ak");
                    auto src=original(id);
                    sheet.row(i,src,Figure(src,id).encode(),animation(id,i),i?1.12:.45);
                }
                sheet.write(fs::path(".wto-local/people")/(civ?"population_civil.png":"population_combat.png"));
            }
            Sheet details(2);
            for(int i=0;i<2;i++){
                id=i?"girl_01_skinned":"ar_mojahed_01_ak";
                auto src=original(id),out=Figure(src,id).encode(),clip=animation(id,i);
                for(int c=0;c<2;c++)render(*details.image,c,i,c?out:src,clip,i?1.6:1.55,
                    i?1400:1120,i?mesh::Point{-.028,-.23,1.56}:mesh::Point{.7,-.089,1.38});
            }
            details.write(".wto-local/people/population_detail.png");
            // Обе версии центрируем по исходной кисти, сохраняя смещение в кадре.
            Sheet grip(2);
            id="ar_mojahed_01_ak";
            auto src=original(id);
            Figure figure(src,id);
            auto out=figure.encode();
            auto hand=figure.joint.at("Bip01_L_Hand");
            for(int i=0;i<2;i++){
                auto clip=animation(id,i);
                Skin ref(src,get(src,4)==1);
                pose(ref,clip);
                mesh::Point centre{};
                int count=0;
                for(size_t j=0;j<ref.p.size();j++)if(ref.bones[j][0]==hand){
                    centre=centre+unpack(ref.p[j]);
                    ++count;
                }
                require(count>0,"empty palm");
                auto root=local(clip,get(clip,get(clip,60)+24)+8);
                centre=centre*(1./count)-mesh::Point{root[12],root[13],-.02};
                for(int c=0;c<2;c++)render(*grip.image,c,i,c?out:src,clip,i?.05:1.55,1450,centre);
            }
            grip.write(".wto-local/people/population_grip.png");
        }
    }catch(const exception& e){cerr<<id<<" "<<e.what()<<endl;return 1;}
    return 0;
}
