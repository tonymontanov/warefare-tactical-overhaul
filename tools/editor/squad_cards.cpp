// Из корня проекта собрать C++17 с -lshlwapi -lbcrypt -lgdiplus -lgdi32.
// squad_cards write обновляет TGA, verify сверяет содержимое побайтно.
#include "population_view.h"
#include "../tests/infantry_meshes.h"
#include <sstream>
namespace mesh {
Bytes asset(const fs::path& rel){
    return read(fs::exists(populationBasis/rel)?populationBasis/rel:populationGame/"basis"/rel);
}
constexpr int ss=4,w=170*ss,h=110*ss;
struct Actor {
    string skin,clip,gun;
    double angle,x,ground;
};
struct Card {
    vector<U> image=vector<U>(w*h);
    vector<float> depth=vector<float>(w*h);
    double scale=53*ss;
    vector<array<double,3>> shadows;
    void actor(Actor a){
        auto path=fs::path("animations/new/skin")/(a.skin+".mld");
        auto data=asset(path);
        auto rel=fs::path("animations/new/anim")/(a.clip+".mld");
        auto clip=asset(rel);
        Skin body(data,get(data,4)==1);
        map<string,Mat> joints;
        pose(body,clip,&joints);
        double co=cos(a.angle),si=sin(a.angle),lo=10,hi=-10,zmin=10;
        for(auto q:body.p){
            double x=q[0]*co+q[1]*si;
            lo=min(lo,x);hi=max(hi,x);zmin=min(zmin,double(q[2]));
        }
        double center=(lo+hi)/2;
        shadows.push_back({a.x,a.ground-1,max(18.,(hi-lo)*scale/(1.9*ss))});
        auto project=[&](Point q)->Point{
            double x=q[0]*co+q[1]*si,y=q[1]*co-q[0]*si;
            return {ss*a.x+scale*(x-center),ss*a.ground-scale*(q[2]-zmin),-y};
        };
        fill(depth.begin(),depth.end(),-100);
        auto draw=[&](const Bytes& b,const vector<V>& positions,const vector<V>& normals,
                      const vector<Tex>& uv,const vector<Face>& faces,bool gun){
            vector<Texture> tex;
            for(size_t p=0;(p=b.find("people\\",p))!=string::npos;){
                p+=7;
                tex.emplace_back(b.substr(p,b.find(".tga",p)-p));
            }
            vector<H> mat(faces.size());
            if(tex.size()>1)mat=entries<H>(b,"MTID");
            vector<Point> screen;
            for(auto q:positions)screen.push_back(project({q[0],q[1],q[2]}));
            for(U j=0;j<faces.size();j++){
                auto f=faces[j];
                Point p=screen.at(f[0]),d=screen.at(f[1])-p,e=screen.at(f[2])-p;
                double det=d[0]*e[1]-e[0]*d[1];
                if(abs(det)<1e-6)continue;
                int x0=int(p[0]+min({0.,d[0],e[0]})),x1=int(p[0]+max({0.,d[0],e[0]}));
                int y0=int(p[1]+min({0.,d[1],e[1]})),y1=int(p[1]+max({0.,d[1],e[1]}));
                require(x0>=0&&x1<w&&y0>=0&&y1<h,a.skin+" "+a.clip+" "+to_string(x0)+","+to_string(y0)+".."+to_string(x1)+","+to_string(y1));
                for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                    double dx=x-p[0],dy=y-p[1],s=(dx*e[1]-dy*e[0])/det,t=(dy*d[0]-dx*d[1])/det;
                    int k=y*w+x;
                    double z=p[2]+s*d[2]+t*e[2];
                    if(s<0||t<0||s+t>1||z<=depth[k])continue;
                    depth[k]=z;
                    auto at=[&](const auto& v,int i){return v[f[0]][i]*(1-s-t)+v[f[1]][i]*s+v[f[2]][i]*t;};
                    auto c=tex.at(mat.at(j)).sample(at(uv,0),at(uv,1));
                    double nx=at(normals,0),ny=at(normals,1),nz=at(normals,2);
                    double light=(gun?.79:.79)+.59*max(0.,-.30*(nx*co+ny*si)-.58*(ny*co-nx*si)+.75*nz);
                    U pixel=255;
                    for(double value:c)pixel=(pixel<<8)+U(clamp(light*value+4,0.,255.));
                    image[k]=pixel;
                }
            }
        };
        draw(data,body.p,body.n,body.uv,body.faces,false);
        if(a.gun.empty())return;
        auto model=asset(fs::path("models/other")/(a.gun+".mld"));
        auto pos=entries<V>(model,"POST"),n=entries<V>(model,"VNRM");
        auto hand=[&](string side)->Point{
            auto m=joints.at("Bip01_"+side+"_Hand");
            return {m[12],m[13],m[14]};
        };
        // В кадрах стрельбы ось прицеливания совпадает с X. В походной позе её задают кисти.
        auto r=hand("R"),l=hand("L");
        auto front=unit(l-r);
        front=unit({front[0],front[1],front[2]*.37});
        Point up={0,0,1};
        if(a.gun=="metis"||a.gun=="podnos"){
            // У «Метиса» наклон POST компенсируется поворотом FRAM.
            front=a.gun=="metis"?unit({.401168,0,-.773867}):Point{1,0,0};
            r={r[0]+(a.gun=="metis"?.35:.12),0,zmin+(a.gun=="metis"?.268:.33)};
        }else if(a.gun=="igla"||a.gun=="stinger"){
            front=unit({1,0,.21});r=r+Point{.018,.04,-.04};
        }else if(a.gun=="javelin"||a.gun=="wto_rpg7"||a.gun=="rpoa"){
            front={1,0,0};
            r=r+Point{a.gun=="javelin"?-.12:.01,.065,a.gun=="wto_rpg7"?.125:.09};
        }else {
            if(a.clip!="st_stay_calm_m16")front={1,0,0};
            // После seatWeapon центр хвата находится в начале координат FRAM.
            if(grips.count(a.gun)){
                auto frame=find(model,"FRAM")+16;
                auto offset=get<V>(model,frame+48);
                for(auto& q:pos)q=pack(unpack(q)*get<float>(model,frame)+unpack(offset));
                r=r+front*.036+Point{0,.07,.032};
            }else r=r+front*.26+Point{0,.07,.07};
        }
        auto side=normal(up,front);
        up=normal(front,side);
        auto rotate=[&](V q){return front*q[0]+side*q[1]+up*q[2];};
        for(auto& q:pos)q=pack(rotate(q)+r);
        for(auto& q:n)q=pack(rotate(q));
        draw(model,pos,n,entries<Tex>(model,"UV00"),entries<Face>(model,"INDX",3),true);
    }
    Bytes tga(){
        Bytes result(18,0);result[2]=2;result[12]=char(170);result[14]=110;result[16]=32;result[17]=8;
        for(int y=h-ss;y>=0;y-=ss)for(int x=0;x<w;x+=ss){
            int rgb[3]{},count=0;
            for(int j=0;j<ss;j++)for(int i=0;i<ss;i++){
                auto p=image[(y+j)*w+x+i];
                if(!p)continue;
                for(int c=0;c<3;c++)rgb[c]+=(p>>(8*c))&255;
                count++;
            }
            double shadow=0;
            for(auto [cx,cy,r]:shadows){
                double dx=(x/ss-cx)/r,dy=(y/ss-cy)/4.;
                shadow=max(shadow,76*(1-dx*dx-dy*dy));
            }
            double alpha=count*255+shadow*(ss*ss-count);
            for(int c:rgb)result+=char(int(255*c/max(1.,alpha)));
            result+=char(int(alpha/(ss*ss)+.5));
        }
        result.append(8,0);result+=string("TRUEVISION-XFILE.\0",18);
        return result;
    }
};
using Cards=map<string,Bytes>;
void gallery(const Cards& cards){
    Sheet session(1);
    constexpr int cols=6,dx=198,dy=143;
    vector<vector<string>> groups(4);
    const wchar_t* names[]={L"Союзники",L"Саудовская Аравия",L"Противник",L"Могадишо"};
    for(auto& [id,data]:cards)
        groups[id.rfind("ar_",0)==0?2:id.rfind("saudi_",0)==0?1:id.rfind("mog93_",0)==0?3:0].push_back(id);
    int rows=0;
    for(auto& ids:groups)rows+=(ids.size()+cols-1)/cols;
    Bitmap page(cols*dx+24,rows*dy+88+44*int(groups.size()));
    Graphics g(&page);
    g.Clear(Color(19,30,39));
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    SolidBrush title(Color(255,215,141)),label(Color(215,226,233)),panel(Color(183,179,156));
    Gdiplus::Font heading(L"Segoe UI",25,FontStyleBold,UnitPixel),font(L"Segoe UI",13,FontStyleRegular,UnitPixel);
    g.DrawString(L"WARFARE    /    ОТРЯДЫ",-1,&heading,PointF(24,18),&title);
    Gdiplus::Font section(L"Segoe UI",19,FontStyleBold,UnitPixel);
    int top=68;
    for(size_t i=0;i<groups.size();++i){
      g.DrawString(names[i],-1,&section,PointF(24,top+4),&label);
      top+=44;
      int index=0;
      for(auto& id:groups[i]){
        auto& data=cards.at(id);
        int x=26+dx*(index%cols),y=top+dy*(index/cols);
        g.FillRectangle(&panel,x,y,170,110);
        Bitmap tile(170,110,-680,PixelFormat32bppARGB,(BYTE*)data.data()+18+109*680);
        require(g.DrawImage(&tile,x,y,170,110)==Ok,id);
        wstring caption(id.begin(),id.end());
        g.DrawString(caption.c_str(),-1,&font,PointF(x,y+111),&label);
        index++;
      }
      top+=dy*((index+cols-1)/cols);
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    require(page.Save(L"docs/research/squad-cards.png",&png,nullptr)==Ok,"squad-cards.png");
}
// В магазине все варианты с __ используют одну карточку исходного отряда.
struct DefaultSquads {
    map<string,vector<string>> members;
    map<string,string> skins;
    map<string,set<string>> weapons;
    DefaultSquads(){
        auto dir=populationBasis/"scripts/species",squads=dir/"squads.xml";
        set<string> bases;
        for(auto& [id,value]:models(squads,1)){
            if(id.empty()||id[0]=='#'||id=="sysname")continue;
            auto base=id.substr(0,id.find("__"));
            bases.insert(base);
            if(base==id)members[id];
        }
        for(auto& id:bases)require(members.count(id),"missing base squad "+id);
        for(int col=2;col<=13;col++)for(auto& [id,value]:models(squads,col))
            if(members.count(id)&&!value.empty())members[id].push_back(value.substr(0,value.find(':')));
        for(auto& [id,model]:models(dir/"humans.xml",13))skins[id]=model;
        map<string,string> guns,mounts;
        for(auto& [id,path]:models(dir/"guns.xml",22))
            if(path.rfind("models/other/",0)==0)guns[id]=fs::path(path).stem().string();
        for(auto& [id,gun]:models(dir/"gun_mounts.xml",2))mounts[id]=gun;
        for(auto& [id,list]:models(dir/"humans.xml",14)){
            istringstream input(list);
            for(string m;input>>m;)if(mounts.count(m)&&guns.count(mounts.at(m)))
                weapons[id].insert(guns.at(mounts.at(m)));
        }
    }
    void check(const string& id,initializer_list<Actor> group){
        require(members.count(id)&&group.size(),"unknown or empty squad "+id);
        auto slots=members.at(id);
        for(auto& a:group){
            auto slot=find_if(slots.begin(),slots.end(),[&](const string& human){
                auto& guns=weapons[human];
                return skins.at(human)==a.skin&&(a.gun.empty()?guns.empty():guns.count(a.gun)>0);
            });
            require(slot!=slots.end(),id+" non-default actor "+a.skin+" / "+a.gun);
            slots.erase(slot);
        }
    }
};
void run(string mode,string only){
    Cards cards;
    DefaultSquads defaults;
    auto card=[&](string id,initializer_list<Actor> group,double scale=52){
        if(!only.empty()&&id!=only)return;
        defaults.check(id,group);
        Card c;c.scale=scale*ss;
        cout<<id<<endl;
        for(auto& a:group)c.actor(a);
        require(cards.emplace(id,c.tga()).second,"duplicate "+id);
    };
    string ak="ar_infantry_01_ak",pk="ar_infantry_01_pk",svd="ar_infantry_01_svd",rpg="ar_infantry_01_rpg";
    string ma="ar_mojahed_01_ak",mp="ar_mojahed_02_pk",ms="ar_mojahed_03_svd",mr="ar_mojahed_04_rpg",mo="ar_mojahed_01";
    string st="st_shoot_m16",sit="sit_shoot_m16",lay="lay_shoot_m16",move="st_shoot_on_move_m16",ready="st_stay_m16";
    string mg="lay_shoot_minimi",kneel="sit_shoot_m16",rocket="sit_shoot_rpg";
    string rifle="wto_ak47",machine="wto_pk",scope="wto_svd";
    string calm="st_stay_calm_m16",sr="st_shoot_rpg",igla="igla";
    card("ar_infantry_01",{{ak,calm,rifle,1.05,75,99},{ak,sit,rifle,.6,109,101},{pk,mg,machine,2.7,99,106}});
    card("ar_infantry_light_01",{{ak,move,rifle,.67,106,96},{ak,st,rifle,2.31,61,97},{ak,sit,rifle,.4,83,106}});
    card("ar_infantry_medium_01",{{ak,st,rifle,2.74,65,96},{ak,move,rifle,.53,112,101},{pk,kneel,machine,2.68,74,106}});
    card("ar_infantry_heavy_01",{{svd,st,scope,2.32,58,98},{ak,st,rifle,.66,99,95},{pk,mg,machine,.39,71,106}});
    string tube="wto_rpg7";
    card("ar_infantry_rpg_squad_01",{{ak,st,rifle,.58,112,95},{rpg,sr,tube,2.55,55,100},{rpg,rocket,tube,2.68,82,105}});
    card("ar_infantry_small_01",{{ak,move,rifle,.48,93,98},{ak,sit,rifle,2.7,74,105}});
    card("ar_sniper_squad_01",{{ak,calm,rifle,1.15,101,99},{svd,lay,scope,2.85,100,105}});
    card("ar_infantry_pk",{{ak,st,rifle,.72,91,97},{pk,kneel,machine,2.62,74,101},{pk,mg,machine,.4,76,106}});
    card("ar_mojahed_01",{{ma,st,rifle,2.84,62,97},{ma,move,rifle,.62,112,98},{"ar_mojahed_05_rpk",mg,"wto_rpk",2.62,98,105}});
    card("ar_mojahed_rpg_squad_01",{{ma,move,rifle,.61,109,99},{mr,sr,tube,2.55,55,98},{mr,rocket,tube,2.5,89,105}});
    card("ar_mojahed_sniper",{{ms,sit,scope,.41,93,94},{ms,lay,scope,2.72,99,105}});
    card("ar_mojahed_pk",{{ma,st,rifle,2.73,64,95},{mp,st,machine,.54,105,98},{mp,mg,machine,.5,68,106}});
    card("ar_merc_ptur_squad_01",{{"ar_mercenary_02",st,"m16",.51,105,98},{mo,"st_stay_ags","metis",2.79,79,105}});
    card("ar_mortar_team_01",{{ma,st,rifle,.52,105,98},{mo,"st_stay_mortar","podnos",2.77,85,104}},48);
    card("ar_merc_pzrk_squad_01",{{"ar_mercenary_04",ready,"hkmp5",.67,111,97},{mo,rocket,igla,2.78,72,104}});
    card("ar_mojahed_pzrk_squad_01",{{ma,st,rifle,2.58,60,95},{ma,st,rifle,.55,109,98},{mo,rocket,igla,2.78,84,105}});
    card("ar_black_said",{{"ar_investigation_02","civil_st_walk","",1.3,85,103}});
    card("ar_commando_01",{{"ar_investigation_01",move,"m4",.7,105,96},{"ar_investigation_02",st,"m4",2.71,62,97},{"ar_sapper_02",sit,"m24",.54,79,106}});
    card("ar_mercenary_01",{{"ar_mercenary_02",st,"m16",2.53,83,97},{"ar_mercenary_04",move,"hkmp5",.65,116,99},{"ar_mercenary_01",lay,"barret",2.63,98,106}});
    string c2="ar_tank_crew_02",c3="ar_tank_crew_03",c4="ar_tank_crew_04";
    card("ar_tank_crew_01",{{c2,calm,"aksu",1.62,86,99},{c3,move,"aksu",2.53,51,100},{c3,sit,"aksu",.45,108,105}});
    card("ar_heli_crew_01",{{c2,move,"aksu",.8,101,98},{c2,sit,"aksu",2.76,69,105}});
    card("ar_btr_crew_01",{{c3,calm,"aksu",1.72,100,99},{c4,st,"aksu",2.47,68,104}});
    string d1="wt_delta_01",d2="wt_delta_02",d3="wt_delta_03",d4="wt_delta_04",r2="wt_rangers_02";
    card("mog93_delta",{{d1,st,"m4lcu",2.63,65,96},{d2,move,"m4lcu",.83,108,98},{d4,sit,"wto_colt_model_723",.33,77,105}});
    card("mog93_rangers",{{"wt_rangers_03",move,"m16",.49,92,95},{"wt_rangers_01",sit,"m16",2.78,76,101},{r2,mg,"minimi",.56,71,106}});
    card("mog93_mg",{{r2,kneel,"minimi",.71,93,97},{"wt_rangers_01",mg,"wto_m60",2.73,101,105}});
    card("mog93_gordon",{{d4,sit,"wto_colt_model_723",2.7,95,101}},68);
    card("mog93_shughart",{{d1,sit,"wto_m21",.53,70,101}},68);
    card("mog93_blackburn",{{r2,"civil_sit_walk","",.7,85,101}},65);
#include "squad_groups.h"
    require(!cards.empty(),"unknown squad card: "+only);
    if(only.empty())for(auto& [id,slots]:defaults.members)require(cards.count(id),"missing card "+id);
    if(mode=="preview"||(mode=="write"&&only.empty()))gallery(cards);
    if(mode=="preview")return;
    for(auto& [id,bytes]:cards){
        auto path=populationBasis/"textures/ui/pictures/tech_pic"/(id+".tga");
        if(mode=="write"&&(!fs::exists(path)||read(path)!=bytes))save(path,bytes);
        require(read(path)==bytes,"mismatch "+id);
    }

}
}
int main(int argc,char** argv){
    try{
        mesh::require((argc==2||argc==3)&&(std::string(argv[1])=="write"||std::string(argv[1])=="verify"||std::string(argv[1])=="preview"),"squad_cards write|verify|preview [id]");
        mesh::require(argc==2||std::string(argv[1])!="preview","preview renders all squads");
        mesh::run(argv[1],argc==3?argv[2]:"");
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
