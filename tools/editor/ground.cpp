// Наземные варианты на базе исходных MLD. Заменяем только нужные узлы.
#include "ground_view.h"
#include "minigun.h"
#include <sstream>
namespace mesh {
struct Ground {
    fs::path basis,game;
    bool write;
    map<string,Bytes> outputs;
    Bytes original(string path) const {
        auto stock=game/"_wto_vanilla/basis"/path;
        return read(fs::exists(stock)?stock:game/"basis"/path);
    }
    void emit(string path,Bytes bytes){
        require(outputs.emplace(path,std::move(bytes)).second,"duplicate "+path);
    }
    // Сохраняем исходную маску прозрачности DXT5 и все уровни детализации.
    // На каждом уровне сжимаем цвет после усреднения узора с исходной сетки.
    static Bytes repaint(const Bytes& src,bool btr,bool burned){
        expect(src,84,"DXT5");
        require(get(src,12)==512&&get(src,16)==512&&get(src,28)==10,"HMMWV texture");
        Bytes out=src.substr(0,128);
        Image img;
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            U p=128+16*((y/4)*128+(x/4))+8;
            auto a=from565(get<H>(src,p)),b=from565(get<H>(src,p+2));
            U index=(get(src,p+4)>>(2*((y%4)*4+x%4)))&3;
            RGB rgb;
            for(int i=0;i<3;i++)rgb[i]=index==0?a[i]:index==1?b[i]:index==2?(2*a[i]+b[i])/3:(a[i]+2*b[i])/3;
            double r=hypot(x-446.,y-205.);
            if(btr){
                // Слева внизу — шины. Правые 352 столбца отводим под фактуру листовой брони.
                double f=(rgb[0]+rgb[1]+rgb[2])/3.;
                if(x>=160){
                    double patina=sin(.034*x+.075*y)+cos(.106*x-.089*y)+sin(.183*x+.24*y);
                    U hash=(x*73856093u)^(y*19349663u);
                    hash=(hash^(hash>>13))*1274126177u;
                    f=61+patina*1.6+int(hash%11)-5+clamp(.035*(f-150),-3.,3.);
                    if(burned)f*=.68+.21*cos(.025*y-.04*x);
                }else if(y>399&&x<139)f*=.64;
                else f*=.44;
                int l=clamp(int(f),9,204);
                rgb={l-3,l,l+2};
                if(x<160&&y<48){
                    const RGB metal[]={{14,16,19},{31,33,35},{80,84,86},{132,136,135},
                        {58,63,64},{162,123,70},{43,59,68},{43,47,50}};
                    rgb=metal[x/20];
                    if(burned)for(auto& channel:rgb)channel=channel*3/5;
                }
            }else if((r<47&&r>25)||(x>=302&&x<=461&&y>=53&&y<=90)){
                int l=clamp(int((rgb[0]+rgb[1]+rgb[2])*.13),17,88);
                rgb={l,l,l-1};
            }else if(rgb[0]>rgb[2]+10&&rgb[0]>60&&rgb[0]<rgb[1]*1.48){
                double u=x+9*sin(.057*y)+7*sin(.052*x+.03*y)+3*sin(.17*y);
                double v=y+9*sin(.041*x)+6*sin(.06*y+.05*x)+2*sin(.19*x);
                double k=sin(.095*v+.022*u)+.62*cos(.057*u-.015*v)+.45*sin(.116*u+.096*v);
                RGB tone=k>1.17?RGB{37,38,33}:k>.51?RGB{90,70,53}:k>-.81?RGB{72,86,54}:RGB{115,114,77};
                double l=(rgb[0]*.4+rgb[1]*.6)/196.;
                for(int i=0;i<3;i++)rgb[i]=clamp(int(tone[i]*l+(rgb[i]-170)*.08),6,225);
            }
            img.push_back(rgb);
        }
        for(int w=512;w;w/=2){
            Bytes blocks;
            dxt1(blocks,img,w,w);
            for(size_t j=0;j<blocks.size();j+=8){
                out+=src.substr(out.size(),8);
                out+=blocks.substr(j,8);
            }
            if(w==1)break;
            Image next;
            for(int y=0;y<w;y+=2)for(int x=0;x<w;x+=2){
                RGB pixel{};
                for(int j:{0,1})for(int i:{0,1})for(int k=0;k<3;k++)pixel[k]+=img[(y+j)*w+x+i][k];
                for(int& v:pixel)v=(v+2)/4;
                next.push_back(pixel);
            }
            img=std::move(next);
        }
        require(out.size()==src.size(),"HMMWV mip chain");
        return out;
    }
    // Детали на исходном материале получают цвета из небольших однородных
    // фрагментов того же атласа. Слоты, которыми пользуются колёса, неизменны.
    struct Palette {
        array<Tex,8> colors{};
        explicit Palette(const Bytes& b,bool burned){
            Texture t("wto_infantry_metal1");
            t.b=b;
            array<double,8> errors;
            errors.fill(1e9);
            const RGB goal[]={{25,26,25},{37,39,39},{71,72,67},{111,112,104},{75,81,56},{130,116,82},{50,60,64},{51,54,49}};
            for(int y=2;y<512;y+=4)for(int x=2;x<512;x+=4){
                Tex uv={x/512.f,y/512.f};
                auto c=t.sample(uv[0],uv[1]);
                for(int j=0;j<8;j++){
                    double d=0;
                    for(int i=0;i<3;i++){
                        double delta=c[i]-goal[j][i]*(burned?.64:1.);
                        d+=delta*delta;
                    }
                    if(d<errors[j]){errors[j]=d;colors[j]=uv;}
                }
            }
        }
        void tint(Weapon& w)const{
            for(auto& uv:w.uv)uv=colors.at(clamp(int(uv[1]*8),0,7));
        }
    };
    static void swapString(Bytes& b,string from,string to){
        require(from.size()==to.size(),"MLD path length");
        auto pos=find(b,from);
        require(pos<get(b,44),"MLD strings");
        b.replace(pos,from.size(),to);
    }
    static void moveGun(Weapon& w,Point shift){
        for(auto& v:w.vertices)v=pack(unpack(v)+shift);
    }
    // У исходных шин и катков 6–11 граней. Оставляем оси, ширину и рисунок протектора.
    static void tire(Part& part,bool btr,bool tracked){
        double lo=5,hi=-5;
        for(auto p:part.p){lo=min(lo,double(p[1]));hi=max(hi,double(p[1]));}
        require(abs(hi-lo-(tracked?.263:.358))<.01,"wheel width");
        constexpr int count=32;
        double radius=btr?.576:.454;
        double u0=0,v0=0,r=0;
        if(tracked){
            require(part.p.size()==36,"M113 roller");
            radius=0;
            for(size_t j=24;j<36;j++){
                u0+=part.uv[j][0]*512/12;
                v0+=part.uv[j][1]*512/12;
                radius=max(radius,hypot(double(part.p[j][0]),double(part.p[j][2])));
            }
            r=hypot(part.uv[24][0]*512-u0,part.uv[24][1]*512-v0);
        }
        vector<Weapon::Ring> rings;
        for(auto row:vector<pair<double,double>>{{lo,.55},{lo-.008,.75},{lo+.014,.94},{lo+.047,1},
            {hi-.047,1},{hi-.014,.94},{hi+.008,.75},{hi,.55}}){
            Weapon::Ring ring;
            for(int i=0;i<count;i++){
                double a=2*pi*i/count,r=radius*row.second;
                ring.push_back({r*cos(a),row.first,-r*sin(a)});
            }
            rings.push_back(ring);
        }
        Weapon wheel(false);wheel.uvLength=.15;
        wheel.join(rings,DARK,-1,-1);
        for(size_t j=0;j<wheel.vertices.size();j++){
            auto [x,y,z]=wheel.vertices[j];
            double u=btr?79+x*52/radius:446+x*45/radius;
            double v=btr?458-z*52/radius:205-z*45/radius;
            if(tracked){u=u0+x*r/radius;v=v0-z*r/radius;}
            if(j>=13*count&&j<17*count){
                int k=int(j-13*count);
                double t=((k/4)%8+int(k%4==1||k%4==2))*.125;
                if(tracked){u=y>lo+.1?414:393;v=85+16*t;}
                else if(btr){u=y>lo+.1?3:28;v=421+74*t;}
                else {u=303+157*t;v=y>lo+.1?54:89;}
            }
            wheel.uv[j]={float(u/512),float(v/512)};
        }
        H mat=part.material.front();
        part.clear();part.append(wheel,mat);
    }
    static void flatBack(Part& body,const Palette& paint,bool burned){
        for(auto& point:body.p){
            float& x=point[0];float& z=point[2];
            if(burned){
                if(x<-2.31f&&z>1.38f)z+=.34f;
                else if(x<-2.2f&&z>1.39f)z+=.31f;
                continue;
            }
            if(x<-2.24f&&z>1.39f){
                z=abs(point[1])<.98f?1.812f:1.772f;
                x-=.051f;
            }else if(x<-1.92f&&x>-2.1f&&z>1.49f){
                z+=.281f; // Основание антенны на новой крыше.
            }
        }
        Weapon trim(false);trim.uvLength=.05;
        if(!burned){
            for(double s:{-1.,1.}){
                trim.bar(-2394,-1030,1776,22,18,DARK,s*1017);
                trim.bar(-2340,-1060,1810,17,13,GREEN,s*729);
                trim.bar(-2368,-1030,1293,13,16,RUBBER,s*1108);
                trim.bar(-2340,-2298,1527,41,208,DARK,s*1050);
                trim.bar(-2446,-2368,1496,21,32,BLACK,s*750);
                trim.bar(-2440,-2387,1640,22,17,BLACK,s*751);
                trim.bar(-2440,-2385,1351,22,17,BLACK,s*751);
                trim.bar(-1480,-1425,1682,13,34,GREEN,s*1073);
            }
            trim.bar(-2425,-2376,1787,980,22,GREEN);
            trim.bar(-2442,-2388,1513,21,234,RUBBER);
            trim.bar(-2452,-2387,1450,87,20,BLACK);
            trim.bar(-2447,-2402,1285,971,13,DARK);
        }
        paint.tint(trim);body.append(trim,0);
    }
    static Weapon mounted240(){
        Weapon gun(false);
        gun.bar(-316,81,-4,45,57,DARK);
        gun.bar(-300,47,56,48,13,BLACK);
        gun.bar(-278,-88,72,35,6,METAL);
        gun.bar(-285,-255,92,16,24,BLACK);
        gun.bar(-348,-301,-12,74,34,BLACK);
        for(double s:{-1.,1.}){
            gun.bar(-371,-338,-18,16,67,RUBBER,s*69);
            gun.bar(-255,50,-23,6,9,METAL,s*44);
            gun.bar(-142,-92,25,22,17,BLACK,s*49);
        }
        gun.ring(62,115,0,38,BLACK);
        gun.ring(110,560,0,17,METAL);
        gun.ring(61,349,-43,18,DARK);
        gun.ring(315,370,-43,22,BLACK);
        gun.bar(318,342,-13,20,33,DARK);
        gun.bar(314,337,36,13,37,BLACK);
        gun.bar(289,320,19,10,9,DARK,0,46);
        gun.bar(302,345,74,14,9,BLACK);
        gun.bar(100,136,35,14,13,BLACK,0,48);
        gun.bar(128,217,85,16,13,RUBBER);
        gun.ring(534,560,0,20,DARK);
        gun.ring(557,610,0,24,BLACK);
        for(int i=0;i<4;i++)gun.ring(562+11*i,566+11*i,0,25,DARK);
        return gun;
    }
    static void mount(Vehicle& v,bool burned,const Palette& palette,const Point& muzzle,bool woodland){
        auto& part=v.at("turret01");
        H mat=*max_element(part.material.begin(),part.material.end());
        auto m=locations(v).at("turret01");
        Point axis=burned?Point{.69,0,.087}:Point{muzzle[0]-m[12],muzzle[1]-m[13],muzzle[2]-m[14]};
        require(burned||(axis[0]>.46&&axis[0]<.8&&abs(axis[1])<.06&&abs(axis[2])<.16),"turret position");
        auto gun=woodland?mounted240():minigun();
        gun.bar(-202,166,-101,42,19,DARK);
        gun.bar(-105,145,-59,28,47,BLACK);
        gun.bar(-160,25,-113,36,32,BLACK);
        gun.bar(-150,12,-146,70,11,METAL);
        gun.bar(-259,-59,-91,100,95,GREEN,231);
        gun.bar(-266,-52,3,106,13,DARK,231);
        for(double x:{-235.,-96.})gun.bar(x,x+12,-88,104,97,DARK,231);
        for(int i=0;i<7;i++)gun.bar(-247+26*i,-235+26*i,22,90,7,METAL,181);
        moveGun(gun,axis-Point{.61,0,0});
        if(burned){palette.tint(gun);mat=0;}
        else {
            auto materials=paint(v);
            require(materials.at(mat)=="buildings/weapons","M134 material");
            swapString(v.src,"buildings\\weapons.tga","people\\wto_m134_1.tga");
        }
        part.clear();part.append(gun,mat);
    }
    // Ортогональные виды БТР-60ПА 1963 г. — drawingdatabase.com/btr-60/.
    // Переносим центры вместе с двумя ключами покоя, чтобы колёса не ходили эксцентриком.
    static constexpr float gunnerX=.790f, trunnionX=1.413f, mountRadius=trunnionX-gunnerX;
    static void carrierFrames(Vehicle& v){
        auto world=locations(v);
        map<string,V> changes;
        // Поворот вокруг оси стрелка. Цапфы наклона остаются на переднем краю погона.
        changes["bashnya"]={gunnerX,0,2.043f};
        changes["turret01"]={mountRadius,0,.189f};
        changes["turret02"]={mountRadius,-.076f,.177f};
        for(auto& p:v.parts)if(p.name.find("wheel")!=string::npos){
            auto m=world.at(p.name);
            auto [lo,hi]=minmax_element(p.p.begin(),p.p.end(),[](V a,V b){return a[1]<b[1];});
            float x=m[12]>1?2.116f:m[12]>0?.742f:m[12]>-2?-.852f:-2.228f;
            changes[p.name]={x,copysignf(1.209f,m[13])-.5f*((*lo)[1]+(*hi)[1]),.576f};
        }
        restFrames(v,changes);
    }
    static void restFrames(Vehicle& v,map<string,V> changes){
        auto& b=v.src;
        for(U j=get(b,44)+8;b.compare(j,8,"FRAMSTRF")==0;j+=92){
            string id=v.labelAt(j+8);
            if(changes.count(id))put(b,j+16+48,changes.at(id));
        }
        auto tracks=get(b,get(b,60)+24);
        for(U i=0;i<get(b,tracks+4);i++){
            U t=tracks+8+i*36;
            auto id=v.labelAt(t+8);
            if(!changes.count(id))continue;
            U points=get(b,t+16);
            require(get(b,points+4)==2&&get<V>(b,points+8)==get<V>(b,points+20),"BTR rest keys");
            for(int j:{8,20})put(b,points+j,changes.at(id));
            changes.erase(id);
        }
        require(changes.empty(),"missing BTR pivot");
    }
    static void hubs(Vehicle& v,const Palette& palette){
        auto world=locations(v);
        for(auto& p:v.parts)if(p.name.find("wheel")!=string::npos){
            auto m=world.at(p.name);
            double s=m[13]>0?1.:-1.;
            Weapon hub(false);hub.uvLength=.15;
            hub.loft({{1240,0,218,218},{1353,0,265,265},{1381,0,264,264},
                {1386,0,247,247},{1384,0,229,229}},DARK,24);
            hub.loft({{1380,0,185,185},{1397,0,159,159},{1401,0,126,126}},GREEN,16);
            hub.loft({{1394,0,91,91},{1411,0,86,86}},METAL,16,0,DARK);
            for(int i=0;i<12;i++){
                double a=pi*i/6;
                hub.ring(1376,1399,207*sin(a),14,METAL,207*cos(a));
            }
            palette.tint(hub);
            for(auto& q:hub.vertices)q=pack({-s*q[1],s*q[0]-m[13],q[2]});
            for(auto& q:hub.normals)q=pack({-s*q[1],s*q[0],q[2]});
            p.append(hub);
        }
    }
    // Скруглённый проём с центром на вертикальной оси стрелка.
    // Соседние обводы получаем смещением каждого радиуса, оставляя центры дуг на месте.
    static Ring hatchLoop(double extra,double z){
        Ring loop;
        for(int quarter=0;quarter<4;quarter++){
            double x=quarter==1||quarter==2?-.167:.167;
            double y=quarter<2?.175:-.175;
            for(int j=0;j<=6;j++){
                double a=(6*quarter+j)*pi/12;
                loop.push_back({gunnerX+x+(.170+extra)*cos(a),y+(.170+extra)*sin(a),z});
            }
        }
        return loop;
    }
    static void cutRoof(Weapon& hull,const Ring& back,const Ring& front){
        Ring lip=hatchLoop(0,2.043);
        Point corners[]={front[6],back[6],back[7],front[7]};
        for(size_t i=0;i<lip.size();i++){
            auto j=(i+1)%lip.size();
            if(i/7==j/7)hull.face({lip[i],corners[i/7],lip[j]},GREEN);
            else hull.face({lip[i],corners[i/7],corners[j/7],lip[j]},GREEN);
        }
    }
    static void gunnerHatch(Weapon& w){
        // Нижняя часть шахты уходит в полутень. Сечение не сужается до самого пола.
        Ring inside=hatchLoop(.048,1.165);
        w.face(inside,BLACK);
        auto band=[&](double extra,double z,int shade){
            Ring next=hatchLoop(extra,z);
            for(size_t i=0;i<inside.size();i++){
                size_t j=(i+1)%inside.size();
                w.face({inside[i],next[i],next[j],inside[j]},shade);
            }
            inside=std::move(next);
        };
        band(.048,1.736,BLACK);
        band(.043,1.825,RUBBER);
        band(.010,1.855,DARK);
        band(.010,1.934,RUBBER);
        band(0,1.947,METAL);
        band(0,2.011,DARK);
        band(0,2.021,BLACK);
        band(0,2.057,METAL);
        band(.006,2.062,EDGE);
        band(.014,2.062,METAL);
        band(.018,2.050,DARK);
        band(.035,2.049,GREEN);
        band(.040,2.041,DARK);
        for(double s:{-1.,1.}){
            w.bar(578,606,1678,14,174,DARK,s*360);
            w.bar(973,1001,1678,14,174,DARK,s*360);
            w.bar(626,954,1923,9,13,DARK,s*352);
            w.bar(639,941,1921,7,5,METAL,s*342);
            for(double x:{657.,903.})w.bar(x,x+20,2053,9,4,METAL,s*371);
        }
        // Крышка откинута за спину стрелка и проходит над неподвижным погоном.
        // Её обратная сторона с рамкой и ручкой видна сверху.
        Weapon lid(false);lid.uvLength=.15;
        vector<Ring> plate;
        for(auto row:vector<Pair>{{.012,-.018},{.023,-.010},{.023,.008},{.015,.016}}){
            auto outline=hatchLoop(row[0],row[1]);
            for(auto& q:outline)q[0]-=gunnerX+.360;
            plate.push_back(outline);
        }
        lid.join(plate,DARK,GREEN,GREEN);
        for(double edge:{-.012,-.042}){
            auto a=hatchLoop(edge,.016),b=hatchLoop(edge,.026);
            for(auto& loop:{&a,&b})for(auto& q:*loop)q[0]-=gunnerX+.360;
            for(size_t i=0;i<a.size();i++){
                auto j=(i+1)%a.size();
                if(edge==-.012)lid.face({a[i],a[j],b[j],b[i]},DARK);
                else lid.face({a[i],b[i],b[j],a[j]},DARK);
            }
        }
        auto outer=hatchLoop(-.012,.026),inner=hatchLoop(-.042,.026);
        for(auto& loop:{&outer,&inner})for(auto& q:*loop)q[0]-=gunnerX+.360;
        for(size_t i=0;i<outer.size();i++){
            auto j=(i+1)%outer.size();
            lid.face({inner[i],outer[i],outer[j],inner[j]},METAL);
        }
        for(double s:{-1.,1.}){
            lid.bar(-554,-161,22,11,7,DARK,s*201);
            lid.bar(-561,-517,24,17,10,DARK,s*92);
            lid.bar(-551,-529,47,10,23,METAL,s*92);
            lid.bar(-154,11,29,25,13,DARK,s*152);
            for(double x:{-130.,-68.})lid.bar(x,x+14,43,9,4,METAL,s*152);
        }
        lid.bar(-551,-529,68,101,10,BLACK);
        lid.bar(-395,-300,27,42,12,DARK);
        lid.bar(-364,-342,45,97,9,METAL);
        double a=pi/9;
        auto tilt=[&](V v){return V{float(v[0]*cos(a)+v[2]*sin(a)),v[1],float(v[2]*cos(a)-v[0]*sin(a))};};
        for(auto v:lid.vertices)w.vertices.push_back(pack(unpack(tilt(v))+Point{.395,0,2.086}));
        for(auto n:lid.normals)w.normals.push_back(tilt(n));
        auto start=w.uv.size();
        w.uv.insert(w.uv.end(),lid.uv.begin(),lid.uv.end());
        for(auto f:lid.faces){
            for(auto& i:f)i=H(i+start);
            w.faces.push_back(f);
        }
        // Две оси шарниров, наружные проушины и центральная втулка.
        for(double s:{-1.,1.}){
            for(double off:{-47.,47.})w.bar(371,424,2068,14,28,DARK,s*152+off);
            for(int j=0;j<4;j++){
                double half=j==0?68:j==1?29:14;
                double y=s*.152+(j>=2?(j==2?.048:-.048):0);
                double r=j==0?.014:j==1?.032:.029;
                vector<Ring> pin;
                for(double d:{-.001*half,.001*half}){
                    Ring arc;
                    for(int k=0;k<12;k++)arc.push_back({.395+r*cos(k*pi/6),y+d,2.086-r*sin(k*pi/6)});
                    pin.push_back(arc);
                }
                w.join(pin,j==0?EDGE:j==1?METAL:DARK,-1,-1);
            }
        }
    }
    static void carrier(Vehicle& v,const Palette& palette){
        auto& body=v.at("korpus");
        // Профиль снят с чертежа с шагом 3,19 мм/пиксель. Полка огибает
        // переднюю ось, нос клиновидный, на корме короткий излом моторного отсека.
        body.clear();
        carrierFrames(v);
        hubs(v,palette);
        Weapon hull(false);hull.uvLength=.008;
        vector<Ring> sections;
        for(auto row:vector<array<double,9>>{
            // X, полуширина и высота днища, наружная кромка и высота полки,
            // полуширина и высота крыши, стенка днища, основание наклонного борта.
            {-3410,564,748,891,1251,881,1525,880,888},
            {-3157,564,516,1260,1251,864,1650,942,1064},
            {-2880,564,516,1320,1251,843,1778,942,1132},
            {-2395,564,516,1410,1251,818,1984,942,1256},
            {-1840,564,516,1410,1251,802,2026,942,1256},
            { -580,564,516,1410,1251,802,2043,942,1256},
            { 2086,564,516,1410,1251,802,2043,942,1256},
            { 2186,564,516,1395,1228,802,2043,942,1256},
            { 2678,565,516,1281,1074,797,1680,946,1248},
            { 2851,560,656,1150,1153,794,1560,935,1142},
            { 3509,435,1286,572,1414,513,1482,536,557},
            { 3588,410,1435,498,1454,494,1474,467,496}}){
            auto [x,a,b,c,d,e,f,h,g]=row;
            double skirt=min(68.,(f-d)*.31);
            Ring ring;
            for(auto yz:vector<Pair>{{a,b},{h,b+.22*(d-b)},{h,d-8},{c,d},{c,d+skirt},{g,d+skirt},{e,f},
                                     {-e,f},{-g,d+skirt},{-c,d+skirt},{-c,d},{-h,d-8},{-h,b+.22*(d-b)},{-a,b}})
                ring.push_back({x*.001,yz[0]*.001,yz[1]*.001});
            sections.push_back(ring);
        }
        for(size_t j=1;j<sections.size();j++)for(int k=0;k<14;k++){
            if(k==6&&sections[j-1][6][0]<gunnerX&&sections[j][6][0]>gunnerX){
                cutRoof(hull,sections[j-1],sections[j]);
                continue;
            }
            int l=(k+1)%14;
            hull.face({sections[j-1][k],sections[j-1][l],sections[j][l],sections[j][k]},GREEN);
        }
        for(bool nose:{false,true}){
            auto& a=nose?sections.back():sections.front();
            for(int i:{0,1,2,3,5}){
                Ring plate{a[i],a[i+1],a[12-i],a[13-i]};
                if(!nose)reverse(plate.begin(),plate.end());
                hull.face(plate,GREEN);
            }
        }
        for(size_t j=0;j<hull.uv.size();j++){
            auto [x,y,z]=hull.vertices[j];
            auto n=hull.normals[j];
            hull.uv[j]={float(.658+.086*x),float(.49+.219*y-.29*(z-1.31))};
            if(abs(n[0])>.74)hull.uv[j]={float(.67+.184*y),float(.52-.37*(z-1.16))};
            if(abs(n[1])>.43)hull.uv[j][1]=float(.53-.54*(z-1.37));
        }
        body.append(hull);
        for(auto& part:v.parts)if(part.name=="cap01"||part.name=="cap02"){
            // У ПА нет нижних бортовых дверей. Сохраняем служебные узлы как планки днища.
            part.clear();
            Weapon sill(false);sill.bar(-320,335,104,161,29,DARK);
            palette.tint(sill);part.append(sill);
        }
        Weapon w(false);w.uvLength=.01;
        gunnerHatch(w);
        // Неподвижная направляющая на корпусе. Сверху остаётся зазор под патронной коробкой.
        auto rail=[&](double halfWidth,double z,int shade){
            for(int j=0;j<48;j++){
                double a=pi*j/24,b=pi*(j+1)/24;
                vector<Ring> section;
                auto point=[](double t,double r,double h)->Point{
                    return {gunnerX+r*cos(t),r*sin(t),h};
                };
                for(double h:{2.037,z})section.push_back({
                    point(a,mountRadius-halfWidth,h),point(a,mountRadius+halfWidth,h),
                    point(b,mountRadius+halfWidth,h),point(b,mountRadius-halfWidth,h)});
                w.join(section,shade,-1,-1);
            }
        };
        rail(.045,2.052,DARK);
        rail(.019,2.054,METAL);
        w.bar(-1462,-609,2034,341,16,DARK,389);
        w.bar(-1436,-631,2045,320,18,GREEN,389);
        w.bar(-1234,-1068,2086,13,9,METAL,633);
        for(double x:{-1230.,-1088.})w.bar(x,x+18,2072,13,18,DARK,633);
        w.bar(-2150,-560,2039,7,9,DARK,0,-13);
        w.bar(-550,-537,2040,791,7,METAL);
        // Волноотбойник и тяги снаружи носовой брони.
        w.bar(3148,3511,862,704,28,DARK,0,292);
        w.bar(3182,3537,861,682,18,GREEN,0,287);
        for(int j=0;j<3;j++)w.bar(3226+119*j,3245+119*j,864+97*j,684,15,METAL);
        for(double y:{-338.,0.,338.})w.bar(3215,3506,865,8,11,DARK,y,235);
        w.bar(3120,3451,1547,190,16,DARK,0,-39);
        w.bar(3138,3435,1565,177,7,GREEN,0,-35);
        w.bar(3442,3528,1513,131,23,METAL);
        for(double s:{-1.,1.}){
            w.bar(3492,3597,1134,20,19,DARK,s*607,318);
            w.bar(3158,3380,875,23,14,DARK,s*608,340);
            w.bar(3340,3547,1112,30,17,METAL,s*607,124);
            w.bar(3590,3608,1420,44,40,DARK,s*496);
            w.bar(3485,3601,1431,76,15,GREEN,s*551);
            // Верхние люки имеют прямую переднюю кромку с петлями.
            for(int i=0;i<2;i++){
                vector<Ring> rings;
                for(double z:{2.042+i*.018,2.06+i*.018}){
                    Ring a;
                    double r=.354-.022*i;
                    for(int j=0;j<=16;j++){
                        double t=(1+j/8.)*pi/2;
                        a.push_back({1.854+r*cos(t),s*.409+r*sin(t),z});
                    }
                    a.push_back({1.986-i*.022,s*.409-r,z});
                    a.push_back({2.019-i*.022,s*.409-r+.041,z});
                    a.push_back({2.019-i*.022,s*.409+r-.041,z});
                    a.push_back({1.986-i*.022,s*.409+r,z});
                    rings.push_back(a);
                }
                w.join(rings,i?GREEN:BLACK,-1,-1);
            }
            for(double y:{-222.,222.}){
                w.bar(1978,2060,2080,39,19,DARK,s*409+y);
                w.bar(1995,2030,2100,45,11,METAL,s*409+y);
            }
            w.bar(2080,2206,2073,104,35,DARK,409*s);
            w.bar(2175,2210,2079,96,17,BLACK,409*s);
            // Стёкла с обрамлением, дворники, кронштейны крышек, две фары с каждой стороны.
            w.bar(2372,2668,1912,274,19,BLACK,s*405,-215);
            w.bar(2395,2645,1918,242,14,RUBBER,s*405,-182);
            w.bar(2357,2709,1931,277,19,DARK,s*405,-4);
            w.bar(2361,2702,1950,270,8,GREEN,s*405,-3);
            w.bar(2397,2686,1934,97,9,METAL,s*405,-3);
            w.bar(2384,2670,1903,9,10,METAL,s*634,-12);
            w.bar(2643,2681,1739,11,94,DARK,s*641);
            w.bar(2752,2868,1631,24,16,METAL,s*442,-65);
            w.bar(2666,2791,1707,9,13,DARK,s*442,-83);
            w.bar(2458,2594,1698,32,115,DARK,s*887);
            w.bar(2501,2607,1777,62,18,DARK,s*877);
            w.bar(2808,3011,1452,19,15,METAL,s*887,108);
            w.bar(2909,2966,1466,18,89,DARK,s*887);
            w.bar(2678,2736,1625,16,111,DARK,s*887);
            for(double t:{0.,1.}){
                double x=t?2834:3070,z=t?1812:1600;
                w.bar(x-147,x-109,z-98,13,108,DARK,888*s);
                w.loft({{x-164,z,39,39},{x-105,z,82,82},{x-39,z,95,95},{x,z,95,95}},DARK,16,885*s);
                w.loft({{x-13,z,102,102},{x+5,z,102,102}},METAL,16,885*s);
                w.loft({{x+4,z,87,87},{x+9,z,88,88}},BLACK,16,885*s,EDGE);
                for(double d:{-1.,1.})w.bar(x+7,x+16,z+19*d,90,6,DARK,885*s);
            }
            w.bar(2505,2734,1786,28,21,DARK,889*s,-12);
            w.bar(2180,2408,1691,38,19,DARK,s*1004,-21);
            w.ring(2666,2770,1530,42,RUBBER,s*1042);
            w.ring(2768,2784,1530,36,KHAKI,s*1042);
            w.bar(2897,3053,1558,249,21,DARK,s*425,-18);
            w.bar(2922,3033,1577,219,10,GREEN,s*425,-15);
            // Прямые бортовые полки, вторая кромка под наклонным листом.
            w.bar(-2393,2086,1287,13,34,GREEN,s*1404);
            w.bar(-2392,2086,1316,79,8,METAL,s*1337);
            w.bar(-2288,2067,1327,17,7,DARK,s*1253);
            w.bar(-1802,2070,2026,16,9,METAL,s*805,16);
            w.bar(2144,2429,1766,26,38,METAL,s*975);
            w.bar(2152,2401,1766,17,23,BLACK,s*995);
            // Приводим детали с бокового вида к наклонной плоскости борта.
            auto side=[&](Weapon& panel){
                for(auto& q:panel.vertices){
                    auto [x,y,z]=q;
                    q=pack({x,s*(1.256-(z-1.319)*.628)+.847*y,z+.532*y*s});
                }
                for(auto& n:panel.normals){
                    auto [x,y,z]=n;
                    n=pack(unit({x,.847*y-.532*s*z,.532*s*y+.847*z}));
                }
                palette.tint(panel);body.append(panel);
            };
            Weapon panel(false);panel.uvLength=.06;
            panel.bar(-2186,-1856,1714,16,194,DARK,s*8);
            panel.bar(-2171,-1871,1714,19,178,GREEN,s*18);
            for(double z:{1591.,1820.})panel.bar(-2227,-2132,z,15,28,METAL,s*39);
            panel.bar(-1912,-1812,1703,16,14,BLACK,s*39);
            for(auto row:vector<array<double,3>>{{-1787,-1296,1981},{435,934,1981},{1430,1905,1981},
                    {-1661,-1027,1582},{411,1034,1582},{1315,1933,1582}}){
                auto [a,b,z]=row;
                panel.bar(a+29,b-29,z,11,11,METAL,s*61);
                panel.bar(a,a+37,z-48,11,11,METAL,s*55,47);
                panel.bar(b-37,b,z,11,11,METAL,s*55,-47);
                for(double x:{a,b})panel.bar(x-12,x+12,z-48,36,13,DARK,s*26);
            }
            for(double x:{-276.,384.,985.}){
                for(int j:{0,1,2}){
                    vector<Ring> rings;
                    for(double t:{-.005,.009}){
                        Ring r;
                        for(int i=0;i<16;i++){
                            double a=i*pi/8,rad=j==0?.104:j==1?.094:.079;
                            double u=cos(a);
                            r.push_back({x*.001+rad*u*(u>0?1.18:.81),s*(t+.012*j),1.799+rad*sin(a)*(1-u*.32)});
                        }
                        if(s>0)reverse(r.begin(),r.end());
                        rings.push_back(r);
                    }
                    panel.join(rings,j==0?BLACK:j==1?METAL:GREEN,-1,-1);
                }
                panel.ring(x+63,x+91,1797,13,DARK,s*31);
            }
            for(int j=0;j<12;j++){
                double x=-740+j*80;
                panel.bar(x,x+81,1514-42*sin(pi*j/12),10,10,DARK,26*s,42*(sin(pi*j/12)-sin(pi*(j+1)/12)));
            }
            for(double x:{-748.,206.})panel.bar(x-17,x+17,1558,28,69,METAL,s*27);
            side(panel);
            // Ступени стянуты книзу. Рычаги подвески соединяют колёса с корпусом.
            for(double x:{-1536.,-57.,1425.}){
                w.bar(x-64,x+64,912,14,11,METAL,s*1390);
                w.bar(x-187,x-64,1256,14,11,METAL,s*1390,-344);
                w.bar(x+64,x+187,912,14,11,METAL,s*1390,344);
            }
            for(double x:{-2228.,-852.,742.,2116.}){
                w.bar(x-92,x+92,664,152,54,DARK,s*969);
                w.bar(x-48,x+49,872,49,294,RUBBER,s*1012);
            }
            // Глушители идут под углом к корме. На кожухах поперечные рёбра.
            w.bar(-2712,-2226,1752,42,37,DARK,s*1037,236);
            w.bar(-2250,-2190,1984,121,28,METAL,s*920);
            w.bar(-2340,-2180,1990,36,51,GREEN,s*813);
            w.bar(-3020,-2558,1517,91,95,DARK,s*1009,295);
            w.bar(-3010,-2551,1530,93,76,METAL,s*1013,292);
            for(int j=0;j<6;j++){
                double x=-2993+j*74;
                w.bar(x,x+17,1531+j*47,101,92,DARK,s*1013,11);
                w.bar(x+20,x+67,1499+j*47,9,14,BLACK,s*1108,30);
            }
            w.bar(-3212,-2939,1267,47,38,DARK,s*1027,279);
            w.bar(-2934,-2867,1471,69,142,DARK,s*1000);
            w.bar(-2664,-2579,1670,71,81,DARK,s*1007);
            w.bar(-3310,-3178,1260,48,42,BLACK,s*1027,48);
            // Решётки моторного отсека, два люка доступа, направляющие.
            w.bar(-3371,-2630,1554,319,19,BLACK,s*333,355);
            for(int j=0;j<16;j++){
                double x=-3343+j*43;
                w.bar(x,x+24,1587+j*20.8,315,14,METAL,s*333,8);
            }
            for(double y:{66.,302.,608.})w.bar(-3361,-2642,1591,14,14,GREEN,s*y,347);
            w.bar(-2529,-2226,1956,369,13,DARK,s*393,57);
            w.bar(-2198,-1777,1994,357,16,DARK,s*395,26);
            w.bar(-2177,-1802,2007,341,13,GREEN,s*395,24);
            for(double y:{171.,624.})w.bar(-2222,-2142,2028,40,17,METAL,s*y);
            w.bar(-3510,-3158,972,186,25,DARK,s*1056);
            w.bar(-3492,-3183,1101,182,132,GREEN,s*1056);
            w.bar(-3511,-3484,1096,179,128,METAL,s*1056);
            w.bar(-3495,-3377,1180,437,125,GREEN,s*698);
            w.ring(-3478,-3377,1450,55,BLACK,s*785);
            w.ring(-3491,-3471,1450,38,KHAKI,s*785);
        }
        // Круглая заслонка водомёта и обрамление кормового листа.
        w.loft({{-3608,1077,324,324},{-3538,1077,347,347},{-3392,1077,347,347}},DARK,24,0,-1,GREEN);
        w.bar(-3610,-3591,1077,12,311,METAL);
        w.bar(-3596,-3530,1393,93,19,METAL);
        w.bar(-3596,-3530,774,93,19,METAL);
        w.bar(-3442,-3362,1468,789,13,GREEN);
        palette.tint(w);body.append(w);
        // СГМБ на открытой вертлюжной установке перед прямоугольным люком.
        // Вид спереди и слева, схема крепления — btvt.info/1inservice/btr-60.htm, илл. 7–10.
        auto& base=v.at("bashnya");base.clear();
        Weapon collar(false);collar.uvLength=.25;
        collar.bar(-105,70,12,77,18,DARK);
        collar.bar(-58,45,79,56,60,METAL);
        collar.bar(-85,59,124,81,18,BLACK);
        for(double s:{-1.,1.}){
            collar.bar(-65,31,158,17,58,GREEN,s*64);
            collar.bar(-166,-15,14,15,12,METAL,s*63,106);
        }
        moveGun(collar,{mountRadius,0,0});
        palette.tint(collar);base.append(collar);
        auto& aux=v.at("turret02");aux.clear();
        Weapon hinge(false);hinge.bar(-28,25,0,20,24,DARK);
        palette.tint(hinge);aux.append(hinge);
        auto& main=v.at("turret01");main.clear();
        Weapon gun(false);gun.uvLength=.29;
        // Коробка, пара вертикальных рукояток и рамочный прицел.
        gun.bar(-339,112,-6,39,49,DARK);
        gun.bar(-360,-324,-16,75,31,BLACK);
        gun.bar(-414,-350,-8,57,12,METAL);
        for(double y:{-65.,65.}){
            gun.bar(-419,-390,-12,16,69,RUBBER,y);
            gun.bar(-423,-387,53,18,7,METAL,y);
            gun.bar(-423,-387,-79,18,7,METAL,y);
        }
        gun.bar(-315,69,46,41,9,BLACK);
        gun.bar(-288,-109,58,27,6,METAL);
        for(double y:{-15.,15.})gun.bar(-285,-273,90,4,36,METAL,y);
        gun.bar(-286,-272,125,18,6,DARK);
        gun.bar(-182,-127,11,7,23,BLACK,-42);
        gun.bar(-307,98,-42,5,8,BLACK,-41);
        gun.bar(-82,114,-63,56,11,METAL);
        gun.bar(-34,28,-48,91,16,DARK);
        gun.bar(-66,178,-76,22,8,GREEN);
        // Патронная коробка справа, рёбра жёсткости и дуга подачи.
        gun.bar(-186,59,-89,67,113,GREEN,-147);
        gun.bar(-190,64,23,71,12,DARK,-147);
        gun.bar(-197,70,-201,69,9,DARK,-147);
        for(double z:{-145.,-87.,-28.})gun.bar(-167,45,z,6,6,METAL,-214);
        gun.bar(-122,28,21,66,21,BLACK,-79);
        for(int j=0;j<9;j++)gun.bar(-112+j*15,-103+j*15,49,59,7,KHAKI,-83);
        gun.bar(-145,20,58,59,6,GREEN,-92);
        gun.bar(-140,17,39,7,22,GREEN,-148);
        // Конический переход, газовая трубка, высокий намушник и пламегаситель.
        gun.loft({{95,0,34,34},{151,0,28,28},{224,0,21,21},{498,0,16,16},{614,0,14,14}},METAL,12);
        gun.ring(113,325,-41,15,BLACK);
        gun.ring(278,351,-41,20,METAL);
        gun.bar(286,316,-16,16,28,DARK);
        gun.ring(280,316,0,28,BLACK);
        gun.bar(126,199,22,10,9,DARK,0,46);
        gun.bar(168,289,69,14,13,RUBBER);
        gun.ring(523,553,0,24,DARK);
        gun.bar(525,546,34,9,29,BLACK);
        gun.ring(521,548,62,18,DARK);
        gun.ring(601,618,0,19,BLACK);
        gun.loft({{612,0,16,16},{677,0,27,27},{683,0,28,28}},DARK,12,0,BLACK);
        moveGun(gun,{0,0,.033});
        palette.tint(gun);main.append(gun);
    }
    // Координаты центров суставов в исходной позе получаем из обратных матриц привязки.
    // Два узла man и два dead_man участвуют в штатной смене состояния машины.
    void passenger(Part& p,bool driver,bool dead){
        auto b=read(basis/"animations/new/skin"/(driver?"us_tank_crew_01.mld":"us_tank_crew_04.mld"));
        Skin s(b,get(b,4)==1);
        require(!reflected(b)&&b.find("people\\us_tank_crew.tga")!=string::npos,"Land Rover crew");
        auto tr=entries<Mat>(b,"LBOM");
        map<string,int> bone;
        vector<Point> bind(tr.size()),goal(tr.size()),axis(tr.size());
        vector<double> ratio(tr.size(),1);
        auto forward=[](Point a){return Point{-a[1],a[0],a[2]};};
        for(size_t j=0;j<tr.size();j++){
            auto m=tr[j];Point center{};
            for(int i=0;i<3;i++)center[i]=-(m[12]*m[4*i]+m[13]*m[4*i+1]+m[14]*m[4*i+2]);
            bind[j]=forward(center);
            bone[label(b,get(b,find(b,"LCBN")+20+4*j)).substr(6)]=int(j);
        }
        auto cross=[](Point a,Point b)->Point{
            return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
        };
        auto rot=[&](int i,Point q){
            auto t=cross(axis[i],q);
            return q+t+cross(axis[i],t)*ratio[i];
        };
        auto align=[&](int i,Point a,Point b){
            a=unit(a);b=unit(b);axis[i]=cross(a,b);
            ratio[i]=1./(1.+a[0]*b[0]+a[1]*b[1]+a[2]*b[2]);
        };
        int pelvis=bone.at("Pelvis"),spine=bone.at("Spine");
        Point seat=driver?Point{.138,.46,1.015}:Point{-.635,0,1.91};
        double size=driver?.94:.97;
        align(spine,{0,0,1},dead?(driver?Point{.2,.56,.67}:Point{.68,-.12,.29}):Point{driver?-.08:.105,0,1});
        for(size_t i=0;i<tr.size();i++){
            if(int(i)!=pelvis){axis[i]=axis[spine];ratio[i]=ratio[spine];}
            goal[i]=seat+rot(int(i),bind[i]-bind[pelvis])*size;
        }
        if(dead)align(bone.at("Head"),{0,0,1},{.86,.13,-.1});
        for(double sign:{-1.,1.}){
            string side=sign<0?"R_":"L_";
            int thigh=bone.at(side+"Thigh"),calf=bone.at(side+"Calf"),foot=bone.at(side+"Foot"),toe=bone.at(side+"Toe0");
            auto link=[&](int i,int j,Point end){
                goal[j]=end;
                align(i,bind[j]-bind[i],goal[j]-goal[i]);
            };
            goal[thigh]=seat+(bind[thigh]-bind[pelvis])*size;
            link(thigh,calf,seat+(driver?Point{.365,.143*sign,.051}:Point{.055,.148*sign,-.383}));
            link(calf,foot,seat+(driver?Point{.523,.14*sign,-.286}:Point{-.072,.154*sign,-.762}));
            axis[foot]=axis[toe]={};goal[toe]=goal[foot]+(bind[toe]-bind[foot])*size;
            int arm=bone.at(side+"UpperArm"),elbow=bone.at(side+"Forearm"),hand=bone.at(side+"Hand");
            Point mid=driver?Point{.285,.46+sign*.253,1.271}:Point{-.494,sign*.256,2.185};
            Point wrist=driver?Point{.565,.46+sign*.133,1.337}:Point{-.304,sign*.083,2.199};
            if(dead){
                mid=goal[arm]+Point{driver?.135:-.065,.08*sign,-.212};
                wrist=mid+Point{.18,.026*sign,driver?.06:-.132};
            }
            link(arm,elbow,mid);link(elbow,hand,wrist);
            align(hand,bind[hand]-bind[elbow],{1,-.28*sign,dead?-.58:.13});
        }
        p.clear();
        p.faces=s.faces;p.uv=s.uv;p.material.assign(s.faces.size(),1);
        for(size_t k=0;k<s.p.size();k++){
            Point q{},n{};
            for(int j=0;j<4;j++)if(auto w=s.weights[k][j];w>0){
                int i=s.bones[k][j];
                q=q+(goal[i]+rot(i,forward(unpack(s.p[k]))-bind[i])*size)*w;
                n=n+rot(i,forward(unpack(s.n[k])))*w;
            }
            p.p.push_back(pack(q));p.n.push_back(pack(unit(n)));
        }
    }
    #include "condor.h"
    void rover(){
        string path="models/vehicles/car_landrover110";
        auto b=original(path+".mld");
        Vehicle v(b);
        require(v.encode()==b&&paint(v).at(1)=="people/us_infantry_01_high","Land Rover donor");
        swapString(v.src,"people\\us_infantry_01_high.tga","people\\us_tank_crew_______.tga");
        require(read(basis/"textures/people/us_tank_crew.dds")==read(basis/"textures/people/us_tank_crew_______.dds"),"crew texture");
        for(bool dead:{false,true})for(bool driver:{false,true})
            passenger(v.at(string(dead?"dead_man":"man")+(driver?"01":"02")),driver,dead);
        auto out=v.encode();
        require(Vehicle(out).encode()==out,"Land Rover round trip");
        emit(path+".mld",out);
        string file="materials/"+path+".mats";
        auto mat=original(file);
        for(size_t p=0;(p=mat.find("us_infantry_01_high",p))!=string::npos;)
            mat.replace(p,19,"us_tank_crew_______");
        emit(file,mat);
    }
    void variant(string id,string donor){
        cout<<id<<endl;
        string folder="scripts/lboxes/models/vehicles/";
        auto boxes=original(folder+donor+".lbox");
        bool btr=id=="car_btr60",wood=id=="car_hummer_woodland";
        if(btr){
            auto relocate=[&](string from,string to){boxes.replace(find(boxes,from),from.size(),to);};
            relocate("2.54183 0.0184436 2.09023","2.096 0 2.265");
            relocate("-3.76938 -1.24908 1.56447","-3.31 -1.027 1.26");
            relocate("-3.77218 1.27859 1.55152","-3.31 1.027 1.26");
            if(boxes.back()!='\n')boxes+="\r\n";
            boxes+="korpus.bashnya.man01\tman\tman\t0.79 0 1.18\t0 0 0 1\t1 1 1\t\t\t\r\n";
            auto wreck=original(folder+donor+"_burn.lbox");
            string oldSight="2.54538 0.0184436 2.08142";
            wreck.replace(find(wreck,oldSight),oldSight.size(),"2.096 0 2.265");
            emit(folder+id+"_burn.lbox",wreck);
        }
        Point muzzle{};
        istringstream line(boxes.substr(find(boxes,"korpus.bashnya.turret01.sight01")));
        string key,kind,type;
        require(bool(line>>key>>kind>>type>>muzzle[0]>>muzzle[1]>>muzzle[2]),"sight01");
        emit(folder+id+".lbox",boxes);
        for(bool burned:{false,true}){
            string suffix=burned?"_burn.mld":".mld";
            auto base=original("models/vehicles/"+donor+suffix);
            Vehicle v(base);
            require(v.encode()==base,"stock round trip "+donor+suffix);
            auto texture="textures/"+paint(v)[0]+".dds";
            if(wood&&!burned){
                auto dds=repaint(original(texture),false,false);
                texture="textures/vehicle/wto_wood01.dds";
                emit(texture,dds);
                swapString(v.src,"vehicle\\car_hummer.tga","vehicle\\wto_wood01.tga");
            }
            if(btr){
                auto dds=repaint(original(texture),true,burned);
                string path=burned?"car_btr60_burn":"car_btr60";
                swapString(v.src,paint(v)[0].substr(8)+".tga",path+".tga");
                texture="textures/vehicle/"+path+".dds";
                emit(texture,dds);
                // Нейтральная окраска без зелёной маски материала БТР-70.
                string material=burned?"car_btr70":"car_btr70c";
                emit("materials/models/vehicles/"+path+".mats",
                     material+" simple/tex_only\r\nTexture = vehicle/"+path+"\r\n.\r\n");
            }
            Palette palette(outputs.count(texture)?outputs.at(texture):original(texture),burned);
            if(btr)for(int i=0;i<8;i++)palette.colors[i]={(i*20+10)/512.f,24/512.f};
            if(btr||!burned)
                for(auto& part:v.parts)if(part.name.find("wheel")!=string::npos)tire(part,btr,id.find("m113")!=string::npos);
            if(wood)flatBack(v.at("korpus"),palette,burned);
            if(btr)carrier(v,palette);
            else mount(v,burned,palette,muzzle,wood);
            auto bytes=v.encode();
            Vehicle check(bytes);
            require(check.encode()==bytes,"generated round trip");
            if(!burned){
                auto world=locations(check);
                double distance=1e6;
                for(auto& q:check.at("turret01").p)distance=min(distance,norm(worldPoint(world.at("turret01"),q)-muzzle));
                require(distance<.057,id+" sight gap "+to_string(distance));
            }
            emit("models/vehicles/"+id+suffix,bytes);
        }
    }
    void sheet(const fs::path& path,vector<pair<string,wstring>> rows){
        int height=432;
        Bitmap page(1620,int(rows.size())*height);
        Graphics g(&page);
        g.Clear(Color(237,241,243));
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Gdiplus::Font font(L"Segoe UI",24,FontStyleBold,UnitPixel);
        SolidBrush ink(Color(38,52,58)),strip(Color(220,228,231));
        int top=0;
        for(auto& row:rows){
            bool detail=row.first=="M134";
            bool people=row.first=="crew",reverse=row.first=="rear"||row.first=="condor_rear",sgmb=row.first=="sgmb";
            bool hatch=row.first=="hatch";
            string id=detail?"car_hummer_m134":people?"car_landrover110":(reverse||sgmb||hatch)?"car_btr60":row.first;
            if(row.first=="condor_rear"||row.first=="condor_guns"||row.first=="condor_cab")id="car_condor";
            string pathName="models/vehicles/"+id+".mld";
            Vehicle v(fs::exists(basis/pathName)?read(basis/pathName):original(pathName));
            for(auto& p:v.parts)if(p.name=="blade01"||p.name=="blade02"||p.name.find("dead_man")==0)p.clear();
            if(detail)v.parts={v.at("turret01")};
            if(people)v.parts={v.at("man01"),v.at("man02")};
            if(sgmb||row.first=="condor_guns")v.parts={v.at("bashnya"),v.at("turret01"),v.at("turret02")};
            g.FillRectangle(&strip,0,top,1620,48);
            g.DrawString(row.second.c_str(),-1,&font,PointF(26,float(top+6)),&ink);
            if(row.first=="condor_cab"){
                drawGround(g,v,0,top+53,810,374,pi-.83,.18);
                drawGround(g,v,810,top+53,810,374,pi/2,.08);
                top+=height;
                continue;
            }
            if(hatch){
                auto closeup=[&](int left,double angle,double tilt,double scale,double centerX){
                    double offset=centerX*sin(angle),z=1.09;
                    double k=scale/(1-.018*(offset*cos(tilt)+z*sin(tilt)));
                    CardCamera camera{angle,tilt,0,405-k*centerX*cos(angle),
                        187+k*(z*cos(tilt)-offset*sin(tilt)),scale,.018};
                    drawGround(g,v,left,top+53,810,374,0,0,.94,nullptr,&camera);
                };
                closeup(0,.15,.68,301,.89);
                closeup(810,pi+.06,1.31,255,.66);
                top+=height;
                continue;
            }
            drawGround(g,v,0,top+53,810,374,reverse?-2.36:sgmb?pi:0,reverse?.41:.03);
            if(id=="car_scud"){
                // Проверочная поза 60° вокруг оси Y направляющей с дочерней ракетой.
                auto& b=v.src;
                bool raised=false;
                for(U f=get(b,44)+8;b.compare(f,8,"FRAMSTRF")==0;f+=92){
                    if(v.labelAt(f+8)!="bashnya")continue;
                    auto m=get<Mat>(b,f+16);
                    Mat tilt={.5f,0,.8660254f,0, 0,1,0,0, -.8660254f,0,.5f,0, 0,0,0,1};
                    put(b,f+16,mul(tilt,m));
                    raised=true;
                }
                require(raised,"SCUD rail");
            }
            drawGround(g,v,810,top+53,810,374,detail?1.12:reverse?-.25:people?1.04:.84,reverse?1.24:.36);
            top+=height;
        }
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        require(page.Save(path.c_str(),&png,nullptr)==Ok,"preview write");
    }
    void preview(const fs::path& dir){
        fs::create_directories(dir);
        GdiplusStartupInput input;
        ULONG_PTR token;
        require(GdiplusStartup(&token,&input,nullptr)==Ok,"GDI+");
        sheet(dir/"condor.png",{{"car_condor",L"Condor 4×4   /   Могадишо"},
            {"condor_cab",L"Рубка водителя и лобовой щит"},
            {"condor_rear",L"Корма и крыша"},{"condor_guns",L"Башня и пулемёты"},
            {"car_condor_burn",L"Остов"}});
        sheet(dir/"hmmwv_woodland_btr60.png",{{"car_hummer_woodland",L"HMMWV Woodland   /   M240"},
            {"car_btr60",L"БТР-60ПА   /   СГМБ 7,62 мм"},{"rear",L"БТР-60ПА   /   Корма и крыша"},
            {"hatch",L"БТР-60ПА   /   Люк стрелка и погон"},{"sgmb",L"СГМБ   /   Открытая установка"}});
        for(string root:{"car_hummer_m134","tank_m113_m134"}){
            wstring title=root[0]=='c'?L"HMMWV":L"M113";
            vector<pair<string,wstring>> rows={{root,title+L"   /   M134"},
                {root+"_arm",title+L"   /   M134    ·    Броня I"},{root+"_arm2",title+L"   /   M134    ·    Броня II"}};
            if(root[0]=='c')rows.push_back({"M134",L"M134 Minigun   /   Турель HMMWV"});
            sheet(dir/(root+".png"),rows);
        }
        sheet(dir/"scud.png",{{"car_scud",L"СКАД   /   Походное положение и проверочный подъём на 60°"},
            {"ammo/wto_scud",L"СКАД   /   Ракета в полёте"}});
        sheet(dir/"allies.png",{{"car_landrover110",L"Land Rover 110"},{"crew",L"Land Rover 110   /   Водитель и стрелок"},
            {"tank_leclerc",L"Leclerc"},{"tank_challenger2",L"Challenger 2"},
            {"tank_warrior",L"Desert Warrior"},{"vertolet_apache_longbow_nurs",L"Apache Longbow"}});
        GdiplusShutdown(token);
    }
    void run(){
        condor();
        rover();
        emit("textures/people/wto_m134_1.dds",read(basis/"textures/people/wto_infantry_metal1.dds"));
        variant("car_hummer_woodland","car_hummer_m240");
        variant("car_btr60","car_btr70");
        for(string root:{"car_hummer_","tank_m113_"})for(string tail:{"","_arm","_arm2"})
            variant(root+"m134"+tail,root+"m240"+tail);
        for(auto& [key,bytes]:outputs){
            if(write)save(basis/key,bytes);
            require(read(basis/key)==bytes,"mismatch "+key);
        }
        cout<<outputs.size()<<" files OK\n";
    }
};
}
int wmain(int argc,wchar_t**argv){
    try{
        mesh::require(argc==4||argc==5,"ground BASIS GAME write|verify [preview_dir]");
        std::wstring action=argv[3];
        mesh::require(action==L"write"||action==L"verify");
        mesh::Ground job{argv[1],argv[2],action==L"write",{}};
        job.run();
        if(argc==5)job.preview(argv[4]);
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
    return 0;
}
