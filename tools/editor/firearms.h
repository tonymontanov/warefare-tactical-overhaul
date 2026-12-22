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
    m["ar_val_p"]=m["wto_qmf"]={-416.3,429.2,51.55,-88,{.115257f,.003603f,.017578f},0,1.106425f};
    m["barret"]={-630.3,630.3,57.65,-263,{.30745f,-.000498f,.042576f},47.84f};
    m["sv94"]={-836.7,698.1,97.85,-482,{.521087f,0,-.008089f},0};
    m["hk41"]=m["wto_hk41_opt"]=m["mp5a2"]={-459.5,459.5,92.85,-127,{.156398f,.002568f,.033874f},16};
    m["hkmp5"]=m["shotgun"]={-170.3,170.3,92.4,-103,{.127218f,.000628f,.063153f},16};
    m["m24"]={-602.6,602.6,28.6,-313,{.345574f,.003088f,.044471f},16};
    m["pk"]=m["wto_pkm_opt"]={-536.6,536.6,83,-239,{.270591f,-.003242f,.006959f},22.4f};
    m["svd"]={-567.7,567.7,33.3,-287,{.321334f,.002746f,.048397f},22.4f};
    m["wto_magnum"]={-650.6,650.6,29.9,-309,{.345532f,.003441f,.087917f},47.84f};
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
    // Сечения магазина поворачиваются по дуге. Дно и рёбра повторяют
    // наклон касательной в одной и той же точке, без излома у пятки.
    void eastMagazine(bool heavy,bool bakelite){
        double arc=heavy?.64:bakelite?.52:.43,radius=heavy?314:bakelite?290:350;
        auto sweep=[&](double start,double stop,int count,double offset,double width,double depth,int shade){
            vector<Ring> rows;
            for(int i=0;i<=count;++i){
                double a=start+(stop-start)*i/count,c=cos(a),s=sin(a);
                Ring r;
                for(auto [u,y]:array<array<double,2>,4>{{{-width,-depth},{width,-depth},{width,depth},{-width,depth}}}){
                    double length=radius-offset-u;
                    r.push_back({(130+radius-length*c)*.001,y*.001,(-36-length*s)*.001});
                }
                rows.push_back(r);
            }
            join(rows,shade,-1,-1);
        };
        sweep(arc,0,9,0,32,14,bakelite?GREEN:RUBBER);
        for(double x:{-29.,29.})sweep(arc,.026,8,x,2.4,15,DARK);
        if(!bakelite)for(double x:{-17.,0.,17.})sweep(arc-.04,.08,7,x,2.5,15,DARK);
        sweep(arc+.019,arc-.01,1,0,34,16,BLACK);
        sweep(.045,.015,1,0,33,16,DARK);
    }
    void eastGrip(int tone){
        strip({{-26,0,-147,20,13},{-26,0,-140,21,15},{-14,0,-102,19,15},
               {-2,0,-69,17,14},{-3,0,-39,23,14}},tone,-.17);
        bar(-47,-5,-144,14,3,BLACK,0,-7);
        for(int i=0;i<6;i++)bar(-37+3*i,-10+3*i,-126+9*i,15.8,1.3,DARK,0,-5);
        // Скоба, спуск и защёлка перед магазином.
        bar(7,66,-81,7,2.5,DARK);
        bar(63,80,-82,7,3,DARK,0,17);
        bar(76,82,-55,8,14,DARK);
        bar(77,95,-46,13,6,METAL);
        bar(80,87,-66,10,3,METAL,0,17);
        strip({{39,0,-74,3,4},{46,0,-64,3,4},{44,0,-53,4,4},{36,0,-40,6,5}},BLACK);
    }
    void eastStock(bool shortGun,bool heavy){
        if(shortGun){
            // Рамка сложена влево, её затыльник лежит рядом с цевьём.
            bar(back,-39,-9,18,28,DARK);
            bar(back+4,-50,-8,8,26,METAL,20);
            for(double s:{-1.,1.})bar(back+9,182,-8+17*s,5,5,DARK,25,24*s);
            bar(175,190,-9,6,47,RUBBER,25);
            bar(143,149,-9,4,36,METAL,25);
        }else{
            bar(back,back+12,-26,20,53,BLACK);
            if(heavy){
                // Выступ под ладонь переходит в узкую шейку со скруглением.
                loft({{back+7,-26,20,52},{-207,-23,22,53},{-174,-25,22,56},
                      {-153,-29,21,59},{-144,-27,20,55},{-138,-10,19,37},
                      {-128,-4,18,29},{-114,-1,17,22},{-101,-1,16,18},
                      {-83,-4,15,16},{-60,-8,16,20},{-46,-9,17,24}},KHAKI,12);
                loft({{back+18,24,12,4},{-208,27,17,7},{-159,27,16,7},{-128,23,12,4}},KHAKI);
            }else{
                loft({{back+7,-25,20,52},{back+34,-22,21,50},{-137,-8,18,32},
                      {-102,-3,16,25},{-75,-7,15,20},{-46,-9,17,23}},RUBBER);
                for(double s:{-1.,1.})
                    loft({{back+27,-21,3,7},{back+35,-20,3,11},{-142,-8,3,5},{-134,-7,3,3}},DARK,8,s*18);
                bar(-64,-45,-6,20,24,BLACK);
            }
        }
    }
    void eastPost(double x){
        ring(x-13,x+13,0,14,DARK);
        bar(x-12,x+11,13,9,6,METAL);
        bar(x-12,x-4,17,5,6,DARK,0,23);
        bar(x+4,x+10,29,5,14,DARK);
        bar(x-8,x+11,42,11,5,METAL);
        bar(x,x+4,50,2,6,BLACK);
        for(double y:{-10.,10.})bar(x-8,x+10,51,2,7,DARK,y);
    }
    void kalash(bool shortGun,bool heavy){
        bool wood=shortGun||heavy;
        int furniture=wood?KHAKI:RUBBER;
        eastStock(shortGun,heavy);
        eastGrip(shortGun?KHAKI:RUBBER);
        eastMagazine(heavy,shortGun);
        // Ствольная коробка, ступенчатая крышка и переключатель огня.
        bar(-51,200,-17,18,27,DARK);
        bar(-48,193,-42,19,3,METAL);
        loft({{-49,8,16,6},{-31,16,19,14},{-13,19,19,16},{157,19,18,16},{174,16,16,12}},METAL,12);
        bar(-51,-35,15,8,5,BLACK);
        bar(-39,158,5,20,3,BLACK);
        bar(66,162,12,3,6,BLACK,-18);
        bar(103,125,13,12,4,METAL,-26);
        bar(-4,122,-18,2,6,METAL,-19,10);
        bar(111,128,-8,5,4,EDGE,-21);
        bar(-28,82,-19,4,6,METAL,19,4);
        for(double side:{-19.,19.}){
            for(double x:{-37.,-5.,45.,165.,181.})bar(x,x+6,-30,2,3,METAL,side);
            loft({{102,-20,2,3},{111,-20,2,6},{143,-20,2,6},{152,-20,2,3}},BLACK,8,side);
        }
        double h=shortGun?321:386,g=shortGun?h+17:h+60;
        ring(193,end-36,0,heavy?11:9,METAL);
        ring(164,g,28,10,DARK);
        loft({{164,19,18,17},{194,19,18,17},{212,13,13,14}},DARK);
        if(shortGun){
            bar(31,71,36,12,5,BLACK);
            bar(35,47,45,9,6,DARK);
        }else{
            bar(126,199,46,9,4,DARK,0,-10);
            bar(146,160,40,13,7,METAL);
            bar(124,133,51,12,4,BLACK);
        }
        // Две накладки разделены окнами над стволом.
        loft({{196,-8,19,18},{214,-9,24,22},{h-28,-8,22,20},{h,-5,18,16}},furniture,12);
        loft({{211,28,16,12},{226,28,19,14},{h-23,28,18,14},{h-8,28,15,12}},furniture);
        for(int i=0;i<=5;i++){
            double x=217+(h-241)*i/5;
            bar(x,x+9,13,17,7,wood?KHAKI:DARK);
            if(!wood)bar(x,x+7,-10,24,17,DARK);
        }
        for(double s:{-1.,1.})bar(212,h-19,-4,4,4,furniture,s*21);
        bar(h-10,h+1,-6,21,18,DARK);
        ring(h-12,h+2,28,14,METAL);
        ring(g-11,g+11,0,14,DARK);
        bar(g-10,g+6,21,11,14,DARK);
        bar(g-15,g+4,31,9,5,METAL,0,-22);
        if(shortGun){
            eastPost(g);
            loft({{end-85,0,14,14},{end-76,0,15,15},{end-36,0,15,15},
                  {end-8,0,22,22},{end,0,22,22}},DARK,12,0,BLACK);
            ring(end-43,end-36,0,17,METAL);
        }else{
            double sight=end-(heavy?75:101);
            eastPost(sight);
            ring(h-5,sight+5,-17,2.5,DARK);
            bar(sight-12,sight+9,-15,6,5,DARK);
            ring(end-55,end,0,10,BLACK);
            if(heavy){
                ring(end-61,end-44,0,14,DARK);
                ring(end-43,end-3,0,13,METAL);
                for(double s:{-12.,12.})bar(end-36,end-8,0,2,3,BLACK,s);
                ring(sight-63,sight-34,0,18,DARK);
                double pivot=sight-50;
                bipod(pivot);
                for(double s:{-1.,1.}){
                    bar(pivot-8,pivot+9,-21,5,7,METAL,s*30);
                    strip({{pivot-20,s*72,-151,11,11},{pivot-17,s*69,-143,11,11}},BLACK);
                }
            }else{
                ring(end-91,end-47,0,15,DARK);
                ring(end-49,end-41,0,16,METAL);
                for(double s:{-1.,1.})bar(end-45,end-7,11*s,10,4,DARK);
                ring(end-10,end,0,16,METAL,0,BLACK);
            }
        }
        if(optic){
            // Лапка за боковую планку с проходом над крышкой.
            bar(-26,85,-16,5,9,DARK,22);
            for(double x:{-19.,60.})bar(x,x+19,16,4,30,METAL,23);
            bar(-20,94,46,16,4,BLACK,12);
            glass(-28,80,false);
        }
        if(wood){
            // Сохраняем развёртку, меняем номера полос на атласе М21.
            // Для бакелита магазина используем тёмный орех.
            constexpr int bands[]={5,5,2,4,1,0,6,3};
            for(auto& coord:uv){
                int band=int(8*coord[1]);
                coord[1]+=(bands[band]-band)*.125f;
            }
        }
    }
    void hk(bool mp,bool small){
        if(small)bar(back,-16,-7,22,36,BLACK);
        else if(mp)stock(RUBBER);
        else {
            // Две направляющие приклада HK, отдельная затыльная пластина.
            for(double y:{-17.,17.}){
                bar(back+9,-25,-7,5,8,METAL,y,9);
                bar(-64,16,2,7,10,DARK,y);
            }
            profile({{back,-96},{back+17,-96},{back+40,-7},{back+12,14},{back,14}},22,RUBBER);
            bar(-46,-22,-9,24,34,BLACK);
        }
        grip(RUBBER);receiver(174);
        double h=small?244:mp?384:421;
        ring(155,end-26,0,11,METAL);
        ring(96,h,26,13,DARK);
        loft({{160,-5,24,35},{h-10,0,20,26},{h,0,18,25}},RUBBER);
        for(double x=176;x<h-16;x+=17)bar(x,x+7,-7,24,22,DARK);
        bar(92,163,-39,23,16,METAL);
        if(mp){
            strip({{167,0,-206,20,12},{147,0,-155,20,13},{129,0,-94,20,13},{126,0,-35,20,13}},DARK,.25);
            bar(146,188,-211,14,5,BLACK,0,11);
        }else curvedMag(false,DARK);
        if(small){
            strip({{211,0,-123,17,14},{208,0,-89,19,16},{211,0,-30,18,16}},RUBBER);
            bar(226,239,-62,12,34,BLACK);
        }
        if(mp&&!small){
            ring(h-3,end,0,22,BLACK);
            ring(h+5,h+22,0,24,METAL);
            ring(end-14,end-3,0,23,DARK);
        }else if(!small)tip(end,0);
        else ring(end-25,end,0,14,BLACK);
        post(h-4);
        if(optic)glass(-33,74,false);
    }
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
    void quiet(bool bolt){
        stock(METAL,true);grip(RUBBER);receiver(186);
        if(bolt){
            bar(95,154,-84,14,47,METAL);
            bar(92,157,-130,16,6,BLACK);
            bar(3,68,4,9,6,EDGE,-23);
            bar(0,10,-11,7,19,DARK,-34);
        }else{
            strip({{146,0,-151,30,14},{131,0,-97,31,15},{122,0,-38,30,15}},DARK,.3);
            bar(114,176,-159,15,4,BLACK,0,18);
        }
        ring(175,end,0,bolt?19:22,DARK);
        double h=bolt?345:280;
        loft({{161,0,25,33},{h,0,24,30}},RUBBER);
        for(double x=176;x<h-12;x+=19)bar(x,x+10,1,25,9,BLACK);
        ring(h,end,0,23,METAL);
        for(double x:{h+2,h+17,end-40,end-11})ring(x,x+8,0,24,BLACK);
        if(!bolt)post(end-51);
        glass(-71,74,bolt);
    }
    void belt(){
        // Сквозной полимерный приклад с широким затыльником и окном для руки.
        bar(back,back+14,-28,22,57,BLACK);
        loft({{back+9,-27,19,56},{back+32,-26,21,59},{back+47,-23,18,55}},RUBBER);
        loft({{back+35,15,20,16},{-181,16,19,13},{-82,10,16,11},{-28,8,18,15}},RUBBER);
        loft({{back+26,-73,16,12},{-232,-70,15,12},{-109,-41,14,10},
              {-82,-31,15,12},{-44,-21,17,18}},RUBBER);
        loft({{-93,-13,15,18},{-77,-12,16,26},{-40,-10,18,30}},RUBBER);
        loft({{back+26,26,17,6},{-249,30,21,10},{-188,31,21,10},
              {-161,28,20,9},{-142,22,16,5}},DARK,12);
        bar(-54,-33,-9,21,32,BLACK);
        eastGrip(RUBBER);
        bar(-40,271,-18,24,31,DARK);
        loft({{-41,14,24,10},{2,23,26,19},{212,23,26,19},{254,15,25,11}},METAL);
        bar(-36,250,10,27,3,BLACK);
        bar(5,121,49,10,3,DARK,0,-9);
        bar(22,42,44,14,7,BLACK);
        bar(3,14,52,13,5,BLACK);
        for(double s:{-1.,1.}){
            bar(-25,251,-37,3,4,BLACK,s*24);
            bar(-20,127,-9,3,5,METAL,s*24);
            bar(30,119,-21,2,6,BLACK,s*24);
            for(double x:{-16.,9.,105.,222.,249.})bar(x,x+6,-30,3,3,EDGE,s*24);
        }
        // Короб с выштамповками, выступающей крышкой и выходом ленты.
        strip({{159,0,-193,68,42},{159,0,-178,76,47},{159,0,-49,76,47}},GREEN);
        bar(78,240,-53,51,7,DARK);
        bar(87,231,-191,45,5,DARK);
        for(double s:{-1.,1.}){
            for(double x:{97.,154.,211.})bar(x,x+10,-123,3,49,GREEN,s*47);
            bar(93,225,-72,3,4,GREEN,s*47);
            bar(93,225,-174,3,4,GREEN,s*47);
            bar(145,171,-62,4,11,METAL,s*50);
        }
        bar(135,226,14,36,12,BLACK);
        bar(131,220,28,30,5,METAL);
        for(int i=0;i<6;i++){
            double y=32+min(i,3)*10,z=12-i*11;
            ring(145,204,z,5.8,KHAKI,y);
            loft({{203,z,5,5},{217,z,2,2}},KHAKI,8,y);
            bar(155,164,z,8,7,DARK,y);
            bar(186,194,z,8,7,DARK,y);
        }
        bar(137,214,-49,12,11,DARK,53);
        // Нижняя трубка, скоба переноски и крепление сошек.
        ring(238,end-28,0,12,METAL);
        ring(261,394,0,17,DARK);
        for(int i=0;i<6;i++)ring(289+i*16,296+i*16,0,19,METAL);
        ring(210,end-193,-37,13,DARK);
        bar(257,282,-15,19,25,DARK);
        ring(268,291,0,22,BLACK);
        bar(272,310,15,7,12,DARK,0,60);
        bar(303,338,74,7,7,METAL);
        loft({{321,74,13,13},{334,74,15,15},{434,74,14,14},{445,74,11,11}},RUBBER);
        for(int i=0;i<6;i++)ring(339+i*16,344+i*16,74,15,DARK);
        ring(end-229,end-193,-37,18,BLACK);
        bar(end-221,end-198,-18,13,21,METAL);
        ring(end-223,end-195,0,16,DARK);
        for(double s:{-1.,1.}){
            bar(end-231,end-201,-39,8,15,DARK,s*22);
            strip({{end-266,s*115,-231,7,7},{end-217,s*24,-39,8,8}},METAL);
            strip({{end-267,s*115,-233,9,9},{end-248,s*81,-161,9,9}},DARK);
            bar(end-289,end-253,-231,12,5,BLACK,s*115);
        }
        eastPost(end-104);
        ring(end-78,end-57,0,16,DARK);
        loft({{end-59,0,14,14},{end-18,0,17,17},{end,0,17,17}},METAL,12,0,BLACK);
        for(double y:{-15.,15.})bar(end-48,end-9,0,2,4,BLACK,y);
        if(optic)glass(-69,82,true);
    }
    void precision(bool mag,bool svd){
        if(svd){
            // Единый вырез приклада тянется до тыльной стороны рукоятки.
            bar(back,back+16,-36,23,70,BLACK);
            bar(back+9,-21,5,17,15,DARK,0,-12);
            bar(back+20,back+133,27,19,10,RUBBER);
            bar(back+9,back+52,-35,17,54,DARK);
            bar(back+7,-25,-95,15,12,DARK,0,-34);
            bar(-48,3,-22,17,26,DARK);
        }
        else{
            int tone=mag?KHAKI:GREEN;
            loft({{back,-30,20,68},{back+38,-30,24,69},{-124,-18,22,49},
                  {-58,-44,17,25},{-21,-48,19,28},{32,-28,23,30},{164,-24,24,26}},tone,12);
            bar(back,back+14,-30,24,69,BLACK);
            loft({{back+34,30,22,11},{-121,30,20,12}},RUBBER);
        }
        double h=svd?476:mag?512:470;
        ring(-30,end,0,mag?14:11,METAL);
        bar(-27,197,4,22,22,DARK);
        bar(-70,168,28,16,6,BLACK);
        if(svd){
            bar(-22,94,-30,18,14,DARK);
            bar(26,90,-32,19,6,METAL);
            bar(-12,10,-20,20,7,BLACK);
            grip(RUBBER);
        }else{
            bar(0,89,-77,8,4,DARK);bar(78,87,-56,8,24,DARK);
            bar(33,39,-53,6,16,METAL);
            bar(0,109,8,8,6,EDGE,-21);
            bar(0,10,-8,7,17,BLACK,-31);
            bar(-4,14,-28,11,8,RUBBER,-33);
        }
        if(mag||svd){
            strip({{146,0,-139,35,16},{130,0,-83,35,16},{128,0,-23,35,16}},DARK,.22);
            bar(110,183,-145,17,5,BLACK,0,15);
            for(double x:{110.,124.,138.,152.})bar(x,x+5,-98,17,30,METAL,0,13);
        }
        loft({{156,-15,24,32},{h-25,-11,21,26},{h,-11,18,21}},svd?KHAKI:mag?KHAKI:GREEN);
        ring(h-9,h+5,-6,24,BLACK);
        if(svd){
            ring(161,h+60,22,12,METAL);
            for(double x=197;x<h-28;x+=33)bar(x,x+19,2,23,6,BLACK);
            post(end-104);tip(end,0);
        }else{
            ring(end-23,end,0,14,BLACK);
            bipod(h-29);
            if(mag)tip(end,0);
        }
        glass(-120,74,true);
    }
    void heavy(bool bullpup){
        if(bullpup){
            bar(back,back+20,-28,23,72,RUBBER);
            loft({{back+12,0,30,46},{back+46,0,33,49},{208,0,32,47},{252,0,28,43}},KHAKI);
            bar(back+24,-121,43,24,8,RUBBER);
            bar(-160,200,-42,23,11,DARK);
            bar(-160,202,48,18,7,DARK);
            for(double x=80;x<219;x+=29)bar(x,x+16,4,34,7,BLACK);
        }else{
            stock(KHAKI);receiver(293);
            bar(-20,260,32,27,18,DARK);
            bar(94,206,-94,20,63,METAL);
            bar(90,212,-153,23,9,BLACK);
            for(double x=116;x<192;x+=22)bar(x,x+6,-92,21,52,DARK);
        }
        grip(RUBBER);
        ring(188,end-94,0,18,METAL);
        double h=bullpup?260:505;
        if(!bullpup){
            ring(255,h,0,27,BLACK);
            ring(277,311,0,34,METAL);
            bar(308,h,-30,19,17,DARK);
            bar(286,316,5,35,38,DARK);
        }
        bipod(h-24);
        ring(end-126,end-83,0,22,BLACK);
        loft({{end-91,0,27,24},{end-72,0,41,31},{end,0,42,32}},DARK,4);
        for(double x:{end-67,end-36})bar(x,x+19,0,43,24,BLACK);
        bar(end-7,end,0,43,32,METAL);
        ring(end-3,end,0,15,BLACK);
        glass(-71,96,true);
        bar(-43,196,54,17,8,BLACK);
    }
    Bytes make(const string& id,const GunSpec& spec){
        back=spec.rear-spec.grip;end=spec.tip-spec.grip;
        optic=id.find("_opt")!=string::npos;
        if(id=="ak74m"||id=="wto_ak74m_opt"||id=="aksu"||id.find("rpk")!=string::npos)
            kalash(id=="aksu",id.find("rpk")!=string::npos);
        else if(id=="hk41"||id=="wto_hk41_opt"||id=="hkmp5"||id=="mp5a2")
            hk(id=="mp5a2"||id=="hkmp5",id=="hkmp5");
        else if(id=="shotgun")shotgun();
        else if(id=="wto_qmf"||id=="ar_val_p")quiet(id=="wto_qmf");
        else if(id=="pk"||id=="wto_pkm_opt")belt();
        else if(id=="m24"||id=="svd"||id=="wto_magnum")precision(id=="wto_magnum",id=="svd");
        else if(id=="barret"||id=="sv94")heavy(id=="barret");
        else require(false,id);
        for(auto& q:vertices){
            q[0]+=float(spec.grip*.001);
            q[2]+=float(spec.axis*.001);
        }
        // Последняя компонента обоих ключей исходного кватерниона.
        return serialize(id,spec.offset,spec.duration,spec.scale,.99999994f);
    }
};
}
