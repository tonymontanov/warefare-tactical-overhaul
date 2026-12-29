#pragma once
#include "weapon_mesh.h"

namespace mesh {
// Локальные оси и координаты сняты с POST до преобразования FRAM.
// Сечения задаются в тысячных долях игровой единицы.
struct Ordnance : Weapon {
    Ordnance():Weapon(false){}
    // Локальная развёртка удерживает даже длинные трубы внутри полосы атласа.
    void panel(Ring points,int tone) {
        auto n=vertices.size();
        Ring reduced=points;
        for(auto& p:reduced)for(double& f:p)f*=.00032;
        face(reduced,tone==GLASS?DARK:tone);
        for(auto p:points) {
            for(int j=0;j<3;j++)vertices[n][j]=float(p[j]*.001);
            if(tone==GLASS)uv[n][1]+=(GLASS-DARK)/8.f;
            ++n;
        }
    }
    void span(P a,P b,double r,double s,int tone,int sides=12,int front=-1,int back=-1) {
        parts.push_back(faces.size());
        P axis=unit(add(b,a,-1)),u=unit(cross(abs(axis[2])<.9?P{0,0,1}:P{1,0,0},axis)),v=cross(axis,u);
        Ring left,right,radial;
        for(int i=0;i<sides;i++){
            double t=6.283185307179586*(i+.5)/sides;
            P d=add(add({},u,cos(t)),v,sin(t));
            radial.push_back(d);
            left.push_back(add(a,d,r));right.push_back(add(b,d,s));
        }
        // Гладкие нормали вдоль обечайки. Кромки торцов остаются резкими.
        P delta=add(b,a,-1);
        double slope=(r-s)/sqrt(delta[0]*delta[0]+delta[1]*delta[1]+delta[2]*delta[2]);
        for(int i=0;i<sides;i++){
            int k=(i+1)%sides;
            auto n=vertices.size();
            panel({left[i],left[k],right[k],right[i]},tone);
            if(sides>=10)for(int j:{i,k,k,i}){
                auto d=unit(add(radial[j],axis,slope));
                for(int l=0;l<3;l++)normals[n][l]=float(d[l]);
                ++n;
            }
        }
        reverse(left.begin(),left.end());
        panel(left,back<0?tone:back);
        panel(right,front<0?tone:front);
    }
    void rod(P a,P b,double r,int shade,int sides=10){
        span(a,b,r,r,shade,sides);
    }
    // Прямоугольное сечение со скошенными углами, для кожухов и рукояток.
    void caseAt(double x,double end,double y,double z,double w,double h,int tone,double rise=0) {
        parts.push_back(faces.size());
        double r=min(w,h)*.32;
        Ring a,b;
        for(auto [dy,dz]:vector<array<double,2>>{{w,h-r},{w-r,h},{-w+r,h},{-w,h-r},
                                                 {-w,-h+r},{-w+r,-h},{w-r,-h},{w,-h+r}}){
            a.push_back({x,y+dy,z+dz});b.push_back({end,y+dy,z+dz+rise});
        }
        for(int i=0;i<8;i++){
            int k=(i+1)%8;
            panel({a[i],a[k],b[k],b[i]},tone);
        }
        reverse(a.begin(),a.end());panel(a,tone);panel(b,tone);
    }
    void tube(double a,double b,double z,double r,int tone,double y=0,int cap=-1,int rear=-1) {
        span({a,y,z},{b,y,z},r,r,tone,16,cap,rear);
    }
    void edge(double x,double y,double z,double r,double width,int tone=RUBBER){
        tube(x,x+width,z,r,tone,y);
        tube(x+width*.21,x+width*.37,z,r+1.6,DARK,y);
    }
    void optic(double x,double y,double z,double len,double r) {
        tube(x,x+len,z,r*.73,DARK,y);
        tube(x-5,x+len*.22,z,r,BLACK,y,-1,GLASS);
        span({x+len*.61,y,z},{x+len*.83,y,z},r*.76,r*1.14,GREEN);
        tube(x+len*.81,x+len+4,z,1.18*r,RUBBER,y,GLASS);
        caseAt(x+len*.38,x+len*.52,y,z+r*.74,r*.5,r*.41,METAL);
        for(double f:{.05,.14,.86,.93})tube(x+len*f,x+len*f+3,z,f<.5?r+1:1.2*r,DARK,y);
    }
    void grip(double x,double y,double top,double height,double slant) {
        P a{x,y,top},b{x+slant,y,top-height};
        span(a,b,20,17,RUBBER,8);
        for(double f:{.36,.51,.66,.81,.94}) {
            P c=add(a,add(b,a,-1),f);
            rod(c,add(c,{0,0,-4}),22-3*f,DARK,8);
        }
        caseAt(x-25,x+26,y,top,19,10,METAL);
    }
    void guard(double x,double y,double z){
        rod({x-6,y,z},{x+54,y,z-4},4,DARK);
        rod({x+54,y,z-4},{x+62,y,z+32},4,DARK);
        rod({x+29,y,z+41},{x+26,y,z+11},4,BLACK);
    }
    void smaw() {
        tube(-536,695,65,43,GREEN,0,BLACK);
        edge(-550,0,65,64,27);
        tube(-522,-485,65,48,METAL);
        tube(-476,126,65,46,GREEN);
        for(int x:{-471,-432,-128,107,418,665})edge(x,0,65,50,13);
        caseAt(151,286,0,21,21,14,DARK);
        grip(206,0,15,96,-18);guard(201,0,-27);
        grip(359,0,23,105,14);
        caseAt(166,242,43,99,42,12,GREEN);
        caseAt(172,213,83,125,17,28,METAL);
        optic(34,83,162,237,24);
        caseAt(96,143,83,162,29,30,GREEN);
        tube(486,692,65,46,DARK);
        tube(500,659,65,48,GREEN);
        edge(682,0,65,49,14);
        tube(694,696,65,39,BLACK);
    }
    void rpg() {
        tube(-875,679,122,55,GREEN,0,BLACK,BLACK);
        span({-875,0,122},{-693,0,122},66,52,DARK,16);
        edge(-877,0,122,67,13);
        tube(-688,-150,122,56,RUBBER);
        for(int x=-659;x<-174;x+=37)tube(x,x+9,122,57.5,DARK);
        edge(-153,0,122,66,54,METAL);
        edge(-95,0,122,61,16);
        edge(533,0,122,60,27);
        edge(650,0,122,59,31);
        caseAt(-4,306,0,59,15,15,DARK);
        caseAt(90,305,0,40,16,13,GREEN);
        grip(9,0,44,102,-17);guard(6,0,4);
        caseAt(-31,89,44,166,35,17,DARK);
        caseAt(-12,81,73,203,15,29,GREEN);
        optic(-42,73,246,168,21);
        caseAt(567,594,23,181,12,16,DARK);
        for(double y:{15.,31.})rod({577,y,188},{582,y,262},3,DARK);
        caseAt(-780,-651,0,183,16,11,GREEN,-8);
    }
    void law() {
        tube(-492,-220,2,34,DARK);
        edge(-494,0,2,41,17);
        tube(-462,-384,2,37,METAL);
        caseAt(-461,-385,0,53,23,21,GREEN);
        tube(-244,492,2,41,GREEN);
        edge(-245,0,2,43,23);
        edge(469,0,2,43,25);
        tube(491,494,2,33,BLACK);
        for(int x:{-204,-184,-164,331,351,371})tube(x,x+6,2,42.5,GREEN);
        caseAt(-125,473,0,47,10,9,DARK);
        caseAt(-126,87,0,58,14,9,GREEN);
        caseAt(53,91,0,71,11,5,RUBBER);
        for(double y:{-8.,8.}){
            rod({-126,y,51},{-136,y,154},3,DARK,6);
            rod({467,y,48},{469,y,132},2.5,DARK,6);
        }
        caseAt(-142,-130,0,152,11,4,DARK);
        caseAt(465,473,0,129,10,3,DARK);
        caseAt(-237,-197,0,-43,17,11,DARK);
        rod({-218,0,-46},{-252,0,-87},4,DARK);
        rod({-252,0,-87},{-330,0,-31},4,DARK);
    }
    void rotateFrame(double a) {
        for(auto* list:{&vertices,&normals})for(auto& p:*list){
            auto [x,y,z]=p;
            p={float(x*cos(a)-z*sin(a)),y,float(z*cos(a)+x*sin(a))};
        }
    }
    void javelin() {
        // Сам контейнер наклонён в POST, матрица корня единичная.
        tube(-590,644,50,73,GREEN,-64,BLACK);
        for(int x:{-471,-201,167,478,601})edge(x,-64,50,79,20);
        for(int x:{-171,453})tube(x,x+13,50,75,KHAKI,-64);
        span({-621,-64,50},{-584,-64,50},121,146,RUBBER,12,-1,BLACK);
        tube(-583,-491,50,144,DARK,-64);
        span({-495,-64,50},{-471,-64,50},146,104,RUBBER,12);
        edge(-615,-64,50,139,14);
        edge(590,-64,50,105,46,RUBBER);
        tube(635,646,50,81,BLACK,-64);
        caseAt(-205,139,-64,-36,38,19,DARK);
        caseAt(235,432,25,-25,93,56,RUBBER);
        caseAt(249,441,124,-14,72,86,GREEN);
        caseAt(272,412,188,-25,23,52,DARK);
        tube(230,304,6,40,BLACK,123,-1,GLASS);
        tube(419,463,2,53,RUBBER,123,GLASS);
        for(double y:{-151.,146.}){
            caseAt(286,368,y,-84,26,38,GREEN);
            grip(331,y,-112,158,-15);
            caseAt(295,357,y,-265,23,12,DARK);
            caseAt(289,377,y,-40,21,24,METAL);
        }
        caseAt(277,377,-115,-43,65,21,DARK);
        rotateFrame(.158);
    }
    void metis() {
        // Разворот компенсирует наклон базиса FRAM исходной модели.
        tube(-523,661,285,87,GREEN,4,BLACK);
        edge(-530,4,285,97,30);
        edge(636,4,285,97,31);
        for(int x:{-329,-92,115,323,534})tube(x,x+14,285,91,METAL,4);
        for(int x:{-293,297})tube(x,x+17,285,88,KHAKI,4);
        caseAt(-354,436,3,179,49,21,DARK);
        caseAt(-178,366,3,130,61,44,GREEN);
        caseAt(-54,122,3,72,75,47,METAL);
        rod({19,-5,-42},{19,-5,61},69,GREEN,16);
        rod({19,-5,-22},{19,-5,4},79,DARK,16);
        caseAt(18,161,139,110,142,43,GREEN);
        tube(22,409,132,49,DARK,173);
        optic(62,183,135,369,46);
        caseAt(350,472,112,97,61,48,GREEN);
        for(double y:{-101.,107.}){
            rod({-201,y*.4,149},{-311,y,129},17,DARK);
            rod({-309,y,129},{-373,y,162},19,RUBBER);
        }
        for(P foot:{P{-154,-190,-258},P{-154,194,-258},P{465,3,-258}}){
            P root{19,0,-12},mid=add(root,add(foot,root,-1),.59);
            span(root,mid,24,17,GREEN);
            rod(mid,foot,14,METAL);
            rod(add(mid,{0,0,6}),add(mid,{0,0,-10}),21,BLACK);
            rod(add(foot,{0,0,-10}),add(foot,{0,0,7}),35,DARK,8);
        }
        rotateFrame(atan2(.773867,.401168));
    }
    void airDefence(bool igla) {
        double x=igla?-1182:-1212,end=igla?686:795,z=igla?258:261,r=igla?64:57;
        tube(x+23,end-4,z,r,GREEN,0,BLACK);
        edge(x,0,z,igla?82:100,48);
        for(double k:{x+71,-708.,-301.,68.,449.,end-86})
            edge(k,0,z,r+5,18,METAL);
        for(double k:{x+110,end-111})tube(k,k+12,z,r+1,KHAKI);
        caseAt(-272,139,0,z-r,32,14,RUBBER);
        if(igla){
            span({624,0,z},{680,0,z},67,116,DARK,16);
            edge(668,0,z,117,18);
            tube(682,686,z,90,BLACK);
            caseAt(-328,161,0,159,44,55,GREEN);
            caseAt(-362,-51,0,75,40,48,GREEN,22);
            caseAt(-346,-64,0,36,43,12,RUBBER,18);
            for(int i=0;i<5;i++)caseAt(-297+34*i,-280+34*i,0,101,46,19,DARK);
            grip(58,3,102,101,-57);
            guard(43,3,67);
            caseAt(120,248,0,144,35,38,DARK);
            span({210,0,148},{334,0,95},40,34,GREEN);
            rod({315,0,103},{349,0,90},36,BLACK);
            optic(44,58,287,194,20);
            caseAt(87,190,50,267,19,21,DARK);
        } else {
            edge(731,0,z,72,64);
            tube(790,795,z,52,BLACK);
            caseAt(-89,669,0,189,39,42,GREEN);
            caseAt(241,658,0,130,46,50,GREEN);
            caseAt(299,613,0,113,49,22,DARK);
            caseAt(-7,89,-10,146,26,14,DARK);
            grip(30,-15,129,134,-27);guard(24,-15,86);
            rod({291,0,145},{291,0,59},36,DARK,12);
            rod({291,0,69},{291,0,42},39,RUBBER,12);
            caseAt(232,329,72,268,47,38,GREEN);
            optic(184,103,288,319,31);
            // Открытая рамка сохраняет характерный просвет над контейнером.
            for(double f:{274.,625.})rod({f,-24,299},{f,-188,471},8,DARK);
            rod({274,-188,471},{625,-188,471},8,DARK);
            rod({274,-101,380},{625,-101,380},5,METAL);
            caseAt(245,645,-44,306,20,13,DARK);
        }
    }
    void drum() {
        // Один и тот же ресурс у inf_hand_gl и inf_striker.
        tube(-67,323,47,26,METAL,0,BLACK);
        edge(290,0,47,31,34);
        caseAt(-209,7,0,51,29,30,DARK);
        caseAt(-17,68,0,45,33,41,METAL);
        tube(-154,-11,-43,90,DARK);
        for(int j=0;j<12;j++){
            double a=6.283185307179586*j/12;
            tube(-143,-25,-43+74*sin(a),19,RUBBER,74*cos(a));
        }
        edge(-155,0,-43,95,13);edge(-28,0,-43,97,15);
        caseAt(-265,-137,0,12,21,19,DARK,29);
        grip(-257,0,-13,99,-57);
        guard(-263,0,-39);
        caseAt(-187,-143,0,-7,15,23,DARK);
        grip(83,0,21,103,10);
        caseAt(-222,12,0,88,16,8,METAL);
        for(int x:{-176,-35})caseAt(x,x+24,0,103,11,14,BLACK);
        optic(-256,0,124,319,18);
    }
    void mortar() {
        // Опорная плита и обе лапы в исходной плоскости грунта.
        rod({-2,15,-290},{-2,15,-251},325,GREEN,16);
        span({-2,15,-251},{-2,15,-215},318,146,GREEN,16);
        for(int i=0;i<8;i++){
            double a=i*.7853981633974483;
            P d{cos(a),sin(a),0};
            rod(add({-2,15,-219},d,83),add({-2,15,-242},d,296),9,DARK,6);
            P end=add({-2,15,-288},d,236);
            rod(end,add(end,{0,0,-34}),25,DARK,6);
        }
        P base{4,15,-228},muzzle{628,15,1070},d=add(muzzle,base,-1);
        auto at=[&](double k){return add(base,d,k);};
        rod(base,muzzle,49,DARK,16);
        rod(at(.04),at(.91),52,GREEN,16);
        for(double f:{.05,.63,.88,.92})rod(at(f),at(f+.021),65,DARK,16);
        span(at(.977),muzzle,56,55,METAL,16,BLACK);
        P pivot{512,15,376};
        for(double side:{-1.,1.}){
            double y=15+side*373;
            P foot{845,y,-289},knee{673,15+side*191,34};
            rod(pivot,knee,23,GREEN);
            rod(knee,foot,17,METAL);
            rod(add(knee,{0,0,18}),add(knee,{0,0,-25}),27,DARK);
            caseAt(793,887,y,-303,46,11,DARK);
            rod(foot,{845,y,-309},24,BLACK);
        }
        rod({512,-91,376},{512,121,376},34,DARK);
        rod({512,15,348},{463,15,637},25,METAL);
        for(double y:{-59.,89.}) {
            rod({509,y,374},{465,y,634},13,GREEN);
            rod({465,y,634},at(.65),23,DARK);
        }
        rod({401,-140,600},{401,180,600},21,GREEN);
        caseAt(374,454,119,615,78,27,METAL);
        rod({418,179,598},{418,179,734},21,DARK);
        tube(357,454,726,25,GREEN,179,GLASS);
    }
    void rpo() {
        tube(-508,407,124,60,GREEN,-2,BLACK,BLACK);
        edge(-510,-2,124,64,33);edge(373,-2,124,64,36);
        for(int x:{-423,-137,67,326})tube(x,x+17,124,62,DARK,-2);
        for(int x:{-403,302})tube(x,x+10,124,61,KHAKI,-2);
        caseAt(64,213,34,81,28,21,DARK);
        caseAt(-9,92,0,60,21,12,DARK);
        grip(11,0,49,98,-22);guard(7,0,13);
        grip(346,0,71,91,-6);
        caseAt(55,120,51,159,23,39,GREEN);
        caseAt(60,106,52,206,16,11,BLACK);
        caseAt(330,364,42,149,22,12,DARK);
        for(double y:{42.,59.})rod({345,y,147},{349,y,201},4,DARK);
    }
    Bytes build(const string& id,const Bytes& src) {
        if(id=="gl_smaw")smaw();
        else if(id=="rpg29")rpg();
        else if(id=="wto_m72")law();
        else if(id=="javelin")javelin();
        else if(id=="metis")metis();
        else if(id=="igla" || id=="stinger")airDefence(id=="igla");
        else if(id=="gl")drum();
        else if(id=="podnos")mortar();
        else if(id=="rpoa")rpo();
        else throw runtime_error(id);
        U frame=find(src,"FRAM"),anim=get(src,60);
        float duration=get<float>(src,anim+20);
        auto dst=serialize(id,get<V>(src,frame+64),duration);
        // Старые треки содержат абсолютные указатели. Переносим ключи и
        // базис целиком, смещая только ссылки внутри блока ANTR.
        U target=get(dst,60);
        require(dst.size()-target==src.size()-anim,id+" track shape");
        dst.replace(find(dst,"FRAM")+16,64,src,frame+16,64);
        dst.replace(target,src.size()-anim,src,anim,src.size()-anim);
        auto relocate=[&](U pos){
            U p=get(src,anim+pos);
            if(p==0xffffffffu)return;
            require(p>=anim && p<src.size());
            expect(src,p,"VLAR");
            put(dst,target+pos,target+(p-anim));
        };
        relocate(24);
        if(duration!=0)for(U p=152;p<176;p+=4)relocate(p);
        return dst;
    }
};
inline const map<string,string> ordnanceSources={
    {"gl_smaw","85a8378d3addcc1c125c5826dd95a7a0c8e8a325637970afd9b0c41f74501ea7"},
    {"rpg29","d41835b9cf57457324a6789dae4c7b87af7493da6c59bf5b5e0e7edc5bfa1b42"},
    {"wto_m72","7cadcaae1095986732dd148ed07fb90e42d78c12fd12e668736e1c862df0abc2"},
    {"javelin","bc5f67c98c3db2b8dd28a0aeddc41650c9f06f55931041ba1aba604e330eb7bf"},
    {"metis","d5adb4f47998fc74aed14fd13a06d813825626aabefd36000858a66be8eafbc0"},
    {"igla","3b6dd8d6c68059d82085a88c361f8ffd9c6c618c13ef9cfd45faf5a73c723a30"},
    {"stinger","226dc966f5aba0ec5733e87f8bfcc64b0269347c0be9c1b3568f60430611b245"},
    {"gl","3fb038c2f80fcd750a9f3969e3b38ec055eb8f92f8e869670a5c728a37f8f7d2"},
    {"podnos","4d3b3555c1a91aab60cd59a9232ad67d3a9ddd85557ec8d4a11779548718c8bd"},
    {"rpoa","30cd7682dbd494124a749033f72409bb932b5b20c5ee2bf6f0f2ee0d07559500"},
};
inline Bytes ordnanceSource(const string& id,const fs::path& game) {
    auto hash=ordnanceSources.at(id);
    string rel="basis/models/other/"+id+".mld";
    static const set<string> mod={"metis","rpg29","wto_m72","rpoa","podnos"};
    Bytes data;
    if(mod.count(id)){
        // Фиксированный список имён и версия до начала цикла 0.111.
        auto cmd="git show d35801e170f342444985a112834b5b95c5eaaec3:"+rel;
        auto pipe=_popen(cmd.c_str(),"rb");
        require(pipe!=nullptr,"git show "+rel);
        char buf[8192];
        while(auto n=fread(buf,1,sizeof buf,pipe))data.append(buf,n);
        require(_pclose(pipe)==0,"missing "+rel);
    }else{
        auto backup=game/"_wto_vanilla"/rel;
        data=read(fs::exists(backup)?backup:game/rel);
    }
    require(sha(data)==hash,"unexpected original "+rel);
    return data;
}
}
