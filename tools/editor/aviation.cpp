// C++17. Из корня мода: aviation write | verify. Исходные машины читаются без записи.
#include "ground_view.h"
#include "minigun.h"
#include <sstream>
namespace mesh {
namespace air {
const fs::path game="D:/Games/Warfare/basis";
const string mld="models/vehicles/", mats="materials/"+mld, boxes="scripts/lboxes/"+mld;
bool writeFiles=false;
void emit(string path,const Bytes& data){
    fs::path p=fs::path("basis")/path;
    if(writeFiles&&(!fs::exists(p)||read(p)!=data))save(p,data);
    require(read(p)==data,"mismatch: "+path);
}
const vector<RGB> colors={
    {16,19,21},{36,40,41},{63,69,70},{99,105,106},{69,75,60},{109,103,76},{35,54,60},{47,53,54},
    {48,53,45},{58,65,56},{80,87,74},{26,32,28},{91,118,126},{61,84,95},{182,175,135},{154,48,38},
    {45,48,40},{24,33,38},{99,89,61},{139,121,86},{179,139,92},{42,55,61},{145,153,148},{215,172,54},
    {61,65,54},{65,74,63},{54,58,50},{68,74,62},{95,102,87},{41,47,38},{110,131,135},{91,84,66}
};
// Внешняя отделка Little Bird. Другие вертолёты используют исходные DDS.
const vector<RGB> graphite={
    {11,12,16},{22,23,27},{61,65,68},{96,101,103},{52,55,54},{91,88,74},{29,42,54},{42,44,49},
    {32,34,39},{39,42,48},{52,55,61},{22,24,30},{75,94,112},{44,62,81},{117,122,124},{178,42,36},
    {45,48,40},{17,20,25},{76,73,62},{146,120,87},{165,129,94},{38,47,59},{166,175,185},{194,145,38},
    {43,46,49},{36,38,43},{47,49,53},{46,48,54},{68,73,79},{31,33,38},{99,121,139},{110,103,84}
};
Bytes livery(bool burn,bool spec=false){
    Bytes out=atlas(false).substr(0,128);
    // В common_shader.fx цвет фракции смешивается с базовым по альфе.
    // DXT1 выдавал 1 по всей обшивке. У штатной Kiowa вне маркировки
    // DXT5 хранит 00 01 и шесть нулевых байтов индексов (маска 0).
    bool mask=!burn&&!spec;
    if(mask){
        out.replace(84,4,"DXT5");put(out,20,U(512*256));put(out,88,U(0));
    }
    Image src;
    for(int y=0;y<256;y++)for(int x=0;x<512;x++){
        int tile=y/64*8+x/64,u=x%64,v=y%64;
        auto c=graphite[tile];
        bool glass=tile==6||tile==12||tile==13||tile==21||tile==30;
        int grain=(x*89+y*179+x*y*3)%11-5;
        int wear=int(3*sin(.27*x+.41*y)+2*cos(.6*x-.1*y));
        if(tile==13){
            double ridge=exp(-pow((u+v*.54-44)*.123,2)),sky=clamp((40.-v)/26.,0.,1.);
            c={int(22+48*sky+18*ridge),int(31+55*sky+22*ridge),int(40+64*sky+27*ridge)};
            wear=0;grain/=4;
        }else if(glass){
            wear=int((31-v)*.29+12*exp(-pow((u+v*.63-42)*.115,2)));
            grain/=3;
        }else if(tile>=8){
            int edge=min({u,v,63-u,63-v});
            if(edge<=4)wear-=12;
            if(edge==5)wear+=9;
            if((edge==7||edge==8)&&((u==edge||63-u==edge?v:u)%12<=1))wear+=24;
            if((u*37+v*13)%109==0)wear+=13;
        }
        for(int& channel:c)channel=clamp(spec?(glass?142:35)+wear:burn?channel/5+11+grain+wear:channel+grain+wear,0,255);
        src.push_back(c);
    }
    for(int level=0;level<10;level++){
        int w=512>>level,h=max(1,256>>level);
        Bytes blocks;
        dxt1(blocks,resizeAxis(resizeAxis(src,512,w,256,false),256,h,w,true),w,h);
        if(!mask)out+=blocks;
        else for(size_t p=0;p<blocks.size();p+=8){
            append(out,U(0x100));append(out,U(0));out.append(blocks,p,8);
        }
    }
    return out;
}
// У штатных корпусов подбираем однотонные области существующего атласа.
struct Paint {
    vector<Tex> tex;
    explicit Paint(string name){
        if(name.empty()){
            for(int i=0;i<32;i++)tex.push_back({float((i%8+.5)/8),float((i/8+.5)/4)});
            return;
        }
        Texture t("../vehicle/"+name);
        for(auto c:colors){
            double best=1e20;Tex bestUv{};
            for(int y=4;y<512;y+=8)for(int x=4;x<512;x+=8){
                double score=0;
                for(int dy:{-2,0,2})for(int dx:{-2,0,2}){
                    auto rgb=t.sample((x+dx)/512.,(y+dy)/512.);
                    for(int i=0;i<3;i++)score+=pow(rgb[i]-c[i],2);
                }
                if(score<best){best=score;bestUv={x/512.f,y/512.f};}
            }
            tex.push_back(bestUv);
        }
    }
    Tex match(Point rgb)const{
        int k=0;double best=1e20;
        for(int i=0;i<int(colors.size());i++){
            auto c=colors[i];double score=0;
            for(int j=0;j<3;j++)score+=pow(rgb[j]-c[j],2);
            if(score<best){k=i;best=score;}
        }
        return tex[k];
    }
};
struct Body {
    Part& p;
    const Paint& paint;
    vector<Point> sights;
    vector<Part> moving;
    vector<Point> pivots;
    bool sniper=false,kiowaCrew=false;
    Body(Vehicle& v,const Paint& m,string name="korpus"):p(v.at(name)),paint(m){}
    // Забрать только что добавленные треугольники в локальную систему оси.
    void detach(size_t start,Point origin,bool barrel){
        bool right=origin[1]<0;
        Part mesh;
        mesh.name=barrel?(right?"turret01":"turret02"):(right?"bashnya02":"bashnya01");
        size_t first=p.faces.size();
        while(first&&p.faces[first-1][0]>=start)first--;
        for(size_t j=start;j<p.p.size();j++){
            mesh.p.push_back(pack(unpack(p.p[j])-origin));
            mesh.uv.push_back(p.uv[j]);mesh.n.push_back(p.n[j]);
        }
        for(size_t j=first;j<p.faces.size();j++){
            auto f=p.faces[j];for(auto& i:f){require(i>=start,"shared pivot");i=H(i-start);}
            mesh.faces.push_back(f);mesh.material.push_back(p.material[j]);
        }
        p.faces.resize(first);p.material.resize(first);
        p.p.resize(start);p.n.resize(start);p.uv.resize(start);
        moving.push_back(std::move(mesh));pivots.push_back(barrel?Point{}:origin);
    }
    void face(const Ring& points,int shade,H mat=0){
        auto n=pack(normal(points[1]-points[0],points[2]-points[0]));
        H start=H(p.p.size());
        for(auto a:points){p.p.push_back(pack(a));p.n.push_back(n);p.uv.push_back(paint.tex.at(shade));}
        if(deck){deckFace(points,shade,start);mat=3;}
        for(size_t i=2;i<points.size();i++){
            p.faces.push_back({start,H(start+i-1),H(start+i)});p.material.push_back(mat);
        }
    }
    // Углы текстурной плитки привязываются к кромкам панели вместе с
    // заклёпками и полосой износа. На гладких участках стекла меняется блик.
    void panel(Point a,Point b,Point c,Point d,int shade,H mat=0){
        size_t start=p.p.size();
        face({a,b,c,d},shade,mat);
        for(size_t j=0;j<4;j++){
            p.uv[start+j][0]+=(j>=2?28.f:-28.f)/512;
            p.uv[start+j][1]+=(j==1||j==2?-28.f:28.f)/256;
        }
    }
    void windowPanel(Point a,Point b,Point c,Point d,bool burn){
        size_t start=p.p.size();
        face({a,b,c,d},13,burn?0:1);
        for(size_t j=start;j<start+4;j++){
            auto [x,y,z]=unpack(p.p[j]);
            p.uv[j]={float((5*64+5+abs(y)*66)/512),float((64+6+(.443-z)*26)/256)};
            p.n[j]=pack(unit({(x-1.189)*1.17,y*1.52,(z+.682)*1.11}));
        }
    }
    void join(const Ring& a,const Ring& b,int c){
        for(int j=0;j<int(a.size());j++){
            int k=(j+1)%a.size();face({a[j],a[k],b[k],b[j]},c);
        }
    }
    void tube(Point a,Point b,double r,int c,int sides=8,double end=0){
        Point dir=unit(b-a),u=normal(dir,abs(dir[2])<.9?Point{0,0,1}:Point{0,1,0}),v=normal(dir,u);
        Ring left,right;
        for(int i=0;i<sides;i++){
            double t=2*pi*(i+.5)/sides;
            Point d=u*cos(t)+v*sin(t);
            left.push_back(a+d*r);right.push_back(b+d*(end?end:r));
        }
        join(left,right,c);
        face(Ring(left.rbegin(),left.rend()),c);face(right,c);
    }
    void box(Point center,Point size,int c){
        Ring a,b;
        for(double s:{-1.,1.})for(double t:{-s,s}){
            Point d={size[0]/2,s*size[1]/2,t*size[2]/2};
            a.push_back(center+Point{-d[0],d[1],d[2]});b.push_back(center+d);
        }
        join(a,b,c);face(Ring(a.rbegin(),a.rend()),c);face(b,c);
    }
    void mount(Weapon w,Point origin){
        for(size_t i=0;i<w.vertices.size();i++){
            w.vertices[i]=pack(unpack(w.vertices[i])+origin);
            w.uv[i]=paint.tex.at(int(w.uv[i][1]*8));
        }
        p.append(w);
    }
    void transfer(const Weapon& w,const Texture& t){
        // Цвет переносится для целого треугольника. Смешивать несмежные
        // координаты исходного атласа борта внутри грани нельзя.
        Weapon result(false);
        map<pair<H,Tex>,H> shared;
        for(auto f:w.faces){
            double u=0,v=0;
            for(H i:f){u+=w.uv[i][0];v+=w.uv[i][1];}
            auto color=t.sample(u/3,v/3);
            if(color[0]>125)color=color*.74;
            auto uv=paint.match(color);
            if(color[0]>75)uv=paint.tex[color[0]>130?3:2];
            for(H& i:f){
                auto [it,added]=shared.emplace(make_pair(i,uv),H(result.vertices.size()));
                if(added){
                    result.vertices.push_back(w.vertices[i]);
                    result.normals.push_back(w.normals[i]);result.uv.push_back(uv);
                }
                i=it->second;
            }
            result.faces.push_back(f);
        }
        p.append(result);
    }
    static Bytes stockPilot(int id){
        auto path=fs::path("animations/new/skin")/("us_tank_crew_0"+to_string(id)+".mld");
        auto stock=populationGame/"_wto_vanilla/basis"/path;
        auto data=read(fs::exists(stock)?stock:game/path);
        require(data.find("people\\us_tank_crew.tga")!=string::npos,"stock crew texture");
        return data;
    }
    static void correctNormals(Weapon& seated){
        // На сгибах после посадки разделяем только нормали, направленные
        // внутрь. Исходная топология, позиции и UV треугольников сохраняются.
        for(auto& f:seated.faces){
            auto a=unpack(seated.vertices[f[0]]);
            auto front=normal(unpack(seated.vertices[f[1]])-a,unpack(seated.vertices[f[2]])-a);
            for(H& i:f){
                auto n=unpack(seated.normals[i]);
                if(front[0]*n[0]+front[1]*n[1]+front[2]*n[2]>=0)continue;
                seated.vertices.push_back(seated.vertices[i]);
                seated.uv.push_back(seated.uv[i]);seated.normals.push_back(pack(front));
                i=H(seated.vertices.size()-1);
            }
        }
    }
    void kiowa(bool machine){
        sniper=!machine;kiowaCrew=true;
        // Удаляем остекление и нижний лист правой задней двери до перепаковки MTID.
        require(p.faces.size()==1020,"Kiowa donor topology");
        auto patch=p.faces[696];
        auto lower=p.faces[697][2];
        auto vertex=patch[0];
        double frac=-p.p[patch[2]][0]/(p.p[lower][0]-p.p[patch[2]][0]);
        patch[0]=H(p.p.size());
        p.p.push_back({.02f,-.787f,-1.48f});p.n.push_back(p.n[vertex]);
        Tex seam{};
        for(int j=0;j<2;j++)seam[j]=p.uv[patch[2]][j]*(1-frac)+p.uv[lower][j]*frac;
        p.uv.push_back(seam);p.faces[696]=patch;
        for(int i:{907,906,905,904,903,902,901,900,698,697,306,305,304}){
            p.faces.erase(p.faces.begin()+i);p.material.erase(p.material.begin()+i);
        }
        if(sniper){
            // Выступающий носовой штырь с крестовиной можно принять за второй ствол.
            int cut=0;
            for(size_t j=p.faces.size();j-->0;){
                auto f=p.faces[j];
                if(max({p.p[f[0]][0],p.p[f[1]][0],p.p[f[2]][0]})<=3.38f)continue;
                p.faces.erase(p.faces.begin()+j);p.material.erase(p.material.begin()+j);cut++;
            }
            require(cut==28,"Kiowa nose attachment");
        }
        box({.48,-.41,-.89},{1.36,.055,1.27},0);
        box({.48,-.69,-1.5},{1.25,.7,.08},7);
        box({.29,-.83,-1.23},{.52,.47,.12},1);
        if(machine)box({.06,-.81,-.99},{.09,.46,.54},11);
        tube({-.06,-.79,-.29},{.025,-.79,-1.47},.035,7);
        tube({.76,-.8,-.29},{1.14,-.79,-1.5},.034,7);
        tube({.025,-.79,-1.47},{1.14,-.79,-1.5},.037,7);
        // Пилот из humans.xml. Верх тела сохраняет хват из sit_shoot_m16;
        // голень опущена за порог скамьи вместо опоры коленом на землю.
        auto b=stockPilot(2);
        Skin pilot(b,get(b,4)==1);
        auto clip=read(game/"animations/new/anim/sit_shoot_m16.mld");
        Skin legs=pilot;
        map<string,B> ids;
        for(U i=0;i<entries<Mat>(b,"LBOM").size();i++)ids[label(b,get(b,find(b,"LCBN")+20+4*i))]=B(i);
        map<B,B> mirror;
        for(string name:{"Thigh","Calf","Foot","Toe0"}){
            auto l="Bip01_L_"+name,r="Bip01_R_"+name;
            if(ids.count(l)&&ids.count(r))mirror[ids.at(r)]=ids.at(l);
        }
        require(mirror.size()>=3,"pilot legs");
        vector<double> weight;
        for(size_t i=0;i<legs.p.size();i++){
            legs.p[i][0]*=-1;legs.n[i][0]*=-1;
            double blend=0;
            for(int j=0;j<4;j++){
                auto& bone=legs.bones[i][j];
                if(mirror.count(bone)){bone=mirror.at(bone);blend+=legs.weights[i][j];}
            }
            weight.push_back(blend);
        }
        pose(pilot,clip);pose(legs,clip);
        Weapon man(false);
        man.faces=pilot.faces;man.normals=pilot.n;man.uv=pilot.uv;
        Point shift={.153,-.926,-1.546};
        for(size_t i=0;i<pilot.p.size();i++){
            auto q=unpack(pilot.p[i]);
            if(weight[i]>.001){
                auto leg=unpack(legs.p[i]),n=unpack(legs.n[i]);
                leg[1]*=-1;n[1]*=-1;
                leg[0]-=.096*clamp((.57-leg[2])/.43,0.,1.);
                q=q*(1-weight[i])+leg*weight[i];
                man.normals[i]=pack(unit(unpack(man.normals[i])*(1-weight[i])+n*weight[i]));
            }
            man.vertices.push_back(pack(shift+q));
        }
        auto seated=p.p.size();
        if(sniper)box({.06,-.926,-.99},{.09,.424,.54},11);
        correctNormals(man);
        p.append(man,4);
        auto gun=read(string("basis/models/other/")+(machine?"wto_m249":"wto_sdmr")+".mld");
        Weapon w(false);
        w.vertices=entries<V>(gun,"POST");w.normals=entries<V>(gun,"VNRM");
        w.faces=entries<Face>(gun,"INDX",3);w.uv=entries<Tex>(gun,"UV00");
        Point origin=shift+Point{machine?.80:.72,-.119,machine?.994:.961};
        auto start=sniper?seated:p.p.size();
        Point pivot={.409,-1.045,-.557};
        Point hip={.249,-.926,-1.03};
        tube({.372,-1.052,-.543},{.436,-1.052,-.551},.047,7);
        // Место стрелка и спинка вращаются вокруг таза. Вертикальная ось
        // установки идёт через таз, ось наклона винтовки проходит у плеча.
        detach(start,sniper?hip:pivot,false);
        mount(w,origin);
        detach(start,pivot,true);
        auto muzzle=origin+Point{.453,0,.077};
        if(sniper){
            pivots.back()=pivot-hip;
            // Середина крайнего кольца ствола до поворота на правый борт.
            double tip=-1;Point center{};int count=0;
            for(auto q:w.vertices)tip=max(tip,double(q[0]));
            for(auto q:w.vertices)if(q[0]>tip-.0001){center=center+unpack(q);count++;}
            require(count>=3,"SDM-R muzzle");
            muzzle=origin+center*(1./count);
            auto d=muzzle-hip;
            muzzle=hip+Point{d[1],-d[0],d[2]};
        }
        sights.push_back(muzzle);
    }
    #include "huey_cabin.h"
    #include "huey_guns.h"
    void huey(bool cannon){
        // Под сдвижной дверью исходный корпус закрыт четырьмя гранями.
        int removed=0;
        for(size_t j=p.faces.size();j-->0;){
            auto f=p.faces[j];
            if(!all_of(f.begin(),f.end(),[&](H i){
                auto [x,y,z]=p.p[i];
                return x>-.45&&x<1.47&&y<-1.11&&z>1.25&&z<2.56;
            }))continue;
            p.faces.erase(p.faces.begin()+j);
            p.material.erase(p.material.begin()+j);
            removed++;
        }
        require(removed==4,"UH-1H door aperture");
        deck=true;
        station(cannon);
        Point pivot={.59,-1.57,cannon?1.664:1.817};
        auto start=p.p.size();
        tube({.59,-1.57,1.52},pivot,.102,2,10);
        detach(start,pivot,false);
        hueyGun(cannon);
        detach(start,pivot,true);
        // Граница по Y на всём секторе. При повороте вправо внутрь может
        // зайти казённая часть, при повороте влево — конец ствола (до 15°).
        double limit=-.925;
        for(size_t j=0;j<p.faces.size();j++)if(p.material[j]==3)
            for(auto i:p.faces[j])if(p.uv[i][1]<.5)limit=min(limit,double(p.p[i][1]));
        for(auto q:moving.back().p){
            double rear=hypot(min(0.f,q[0]),q[2]),side=max(0.f,q[1]);
            double reach=max(hypot(rear,side),side+sin(pi/12)*hypot(q[0],q[2]));
            require(pivot[1]+reach<limit,"UH-1 operator clearance");
        }
    }
    void rotor(){
        // Четыре лопасти в локальной системе land_blade01. Центр совпадает
        // с осью анимации, радиус согласован с диском blade01.
        p.clear();
        tube({0,0,-.116},{0,0,.114},.122,2,12);
        tube({0,0,.102},{0,0,.136},.093,3,12,.052);
        for(int i=0;i<4;i++){
            double a=pi*.085+i*pi/2;
            Point along={cos(a),sin(a),0},across={-sin(a),cos(a),0};
            tube(along*.066,along*.435,.054,7);
            tube(along*.204+Point{0,0,-.076},along*.204+Point{0,0,.075},.049,2);
            tube(along*.083+Point{0,0,-.19},along*.273+Point{0,0,-.02},.018,3,6);
            Ring prev;
            for(auto section:vector<array<double,3>>{{.313,.051,0},{.495,.089,.0},{2.54,.088,-.007},
                                                     {3.85,.087,-.048},{4.018,.085,-.055}}){
                auto [x,r,z]=section;
                Ring next;
                for(auto q:vector<Pair>{{-1.,-.01},{1.,-.015},{1.,.004},{-.43,.023},{-1.,.011}})
                    next.push_back(along*x+across*(r*q[0])+Point{0,0,z+q[1]});
                if(prev.empty())face(Ring(next.rbegin(),next.rend()),2);
                else join(prev,next,x>4?23:7);
                prev=next;
            }
            face(prev,23);
        }
        for(auto q:p.p)require(hypot(q[0],q[1])<4.021&&q[2]>-.214,"main rotor clearance");
    }
    void tailRotor(){
        p.clear();
        tube({0,-.076,0},{0,.061,0},.072,2,10,.041);
        for(double s:{-1.,1.}){
            Point d={.765*s,0,-.644*s},n={.644*s,0,.765*s};
            tube(d*.037,d*.181,.027,7,7);
            Ring last;
            for(auto [r,w]:vector<Pair>{{.116,.026},{.192,.048},{.563,.048},{.654,.045}}){
                Ring loop;
                for(auto [h,a]:vector<Pair>{{-.008,-1.},{-.008,1.},{.008,1.},{.011,-.52},{.005,-1.}})
                    loop.push_back(d*r+n*(w*a)+Point{0,h,0});
                if(!last.empty())join(last,loop,r>.6?23:7);
                last=loop;
            }
            face(last,23);
        }
    }

    void flightCrew(double y){
        // us_heli_crew_01 -> us_crew_02/03 -> us_tank_crew_02/03.
        // Загружаем неизменённый скин до замены пехоты модом.
        auto data=stockPilot(y<0?2:3);
        Skin skin(data,get(data,4)==1);
        auto matrices=entries<Mat>(data,"LBOM");
        map<string,U> bones;
        vector<Point> bind;
        auto forward=[](Point a)->Point{return {-a[1],a[0],a[2]};};
        for(U i=0;i<matrices.size();i++){
            auto name=label(data,get(data,find(data,"LCBN")+20+4*i));
            bones[name.substr(6)]=i;
            auto m=matrices[i];Point q{};
            for(int j=0;j<3;j++)q[j]=-m[12]*m[4*j]-m[13]*m[4*j+1]-m[14]*m[4*j+2];
            bind.push_back(forward(q));
        }
        // По двум концам кости получаем поворот в позу пилота без
        // растягивания её поперечного сечения. Координаты в системе кабины.
        struct BonePose {
            Point from,to,axis;
            double cosine;
            Point turn(Point v)const{
                auto d=Weapon::cross(axis,v);
                return v+d+Weapon::cross(axis,d)*(1./(1+cosine));
            }
        };
        const double scale=.825;
        Point hip={.661,y,-.731},pelvis=bind.at(bones.at("Pelvis"));
        vector<BonePose> pose(bind.size(),{pelvis,hip,{},1.});
        for(double side:{-1.,1.}){
            string prefix=side<0?"R_":"L_";
            auto id=[&](string name){return bones.at(prefix+name);};
            auto align=[&](string name,string next,Point begin,Point end){
                U i=id(name);
                auto u=unit(bind[id(next)]-bind[i]),v=unit(end-begin);
                double c=u[0]*v[0]+u[1]*v[1]+u[2]*v[2];
                require(c>-.98,"OH-6 joint");
                pose[i]={bind[i],begin,Weapon::cross(u,v),c};
            };
            double leg=y+.097*side;
            Point knee={.97,leg,-.699},heel={1.086,leg,-.915};
            align("Thigh","Calf",hip+(bind[id("Thigh")]-pelvis)*scale,knee);
            align("Calf","Foot",knee,heel);
            align("Foot","Toe0",heel,{1.221,leg,-.961});
            pose[id("Toe0")]=pose[id("Foot")];
            auto shoulder=hip+(bind[id("UpperArm")]-pelvis)*scale;
            Point elbow={.718,y+.192*side,-.506};
            Point wrist=side<0?Point{.882,y-.07,-.538}:Point{.857,y+.176,-.65};
            align("UpperArm","Forearm",shoulder,elbow);
            align("Forearm","Hand",elbow,wrist);
            pose[id("Hand")]=pose[id("Forearm")];
        }
        Weapon seated(false);
        seated.faces=skin.faces;seated.uv=skin.uv;
        for(size_t i=0;i<skin.p.size();i++){
            auto q=forward(unpack(skin.p[i])),n=forward(unpack(skin.n[i]));
            Point pos{},normal{};
            for(int j=0;j<4;j++)if(skin.weights[i][j]>0){
                auto& frame=pose.at(skin.bones[i][j]);
                pos=pos+(frame.to+frame.turn(q-frame.from)*scale)*skin.weights[i][j];
                normal=normal+frame.turn(n)*skin.weights[i][j];
            }
            seated.vertices.push_back(pack(pos));seated.normals.push_back(pack(unit(normal)));
        }
        correctNormals(seated);
        p.append(seated,2);
    }
    void cockpit(bool burn){
        // Переборка за десантным отделением и продольная силовая рама.
        box({-.462,0,-.469},{.068,1.032,1.039},7);
        box({.288,0,-1.092},{1.42,.97,.068},25);
        box({.573,0,.329},{.312,.273,.207},7);
        box({.825,0,-.858},{.72,.175,.416},8);
        box({1.254,0,-.467},{.239,.86,.314},7);
        box({1.2,0,-.291},{.239,.91,.047},1);
        for(double s:{-1.,1.}){
            double y=.354*s;
            // Парные приборные блоки, кожух и педали.
            box({1.119,y*.698,-.454},{.041,.307,.214},1);
            box({1.094,y*.698,-.448},{.012,.224,.149},12);
            for(double z:{-.398,-.473,-.548})tube({1.14,.055*s,z},{1.098,.055*s,z},.03,3,7);
            for(double d:{-.084,.084}){
                tube({1.29,y+d,-.956},{1.299,y+d,-.615},.013,7,5);
                box({1.297,y+d,-.951},{.025,.103,.069},2);
            }
            tube({.907,y,-1.067},{.959,y,-.618},.017,3,6);
            tube({.959,y,-.628},{.942,y,-.505},.025,1,7);
            tube({.654,y+.211,-.848},{.91,y+.195,-.705},.014,2,6);
            tube({.872,y+.195,-.724},{.949,y+.195,-.681},.021,1,7);
            // Ферма и подушки кресла, откидное место за спиной.
            box({.464,y,-.554},{.062,.361,.633},2);
            box({.529,y,-.538},{.067,.345,.581},18);
            box({.483,y,-.234},{.125,.275,.212},4);
            box({.689,y,-.893},{.487,.379,.127},18);
            box({-.106,.303*s,-1.035},{.451,.321,.105},7);
            box({.688,y,-1.006},{.321,.231,.128},7);
            box({-.106,.303*s,-.94},{.521,.39,.116},4);
            box({-.345,.316*s,-.658},{.117,.391,.523},18);
            for(double d:{-.15,.15}){
                tube({.418,y+d,-1.073},{.542,y+d,-.964},.025,7,6);
                tube({.43,y+d,-.976},{.453,y+d,-.286},.019,3,6);
                tube({-.419,y+d,-.234},{-.31,y+d,-.733},.019,2,6);
            }
            tube({-.34,.502*s,-.289},{-.093,.503*s,-.88},.019,31,5);
            box({-.194,.504*s,-.631},{.064,.023,.082},3);
            if(!burn)flightCrew(y);
        }
    }
    void fuselage(bool burn){
        p.clear();
        // Продольные сечения по обводу OH-6. Начало координат под втулкой.
        // У носа максимум радиуса сдвинут книзу, крыша уходит назад дугой.
        using Station=array<double,4>;
        const vector<Station> hull={
            {-1.85,-.511,.153,.201},{-1.706,-.51,.323,.34},{-1.505,-.506,.473,.492},
            {-1.214,-.488,.618,.655},{-.858,-.458,.722,.812},{-.52,-.43,.779,.918},
            {-.184,-.418,.812,.973},{.19,-.421,.836,.997},{.511,-.43,.838,.971},
            {.788,-.438,.818,.939},{1.043,-.451,.786,.885},{1.259,-.468,.733,.813},
            {1.467,-.487,.658,.71},{1.627,-.514,.559,.605},{1.751,-.549,.44,.475},
            {1.842,-.597,.311,.326},{1.894,-.638,.177,.177},{1.917,-.654,.059,.059},
            {1.92,-.655,.014,.014}};
        auto sample=[&](double x,double angle){
            size_t i=1;
            while(i+1<hull.size()&&x>hull[i][0])++i;
            auto& a=hull[i-1];auto& b=hull[i];
            double t=(x-a[0])/(b[0]-a[0]);
            auto at=[&](int k){return a[k]+t*(b[k]-a[k]);};
            return Point{x,at(2)*cos(angle),at(1)+at(3)*sin(angle)};
        };
        // Продольные линии идут по границам дверей. Скошенная средняя
        // стойка и округление верхних углов проёмов видны и в профиль.
        constexpr int N=32;
        using Grid=array<Point,N>;
        vector<Grid> grid(22);
        for(int i=0;i<N;i++){
            int h=i<=8?i:i<=24?16-i:i-N;
            int k=clamp(h+3,0,8);
            double a=pi*i/16.;
            double back=array<double,9>{-.284,-.338,-.359,-.373,-.378,-.354,-.288,-.14,.033}[k];
            double post=array<double,9>{.605,.512,.403,.296,.204,.137,.103,.155,.352}[k];
            double rim=array<double,9>{1.351,1.403,1.407,1.385,1.322,1.224,1.079,.944,.768}[k];
            double glass=rim+.103;
            double f=min(1.,(8.-h)/3.);
            if(h>5){back-=.211*(1-f);post-=.199*(1-f);rim-=.169*(1-f);glass-=.169*(1-f);}
            if(h< -3){post+=.033*(h+3);rim+=.06*(h+3);glass+=.06*(h+3);}
            array<double,22> xs={-1.85,-1.706,-1.505,-1.214,-.858,-.52,back,
                back+.43*(post-back),post-.065,post+.069,post+.35*(rim-post),
                post+.711*(rim-post),rim,glass,glass+.28*(1.68-glass),
                glass+.6*(1.68-glass),1.68,1.751,1.842,1.894,1.917,1.92};
            for(size_t j=0;j<xs.size();j++)grid[j][i]=sample(xs[j],a);
        }
        auto smooth=[&](size_t base,bool canopy){
            for(size_t j=base;j<p.p.size();j++){
                auto [x,y,z]=unpack(p.p[j]);
                auto mid=sample(x,0);
                double angle=atan2((z-mid[2])/(sample(x,pi/2)[2]-mid[2]),y/mid[1]);
                auto n=normal(sample(x,angle+.009)-sample(x,angle-.009),
                              sample(x+.014,angle)-sample(x-.014,angle));
                p.n[j]=pack(n);
                if(canopy){
                    // Единая карта отражения на изогнутом фонаре. Внизу виден
                    // холодный рефлекс земли, вверху полоса светлого неба.
                    double u=clamp(7+abs(y)*62+4*n[0],5.,59.);
                    double v=clamp(10.+(.21-z)*19.-9*n[0],4.,58.);
                    p.uv[j]={float((320+u)/512),float((64+v)/256)};
                }
            }
        };
        Ring belt;
        constexpr double beltZ=-.415, frameRadius=.026, cutHalf=frameRadius-.008;
        // Разрезаем оба треугольника стекла по верхней и нижней границам
        // уплотнения. Между ними нет материала с отражением окружения.
        auto pane=[&](const Ring& triangle,double side){
            Ring clipped;
            for(size_t i=0;i<triangle.size();++i){
                Point a=triangle[i],b=triangle[(i+1)%triangle.size()];
                double da=side*(a[2]-beltZ)-cutHalf,db=side*(b[2]-beltZ)-cutHalf;
                if(da>=0)clipped.push_back(a);
                if(da*db<0)clipped.push_back(a+(b-a)*(da/(da-db)));
            }
            if(clipped.size()>=3)face(clipped,13,burn?0:1);
        };
        auto cutGlass=[&](Point a,Point b){
            if((a[2]<beltZ)==(b[2]<beltZ))return;
            belt.push_back(a+(b-a)*((beltZ-a[2])/(b[2]-a[2])));
        };
        for(size_t row=1;row<grid.size();row++)for(int i=0;i<N;i++){
            int k=(i+1)%N,h=i<8?i:i<24?15-i:i-N;
            auto a=grid[row-1][i],b=grid[row-1][k],c=grid[row][k],d=grid[row][i];
            bool open=(row==7||row==8||row==10||row==11||row==12)&&h>=-3&&h<5;
            bool wind=row>=14&&h>=-5;
            bool skylight=row>=10&&row<=12&&h>=6;
            bool glass=wind||skylight;
            if(!open){
                size_t base=p.p.size();
                if(wind&&min({a[2],b[2],c[2],d[2]})<beltZ+cutHalf&&
                    max({a[2],b[2],c[2],d[2]})>beltZ-cutHalf){
                    for(double side:{-1.,1.}){
                        pane({a,b,c},side);pane({a,c,d},side);
                    }
                }else if(glass)face({a,b,c,d},13,burn?0:1);
                else if(row<=6)face({a,b,c,d},9);
                else panel(a,b,c,d,row==9||row==13?10:h<0?8:25);
                smooth(base,glass);
                if(row>=6&&row<=13&&!skylight){
                    auto in=[](Point q){return Point{q[0],q[1]*.969,(q[2]+.45)*.969-.45};};
                    face({in(d),in(c),in(b),in(a)},7);
                }
            }
            // Сечение по реальным рёбрам стекла, включая диагональ a–c.
            if(wind){
                cutGlass(a,b);cutGlass(b,c);cutGlass(a,c);cutGlass(c,d);cutGlass(d,a);
            }
            if(row>=14&&(i==8||i==24||i==21||i==27))
                tube(a,d,i==8||i==24?frameRadius:.014,i==8||i==24?7:2,5);
            if(row>=7&&row<=13&&(i==19||i==29||i==5||i==11))
                tube(a,d,.019,2,5);
            if((row==6||row==8||row==9||row==12||row==13)&&h>=-3&&h<5)
                tube(d,c,.019,row==13?2:7,5);
            if((row==9||row==12)&&h>=6)tube(d,c,.017,7,5);
        }
        // Непрерывная перемычка с чёрным уплотнением и светлой верхней
        // фаской. По внешней стороне обход идёт сверху вниз для join().
        sort(belt.begin(),belt.end(),[](Point a,Point b){return a[1]<b[1];});
        belt.erase(unique(belt.begin(),belt.end(),[](Point a,Point b){
            return norm(a-b)<.003;
        }),belt.end());
        require(belt.size()>8&&belt.front()[1]<-.59&&belt.back()[1]>.59,"OH-6 windshield");
        Ring prior;
        const array<Pair,6> edge={{{frameRadius,-.020},{frameRadius,.015},{cutHalf,frameRadius},
                                   {-cutHalf,frameRadius},{-frameRadius,.015},{-frameRadius,-.020}}};
        for(size_t i=0;i<belt.size();i++){
            Point outward=unit({belt[i][0]-1.13,belt[i][1]*1.18,0});
            Ring section;
            for(auto [z,r]:edge)section.push_back(belt[i]+outward*r+Point{0,0,z});
            if(i==0)face(Ring(section.rbegin(),section.rend()),1);
            else{
                auto start=p.p.size();
                join(prior,section,0);
                for(int k=0;k<8;k++)p.uv[start+k]=paint.tex[k<4?2:3];
                auto n=unpack(p.n[start+8]);
                require(n[0]*outward[0]+n[1]*outward[1]>.8,"OH-6 windshield normal");
            }
            prior=section;
        }
        face(prior,1);
        // Дополнительные уплотнения и поручни на стойках.
        for(int i:{0,16}){
            auto& rim=grid[9];int k=i==0?1:15;
            Point d={0.,i==0?.052:-.052,0.};
            tube(rim[i],rim[i]+d,.015,2,5);
            tube(rim[i]+d,rim[k]+d,.016,3,6);
            tube(rim[k]+d,rim[k],.015,2,5);
            for(int j:{i==0?30:18,i==0?1:15,i==0?3:13}){
                Point edge=grid[13][j];
                tube(edge,edge+d*.52,.012,3,6);
            }
            Point light=grid[12][i==0?30:18];
            tube(light,light+d*1.15,.036,7,6);
            tube(light+d*1.15,light+d*1.52,.033,i==0?15:4,6);
        }
        face(Ring(grid.front().rbegin(),grid.front().rend()),9);
        face(Ring(grid.back().begin(),grid.back().end()),7);
        for(double s:{-1.,1.}){
            // Вертикальные стойки сходятся к центральной накладке на носу.
            tube({1.916,.013*s,-.664},{1.841,.053*s,-.923},.024,7,6);
            tube({1.841,.053*s,-.923},{1.723,.088*s,-1.036},.027,7,6);
            tube({1.905,.017*s,-.651},{1.877,.026*s,-.447},.021,7,6);
        }
        tube({1.883,0,-.732},{1.929,0,-.737},.069,2,12);
        tube({1.928,0,-.737},{1.933,0,-.737},.052,0,12);
        tube({1.707,0,-.957},{1.794,0,-1.017},.082,7,12);
        tube({1.794,0,-1.017},{1.81,0,-1.025},.061,22,12);
        cockpit(burn);

        // Обтекатель редуктора и хвостовой балки OH-6A. Сечения от законцовки
        // к мачте. Низ у корня балки плавно переходит в моторный отсек.
        auto loft=[&](vector<array<double,4>> sections,int shade,double shape){
            Ring last;
            for(auto [x,z,r,h]:sections){
                Ring loop;
                for(int j=0;j<16;j++){
                    double a=pi*(j+.5)/8;
                    auto profile=[&](double v){return copysign(pow(abs(v),shape),v);};
                    loop.push_back({x,r*profile(cos(a)),z+h*profile(sin(a))});
                }
                if(last.empty())face(Ring(loop.rbegin(),loop.rend()),shade);
                else join(last,loop,shade);
                last=loop;
            }
            face(last,shade);
        };
        loft({{-4.763,-.081,.067,.068},{-4.62,-.078,.098,.1},{-3.45,-.01,.126,.159},
              {-2.29,.032,.176,.216},{-2.08,.031,.199,.239},{-1.88,-.003,.228,.296},
              {-1.58,-.079,.315,.448},{-1.12,-.013,.405,.48},{-.52,.129,.425,.423},
              {-.24,.22,.331,.277}},9,.91);
        loft({{-1.465,.336,.182,.056},{-1.39,.38,.233,.133},{-1.28,.431,.265,.182},
              {-.52,.535,.319,.21},{-.177,.564,.34,.208},{.092,.571,.302,.205},
              {.239,.529,.242,.163},{.31,.49,.136,.065}},24,.43);
        // Патрубок, обрамление и внутренняя перегородка выхлопа.
        tube({-1.454,0,-.565},{-1.91,0,-.571},.358,8,18,.242);
        tube({-1.9,0,-.571},{-1.954,0,-.572},.242,2,20);
        tube({-1.953,0,-.572},{-1.962,0,-.572},.214,0,20);
        tube({-1.966,0,-.777},{-1.966,0,-.365},.014,7,6);
        tube({-.025,0,.628},{-.025,0,.834},.191,7,12,.125);
        tube({-.025,0,.772},{-.025,0,.954},.075,2,10);
        tube({-.025,0,.807},{-.025,0,.842},.174,1,12);
        for(double s:{-1.,1.}){
            // Панель доступа к двигателю, замки и заливная горловина.
            auto skin=[&](double x,double a){auto q=sample(x,a);q[1]*=s*1.012;return q;};
            for(double a:{-.39,.14}){
                for(double x=-1.38;x<-.648;x+=.094)
                    tube(skin(x,a),skin(x+.094,a),.009,11,5);
            }
            for(double x:{-1.38,-.628}){
                for(int i=0;i<5;i++)tube(skin(x,-.39+.106*i),skin(x,-.284+.106*i),.009,11,5);
            }
            for(double x:{-1.191,-.805})tube(skin(x,-.335),skin(x+.064,-.335),.013,3,6);
            auto cap=skin(-.814,.219);
            tube(cap-Point{0,.064*s,0},cap+Point{0,.018*s,0},.072,2,12);
            tube(cap+Point{0,.018*s,0},cap+Point{0,.03*s,0},.058,7,12);
            // Жалюзи воздухозаборника, швы капота и тяги автомата перекоса.
            for(int j=0;j<9;j++){
                double x=-1.173+j*.064,y=s*(.275+j*.0046);
                tube({x,y,.37+.009*j},{x+.047,y,.56+.011*j},.018,11,5);
            }
            tube({.154,.255*s,.53},{-.026,.195*s,.721},.067,0,6);
            tube({-.191,.117*s,.719},{-.12,.092*s,.869},.019,2,6);
            // Обтекаемые стойки с опорными башмаками. Полозья загнуты у носа.
            for(double x:{-.688,.629}){
                Point foot{x+(x<0?-.196:.13),.883*s,-1.839};
                size_t start=p.p.size();
                tube({x,.391*s,-1.146},foot,.124,8,10,.101);
                for(size_t j=start;j<p.p.size();j++){
                    auto a=unpack(p.p[j]); double h=clamp((-1.146-a[2])/.693,0.,1.);
                    double y=s*(.391+h*.492);
                    a[1]=y+(a[1]-y)*.38;p.p[j]=pack(a);
                }
                tube(foot-Point{.129,0,0},foot+Point{.129,0,0},.06,2,8);
            }
            Point q={-1.466,.883*s,-1.86};
            for(auto v:Ring{{-1.4,.883*s,-1.86},{1.486,.883*s,-1.86},{1.647,.883*s,-1.84},
                           {1.797,.883*s,-1.777},{1.89,.883*s,-1.693}}){
                tube(q,v,.041,2,10);q=v;
            }
            for(double x:{.76,1.199})tube({x,.434*s,-1.217},{x,.902*s,-1.53},.018,8,7);
            tube({.684,.902*s,-1.53},{1.252,.902*s,-1.53},.021,2,7);
            // Крепление хомутов на балке.
            for(double x:{-2.16,-3.37,-4.33}){
                double k=(x+4.62)/2.33;
                tube({x,s*(.098+k*.082),-.081+.113*k-.039},
                     {x,s*(.098+k*.082),-.081+.113*k+.039},.012,2,6);
            }
            if(!burn){
                auto point=[&](double u,double v){
                    double x=-2.375-s*u;
                    return Point{x,s*(.184+(x+2.29)*.035-.011*abs(v)/.082),.033+(x+2.29)*.042+v};
                };
                for(double x:{-.103,.082}){
                    for(double z:{-.082,.082})tube(point(x-.05,z),point(x+.05,z),.012,14,4);
                    tube(point(x-.05,-.083),point(x-.05,.083),.012,14,4);
                    tube(point(x+.05,-.083),point(x+.05,x<0?.083:0),.012,14,4);
                }
                tube(point(.032,0),point(.132,0),.012,14,4);
            }
        }
        // Наклонный правый стабилизатор и двухчастный киль вместо Т-образного хвоста.
        auto fin=[&](Ring a,Point delta,int c){
            Ring b;for(auto q:a)b.push_back(q+delta);
            face(Ring(a.rbegin(),a.rend()),c);face(b,c);join(a,b,c);
        };
        fin({{-4.437,-.027,-.058},{-4.892,-.027,.958},{-5.176,-.027,1.012},
             {-4.767,-.027,-.111}},{0,.054,0},9);
        fin({{-4.369,-.023,-.082},{-4.729,-.023,-.083},{-4.759,-.023,-.818},
             {-4.617,-.023,-.81}},{0,.046,0},8);
        fin({{-4.41,0,-.077},{-4.78,0,-.077},{-4.997,-1.323,.472},
             {-4.683,-1.323,.472}},{0,0,.043},10);
        tube({-4.902,0,.94},{-4.921,0,1.006},.051,15,8);
        tube({-4.706,0,-.747},{-4.915,0,-.931},.023,2);
        tube({-4.915,0,-.931},{-5.084,0,-.948},.017,2,6);
        tube({-4.626,0,-.076},{-4.626,.272,-.076},.092,7,10,.057);
        tube({-4.426,0,-.066},{-4.296,0,-.061},.113,23,12);
        tube({-1.295,0,.59},{-1.414,0,.736},.014,2,6,.007);
        tube({-1.08,0,-1.111},{-1.341,0,-1.771},.017,1,6,.007);
    }

    void loadout(int variant){
        for(double s:{-1.,1.}){
            for(double x:{-.59,.58}){
                tube({x,.46*s,-1.23},{x,1.29*s,-1.23},.055,7);
                tube({x,.38*s,-1.44},{x,1.11*s,-1.235},.042,7);
            }
            if(!variant){
                box({0,1.06*s,-1.19},{1.61,.48,.074},8);
                for(double x:{-.405,.405}){
                    box({x,1.068*s,-1.112},{.716,.434,.093},4);
                    box({x,.847*s,-.93},{.716,.089,.345},11);
                    for(double dx:{-.279,.279}){
                        box({x+dx,1.059*s,-1.06},{.054,.45,.022},18);
                        tube({x+dx,.879*s,-.765},{x+dx,.879*s,-1.063},.022,18);
                    }
                }
                for(double x:{-.727,0.,.727}){
                    tube({x,1.24*s,-1.19},{x,1.315*s,-1.72},.025,7);
                    tube({x,.702*s,-.97},{x,1.26*s,-.97},.022,2);
                    tube({x,1.26*s,-.97},{x,1.26*s,-1.172},.022,2);
                }
                tube({-.79,1.316*s,-1.72},{.79,1.316*s,-1.72},.032,2);
            }else{
                box({-.016,1.01*s,-1.158},{1.35,.315,.129},8);
                box({-.372,.945*s,-.94},{.583,.35,.393},4);
                box({-.372,.945*s,-.733},{.597,.374,.045},10);
                for(double x:{-.56,-.203})box({x,1.131*s,-.94},{.043,.021,.411},8);
                tube({-.12,1.082*s,-.964},{.38,1.025*s,-.974},.061,2);
                for(int j=0;j<8;j++)box({-.078+j*.051,1.08*s,-.966},{.019,.13,.133},7);
                Point pos={.634,1.048*s,-.923};
                auto start=p.p.size();
                Point pivot=pos-Point{.13,0,0};
                box({.50,1.044*s,-1.062},{.335,.15,.13},2);
                detach(start,pivot,false);
                mount(minigun(),pos);
                detach(start,pivot,true);
                sights.push_back(pos+Point{.61,0,0});
                if(variant==2){
                    for(double x:{-.34,.514}){
                        tube({x,1.013*s,-1.16},{x,1.496*s,-1.05},.062,8);
                        tube({x,1.067*s,-1.17},{x,1.504*s,-.831},.042,8);
                    }
                    double y=1.529*s,z=-.935;
                    tube({-.6,y,z},{.96,y,z},.219,10,16);
                    for(double x:{-.576,-.362,.496,.884})tube({x,y,z},{x+.073,y,z},.229,8,16);
                    for(int i=0;i<7;i++){
                        double a=i*pi/3,r=i<6?.13:0;
                        Point q={.951,y+r*cos(a),z+r*sin(a)};
                        tube(q,q+Point{.033,0,0},.06,2);
                        tube(q+Point{.033,0,0},q+Point{.035,0,0},.047,0);
                        tube(q+Point{-1.552,0,0},q+Point{-1.56,0,0},.047,0);
                    }
                }
            }
        }
        if(variant==2)for(double s:{-1.,1.})sights.push_back({.986,1.529*s,-.935});
    }
};
// Добавляем независимые оси по схеме Black Hawk. Старые смещения материалов,
// опций и строк не меняются. Три новые таблицы расположены перед геометрией.
Bytes installMounts(const Vehicle& source,const Body& body){
    if(body.moving.empty())return source.encode();
    const Bytes& src=source.src;
    U begin=get(src,60),oldFrames=get(src,44),oldMeshes=get(src,48);
    for(auto& q:source.parts)for(auto& it:source.blocks(q.slot))begin=min(begin,get(src,it.second));
    U n=get(src,oldFrames+4),k=U(body.moving.size()),count=n+k;
    require(n==source.parts.size()&&get(src,4)==1&&get(src,get(src,60)+4)==1,"aviation MLMS v1");
    U frames=begin,meshes=frames+8+92*count,refs=meshes+8+40*count,dirs=refs+16*count;
    U size=dirs+40*k-begin;
    Bytes b=src.substr(0,begin)+Bytes(size,0)+src.substr(begin);
    // Новые имена занимают часть освобождённого диапазона FRAM.
    b.replace(oldFrames,8+92*n,8+92*n,'\0');
    b.replace(oldMeshes,8+40*n,8+40*n,'\0');
    put(b,44,frames);put(b,48,meshes);
    U labelPtr=oldFrames;
    for(U pos:{frames,meshes}){b.replace(pos,4,"VLAR");put(b,pos+4,count);}
    U null=0xffffffff;
    auto shift=[&](U pos){
        U pointer=get(b,pos);
        if(pointer!=null){require(pointer>=begin&&pointer<src.size(),"mount offset");put(b,pos,pointer+size);}
    };
    for(U i=0;i<count;i++){
        bool extra=i>=n;
        U f=frames+8+i*92,m=meshes+8+i*40,ref=refs+16*i;
        U orig=extra?0:i,old=oldFrames+8+orig*92;
        b.replace(f,92,src,old,92);b.replace(m,40,src,oldMeshes+8+40*orig,40);
        b.replace(ref,16,src,get(src,old+80),16);put(b,ref+12,m);put(b,f+80,ref);
        U parent=get(src,old+12);
        if(parent!=null)put(b,f+12,parent-oldFrames+frames);
        if(extra){
            auto& part=body.moving.at(i-n);
            U dir=dirs+(i-n)*40;
            b.replace(dir,40,src,get(src,oldMeshes+8+28),40);
            put(b,m+28,dir);put(b,m+8,labelPtr);put(b,f+8,labelPtr);
            b.replace(labelPtr,part.name.size(),part.name);labelPtr+=U(part.name.size())+1;
            put(b,f+12,((i-n)%2)?f-92:frames+8);
            put(b,f+16,Mat{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1});
            if(body.sniper&&i==n)put(b,f+16,Mat{0,-1,0,0,1,0,0,0,0,0,1,0,0,0,0,1});
            put(b,f+64,pack(body.pivots.at(i-n)));
        }
        U dir=get(b,m+28);expect(b,dir,"RFAR");
        require(get(b,dir+4)==7,"aviation directory");
        for(U j=0;j<7;j++){
            U at=dir+12+j*4;
            shift(at);U pos=get(b,at);put(b,pos+4,pos+8);
        }
    }
    if(body.deck){
        // Четвёртый материал получает собственные Texture и SpecularMap.
        // Маска, степень и сила блика остаются штатными.
        auto name=[&](string path){
            U pos=labelPtr;
            b.replace(pos,path.size(),path);
            labelPtr+=U(path.size())+1;
            return pos;
        };
        U diffuse=name("vehicle\\wto_huey_station.tga");
        U spec=name("vehicle\\wto_huey_station_spec.tga");
        U old=get(src,52),table=(labelPtr+3)&~3u,added=table+8+24*3;
        U shader=added+24,base=get(src,old+20),cursor=shader+56;
        require(source.materialCount==3&&get(src,base+4)==3,"UH-1 material slots");
        expect(src,base+8,"MSASSMPL");expect(src,base+40,"MSASSPMP");
        b.replace(table,80,src,old,80);
        put(b,52,table);put(b,table+4,U(4));
        b.replace(added,24,src,old+8,24);put(b,added+12,shader);
        b.replace(shader,56,src,base,56);
        for(U offset:{20,52}){
            U opt=get(src,base+offset),len=8+16*get(src,opt+4);
            U value=get(src,opt+20);
            expect(src,value,"STROSTRF");
            require(cursor+len+12<=oldFrames+8+92*n,"UH-1 shader space");
            b.replace(cursor,len,src,opt,len);put(b,shader+offset,cursor);
            put(b,cursor+20,cursor+len);cursor+=len;
            b.replace(cursor,12,src,value,12);put(b,cursor+8,offset==20?diffuse:spec);
            cursor+=12;
        }
    }
    if(body.kiowaCrew){
        // На Kiowa заняты оба материала винтов. Копируем простой шейдер
        // неподвижной лопасти в пятый слот, сохраняя исходные 0..3.
        string skin="people\\us_tank_crew.tga";
        U name=labelPtr;
        b.replace(name,skin.size(),skin);labelPtr+=U(skin.size())+1;
        U table=(labelPtr+3)&~3u,old=get(src,52),added=table+8+24*4;
        U value=added+24,options=value+12,shader=options+24;
        require(source.materialCount==4&&shader+24<=oldFrames+8+92*n,"Kiowa material space");
        U blade=old+8+24*2,base=get(src,blade+12),opt=get(src,base+20);
        expect(src,base+8,"MSASSMPL");expect(src,opt+8,"OPTNSTRF");
        expect(src,get(src,opt+20),"STROSTRF");
        b.replace(table,8+24*4,src,old,8+24*4);
        put(b,52,table);put(b,table+4,U(5));
        b.replace(added,24,src,blade,24);put(b,added+12,shader);
        b.replace(shader,24,src,base,24);put(b,shader+20,options);
        b.replace(options,24,src,opt,24);put(b,options+20,value);
        b.replace(value,12,src,get(src,opt+20),12);put(b,value+8,name);
    }
    require(labelPtr<=oldFrames+8+92*n,"mount labels");
    put(b,72,labelPtr-76);
    shift(60);U channel=get(b,60)+8;shift(channel+16);
    U tracks=get(b,channel+16);
    require(tracks+8+n*36==b.size()&&get(b,tracks+4)==n,"aviation tracks");
    for(U i=0;i<n;i++)for(U off=12;off<36;off+=4)shift(tracks+8+36*i+off);
    Bytes rows=b.substr(tracks+8);b.resize(tracks);
    for(U i=0;i<k;i++){
        U time=U(b.size());
        b+="VLAR";append(b,U(2));append(b,0.f);append(b,get<float>(b,channel+12));
        b+="VLAR";append(b,U(2));for(int j=0;j<2;j++)append(b,pack(body.pivots[i]));
        auto q=body.sniper&&i==0?array<float,4>{0,0,-.70710678f,.70710678f}:array<float,4>{0,0,0,1};
        b+="VLAR";append(b,U(2));for(int j=0;j<2;j++)append(b,q);
        rows+="FRATSTRF";append(rows,get(b,frames+8+92*(i+n)+8));
        for(U value:{time,time+16,time,time+48,null,null})append(rows,value);
    }
    put(b,channel+16,U(b.size()));b+="VLAR";append(b,count);b+=rows;
    Vehicle rig(b);
    for(U i=0;i<count;i++){
        auto& part=rig.parts[i];U slot=part.slot;
        part=i<n?source.parts[i]:body.moving[i-n];part.slot=slot;
    }
    return rig.encode();
}
void moveFrame(Bytes& b,string target,bool door){
    auto set=[&](U pos){
        if(door){put(b,pos,-1.391f);return;}
        bool tail=target=="land_blade02"||target=="blade02";
        put(b,pos,pack(tail?Point{-4.626,.272,-.076}:Point{-.025,0,.945}));
    };

    bool found=false;
    for(U j=get(b,44)+8;b.compare(j,8,"FRAMSTRF")==0;j+=92)
        if(target==b.c_str()+get(b,j+8)){set(j+64);found=true;}
    require(found,target+" frame");
    U channel=get(b,60);
    std::set<U> done;
    for(U i=0;i<get(b,channel+4);i++){
        U tracks=get(b,channel+24+i*20);
        for(U j=0;j<get(b,tracks+4);j++){
            U r=tracks+8+j*36;
            if(target!=b.c_str()+get(b,r+8))continue;
            U vals=get(b,r+16);
            if(!done.insert(vals).second)continue;
            for(U k=0;k<get(b,vals+4);k++)set(vals+8+k*12);
        }
    }
}
void substitute(Bytes& b,string from,string to){
    require(from.size()==to.size(),"texture path length");
    for(size_t i=0;(i=b.find(from,i))!=string::npos;i+=from.size())b.replace(i,from.size(),to);
}
void replacePosition(Bytes& b,string key,string coords){
    auto pos=find(b,"korpus."+key+"\t");
    for(int i=0;i<3;i++)pos=b.find('\t',pos)+1;
    b.replace(pos,b.find('\t',pos)-pos,coords);
}
void build(string id,int variant,const Paint& paint){
    bool huey=id.find("uh1h")!=string::npos,oh=id.find("oh6")!=string::npos;
    string src=huey?"vertolet_uh1h":"vertolet_kiowa_base";
    auto file=[&](string path){return read((huey&&fs::exists(fs::path("basis")/path)?fs::path("basis"):game)/path);};
    for(bool burn:{false,true}){
        string name=src+(burn?"_burn":""),out="wto_"+id+(burn?"_burn":"");
        Bytes b=file(mld+name+".mld"),material=file(mats+name+".mats"),box=burn?"version\t1\r\n":file(boxes+name+".lbox");
        Vehicle model(b);
        Body body(model,paint);
        if(oh){
            body.fuselage(burn);
            if(!burn){
                body.loadout(variant);
                Body(model,paint,"land_blade01").rotor();
                Body(model,paint,"land_blade02").tailRotor();
                for(auto& part:model.parts)if(part.name=="blade01"||part.name=="blade02"){
                    double radius=0;
                    for(auto q:part.p)radius=max(radius,hypot(double(q[0]),double(part.name=="blade01"?q[1]:q[2])));
                    require(radius>.1,"rotor disc");
                    for(auto& q:part.p)q=pack(unpack(q)*((part.name=="blade01"?4.02:.654)/radius));
                }
            }else{
                body.tube({-3.68,-.58,.34},{-.025,0,.934},.098,1,5);
                body.tube({-.025,0,.934},{2.81,.49,-.15},.098,1,5);
            }
            b=installMounts(model,body);
            if(!burn){
                for(auto s:{"blade01","land_blade01","blade02","land_blade02"})moveFrame(b,s,false);
                replacePosition(box,"land_wheel01","0.184 0.883 -1.86");
                replacePosition(box,"land_wheel02","0.184 -0.883 -1.86");
                replacePosition(box,"land_wheel03","-5.084 0 -0.948");
                replacePosition(box,"exhaustsmoke01","-1.966 0.055 -0.572");
                replacePosition(box,"exhaustsmoke02","-1.966 -0.055 -0.572");
                replacePosition(box,"flare01","1.13 0.42 -1.188");replacePosition(box,"flare02","1.13 -0.42 -1.188");
                if(!variant){
                    box+="korpus.cargo\tmodule\tbox\t0 0 -1.1\t0 0 0 1\t1.5 2.6 0.5\t\t\t\r\n";
                    for(int s:{1,-1})box+=string("korpus.crew_enter0")+(s>0?"1":"2")+"\tcrew_enter\tpyramid\t0 "+
                        (s>0?"1.65":"-1.65")+" -1.45\t0 0 "+(s>0?"-":"")+"0.707107 0.707107\t0.352203 0.0781008 0.0710057\t\t\t\r\n";
                }
            }
            substitute(b,"vertolet_kiowa","wto_oh6_livery");
            substitute(material,"vehicle/vertolet_kiowa","vehicle/wto_oh6_livery");
            if(!burn){
                // У OH-6 физические лопасти уже окрашены основным атласом,
                // а вращающиеся диски используют 3. Слот 2 свободен для скина.
                for(auto& part:model.parts)if(part.name!="korpus")
                    require(count(part.material.begin(),part.material.end(),2)==0,"OH-6 rotor material");
                string old="vehicle\\vertolet_blade.tga",skin="people\\us_tank_crew.tga";
                skin.resize(old.size(),'\0');
                substitute(b,old,skin);
                material.replace(0,find(material,"/*******alpha_blades"),
                    "wto_oh6_crew simple/tex_only\r\nTexture = people/us_tank_crew\r\n.\r\n\r\n");
                require(mesh::paint(Vehicle(b)).at(2)=="people/us_tank_crew","OH-6 flight crew");
            }
        }else if(!burn){
            if(huey)body.huey(variant==1);else body.kiowa(variant==1);
            if(body.sniper)for(string flare:{"flare01","flare02"}){
                auto at=find(box,"korpus."+flare+"\t");
                box.erase(at,box.find('\n',at)+1-at);
            }
            b=installMounts(model,body);
            if(body.kiowaCrew){
                material+="\r\nwto_kiowa_crew simple/tex_only\r\nTexture = people/us_tank_crew\r\n.\r\n";
                auto textures=mesh::paint(model);
                textures.push_back("people/us_tank_crew");
                require(mesh::paint(Vehicle(b))==textures,"Kiowa materials");
            }
            if(huey){
                moveFrame(b,"Object01",true);
                material+="\r\nwto_huey_station simple/tex_color_mask_specular_map\r\n"
                          "Texture = vehicle/wto_huey_station\r\nSpecularMap = vehicle/wto_huey_station_spec\r\n"
                          "MaskColor={1,1,1,0}\r\nSpecularPower=40\r\nSpecularIntensity=1\r\n.\r\n";
                require(mesh::paint(Vehicle(b)).at(3)=="vehicle/wto_huey_station","UH-1 material");
            }
        }
        for(size_t i=0;i<body.sights.size();i++){
            auto a=body.sights[i];ostringstream line;
            line<<"korpus.";
            if(i<2)line<<body.moving.at(2*i).name<<"."<<body.moving.at(2*i+1).name<<".sight01";
            else line<<"sight1"<<i-1;
            line<<"\tsight\tpyramid\t"<<a[0]<<" "<<a[1]<<" "<<a[2]
                <<(body.sniper?"\t0 0 -0.70710678 0.70710678":"\t0 0 0 1")
                <<"\t0.352203 0.0781008 0.0710057\t\t\t\r\n";
            if(box.back()!='\n')box+="\r\n";
            box+=line.str();
        }
        // Как в штатном LBOX Black Hawk сохраняем все девять колонок,
        // в том числе пустые поля в конце строки точки выстрела.
        if(!burn){
            istringstream input(box);
            string row;
            box.clear();
            while(getline(input,row)){
                if(!row.empty()&&row.back()=='\r')row.pop_back();
                if(row.empty())continue;
                auto fields=1+count(row.begin(),row.end(),'\t');
                require(fields<=9,"invalid LBOX "+out);
                box+=row+string(9-fields,'\t')+"\r\n";
            }
        }
        if(burn)material=material.substr(0,material.find_last_not_of(" \t\r\n")+1)+"\r\n";
        Vehicle check(b);require(check.encode()==b,"roundtrip "+id);
        cout<<out<<" "<<check.at("korpus").faces.size()<<" faces"<<endl;
        emit(mld+out+".mld",b);emit(mats+out+".mats",material);emit(boxes+out+".lbox",box);
    }
}
// Слева полный вид с остановленными винтами, справа крупный план.
void preview(string name,vector<pair<string,wstring>> rows){
    Sheet sheet(1);
    sheet.image=make_unique<Bitmap>(1664,int(rows.size())*474+20);
    Graphics g(sheet.image.get());
    g.Clear(Color(25,33,40));
    SolidBrush paper(Color(188,201,206)),ink(Color(226,236,237));
    Gdiplus::Font font(L"Segoe UI",22,FontStyleBold,UnitPixel);
    int top=12;
    for(auto& [id,title]:rows){
        Vehicle model(read(fs::path("basis")/(mld+"wto_"+id+".mld")));
        model.parts.erase(remove_if(model.parts.begin(),model.parts.end(),[](auto& p){
            return p.name=="blade01"||p.name=="blade02";
        }),model.parts.end());
        g.DrawString(title.c_str(),-1,&font,PointF(24,float(top)),&ink);
        g.FillRectangle(&paper,18,top+40,912,419);
        g.FillRectangle(&paper,944,top+40,702,419);
        drawGround(g,model,18,top+40,912,419,.55,.238,.965);
        bool huey=id.find("uh1h")!=string::npos,oh=id.find("oh6")!=string::npos;
        // Рамка вокруг узла вооружения в проекции. Сохраняем пропорции без
        // деформации обрезанных частей корпуса.
        bool sniper=id=="kiowa_sdmr";
        double angle=sniper?-.857:oh?.75:.18,tilt=oh?.194:.082;
        auto project=[&](Point p){
            auto [x,y,z]=p;
            return Pair{x*cos(angle)+y*sin(angle),-cos(tilt)*z-sin(tilt)*(y*cos(angle)-x*sin(angle))};
        };
        auto world=locations(model);
        double l=1e3,r=-1e3,t=1e3,b=-1e3;
        for(auto& part:model.parts)for(auto p:part.p){
            auto [x,y]=project(worldPoint(world.at(part.name),p));
            l=min(l,x);r=max(r,x);t=min(t,y);b=max(b,y);
        }
        auto [x,y]=project(sniper?Point{.23,-1.31,-.903}:oh?Point{.09,-.41,-.76}:huey?Point{.91,-1.57,1.87}:Point{.6,-.94,-.923});
        double k=oh?142:huey?231:279;
        int w=int(ceil(k*(r-l))),h=int(ceil(k*(b-t)));
        g.SetClip(Rect(944,top+40,702,419));
        drawGround(g,model,1295-int(k*(x-l)),top+250-int(k*(y-t)),w,h,angle,tilt,1.);
        g.ResetClip();top+=474;
    }
    auto dir=fs::path("docs/research/vehicles");
    fs::create_directories(dir);
    sheet.write(dir/(name+".png"));
}
void orthographicOH6(){
    Sheet sheet(1);
    sheet.image=make_unique<Bitmap>(2140,1460);
    Graphics g(sheet.image.get());
    g.Clear(Color(25,33,40));
    SolidBrush paper(Color(200,211,216)),ink(Color(226,236,237));
    Gdiplus::Font font(L"Segoe UI",24,FontStyleBold,UnitPixel);
    int top=12;
    for(auto [id,title]:vector<pair<string,wstring>>{{"transport",L"OH-6"},
            {"mg",L"OH-6 (пулемет)"},{"attack",L"OH-6 (пулемет, НУРС)"}}){
        Vehicle v(read(fs::path("basis")/(mld+"wto_oh6_"+id+".mld")));
        auto hide=[&](string name){
            v.parts.erase(remove_if(v.parts.begin(),v.parts.end(),[&](const Part& part){return part.name==name;}),v.parts.end());
        };
        hide("blade01");hide("blade02");
        g.DrawString(title.c_str(),-1,&font,PointF(23,float(top)),&ink);
        int y=top+40;
        for(auto rc:vector<Rect>{{18,y,1010,426},{1040,y,512,426},{1564,y,558,426}})
            g.FillRectangle(&paper,rc);
        drawGround(g,v,18,y,1010,426,0,0,.955);
        hide("land_blade01");
        drawGround(g,v,1040,y,512,426,pi/2,0,.92);
        drawGround(g,v,1564,y,558,426,-.96,.55,.951);
        top+=480;
    }
    sheet.write(fs::path("docs/research/vehicles/oh6-views.png"));
}
#include "huey_finish.h"
void run(bool hueyOnly){
    huey::finish();
    Paint kiowa("vertolet_kiowa"),huey("vertolet_uh1h"),oh("");

    build("uh1h_m61",1,huey);build("uh1h_m40",0,huey);
    if(hueyOnly)return;
    build("kiowa_sdmr",0,kiowa);build("kiowa_m249",1,kiowa);
    emit("textures/vehicle/wto_oh6_livery.dds",livery(false));
    emit("textures/vehicle/wto_oh6_livery_burn.dds",livery(true));
    emit("textures/vehicle/wto_oh6_livery_spec.dds",livery(false,true));
    build("oh6_transport",0,oh);build("oh6_mg",1,oh);build("oh6_attack",2,oh);
}
}}
int main(int argc,char** argv){
    try{
        if(argc==2&&std::string(argv[1])=="preview"){
            mesh::air::preview("kiowa-huey",{{"kiowa_sdmr",L"«Кайова Уорриор» (снайп.)"},{"kiowa_m249",L"«Кайова Уорриор» (пулемет)"},
                {"uh1h_m61",L"«Хьюи» (автопушка)"},{"uh1h_m40",L"«Хьюи» (гранатомет)"}});
            mesh::air::orthographicOH6();
            mesh::air::preview("oh6",{{"oh6_transport",L"OH-6"},{"oh6_mg",L"OH-6 (пулемет)"},
                {"oh6_attack",L"OH-6 (пулемет, НУРС)"}});
            return 0;
        }
        bool hueyOnly=argc==3&&std::string(argv[2])=="huey";
        mesh::require((argc==2||hueyOnly)&&(std::string(argv[1])=="write"||std::string(argv[1])=="verify"),"aviation write|verify [huey] | preview");
        mesh::air::writeFiles=std::string(argv[1])=="write";
        mesh::air::run(hueyOnly);return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
