#pragma once
#include "ordnance.h"

namespace mesh {
// Локальное начало и положение хвата унаследованы от minimi и gl.
// Передний торец и sight01 заданы одной координатой для каждого варианта.
struct SupportVariant: Ordnance {
    static constexpr double m60End=519, m79End=221, m320End=123;
    void m60(){
        // Широкая задняя часть ствольной коробки утоплена в короткий приклад.
        // Верх и низ сечения меняются независимо. У пятки кромка
        // закругляется, над вырезом остаётся плоское ребро.
        vector<Ring> stock;
        for(auto [x,low,high,w]:vector<array<double,4>>{
            {-589,-40,109,29},{-579,-46,108,32},{-562,-45,104,34},
            {-550,-41,101,35},{-496,-1,88,36},{-486,3,87,36},
            {-466,3,87,36},{-461,7,84,34}}){
            Ring section;
            for(auto [y,z]:vector<array<double,2>>{{w,high-8},{w-7,high},
                {7-w,high},{-w,high-8},{-w,low+8},{7-w,low},{w-7,low},{w,low+8}})
                section.push_back({(x-.067*(z-low))*.001,y*.001,z*.001});
            stock.push_back(section);
        }
        join(stock,RUBBER,-1,-1);
        profile({{-598,-39},{-592,-46},{-580,-45},{-591,110},{-607,111}},31,BLACK);
        caseAt(-598,-568,0,111,12,4,DARK,-2);
        caseAt(-524,-369,0,85,27,13,DARK,2);
        caseAt(-475,-40,0,50,33,43,METAL);
        for(double sign:{-1.,1.}){
            for(int i=0;i<16;i++){
                double z=-32+i*8;
                double end=min(-476.,-556+(z+35)*1.32);
                bar(-580-.067*(z+32),end,z,3,1.35,DARK,sign*(z<0?33.5:34.5));
            }
            for(double x:{-548.,-501.,-480.})
                rod({x,sign*32,57},{x,sign*39,57},5,BLACK,10);
        }
        caseAt(-379,-55,0,101,32,8,DARK);
        caseAt(-287,-81,0,111,30,7,RUBBER,1);
        caseAt(-397,-338,0,110,18,12,DARK);
        caseAt(-376,-359,0,126,14,9,BLACK);
        for(double y:{-34.,34.}){
            caseAt(-462,-51,y,23,3,7,DARK);
            caseAt(-356,-215,y,65,3,6,RUBBER);
            caseAt(-167,-62,y,66,4,14,DARK);
            for(double x:{-377.,-313.,-252.,-196.,-67.})
                rod({x,y-4,38},{x,y+4,38},5,BLACK,8);
        }
        caseAt(-350,-197,0,1,20,11,DARK);
        // Выемка под ладонь, расширенная пятка и скруглённые рёбра рукояти.
        vector<Ring> grip;
        for(auto [x,z,r,w]:vector<array<double,4>>{
            {-318,-100,20,12},{-319,-96,25,15},{-320,-87,25,16},
            {-318,-77,23,16},{-309,-57,22,17},{-300,-41,23,17},
            {-296,-32,26,17},{-295,-23,27,18},{-298,-16,32,18},
            {-302,-11,42,18},{-302,0,44,18}}){
            Ring section;
            for(auto [dx,y]:vector<array<double,2>>{{6-r,-w},{r-6,-w},{r,7-w},
                {r,w-7},{r-6,w},{6-r,w},{-r,w-7},{-r,7-w}})
                section.push_back({(x+dx)*.001,y*.001,(z-(z<-80?.24*dx:0))*.001});
            grip.push_back(section);
        }
        join(grip,RUBBER,-1,-1);
        for(int i=0;i<8;i++){
            double x=-319+i*2.85;
            caseAt(x-19,x+18,0,-81+i*6,18,1.6,DARK);
        }
        for(double y:{-4.,4.}){
            rod({-284,y,-34},{-267,y,-41},4,BLACK);
            rod({-268,y,-41},{-230,y,-41},4,BLACK);
            rod({-231,y,-41},{-219,y,-32},4,BLACK);
            rod({-219,y,-32},{-217,y,-7},4,BLACK);
        }
        rod({-249,0,-8},{-244,0,-20},5,METAL);
        rod({-244,0,-20},{-248,0,-29},4,METAL);
        // Мягкая сумка слева, с провисанием дна и короткой видимой лентой.
        strip({{-143,-76,-115,49,32},{-147,-74,-100,62,43},
               {-145,-71,-14,65,40},{-142,-66,40,59,34}},GREEN,.08);
        caseAt(-211,-78,-71,32,44,13,RUBBER);
        caseAt(-205,-84,-45,72,17,21,DARK);
        caseAt(-201,-110,-45,49,10,9,METAL);
        for(double x:{-187.,-105.})caseAt(x,x+13,-112,-38,4,61,KHAKI);
        for(int j=0;j<6;j++){
            double y=-36-11*j,z=87-1.42*j*j;
            tube(-184,-124,z,6,KHAKI,y);
            tube(-173,-161,z,7,DARK,y);
            if(j)rod({-167,y,z},{-167,y+11,87-1.42*(j-1)*(j-1)},5,METAL,6);
        }
        // Отдельное цевьё с рёбрами снизу и верхним кожухом с прорезями.
        tube(-74,m60End-42,69,13,METAL);
        tube(-63,339,24,13,DARK);
        loft({{-57,38,33,48},{-28,34,39,48},{143,30,37,42},
              {188,37,31,35}},RUBBER,12);
        caseAt(-51,181,0,85,30,16,DARK,-6);
        for(int i=0;i<10;i++){
            double x=-31+i*21;
            caseAt(x,x+7,0,20,39,30,BLACK,1);
            for(double y:{-31.,31.})caseAt(x,x+13,y,86-i*.6,2,5,BLACK);
        }
        edge(189,0,69,19,20);
        tube(214,336,24,17,METAL);
        caseAt(300,342,0,46,16,34,DARK);
        caseAt(316,333,0,97,9,38,BLACK);
        caseAt(309,340,0,135,12,5,DARK);
        edge(384,0,69,22,32,METAL);
        for(double y:{-1.,1.}){
            rod({400,y*16,64},{389,y*71,-87},10,DARK);
            rod({390,y*68,-78},{371,y*121,-220},7,METAL);
            caseAt(344,390,y*121,-220,15,5,BLACK);
        }
        tube(447,m60End-1,69,17,BLACK);
        for(double x:{450.,463.,509.})tube(x,x+6,69,19,DARK);
        tube(515,m60End,69,16,METAL,0,BLACK);
        for(double y:{-16.,16.})caseAt(474,502,y,69,2,3,METAL);
        // Рукоятка откинута на левую сторону.
        rod({-55,-27,76},{-27,-71,126},8,METAL);
        tube(-27,93,126,13,RUBBER,-71);
        for(int x=-22;x<89;x+=15)tube(x,x+6,126,14,DARK,-71);
    }

    // Hawk MM-1. База пропорций — профиль без ремня. Ось верхней
    // каморы совпадает со стволом, обе рукоятки наклонены назад.
    void mm1(){
        constexpr double scale=635./594.; // длина образца и длина на фотографии в пикселях
        constexpr double turn=6.283185307179586, axis=-93, pitch=96, bore=axis+pitch;
        // Кромка и внутренняя стенка, чтобы на косых видах за ближней
        // кромкой оставалась видна противоположная стенка канала.
        auto hollow=[&](double back,double front,double y,double z,int sides){
            parts.push_back(faces.size());
            auto ringAt=[&](double x,double r){
                Ring points;
                for(int i=0;i<sides;i++){
                    double a=turn*i/sides;
                    points.push_back({x,y+r*cos(a),z+r*sin(a)});
                }
                return points;
            };
            auto last=ringAt(back,23.7);
            auto band=[&](double x,double r,int shade,int radial){
                auto next=ringAt(x,r);
                for(int i=0;i<sides;i++){
                    int k=(i+1)%sides;
                    auto n=vertices.size();
                    panel({last[i],last[k],next[k],next[i]},shade);
                    if(radial)for(int j:{i,k,k,i}){
                        double a=turn*j/sides;
                        normals[n++]={0,float(radial*cos(a)),float(radial*sin(a))};
                    }
                }
                last=next;
            };
            band(front-1,23.7,DARK,1);
            band(front,22.9,METAL,0);
            band(front,20/scale,EDGE,0);
            band(front-21,20/scale,BLACK,-1);
            panel(last,BLACK);
        };
        // Широкая крышка с кольцевым швом и двенадцатью винтами по ободу.
        auto cover=[&](double x,double end,double r,double s,int shade){
            span({x,0,axis},{end,0,axis},r,s,shade,40);
        };
        cover(-230,-226,115,119,METAL);
        cover(-226,-185,119,119,DARK);
        cover(-185,-181,117.5,117.5,BLACK);
        cover(-181,-152,119,119,DARK);
        cover(-152,-149,119,117,DARK);
        const auto coverEnd=vertices.size();
        for(int i=0;i<12;i++){
            double a=turn*i/12;
            if(i)hollow(-151,-31,pitch*sin(a),axis+pitch*cos(a),16);
            else tube(-151,-31,bore,23.7,DARK);
            auto at=[&](double r){return P{-163,r*sin(a),axis+r*cos(a)};};
            span(at(117),at(120),4,3.8,DARK,8,BLACK);
        }
        tube(-246,-226,axis,18,DARK);
        span({-249,0,axis},{-245,0,axis},15,18,METAL,20);
        tube(-151,-16,axis,18,DARK);
        // У литой рамы закруглён переход в скос под стволом. Окно для
        // пальцев открыто снизу, вверху его край переходит в свод.
        hollow(-32,225,0,bore,24);
        tube(-32,57,bore,28,DARK);
        auto frame=[&](double x,double foot,double w){
            Ring r;
            for(auto [y,z]:vector<array<double,2>>{{w,-3},{w-4,9},{4-w,9},{-w,-3},
                {-w,foot+5},{5-w,foot},{w-5,foot},{w,foot+5}})
                r.push_back({x*.001,y*.001,z*.001});
            return r;
        };
        vector<Ring> bridge;
        for(auto [x,z,w]:vector<array<double,3>>{
            {-32,-106,16},{-20,-94,16},{18,-43,17},{24,-37,18},
            {30,-34,19},{37,-34,19},{44,-37,19},{50,-45,19},{54,-54,19}})
            bridge.push_back(frame(x,z,w));
        join(bridge,DARK,-1,-1);
        profile({{48,-53},{91,-54},{93,-46},{58,17},{48,14}},16,DARK);
        // Задняя коробка, спусковой крючок и накатанная головка.
        profile({{-315,-14},{-294,-29},{-228,-29},{-228,22},{-315,22}},16,DARK);
        caseAt(-317,-224,0,22,18,3,METAL);
        tube(-337,-311,1,9,METAL);
        span({-369,0,1},{-366,0,1},11,13,RUBBER,16);
        tube(-366,-332,1,13,RUBBER);
        for(int i=0;i<7;i++)tube(-365+5*i,-363+5*i,1,13.4,DARK);
        rod({-246,0,-27},{-242,0,-38},4,BLACK);
        rod({-243,0,-37},{-235,0,-48},3.5,BLACK);
        rod({-236,0,-47},{-230,0,-50},3,BLACK);
        // Плавно скруглённые накладки на общей тонкой рамке.
        auto handle=[&](double x,double z,double rake){
            vector<Ring> grip;
            for(auto [h,w,d]:vector<array<double,3>>{
                {-47,20,15},{-45,25,18},{-40,27,19},{27,24,19},
                {35,22,19},{42,16,18},{47,8,15},{48,6,12}}){
                Ring section;
                for(auto [u,v]:vector<array<double,2>>{{5-w,-d},{w-5,-d},{w,-d+5},{w,d-5},
                    {w-5,d},{5-w,d},{-w,d-5},{-w,5-d}})
                    section.push_back({(x+h*rake+u)*.001,v*.001,(z+h)*.001});
                grip.push_back(section);
            }
            join(grip,RUBBER,-1,-1);
            for(double s:{-1.,1.}){
                profile({{x-41*rake-19,z-41},{x-41*rake+18,z-41},
                    {x+26*rake+17,z+26},{x+36*rake+11,z+36},
                    {x+38*rake,z+38},{x+36*rake-11,z+36},{x+26*rake-17,z+26}},1.4,BLACK,s*19);
                for(double h:{-34.,17.}){
                    double u=x+rake*h;
                    span({u,19*s,z+h},{u,22*s,z+h},5.6,4.7,METAL,10);
                    rod({u-3,22*s,z+h+2},{u+3,22*s,z+h-2},1,BLACK,6);
                }
            }
        };
        handle(-286,-63,.27);
        handle(62,-82,.30);
        // Верхняя тяга проходит в двух направляющих, между ней и
        // барабаном остаётся узкий сквозной просвет.
        tube(-259,102,48,12,DARK);
        caseAt(-233,-178,0,27,26,6,DARK);
        caseAt(-233,-166,0,48,15,16,DARK);
        tube(-35,50,48,17,DARK);
        caseAt(-34,49,0,31,16,8,DARK);
        tube(49,102,48,14,DARK);
        tube(-260,-234,48,13,DARK);
        rod({-255,-21,40},{-255,12,40},6,METAL);
        for(double s:{-1.,1.}){
            rod({-208,s*12,32},{-208,s*27,32},5,METAL);
            for(double x:{-305.,-291.,-239.})
                rod({x,s*15,12},{x,s*17,12},3,BLACK,8);
            for(double x:{-25.,-6.,15.,37.})
                rod({x,s*14,31},{x,s*17,31},3,BLACK,8);
        }
        // Непрерывная развёртка вдоль ствола. Не растягиваем один
        // фрагмент атласа на всю длину каждой грани цилиндра.
        auto anchor=grips.at("wto_mm1");
        for(size_t i=0;i<vertices.size();i++){
            auto [x,y,z]=vertices[i];
            int shade=int(uv[i][1]*8);
            double v=(uv[i][1]*8-shade-.5)*.62;
            if(abs(normals[i][0])<.01 && abs(normals[i][1])<.99999)
                v=-.31*normals[i][2];
            double u=.58+.92*x+.49*y+.08*z;
            if(i<coverEnd){
                // На плоском торце нужна собственная проекция. На ободе
                // координата вдоль оси не должна зависеть от нормали.
                double height=z-axis*.001;
                bool end=abs(normals[i][0])>.99;
                u=.5+(end?y:height+.31*y)*1.62;
                v=end?height*3.2:(x+.19)*8.4;
            }
            uv[i]={float(u),float((shade+.5+v)/8)};
            vertices[i]={float(scale*x+(1-scale)*anchor[0]*.001),float(scale*y),
                         float(scale*z+(1-scale)*anchor[1]*.001)};
        }
    }

    void m79(){
        // Полосы атласа М-21: орех, тёмное дерево, сталь, воронение, кромка, резина.
        constexpr int walnut=0,stain=1,steel=2,blue=3,highlight=4,pad=5;
        // Гребень сильно выступает над шейкой. Низ ложи почти горизонтальный.
        loft({{-501,47,23,64},{-478,48,25,64},{-455,44,25,57},{-438,38,24,50},
              {-419,35,23,45},{-339,27,21,37},{-318,23,19,32},{-301,13,18,29},
              {-289,5,18,31},{-279,4,18,32},{-268,8,18,30},{-252,18,19,30},
              {-229,29,21,31},{-198,34,23,33},{-163,35,22,33}},walnut,14);
        profile({{-524,-16},{-498,-17},{-498,112},{-517,112},{-524,103}},23,pad);
        caseAt(-502,-496,0,47,25,65,stain);
        caseAt(-459,-430,0,-13,9,5,blue);
        rod({-449,-9,-18},{-449,9,-18},4,steel);
        loft({{-178,31,23,29},{-158,35,26,34},{-139,35,26,34},
              {-38,30,22,26},{-26,33,21,22}},blue,12);
        caseAt(-165,-33,0,20,24,17,steel);
        caseAt(-207,-154,0,68,8,5,blue,7);
        caseAt(-181,-113,0,72,10,6,blue);
        rod({-204,-8,69},{-204,8,69},6,highlight);
        for(double y:{-24.,24.}){
            rod({-42,y-4,16},{-42,y+4,16},8,highlight);
            rod({-158,y-3,33},{-158,y+3,33},6,blue);
        }
        rod({-207,0,9},{-202,0,-24},3,blue);
        rod({-202,0,-24},{-190,0,-31},3,blue);
        rod({-190,0,-31},{-164,0,-29},3,blue);
        rod({-164,0,-29},{-153,0,-21},3,blue);
        rod({-153,0,-21},{-151,0,10},3,blue);
        rod({-188,0,12},{-192,0,-9},4,steel);
        rod({-192,0,-8},{-185,0,-18},3,steel);
        tube(-159,m79End,47,26,steel,0,pad);
        tube(-164,-135,47,28,blue);
        tube(-150,-143,47,29,steel);
        tube(207,219,47,27,blue);
        loft({{-46,13,20,10},{-33,14,29,15},{89,14,28,15},
              {107,16,26,13},{115,21,20,9}},walnut,12);
        caseAt(-30,109,0,22,26,3,stain);
        rod({68,0,3},{68,0,-7},5,blue);
        // Рамка с открытым просветом и ползунком.
        caseAt(36,71,0,76,16,6,blue);
        rod({54,-23,82},{54,23,82},8,steel);
        for(double y:{-15.,15.})rod({54,y,80},{46,y,207},4,blue,8);
        caseAt(40,52,0,206,19,4,blue);
        caseAt(44,62,0,126,22,5,steel);
        caseAt(47,60,0,133,6,4,blue);
        rod({52,-25,126},{52,-19,126},8,highlight);
        for(int j=0;j<7;j++)bar(44,51,140+9*j,2,1,highlight,-18);
        caseAt(177,208,0,73,9,5,blue);
        caseAt(192,202,0,84,3,9,blue);
    }

    void m320(){
        // Отдельный M320. Скруглённая пятка, выдвижные тяги и защёлка.
        strip({{-434,0,-58,19,16},{-437,0,-50,28,21},{-439,0,-28,30,22},
               {-439,0,112,30,22},{-436,0,124,25,20},{-433,0,129,17,17}},RUBBER);
        for(int z=-37;z<=106;z+=9)bar(-472,-463,z,18,2,DARK);
        for(double s:{-1.,1.}){
            caseAt(-459,-426,s*21,34,3,68,DARK);
            caseAt(-448,-432,s*24,34,2,63,METAL);
            caseAt(-427,-200,s*12,74,7,8,METAL);
            caseAt(-427,-207,s*12,79,8,2,EDGE);
        }
        rod({-384,-9,75},{-384,5,96},6,DARK);
        caseAt(-370,-52,0,62,20,13,DARK);
        caseAt(-336,-164,0,31,20,24,METAL);
        caseAt(-288,-85,0,12,17,14,RUBBER);
        strip({{-300,0,-124,22,14},{-299,0,-118,25,16},{-280,0,-49,24,17},
               {-279,0,-37,25,17},{-289,0,-22,32,18},{-300,0,-4,36,19},{-300,0,21,36,19}},RUBBER,-.23);
        bar(-325,-276,-121,17,4,BLACK);
        for(double y:{-19.,19.}){
            caseAt(-315,-291,y,-95,2,4,DARK,78);
            rod({-318,y-4,47},{-318,y+4,47},10,BLACK);
            caseAt(-330,-299,y,4,4,5,DARK,22);
            rod({-306,y-6,16},{-306,y+6,16},6,METAL);
        }
        bar(-267,-202,-56,8,3,DARK,0,-7);
        bar(-203,-190,-63,8,3,DARK,0,4);
        strip({{-191,0,-60,4,8},{-185,0,-53,4,8},{-177,0,5,5,8}},DARK);
        strip({{-217,0,-48,3,4},{-224,0,-42,3,4},{-227,0,-27,4,4},{-223,0,6,6,5}},BLACK);
        // Поворотный кожух с двумя открытыми продольными пазами по бокам.
        tube(-282,m320End,47,28,DARK,0,BLACK);
        tube(-251,47,40,31,BLACK);
        caseAt(-289,76,0,79,25,13,METAL);
        caseAt(-277,86,0,5,23,9,DARK);
        for(double s:{-1.,1.}){
            double y=s*29;
            caseAt(-285,66,y,70,6,13,METAL);
            caseAt(-285,66,y,11,6,9,DARK);
            for(double x:{-279.,-247.,-222.})caseAt(x,x+13,y,39,6,31,METAL);
            for(double x:{-271.,-185.,-80.,21.})rod({x,23*s,68},{x,37*s,68},4,BLACK);
            caseAt(45,76,y,41,5,31,METAL);
            caseAt(24,52,y,54,5,5,METAL,-15);
            caseAt(24,52,y,24,5,5,METAL,15);
        }
        tube(73,98,47,32,METAL);
        for(int x=79;x<99;x+=7)tube(x,x+3,47,34,DARK);
        tube(109,120,47,30,BLACK);
        caseAt(-41,83,0,-4,20,6,BLACK);
        rod({43,-22,-25},{43,22,-25},19,DARK);
        rod({43,-24,-25},{43,24,-25},10,METAL);
        strip({{39,0,-147,10,12},{35,0,-139,18,15},{34,0,-122,20,17},
               {41,0,-41,18,16},{43,0,-8,20,18}},RUBBER);
        for(int z=-128;z<-94;z+=6)bar(14,32,z,17,2,BLACK);
        // Откидная рамка слева. Просветы под мостиком и между стойками.
        caseAt(-199,-101,-29,84,12,9,BLACK);
        for(double x:{-193.,-119.})caseAt(x,x+16,-36,104,8,21,DARK);
        bar(-223,-51,124,9,8,METAL,-36);
        for(double x:{-220.,-57.})rod({x,-49,124},{x,-26,124},10,BLACK);
        for(double y:{-42.,-30.}){
            bar(-221,-212,128,2,4,DARK,y,42);
            bar(-213,-203,169,2,4,DARK,y,58);
            bar(-65,-57,129,3,5,DARK,y,29);
        }
        caseAt(-207,-199,-36,226,9,4,METAL);
        caseAt(-62,-53,-36,157,8,4,BLACK);
    }

    Bytes build(const string& id){
        if(id=="wto_m60"){
            m60();
            return serialize(id,{.295073f,-.00745f,.067455f});
        }
        if(id=="wto_m79")m79();
        else if(id=="wto_mm1")mm1();
        else if(id=="wto_m320")m320();
        else throw runtime_error(id);
        return serialize(id,{.285815f,.001338f,.062914f});
    }
};
}
