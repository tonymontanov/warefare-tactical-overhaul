#pragma once
#include "beng12_city.h"

namespace beng {
// Единственная мощёная площадка — терраса бассейна.
// Стоянки и проезды имеют сплошную потёртую поверхность без сетки плит.
inline void courtyardMaterials(Files& files){
    Rng rng{52813};
    for(string type:{"pavers","slabs","turf","garden"}){
        Image out(256,256);
        bool lawn=type=="turf",stone=type=="pavers";
        int size=stone?16:64;
        for(int y=0;y<256;y++)for(int x=0;x<256;x++){
            int u=x+(stone&&(y/size)%2?size/2:0),v=y;
            int edge=min({x,y,255-x,255-y});
            int seam=min(u%size,v%size);
            double wear=sin(x*.07+y*.04)+cos(y*.16-x*.02)+cos(x*.04+y*.03);
            int grain=rng.range(19)-9;
            int c=grain+int(4*wear)+((u/size*79+v/size*27)%13-6);
            if(stone)c+=seam==0?-17:seam==1?4:0;
            int alpha=lawn?min(211,max(0,edge*8+grain)):min(230,edge*70);
            if(lawn){
                // Рваный край дернины плавно переходит в сухую землю.
                double f=sin(.043*x+.019*y)+cos(.067*y-.015*x)+.45*wear;
                alpha=clamp(int(4.5*(edge-5+7*f)+grain),0,clamp(int(169+19*f),110,211));
                c+=rng.range(33)-16+int(5*f);
            }
            out.pixels[y*256+x]=rgba((lawn?99:stone?189:153)+c,(lawn?111:stone?167:146)+c,
                                     (lawn?58:stone?134:133)+c,alpha);
            if(type=="slabs"){
                // Убираем масштабируемые швы между соседними проездами.
                int grit=grain+int(3*wear+3*sin(.11*x+.13*y)*cos(.19*y));
                int opacity=clamp(23*edge+grain,0,172);
                out.pixels[y*256+x]=rgba(149+grit,140+grit,123+grit,opacity);
            }
            if(type=="garden"){
                // Грядки вдоль стен теплиц. У торцов остаются проходы.
                double f=sin((y+1.6*wear)*.36);
                int ridge=clamp(grain+int(4*wear+21*f),-52,52);
                out.pixels[y*256+x]=rgba(106+ridge,82+ridge,56+ridge,min(218,edge*12));
            }
        }
        files["basis/textures/decals/beng12_"+type+".tga"]=tga(out);
    }
}

inline void City::compoundDetails(){
    auto drive=[&](const Path& line,double w,string kind){
        for(size_t i=1;i<line.size();i++){
            auto [x,y]=line[i-1];auto [u,v]=line[i];
            double len=hypot(u-x,v-y);
            int n=kind=="slabs"?1:int(ceil(len/11));
            for(int j=0;j<n;j++){
                double f=(j+.5)/n;
                surface(kind,x+(u-x)*f,y+(v-y)*f,deg(atan2(u-x,v-y)),len/n+.12,w);
            }
        }
    };
    auto hedge=[&](Point a,Point b){
        int n=max(1,int(round(dist(a,b)/2.45)));
        for(int i=0;i<=n;i++){
            double t=double(i)/n;
            object(i%3?"tr_bush02a":"tr_bush03c",a.first+(b.first-a.first)*t,
                   a.second+(b.second-a.second)*t,(37*i)%360);
        }
    };
    // Движок группирует декали по текстуре. У газона отдельные полосы,
    // иначе он закрывает мощение независимо от порядка записей.
    surface("turf",243,306,15,19,7);
    surface("turf",248,341,15,23,9);
    surface("turf",254,369,15,25,19);
    surface("turf",279,338,15,23,10);
    surface("turf",261,245,15,9,29);
    surface("turf",290,250,15,15,18);
    surface("turf",241,257,15,25,11);
    surface("turf",299,249,15,22,10);
    surface("turf",285,359,15,18,14);
    surface("turf",266,298,15,15,13);
    surface("turf",278,303,15,18,9);
    drive({{219,238},{231,280},{234,314},{235,358},{258,442}},8,"slabs");
    drive({{231,280},{260,274},{309,272}},7.6,"slabs");
    // Один проезд вдоль восточной кромки стоянки у B.
    drive({{309,272},{318,309}},6.4,"slabs");
    surface("turf",243,285,15,12,10);
    surface("turf",265,282,3,6,16);
    surface("turf",208,259,15,9,16);
    surface("turf",202,246,15,5,14);
    surface("turf",213,293,10,26,14);
    surface("turf",228,294,6,27,5);
    hedge({203,249.4},{209,247.8});
    object("tr_palm03_01",198,250.8,15);
    object("tr_cypress_01",242,287,90);
    object("com_street_lamp01",256,282,15);
    object("com_bench03",262,282,0);
    object("com_flowerbed_01",258,282,15);
    hedge({245,352},{247.5,361});
    hedge({256,364},{262,362.5});
    object("com_fountain02",264,350,15);
    for(int sign:{-1,1}){
        object("com_bench01",264+sign*6.8,350-sign*1.8,sign>0?105:285);
        object("com_flowerbed_01",264+sign*10,350-sign*1.7,105);
        object("com_street_lamp01",264+sign*5,350+sign*6,15);
    }
    // Разворотная площадка у служебных корпусов B и TOC.
    surface("slabs",296,299,0,49,23);
    hedge({309,312},{309,316});
    object("ar_tent_02",326,270,15);
    object("ar_tent_01",332,269,15);
    for(int x:{326,332}){
        object("com_chair_01",x-1,267,30);
        object("com_chair_01",x+1,271,210);
        object("com_flowerbed_01",x+1,277);
    }
    hedge({321,283},{324,296});
    hedge({356,277},{360,291});
    hedge({369,300},{378,334});
    hedge({354,328},{359,346});
    object("com_bench01",361,319,105);
    object("com_bench01",362,338,105);
    object("com_street_lamp01",363,327,15);
    // Единая терраса по осям бассейна. Боковые скамейки стоят на грунте.
    surface("pavers",265,259,15,19,24);
    surface("turf",203,393,0,70,16);
    surface("turf",220,397,0,48,10);
    surface("turf",286,398,0,64,18);
    surface("turf",205,324,9,65,10);
    surface("turf",220,334,5,50,8);
    // Полоса движения и площадка для высадки возле LOAD остаются свободны.
    hedge({199,256},{211,253});
    hedge({201,261},{212,258});
    object("com_street_lamp01",216.5,261,15);
    object("com_bench03",214,271,15);
    object("com_flowerbed_03",208,264,105);
    for(auto [x,y]:Path{{187,284},{191,300},{198,302},{200,310},{202,322},
                        {204,334},{207,347},{209,358}}){
        object("tr_leafstree_03",x,y,x*7);
        object("tr_bush02b",x+2,y-2,y);
        object("tr_bush04a",x+2,y+2,x);
    }
    for(int i=0;i<8;i++){
        object("tr_bush02a",219+i*.5,281+i*2.7,i*37);
        object("tr_bush02a",250+i*2.8,248-i*.75,i*35);
    }
    object("com_bench03",216,302,103);
    object("com_bench03",216,336,103);
    object("com_street_lamp03",216,307,180);
    object("ar_vase_03",215,334);
    object("ar_vase_03",216,338);
    // Сад между бассейном и навесами у B.
    surface("turf",328,220,105,43,5);
    surface("turf",330,233,105,35,7);
    surface("turf",347,244,15,15,22);
    hedge({314,224},{344,216});
    hedge({316,234},{334,229});
    for(auto [x,y]:Path{{311,224},{324,220},{337,217},{349,214},
                        {349,227},{342,239},{353,244},{357,236}})
        object("tr_palm03_01",x,y,x*7);
    for(auto [x,y]:Path{{319,231},{338,226}}){
        object("com_bench01",x,y,15);
        object("ar_vase_01",x-2,y+.5,15);
        object("ar_vase_01",x+2,y-.5,15);
    }
    object("com_street_lamp01",310,234,15);
    object("com_street_lamp01",348,223,15);
    // Деревянная ограда и затенённая скамья по южную сторону стоянки.
    surface("turf",284,333,158,12,8);
    surface("turf",301,334,158,16,8);
    surface("turf",314,327,15,12,9);
    object("com_bench01",300,332,68);
    object("com_flowerbed_01",299,329,0);
    object("tr_palm03_01",305,326,0);
    object("tr_palm03_01",286,337,90);
    hedge({290,326},{285.5,336.5});
    object("com_street_lamp01",293,342,15);
    surface("turf",326,355,105,37,8);
    hedge({315,359},{337,353});
    for(auto [x,y]:Path{{306,353},{314,356},{327,353},{338,351},{351,349}})
        object("tr_palm03_01",x,y,x+y);
    for(int y=370;y<=430;y+=4){
        if(y<410||y>416)object("tr_bush02b",296,y,6*y);
        if(y<=414)object("tr_bush02a",225,y,3*y);
    }
    for(int y:{382,403}){
        object("com_bench03",270,y,0);
        object("ar_pot_01",270,y+2,0);
        object("com_bench03",217,y+5,180);
        object("ar_pot_01",217,y+7,0);
    }
    for(int y:{375,394,414}){
        object("com_street_lamp03",277,y,180);
        object("com_street_lamp03",209,y,0);
    }
    // Размеченная парковка доходит до кромки основного проезда.
    // Место у поста и хозяйственные дворы оставляем грунтовыми.
    drive({{487,659},{487,617.5}},8.5,"slabs");
    surface("slabs",502.5,631,0,27,23);
    surface("turf",480,616,0,10,9);
    surface("turf",502,601,0,10,16);
    surface("turf",526,601,0,9,23);
    surface("turf",478,585,0,5,13);
    surface("turf",463,591,0,16,12);
    surface("turf",535,638,0,9,10);
    surface("turf",462,643,0,5,13);
    surface("turf",531,578,0,28,8);
    surface("turf",545,642,0,6,26);
    object("us_penthouse",555,611,0);
    for(int y:{607,609,611,613}){
        object("us_crate_01",555,y,90);
        object("us_crate_02",556.5,y,90);
    }
    object("com_bench03",503,597,90);
    object("com_bench03",529,596,90);
    object("com_street_lamp01",507,597,0);
    object("com_street_lamp01",532,596,0);
    object("us_mil_entrance_02",477,646,0);
    object("us_mil_barrier",472,647,90);
    object("us_mil_barrier",503,646,90);
    for(int x:{476,479,496,499})object("us_bet_barrier_01",x,649,90);
    // Перед штабом оставляем обзор на перекрёсток и разрыв у поста.
    surface("turf",465,655,92,19,4);
    for(double x:{510.,532.,554.})
        surface("turf",x,654-(x-510)*.038,92.2,22,4);
    for(auto [x,y]:Path{{458,655},{462,655},{468,655},{505,654},{510,654},
                       {521,654},{525,653},{543,653},{558,652},{562,652}})
        object("tr_bush03c",x,y,x*7);
    // Карман на противоположной стороне дороги. Средние места пусты
    // для высадки D. У торца жилого ряда — маленький тенистый сквер.
    surface("slabs",521,684,90,30,10);
    for(double x:{510.,514.,518.,522.,526.,530.,534.}){
        auto d=pad;d["texture"]="decals/parking_line_decal_01";
        d["position"]=pos(x,685);d["orientation"]=rotation(0);
        d["scale"]=xyz(.58,.68,0);push(d);
    }
    object("car_fiat_old",510,685,180);
    object("car_mazda_old",514,685,2);
    for(double y:{681.,687.}){
        object("com_tree_bed01",540,y);
        object("tr_cypress_01",540,y,0);
        object("com_flowerbed_01",544,y);
    }
    object("com_bench01",540,684,90);
    object("com_bench01",544,684,270);
    // Разметка и укрытия по двум сторонам въезда, без барьеров поперёк дороги.
    for(int side:{-1,1}){
        object("us_crate_01",487+side*13,642,90);
        object("us_crate_02",487+side*13,644,90);
    }
    for(int i=0;i<4;i++){
        object("us_crate_01",496+1.8*i,586,90);
        object("us_crate_02",496+1.8*i,584,90);
    }

    // Задний сад. Входы в корпуса и полоса от ворот до стоянки свободны.
    object("ar_pool_01",265,259,15);
    auto water=pad;
    water["texture"]="decals/beng12_pool";
    water["position"]=pos(265,259);water["orientation"]=rotation(15);
    water["scale"]=xyz(1.46,2.39,0);push(water);
    for(auto [x,y]:Path{{247,253},{249,252},{252,251},{255,251},{256,250},
                        {276,246},{279,245},{282,244},{285,243},{287,242},{290,241},
                        {245,282},{246,284},{244,286},{244,288},{246,289},{249,290}})
        object("tr_bush02a",x,y,x-y);
    for(auto [x,y]:Path{{249,257},{244,294},{283,247},{292,266}})
        object("tr_palm03_01",x,y,x*2);
    object("com_bench03",250,262,105);
    object("ar_pot_02",250,259);
    object("ar_vase_03",251,264);
    object("com_bench03",283,262,285);
    object("ar_pot_02",282,260);
    object("ar_pot_02",284,264);
    for(int i=0;i<4;i++)object("ar_pool_01_shezlong_01",259+i*3,253-i*.8,15);
    for(auto [x,y]:Path{{247,268},{251,268},{277,258},{282,257},{283,252},{287,251},
                        {320,261},{327,259},{333,258},{362,294},{356,348},{365,345},
                        {274,333},{277,331},{242,319},{248,338},{249,341},{288,350}})
        object("tr_bush01a",x,y,x+y);
    for(auto [x,y]:Path{{248,266},{281,260},{324,262},{337,258},{307,338},{367,343},
                        {220,296},{222,321},{297,242},{279,336},{271,418},{237,397}})
        object("tr_palm02_01",x,y,x+2*y);
    for(auto [x,y]:Path{{246,265},{249,264},{277,251},{275,252},{221,324},{219,325},
                        {245,362},{248,360},{284,360},{290,378},{310,337},{308,335}})
        object("kamen_02",x,y,y);
    object("ar_tent_03",260,249,15);
    object("ar_tent_01",266,247.5,15);
    object("com_bench03",275,312,15);
    object("ar_pot_02",275,315);
    object("ar_vase_01",248,313);
    object("com_chair_01",276,269,165);
    object("com_chair_01",279,268,210);
    // Радиопост рядом с восточным корпусом, палатка у северной ограды.
    object("us_mil_tent_01",549,564,90);
    object("us_parantenn_01",564,561,180);
    object("us_mil_container_02",500,590,90);
    object("us_mil_tent_02",473,577,0);
    object("us_watchtower_03",457,561,45);
    object("us_mil_container_01",473,562,89);
    object("us_mil_container_02",473,566,89);
    object("us_parantenn_01",463,572,160);
    object("us_condition_01",464,577,180);
    object("us_mil_container_01",550,602,90);
    object("loc_blockpost_house",467,634,175);
    object("us_mil_container_01",509,560,88);
    object("us_mil_container_02",517,560,88);
    object("us_parantenn_01",518,565,90);
    // Места у поста связи и площадка для разгрузки у палатки.
    object("com_chair_01",554,570,125);
    object("com_chair_01",557,569,210);
    object("us_crate_02",559,565,92);
    object("us_crate_02",478,570,87);
    object("sack_pale_01",479,572,80);
    object("sack_dark_01",481,572,105);
    object("com_bench03",475,586,90);
    for(auto [x,y]:Path{{456,569},{458,571},{459,575},{455,579},{461,582},
                        {504,560},{502,562},{535,559},{539,562},{566,569},{565,574}})
        object("tr_bush02b",x,y,x+y);
    for(auto [x,y]:Path{{456,573},{458,579},{502,559},{537,560},{565,571}})
        object("kamen_02",x,y,y);
    for(auto [x,y]:Path{{465,574},{465,576},{467,571},{468,569},{470,570},
                        {481.7,573.5},{481.7,575},{481.7,578.5},{473,632},{473,634},
                        {461,634},{461,636},{463,636},{527,564},{525,564},
                        {529,565},{546,605},{549,605},{557,565},{558,566}})
        object("us_crate_01",x,y,90);
    for(auto [x,y]:Path{{465,581},{466,583},{481,581},{481,582},{547,599},{561,570},
                        {561,571},{526,561},{475,631},{463,633},{466,608}}){
        object("com_barrel_old_01",x,y,25);
    }
    for(auto [x,y]:Path{{484,580},{490,580},{503,564},{511,564},{467,616},{539,593},
                        {533,605},{526,603},{516,599},{498,612},{457,632},{535,640}})
        object("kamen_02",x,y,x+y);
    for(auto [x,y]:Path{{464,591},{466,593},{482,585},{475,613},{488,560},
                        {495,599},{535,618},{538,579},{537,584},{527,599},
                        {524,599},{522,599},{568,612},{566,610},{525,643}})
        object("tr_bush03c",x,y,x-y);
    for(auto [x,y]:Path{{465,588},{473,615},{486,579},{522,589},{535,600},
                        {536,562},{569,621},{465,640},{544,601}})
        object("tr_palm03_01",x,y,x*3+y);
    wall({{464,585},{464,580}},false);
    wall({{483,580},{483,571}},false);
    wall({{523,562},{532,562}},false);
    wall({{468,623},{475,623}},false);
    wall({{541,621},{549,621}},false);
    for(auto [x,y]:Path{{497,626},{497,632},{499,636},{499,642},
                        {509,627},{509,635},{509,642},{461,610},
                        {290,302},{290,310},{290,318},{302,293},{302,301}}){
        auto d=pad;d["texture"]="decals/parking_line_decal_01";
        d["position"]=pos(x,y);d["orientation"]=rotation(90);d["scale"]=xyz(.58,.68,0);push(d);
    }
    for(int i=0;i<4;i++){
        object("us_crate_01",541+2*i,571);
        object("us_crate_02",567,602+2*i);
    }
    for(auto [x,y]:Path{{488,573},{489,569},{458,578},{457,582},{540,576},{562,576},
                        {525,582},{528,585},{570,637},{549,641},{514,618},{515,620},
                        {533,617},{536,618},{499,606},{481,616},{471,643}})
        object("tr_bush02a",x,y,x-y);
    for(auto [x,y]:Path{{489,571},{459,579},{529,583},{533,618},{516,619},{463,638}})
        object("kamen_02",x,y,x+y);
    for(auto [x,y]:Path{{486,563},{526,567},{539,573},{564,639},{460,628},{495,607}})
        object("tr_cypress_01",x,y,x+y);
    // На пустыре остаётся сквозной проход с востока вдоль ряда парников.
    auto greenhouse=models.at("ar_pool_01");
    greenhouse["script_id"]="scripts/species/buildings.txt#beng12_greenhouse";
    models["beng12_greenhouse"]=greenhouse;
    for(auto [x,y]:Path{{604,543},{627,541},{650,539},{621,605},{644,603},{667,601}}){
        object("beng12_greenhouse",x,y,95);
        surface("garden",x,y+6,95,20,5);
        surface("garden",x,y-6,95,20,5);
        plan.rectangle(x-9,y-3,x+9,y+3,rgb(0x9ea88a));
        paint.rectangle(x-10,y-4,x+10,y+4,rgb(0x656565));
        for(int i=0;i<5;i++)object(i%2?"tr_bush01a":"tr_bush02b",x-8+i*4,y+6-.35*i,y+i);
    }
    for(auto [x,y]:Path{{587,555},{589,558},{601,594},{604,598},{629,557},{628,554},
                        {666,586},{671,585},{679,565},{690,577},{693,579},{608,616}}){
        object("kamen_09",x,y,x+y);
        object("tr_bush04a",x+2,y-2,x+y);
    }
    // Кромка поля. Колеи идут от просёлка к торцу парников.
    drive({{581,516},{581,535},{590,550},{596,554},{661,549}},2.8,"garden");
    for(auto [x,y]:Path{{593,545},{612,561},{624,558},{663,556},{668,581},{678,590},{652,591},{637,589},{586,581}}){
        object("tr_bush04a",x,y,x*3);
        object("tr_bush01a",x+2.6,y-1,y*2);
        object("kamen_02",x+1,y+1.6,x+y);
    }
    object("ar_handcart_01",669,553,95);
    object("com_barrel_old_01",666,555);
    object("ar_basket_01",668,556);
}

inline void City::districts(){

    auto inside=[](double x,double y){return x>20&&y>20&&x<districtSize-20&&y<districtSize-20;};
    blocks();
    // Сохраняем свободное место между выходами и краем дороги.
    int aprons=0;
    for(auto& d:Dta{binary()}.parse()){
        if(d.kind!="buildings"||!opt(d,"name").empty())continue;
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        if(!sizes.count(key))continue;
        auto [y,x]=d.xy();
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w"));
        auto [w,h,cx,cy]=sizes.at(key);
        for(auto [i,j]:facade(d.sys).doors){
            double X=x+i*sin(t)+j*cos(t),Y=y+i*cos(t)-j*sin(t);
            // Точка LBOX отмечает выход отряда на улицу. Она может
            // находиться в нескольких метрах от самой двери.
            double a=clamp(i,cx-w,cx+w),b=clamp(j,cy-h,cy+h);
            double sx=x+a*sin(t)+b*cos(t),sy=y+a*cos(t)-b*sin(t);
            double best=9,dx=0,dy=0;
            for(auto [a,b,r]:streets){
                double len=dist(a,b),u=(b.first-a.first)/len,v=(b.second-a.second)/len;
                double off=(X-a.first)*u+(Y-a.second)*v;
                if(off<0||off>len)continue;
                double signedDist=(X-a.first)*v-(Y-a.second)*u;
                double gap=abs(signedDist)-(r>5?r+.9:r-.3);
                if(gap>=best)continue;
                double side=signedDist>0?1:-1;
                if(side*(v*(X-x)-u*(Y-y))>0)continue;
                dx=-side*v;dy=side*u;best=gap;
            }
            if(best>=9)continue;
            // Выход уже может быть на проезжей части.
            double endX=X+dx*best,endY=Y+dy*best;
            if((endX-sx)*dx+(endY-sy)*dy<.55)continue;
            best=hypot(endX-sx,endY-sy);
            dx=(endX-sx)/best;dy=(endY-sy)/best;
            double elev=deg(atan2(dx,dy));
            Lot path(sx+dx*best*.5,sy+dy*best*.5,best*.5,.92,90-elev);
            if(!lots.clear(path,-.04,true))continue;
            lots.book(path,true);aprons++;
        }
    }
    cout<<"Reserved door approaches: "<<aprons<<'\n';
    auto put=[&](string m,double x,double y,double r,double angle){
        Lot bounds(x,y,r,r);
        if(!inside(x,y)||!models.count(m)||!lots.clear(bounds,.8))return;
        object(m,x,y,angle);lots.book(bounds);
    };
    const Strings trees={"tr_leafstree_02","tr_leafstree_03","tr_palm01_01","tr_palm03_01"};
    const Strings parked={"car_fiat_old","car_mazda_old","car_plymouth_old_01","car_minivan_old"};
    // Машины ставим вдоль дороги, фонарные опоры образуют ряд.
    for(auto [a,b,r]:streets)for(auto [x,y,u,v]:samples(a,b,13,9)){
        double angle=deg(atan2(u,v));
        if(!inside(x,y))continue;
        for(int side:{-1,1}){
            double X=x-v*side*(r+1),Y=y+u*side*(r+1);
            if(rng.range(7)==0){
                double px=x-v*side*(r+2.6),py=y+u*side*(r+2.6);
                Lot bay(px,py,3.3,1.5,90-angle);
                if(inside(px,py)&&lots.clear(bay,.6)){
                    object(rng.choice(parked),px,py,angle+(side<0?180:0));lots.book(bay);
                }
            }else if(r>5&&side==1)put("com_street_lamp03",X-v,Y+u,.55,angle+90);
            else put(rng.choice(trees),X-v*side*1.6,Y+u*side*1.6,1.6,angle);
        }
        if(rng.range(3)==0)continue;
        int side=rng.range(2)?-1:1;
        auto dcl=pad;dcl["texture"]="decals/"+rng.choice({"sand12","sand14","sand17","black13","black15"});
        // Декали с песком и выбоинами относятся к уличной сети.
        if((x>=215&&x<=320&&y>=234&&y<450)||(x>=480&&x<=545&&y>=605&&y<=659))continue;
        dcl["orientation"]=rotation(angle);dcl["position"]=pos(x-v*side*(r-2),y+u*side*(r-2));
        dcl["scale"]=xyz(.72,.63,0);push(dcl);
    }
    // Перед магазинами используем короткую ручную тележку длиной 2,4 м.
    // Длинная модель с двумя оглоблями осталась только у рыночных навесов.
    int yards=0;
    for(auto& d:Dta{binary()}.parse()){
        if(d.kind!="buildings"||!opt(d,"name").empty())continue;
        string key=starts(d.sys,{"ar_house_city_"})?d.sys.substr(14,2):d.sys;
        if(!sizes.count(key))continue;
        auto [y,x]=d.xy();
        double t=2*atan2(d.num("orientation.z"),d.num("orientation.w"));
        double u=sin(t),v=cos(t);
        auto [w,h,a,b]=sizes.at(key);
        bool shop=key=="ar_shop_05", cafe=starts(key,{"ar_cafe_"});
        bool done=false;
        for(int side:{-1,1})for(int corner:{-1,1}){
            double offset=a+corner*(w-2.8);
            double X=x+u*offset+v*(b+side*(h+2.)),Y=y+v*offset-u*(b+side*(h+2.));
            Lot yard(X,Y,2.52,1.58,90-deg(t));
            if(done||!inside(X,Y)||!lots.clear(yard,.32))continue;
            int first=count;
            lots.book(yard);done=true;yards++;
            if(shop){
                object("ar_handcart_02",X-u,Y-v,deg(t));
                object("ar_basket_01",X+1.4*u,Y+1.4*v,deg(t));
            }else if(cafe){
                object("ar_tent_03",X,Y,deg(t));
                object("com_chair_01",X-u,Y-v,deg(t)+65);
                object("com_chair_01",X+u,Y+v,deg(t)-65);
                object("ar_pot_01",X+2*u,Y+2*v,deg(t));
            }else if(yards%4==0){
                object("com_bench01",X-u,Y-v,deg(t)+90);
                object("com_flowerbed_01",X+u*1.25,Y+v*1.25,deg(t));
            }else if(yards%3==0){
                object("com_refuse_container01",X-u,Y-v,deg(t));
                object("com_refuse_bin01",X+u,Y+v,deg(t));
            }else{
                surface("turf",X,Y,deg(t),5,3);
                object("tr_cypress_01",X-u,Y-v,deg(t));
                object("tr_bush02b",X+u,Y+v,deg(t));
            }
            linkYard(d,first);
        }
    }
    cout<<"Furnished yards: "<<yards<<'\n';
    // Углы двух пересекающихся проспектов. Штанга смотрит на проезд.
    for(auto [x,y,a]:vector<tuple<int,int,int>>{
        {698,653,0},{722,677,180},{385,660,0},{405,684,180},
        {693,295,180},{719,271,0},{476,143,0},{493,160,180}})
        put("com_traffic_lights01",x,y,.6,a);
    for(auto [a,b,r]:streets)for(auto [x,y,u,v]:samples(a,b,11,8)){
        if(r<=5)continue;
        for(int side:{-1,1}){
            double X=x-v*side*(r+1.4),Y=y+u*side*(r+1.4);
            Lot bed(X,Y,.83,.83);
            if(!inside(X,Y)||!lots.clear(bed,.38)||!lots.clear({X,Y,3.3,3.3},.1,true))continue;
            object("com_tree_bed01",X,Y);
            object(y<400?"tr_palm01_01":"tr_leafstree_03",X,Y,rng.range(360));
            lots.book(bed);
        }
    }
    // Сухие кусты и камни остаются на окраинах, дворы заняты зеленью.
    for(int i=0;i<2400;i++){
        int x=21+rng.range(districtSize-42),y=21+rng.range(districtSize-42);
        bool bare=!playable(x,y);
        if(bare&&i%3==0)put(rng.choice({"kamen_01","kamen_09"}),x,y,1.65,i%360);
        for(int j=0;j<4;j++){
            auto m=bare?rng.choice({"tr_drytree_01","tr_bush04a","tr_bush02b"}):
                rng.choice({"tr_palm01_01","tr_leafstree_03","tr_bush02b","tr_cypress_01"});
            double a=x+rng.uniform(-7,7),b=y+rng.uniform(-7,7);
            bool crown=m=="tr_palm01_01"||m=="tr_leafstree_03";
            put(m,a,b,crown?3.2:m=="tr_cypress_01"?1.2:1.65,rng.range(360));
        }
    }
    // Посадки оставляют асфальт и развязки свободными.
    // Крона должна умещаться между фасадами, опора не занимает вход.
    Lots curb=lots;
    for(auto& [cell,items]:curb.cells){
        items.erase(remove_if(items.begin(),items.end(),[](auto& p){
            auto& b=p.first;
            return p.second&&b.w>b.h+1&&b.h>4; // продольная полоса улицы
        }),items.end());
    }
    for(auto [a,b,r]:streets){
        double angle=deg(atan2(b.second-a.second,b.first-a.first));
        curb.book({(a.first+b.first)/2,(a.second+b.second)/2,dist(a,b)/2+r,r-.65,angle});
    }
    int lamps=0,palms=0;
    Path lightPosts;
    for(auto& d:Dta{binary()}.parse())
        if(d.kind=="buildings"&&starts(d.sys,{"com_street_lamp"}))
            lightPosts.emplace_back(d.xy().second,d.xy().first);
    for(auto [a,b,r]:streets){
        if(r<5)continue;
        double len=dist(a,b),u=(b.first-a.first)/len,v=(b.second-a.second)/len;
        for(int side:{-1,1}){
            int n=0;
            for(double f=side>0?16.:28.;f<len-11;f+=13,n++){
                bool lamp=(n%3)==0;
                for(int offset:{0,2,-2,4,-4}){
                    double x=a.first+u*(f+offset)-v*side*(r+.18);
                    double y=a.second+v*(f+offset)+u*side*(r+.18);
                    if(!inside(x,y))continue;
                    Lot spot(x,y,lamp?.28:.78,lamp?.28:.67,deg(atan2(v,u)));
                    if(!curb.clear(spot,.08))continue;
                    // Асфальт не препятствует кроне. Избегаем стен и навесов.
                    if(!lots.clear({x,y,lamp?1.2:3.3,lamp?1.15:3.2,deg(atan2(v,u))},.12,true))continue;
                    if(lamp){
                        // Включаем сюда опоры соседнего участка на сгибе улицы.
                        if(any_of(lightPosts.begin(),lightPosts.end(),[&](Point p){return dist(p,{x,y})<12;}))continue;
                        lightPosts.emplace_back(x,y);
                        object("com_street_lamp03",x,y,deg(atan2(side*v,-side*u)));
                        if(lamps++%4!=0)surface("lamp",x+side*2.15*v,y-side*2.15*u,0,13,13);
                    }else{
                        object("com_tree_bed01",x,y);
                        object(r>8?"tr_palm01_01":"tr_leafstree_03",x,y,deg(atan2(u,v))+90*(n%2));
                        palms++;
                    }
                    curb.book({x,y,3,3});
                    break;
                }
            }
        }
    }
    cout<<"Curbside lamps "<<lamps<<", trees "<<palms<<"\n";
    for(auto& [name,x,y]:vector<tuple<string,int,int>>{
        {"technical\\generator\\004",565,631},{"human\\metal\\009",195,276},
        {"technical\\electro\\002",341,340},{"human\\metal\\003",479,585},
        {"human\\netting\\001",140,512},{"human\\metal\\013",710,288}}){
        auto d=sounds.at(name);d["position"]=xyz(y,x,z(x,y)+3);d["entity_id"]=id++;push(d);
    }
}
}
