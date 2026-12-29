#pragma once
#include "weapon_mesh.h"

namespace mesh {
// Координаты в миллиметрах, до FRAM. Для моделей с нулевой длительностью
// у исходника отсутствовал трек FRAT. Крепление и срез не зависят от оптики.
struct GunSpec {
    double rear,tip,axis,grip;
    V offset;
    float duration,scale=1;
};
inline const map<string,GunSpec> firearms=[]{
    map<string,GunSpec> m;
    m["ak74m"]=m["wto_ak74m_opt"]={-220.6,702.8,90.1,33,{0,0,0},0};
    m["rpk74"]=m["wto_rpk74_opt"]={-205.7,867.5,89.25,36,{0,0,0},0};
    m["aksu"]={-258.7,258.7,74.35,-185,{.226685f,.000110f,.010706f},16};
    m["ar_val_p"]={-416.3,429.2,51.55,-88,{.115257f,.003603f,.017578f},0,1.106425f};
    m["wto_qmf"]={-530,494,56,-212,{.222548f,.001396f,.040808f},47.84f};
    m["barret"]={-630.3,630.3,57.65,-263,{.30745f,-.000498f,.042576f},47.84f};
    m["sv94"]={-836.7,698.1,97.85,-482,{.521087f,0,-.008089f},0};
    m["hk41"]=m["wto_hk41_opt"]=m["mp5a2"]={-459.5,459.5,92.85,-127,{.156398f,.002568f,.033874f},16};
    m["mp5a2"].tip=265;
    m["hkmp5"]=m["shotgun"]={-170.3,170.3,92.4,-103,{.127218f,.000628f,.063153f},16};
    m["m24"]={-602.6,602.6,28.6,-313,{.345574f,.003088f,.044471f},16};
    m["pk"]=m["wto_pkm_opt"]={-536.6,536.6,83,-239,{.270591f,-.003242f,.006959f},22.4f};
    m["wto_svd"]=m["svd"]={-567.7,567.7,33.3,-287,{.321334f,.002746f,.048397f},22.4f};
    m["wto_magnum"]={-650.6,650.6,29.9,-309,{.345532f,.003441f,.087917f},47.84f};
    m["wto_ak47"]=m.at("ak74m");
    m["wto_pk"]=m.at("pk");
    m["wto_rpk"]=m.at("rpk74");
    return m;
}();

struct Firearm:Weapon {
    double back=0,end=0;
    bool optic=false;
    Firearm():Weapon(false){uvLength=.35;}
    void stock(int tone,bool open=false){
        bar(back,back+14,-30,22,65,BLACK);
        if(open){
            bar(back+9,-25,19,17,12,tone,0,-14);
            profile({{back+12,-93},{back+30,-94},{-4,-44},{-18,-26},{back+12,-66}},14,tone);
            bar(back+12,back+45,-25,17,51,tone);
            bar(-48,-19,-15,17,28,tone);
            bar(back+31,back+115,32,20,7,DARK);
        }else{
            loft({{back+8,-30,21,62},{back+48,-25,22,56},{-125,-9,18,33},{-54,-6,16,24},{-26,-8,17,31}},tone,12);
            bar(back+12,back+35,-88,9,6,BLACK);
        }
        bar(-41,-20,-6,22,32,BLACK);
    }
    void grip(int tone){
        strip({{-31,0,-161,22,14},{-28,0,-143,23,16},{0,0,-71,20,16},{3,0,-37,22,14}},tone,-.21);
        bar(-54,-8,-154,17,6,BLACK,0,-10);
        for(int i=0;i<5;i++)bar(-45+5*i,-9+5*i,-136+12*i,16,1.6,DARK,0,-7);
        bar(9,86,-86,7,4,DARK);
        bar(78,87,-66,8,22,DARK);
        bar(40,47,-62,5,16,METAL,0,10);
    }
    void receiver(double front){
        loft({{-32,-9,19,30},{-18,-10,22,35},{front-12,-10,22,35},{front,-8,19,30}},DARK);
        bar(-22,front-13,-42,21,7,METAL);
        ring(-18,front,15,16,METAL);
        for(double side:{-1.,1.}){
            bar(-11,front-17,-14,2,4,BLACK,side*22);
            bar(59,front-14,4,2,6,BLACK,side*22);
            for(double x:{5.,33.,111.})bar(x,x+6,-30,3,3,EDGE,side*22);
        }
        bar(31,67,-9,4,6,METAL,-23,14);
        bar(-24,10,34,11,6,BLACK);
    }
    void curvedMag(bool longMag,int tone){
        double b=longMag?238:197;
        strip({{178,0,-b,32,14},{150,0,-b+48,33,15},{132,0,-96,33,15},{126,0,-29,32,15}},tone,.38);
        for(double i:{-18.,0.,18.})
            strip({{172+i,0,-b+10,2,16},{150+i,0,-b+48,2,16},{132+i,0,-96,2,16},{126+i,0,-50,2,16}},DARK);
        bar(145,210,-b-12,16,5,BLACK,0,25);
    }
    void glass(double x,double z,bool longTube){
        double e=x+(longTube?292:180);
        for(double i:{x+60,e-72}){
            bar(i,i+25,(z+22)*.5,15,(z-22)*.5,DARK);
            bar(i-4,i+29,31,20,6,BLACK);
        }
        loft({{x,z,21,21},{x+49,z,23,23},{x+63,z,16,16},{e-68,z,16,16},
              {e-37,z,27,27},{e,z,27,27}},DARK,12,0,GLASS,GLASS);
        for(double i:{x+3,x+36,x+63,e-68,e-35,e-11})
            ring(i,i+8,z,i>=e-35?29:i<x+60?24:18,BLACK);
        bar(x+78,x+104,z+14,21,12,METAL);
        bar(x+78,x+104,z+29,15,4,BLACK);
    }
    void post(double x){
        ring(x-13,x+13,0,16,DARK);
        profile({{x-15,8},{x+13,8},{x+9,60},{x-4,60}},7,METAL);
        bar(x-9,x+13,59,12,5,BLACK);
        for(double y:{-10.,10.})bar(x-8,x+9,67,2,6,BLACK,y);
    }
    void bipod(double x){
        for(double s:{-1.,1.}){
            bar(x-12,x+16,-18,8,19,DARK,s*22);
            strip({{x-27,s*98,-210,8,9},{x,s*23,-21,9,9}},METAL);
            strip({{x-29,s*98,-212,10,10},{x-17,s*69,-143,10,10}},DARK);
            bar(x-49,x-17,-211,13,6,BLACK,s*98);
        }
    }
#include "eastern.h"
#include "compact_arms.h"
    void shotgun(){
        // У исходного дробовика габариты MP5K, оставляем короткий вариант.
        bar(back,96,-11,21,37,DARK);
        bar(-39,83,4,22,12,METAL);
        strip({{-40,0,-138,21,13},{-35,0,-117,20,15},{-11,0,-39,20,14}},KHAKI);
        bar(4,64,-72,8,4,BLACK);bar(56,65,-56,8,17,BLACK);
        bar(26,32,-52,5,14,METAL);
        ring(81,end,0,15,DARK);
        ring(85,end-20,-33,14,METAL);
        loft({{96,-31,20,18},{110,-29,24,21},{210,-29,24,21},{218,-31,20,18}},KHAKI);
        for(double x=113;x<209;x+=13)ring(x,x+5,-30,24,RUBBER);
        bar(end-34,end-21,-16,11,23,BLACK);
        bar(end-15,end-9,17,4,4,EDGE);
    }
#include "sniper_heavy.h"
#include "sniper_classic.h"
#include "sniper_bolt.h"
#include "mini_fix.h"
    Bytes make(const string& id,const GunSpec& spec){
        back=spec.rear-spec.grip;end=spec.tip-spec.grip;
        optic=id.find("_opt")!=string::npos;
        if(id=="wto_ak47")classicAk();
        else if(id=="wto_pk")classicPk();
        else if(id=="wto_rpk")classicRpk();
        else if(id=="ak74m"||id=="wto_ak74m_opt"||id=="aksu"||id.find("rpk")!=string::npos)
            kalash(id=="aksu",id.find("rpk")!=string::npos);
        else if(id=="hk41"||id=="wto_hk41_opt"||id=="hkmp5"||id=="mp5a2")
            hk(id=="mp5a2"||id=="hkmp5",id=="hkmp5");
        else if(id=="shotgun")shotgun();
        else if(id=="ar_val_p")quiet();
        else if(id=="wto_qmf")miniFix();
        else if(id=="pk"||id=="wto_pkm_opt")belt();
        else if(id=="m24")remington24();
        else if(id=="svd")dragunov();
        else if(id=="wto_svd")classicSvd();
        else if(id=="wto_magnum")lapua();
        else if(id=="barret")barrett99();
        else if(id=="sv94")osv96();
        else require(false,id);
        for(auto& q:vertices){
            q[0]+=float(spec.grip*.001);
            q[2]+=float(spec.axis*.001);
        }
        // Последняя компонента обоих ключей исходного кватерниона.
        return serialize(id,spec.offset,spec.duration,spec.scale,id=="wto_qmf"?1.f:.99999994f);
    }
};
}
