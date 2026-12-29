// Condor UR-425. Координаты деталей в миллиметрах, X направлен к носу.
#include "condor_wheels.h"
#include "condor_finish.h"
static void condorMesh(Vehicle& v,bool wreck){
    map<string,V> pivots={{"bashnya",{0,0,2.18f}},{"turret01",{.44f,.14f,.26f}}};
    if(!wreck)pivots["turret02"]={.44f,-.14f,.26f};
    condorWheelPivots(v,pivots);
    restFrames(v,pivots);
    auto world=locations(v);
    for(auto& p:v.parts)p.clear();
    condorWheels(v,wreck);
    auto add=[&](string name,Weapon& w){
        v.at(name).append(w);
    };
    auto tube=[](Weapon& w,Point a,Point b,double radius,int shade,int cap=-1){
        auto d=Weapon::unit(b-a);
        auto u=Weapon::unit(Weapon::cross(d,abs(d[2])<.9?Point{0,0,1}:Point{0,1,0}));
        auto side=Weapon::cross(d,u);
        vector<Ring> rings(2);
        for(int i=0;i<10;i++){
            double angle=i*pi/5;
            auto off=(u*cos(angle)+side*sin(angle))*radius;
            rings[0].push_back((a+off)*.001);
            rings[1].push_back((b+off)*.001);
        }
        w.join(rings,shade,cap,-1);
    };
    // Узкое днище между колёсами. Подкрылки образуют настоящий вырез в нижнем листе.
    Weapon hull(false);hull.uvLength=.01;
    vector<Ring> sections;
    for(auto [x,b,arch,waist,width,top,roof]:vector<array<double,7>>{
        {-3000,902,925,1470,1070,1900,817},{-2780,605,747,1510,1235,2180,845},
        {-2380,478,659,1510,1235,2180,845},{-2240,478,977,1510,1235,2180,845},
        {-1910,478,1200,1510,1235,2180,845},{-1310,478,1200,1510,1235,2180,845},
        {-1020,478,934,1510,1235,2180,845},{-930,478,594,1510,1235,2180,845},
        {930,478,594,1510,1235,2180,845},{1020,478,934,1510,1235,2180,845},
        {1300,478,1200,1510,1235,2100,875},{1870,478,1200,1510,1235,1897,935},
        {2210,478,1000,1510,1235,1776,970},{2380,514,715,1450,1165,1716,962},
        {2660,683,805,1280,1030,1616,930},{3030,1045,1080,1100,874,1484,874}}){
        Ring ring;
        double y=width-(waist-arch)*.365;
        for(auto [a,h]:vector<Pair>{{505,b},{505,arch},{y,arch},{width,waist},{roof,top},
                                    {-roof,top},{-width,waist},{-y,arch},{-505,arch},{-505,b}})
            ring.push_back({x*.001,a*.001,h*.001});
        sections.push_back(ring);
    }
    hull.join(sections,GREEN,-1,-1);
    // Временная метка основных бронелистов до развёртки всей машины.
    for(auto& uv:hull.uv)uv[1]=1;
    v.at("korpus").append(hull);
    Weapon w(false);w.uvLength=.01;
    // Надписи лежат в плоскости бронелиста. Локальная ось U идёт слева направо.
    auto marking=[&](Point origin,Point u,Point up,double size){
        auto stroke=[&](double a,double b,double c,double d){
            double len=hypot(c-a,d-b),du=.075*(d-b)/len,dv=-.075*(c-a)/len;
            Ring line;
            for(auto [x,z]:vector<Pair>{{a+du,b+dv},{c+du,d+dv},{c-du,d-dv},{a-du,b-dv}})
                line.push_back((origin+(u*x+up*z)*size)*.001);
            w.face(line,BLACK);
            reverse(line.begin(),line.end());w.face(line,BLACK);
        };
        for(double x:{-.76,-.22,.13,.73})stroke(x,0,x,1);
        stroke(-.835,.075,-.145,.075);stroke(.13,.96,.73,.04);
    };
    for(double s:{-1.,1.}){
        for(double axle:{-1637.5,1637.5}){
            // Тонкие гнутые крылья со срезанными углами и тёмной изнанкой.
            vector<Ring> rim;
            for(auto [x,h,y]:vector<array<double,3>>{{-644,935,1055},{-322,1215,1232},
                    {211,1215,1232},{570,1020,1120},{654,927,1050}}){
                Ring r;
                for(auto [a,z]:vector<Pair>{{900,h-48},{y,h-48},{y,h},{900,h+83}})
                    r.push_back({(axle+x)*.001,s*a*.001,z*.001});
                if(s<0)reverse(r.begin(),r.end());
                rim.push_back(r);
            }
            w.join(rim,GREEN,-1,-1);
            w.bar(axle-656,axle-628,702,157,212,RUBBER,s*974);
        }
        // Граница двери следует за изломом борта, петли на заднем крае.
        string cap=s>0?"cap01":"cap02";
        Weapon door(false);door.uvLength=.01;
        auto panel=[&](double a,double b,double h,double width,int color,double delta){
            auto sheet=[&](double z){return s*(1235+(z<1510?.365:-.582)*(z-1510)+delta);};
            door.strip({{36,sheet(a),a,width,h},{36,sheet(1510),1510,width,h},
                        {36,sheet(b),b,width,h}},color);
        };
        panel(605,2130,10,377,EDGE,8);
        panel(626,2110,10,359,GREEN,21);
        door.bar(194,337,1350,33,12,METAL,s*1225);
        for(double z:{978.,1630.})door.bar(-385,-288,z,32,31,EDGE,s*(z<1500?1060:1198));
        if(wreck)add("korpus",door);
        else{
            auto m=world.at(cap);
            moveGun(door,{-m[12],-m[13],-m[14]});
            add(cap,door);
        }
        tube(w,{-188,s*954,688},{-150,s*1065,489},16,EDGE);
        tube(w,{-150,s*1065,489},{189,s*1065,489},16,EDGE);
        tube(w,{189,s*1065,489},{235,s*954,688},16,EDGE);
        for(double x:{-1700.,-589.,532.}){
            w.strip({{x,1005*s,1942,132,27},{x,933*s,2066,132,27}},EDGE);
            w.strip({{x,1027*s,1963,91,16},{x,979*s,2045,91,16}},DARK);
            for(double dz:{0.,81.})w.bar(x-123,x+123,1750+dz,34,11,EDGE,(1113-.582*dz)*s);
            w.bar(x-77,x+77,1786,28,33,GREEN,s*1108);
        }
        marking({-1140,1219*s,1552},{-s,0,0},{0,-.582*s,1},368);
        tube(w,{-2650,893*s,2161},{1070,893*s,2161},24,EDGE);
        // Пакеты дымовых гранат на кормовых скулах, с защитной дугой.
        w.bar(-2640,-1900,1802,87,42,EDGE,s*1105);
        for(int i=0;i<6;i++){
            double x=-2575+i*119;
            tube(w,{x,s*1090,1804},{x-49,s*1215,2050},53,GREEN);
            tube(w,{x-49,s*1215,2050},{x-57,s*1233,2084},54,DARK,BLACK);
        }
        tube(w,{-2700,s*1271,1974},{-1850,s*1271,1974},16,GREEN);
        for(double x:{-2700.,-1850.})tube(w,{x,s*1271,1974},{x,s*940,1974},16,GREEN);
        w.bar(-2230,-890,2194,312,17,EDGE,s*357);
        w.bar(-2200,-920,2213,284,12,GREEN,s*357);
        for(double x:{-2060.,-1040.})w.bar(x-55,x+55,2229,26,22,METAL,s*633);
        // Буксирные проушины, фары, габариты.
        w.ring(2680,2785,826,53,EDGE,740*s);
        tube(w,{2720,740*s,829},{2830,740*s,946},21,GREEN);
        w.ring(2710,2910,1612,113,GREEN,s*604);
        w.ring(2904,2924,1612,98,EDGE,s*604);
        w.ring(2921,2930,1612,80,METAL,s*604,DARK);
        w.ring(2925,2934,1637,41,EDGE,s*622);
        w.bar(2760,2850,1607,54,46,GREEN,s*772);
        w.bar(2850,2861,1607,32,26,KHAKI,s*772);
        w.bar(-3065,-2970,1186,165,90,EDGE,s*773);
        w.ring(-3078,-3058,1191,62,KHAKI,s*774);
    }
    // Передний щит и люк. Левое стекло поднято над пологой плитой моторного отсека.
    w.bar(3022,3052,1299,858,192,EDGE);
    w.bar(3050,3062,1316,806,151,GREEN);
    w.bar(3060,3074,1409,154,38,DARK);
    marking({3068,0,1192},{0,1,0},{0,0,1},166);
    for(double y:{-618.,618.})w.bar(3062,3081,1311,26,52,METAL,y);
    w.bar(2150,2730,1802,250,19,EDGE,1,-206);
    w.bar(2180,2695,1803,225,12,GREEN,1,-184);
    w.bar(960,1735,2202,350,28,DARK,-410,-246);
    for(int i=0;i<13;i++)w.bar(1000+i*58,1037+i*58,2229-i*18.6,350,16,GREEN,-410,4);
    marking({2345,-565,1738},{0,1,0},{-.94,0,.335},332);
    w.strip({{1620,544,1770,643,538},{1475,434,2172,432,390}},GREEN);
    w.strip({{2268,526,1779,23,535},{1913,435,2171,23,383}},EDGE);
    w.strip({{2256,484,1817,17,396},{1965,442,2139,17,330}},BLACK);
    w.strip({{2252,484,1837,15,365},{1995,442,2124,15,310}},DARK);
    tube(w,{2269,566,1815},{2122,218,1971},9,EDGE);
    w.strip({{1681,1084,1782,493,23},{1580,848,2147,300,22}},EDGE);
    w.strip({{1682,1082,1814,424,19},{1580,889,2116,264,19}},DARK);
    w.bar(1115,1910,2179,401,21,GREEN,429);
    tube(w,{1100,874,2189},{1916,874,2189},17,EDGE);
    tube(w,{1130,874,2074},{1750,893,2103},12,METAL);
    tube(w,{1855,-822,1887},{1862,-803,2166},17,EDGE);
    tube(w,{1940,-834,1850},{1940,-832,2056},13,EDGE);
    for(double y:{-739.,-337.,337.,739.}){
        w.bar(2994,3055,1497,47,18,EDGE,y);
        w.ring(3060,3090,1302,19,EDGE,y);
        w.bar(3082,3098,1285,6,40,METAL,y);
    }
    for(double s:{-1.,1.}){
        tube(w,{1862,s*803,2166},{2015,s*1320,2212},15,GREEN);
        tube(w,{1940,s*832,2056},{2015,s*1160,2196},12,EDGE);
        w.bar(1980,2038,2090,81,138,EDGE,1325*s);
        w.bar(1972,1982,2090,67,118,DARK,1325*s);
    }
    // Кормовая дверь с окном, наружные короба и шанцевый инструмент.
    w.bar(-3041,-2975,1370,454,532,EDGE);
    w.bar(-3052,-3040,1370,428,510,GREEN);
    w.bar(-3061,-3051,1718,170,75,EDGE);
    w.bar(-3070,-3060,1718,131,45,DARK);
    w.bar(-3078,-3052,1226,90,20,METAL,-310);
    for(double z:{1040.,1520.,1830.})w.bar(-3076,-3006,z,72,23,EDGE,445);
    w.bar(-3071,-3040,973,197,75,DARK);
    for(int i=0;i<5;i++)w.bar(-3076,-3066,958,9,38,EDGE,i*64-128);
    tube(w,{-2570,540,2174},{-2570,540,2390},23,EDGE);
    if(!wreck)tube(w,{-2570,540,2370},{-2690,540,3160},6,DARK);
    for(double s:{-1.,1.}){
        w.bar(-3154,-2950,1558,232,246,EDGE,698*s);
        w.bar(-3164,-3151,1558,215,228,GREEN,698*s);
        marking({-3171,698*s,1455},{0,-1,0},{0,0,1},193);
    }
    add("korpus",w);
    Weapon turret(false);turret.uvLength=.01;
    tube(turret,{0,0,-13},{0,0,80},595,EDGE);
    vector<Ring> armor;
    for(auto [z,rx,ry]:vector<array<double,3>>{{56,640,550},{240,674,571},{474,472,408}}){
        Ring r;
        for(auto [x,y]:vector<Pair>{{1,.54},{.48,1},{-.72,1},{-1,.57},{-1,-.57},{-.72,-1},{.48,-1},{1,-.54}})
            r.push_back({x*rx*.001,y*ry*.001,z*.001});
        armor.push_back(r);
    }
    turret.join(armor,GREEN,-1,-1);
    tube(turret,{-129,71,466},{-129,71,522},290,EDGE);
    tube(turret,{-129,71,522},{-129,71,540},258,GREEN);
    for(double s:{-1.,1.}){
        turret.bar(-311,-79,370,44,55,EDGE,s*488);
        turret.bar(-282,-106,370,29,30,DARK,s*518);
        turret.bar(160,319,406,55,40,EDGE,s*432);
        turret.bar(188,297,409,31,24,BLACK,s*468);
    }
    // Прожектор справа над маской, защитная решётка и кронштейн.
    turret.bar(175,371,479,85,78,EDGE,-284);
    turret.ring(120,491,649,159,GREEN,-270);
    turret.ring(488,513,649,146,EDGE,-270,DARK);
    for(int i=-3;i<=3;i++){
        double q=i*37.,h=sqrt(142*142-q*q);
        turret.bar(511,521,649+q,h,5,EDGE,-270);
        turret.bar(511,521,649,5,h,EDGE,-270+q);
    }
    for(double s:{-1.,1.}){
        tube(turret,{-535,390*s,271},{-583,536*s,492},58,GREEN);
        tube(turret,{-583,536*s,492},{-595,571*s,543},58,DARK);
        tube(turret,{-404,380*s,265},{-398,524*s,453},55,GREEN);
        tube(turret,{-398,524*s,453},{-397,554*s,499},55,DARK);
        tube(turret,{-236,578*s,221},{128,578*s,221},14,EDGE);
    }
    turret.bar(261,419,529,103,54,GREEN,190);
    turret.bar(418,428,529,81,31,DARK,190);
    add("bashnya",turret);
    for(string id:{"turret01","turret02"}){
        Weapon gun(false);gun.uvLength=.01;
        gun.bar(-105,234,0,131,131,EDGE);
        gun.ring(188,284,0,102,GREEN);
        gun.ring(282,408,0,59,DARK);
        gun.ring(402,960,0,25,METAL);
        gun.ring(947,1040,0,35,DARK,0,BLACK);
        if(wreck&&id=="turret02"){moveGun(gun,{.44,-.14,.26});add("bashnya",gun);}
        else add(id,gun);
    }
}

void condor(){
    string box="scripts/lboxes/models/vehicles/";
    auto boxes=original(box+"car_brdm.lbox");
    auto edit=[&](string id,string pos,string dim=""){
        size_t offset=find(boxes,"korpus."+id+"\t");
        for(int i=0;i<3;i++)offset=boxes.find('\t',offset)+1;
        boxes.replace(offset,boxes.find('\t',offset)-offset,pos);
        if(dim.empty())return;
        for(int i=0;i<2;i++)offset=boxes.find('\t',offset)+1;
        boxes.replace(offset,boxes.find('\t',offset)-offset,dim);
    };
    edit("bashnya.turret01.sight01","1.48 0.14 2.44");
    edit("bashnya.turret02.sight01","1.48 -0.14 2.44");
    edit("bashnya.turret","0 0 2.18","1.29 1.15 0.5");
    edit("engine","1.94 -0.55 0.5","1.86 1.1 1.45");
    edit("crew","0.18 0 0.5","1.65 2.36 1.68");
    edit("exhaust_broken_engine","1.55 -0.52 2.21");
    edit("exhaust_broken_turret","-0.18 -0.12 2.6");
    edit("exhaustsmoke01","1.26 -0.57 2.22");
    for(int i=0;i<4;i++)edit("tracks0"+to_string(i+1),string(i<2? "1.6375 ":"-1.6375 ")+(i%2?"1 0":"-1 0"),"1.13 0.375 1.13");
    if(boxes.back()!='\n')boxes+="\r\n";
    boxes+="korpus.cargo\tmodule\tbox\t-1.8 0 0.5\t0 0 0 1\t2.3 2.36 1.68\r\n";
    boxes+="korpus.driver\tmodule\tbox\t1.94 0.55 0.5\t0 0 0 1\t1.86 1.1 1.45\r\n";
    istringstream input(boxes);
    string row,clean;
    while(getline(input,row))clean+=row.substr(0,row.find_last_not_of("\t\r")+1)+"\r\n";
    emit(box+"car_condor.lbox",clean);
    emit(box+"car_condor_burn.lbox",original(box+"car_brdm_burn.lbox"));
    for(bool wreck:{false,true}){
        string suffix=wreck?"_burn":"",id="car_condor"+suffix;
        string tex="condorUN"+suffix;
        auto base=original("models/vehicles/car_brdm"+suffix+".mld");
        Vehicle v(base);
        require(v.encode()==base&&paint(v).at(0)=="vehicle/car_brdm"+suffix,"Condor donor");
        swapString(v.src,"car_brdm"+suffix+".tga",tex+".tga");
        condorMesh(v,wreck);
        emit("textures/vehicle/"+tex+".dds",CondorFinish(v,wreck).bake());
        string mat=wreck?"car_brdm_burn":"car_brdmc";
        emit("materials/models/vehicles/"+id+".mats",mat+" simple/tex_only\r\nTexture = vehicle/"+tex+"\r\n.\r\n");
        auto out=v.encode();
        Vehicle check(out);
        require(check.encode()==out,"Condor round trip");
        // Сохраняем скулу, верх переднего щита и левый край кабины.
        for(Point corner:vector<Point>{{2.21,1.235,1.51},{3.03,-.874,1.484},{2.263,1.082,1.77}}){
            bool found=false;
            for(auto q:check.at("korpus").p)if(norm(unpack(q)-corner)<.002)found=true;
            require(found,"Condor hull profile");
        }
        auto world=locations(check);
        if(!wreck)for(string gun:{"turret01","turret02"}){
            double gap=1e6;
            Point sight{1.48,gun=="turret01"?.14:-.14,2.44};
            for(auto& q:check.at(gun).p)gap=min(gap,norm(worldPoint(world.at(gun),q)-sight));
            require(gap<.042,"Condor sight");
        }
        emit("models/vehicles/"+id+".mld",out);
    }
}
