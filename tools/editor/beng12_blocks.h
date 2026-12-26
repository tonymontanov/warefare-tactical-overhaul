#pragma once
#include "beng12_city.h"

namespace beng {
inline void City::blocks(){
    // Контуры дворов непараллельны прямоугольникам участков. Вдоль каждой
    // секции оставляем полосу для стены, угловых столбов и подхода к ним.
    map<int,Point> posts;
    for(const auto& item:Dta{binary()}.parse()){
        if(item.kind=="$spline_point")posts[item.num("entity_id")]={item.xy().second,item.xy().first};
        if(item.kind!="$fence")continue;
        auto [x,y]=posts.at(item.num("fence_link_id1"));
        auto [u,v]=posts.at(item.num("fence_link_id2"));
        lots.book({(x+u)/2,(y+v)/2,.5*hypot(u-x,v-y)+.8,1.05,deg(atan2(v-y,u-x))});
    }
    // Свободные плечи поворота у C1 и место для двух машин внутри ворот.
    lots.book({217,232,20,9,-15});
    lots.book({222.5,251.5,25,8,74});
    Rng pick(20120912);
    // Штатные варианты одного корпуса отличаются входами и местами у окон.
    // Декоративные крыльца и колонны той же серии отсеиваем по lbox.
    map<string,Strings> types;
    for(auto& [m,item]:models){
        string key=starts(m,{"ar_house_city_"})?m.substr(14,2):m;
        if(!sizes.count(key)||capacity(m)<3||facade(m).doors.empty())continue;
        types[key].push_back(m);
    }
    const Strings compact={"ar_oldbuilding_01","ar_oldbuilding_05","02","ar_mechet_01_side"};
    const Strings shops={"ar_cafe_01","ar_cafe_02","ar_shop_05"};
    const Strings slim={"02","ar_oldbuilding_01","ar_oldbuilding_05","12","04"};
    const Strings town={"04","06","07","08","09","11","12","13","14","15","16","17"};
    const Strings terraced={"ar_chenini_house_02","ar_chenini_house_03","ar_chenini_house_04","ar_chenini_house_07","01"};
    int local=0,outer=0,commercial=0;
    vector<Point> trade;
    // Локальные оси lbox переходят в оси карты с перестановкой X и Y.
    // Бронируем отдельно коробку дома и площадки перед каждой дверью.
    auto build=[&](const string& key,double x,double y,double angle){
        if(x<21||x>districtSize-21||y<21||y>districtSize-21)return false;
        bool central=playable(x,y);
        if((!central&&outer>=445)||(central&&local>=1120))return false;
        auto [w,h,a,b]=sizes.at(key);
        Lot body(x,y,w,h,angle);
        if(!lots.clear(body,.44))return false;
        auto [lo,hi]=minmax({z(x,y),z(x-8,y-8),z(x-8,y+8),z(x+8,y-8),z(x+8,y+8)});
        if(hi-lo>.6)return false;
        bool store=key=="ar_shop_05"||key=="ar_cafe_01"||key=="ar_cafe_02";
        if(store){
            for(auto& p:trade)if(dist(p,{x,y})<33)return false;
        }
        auto m=pick.choice(types.at(key));
        vector<Lot> entries;
        for(auto [i,j]:facade(m).doors){
            Lot door(x+body.c*(i-a)+body.s*(j-b),y+body.s*(i-a)-body.c*(j-b),1.0,1.0,angle);
            if(!lots.clear(door,.36,true))return false;
            entries.push_back(door);
        }
        if(store)trade.emplace_back(x,y);
        home(m,x,y,90-angle);lots.book(body);
        for(auto& door:entries)lots.book(door,true);
        if(central){++local;if(store)++commercial;}
        else ++outer;
        return true;
    };
    // Четыре высотных ориентира. У ar_oldbuilding_02 узкое основание,
    // однако сама модель представляет собой башню высотой в 24 м.
    for(auto [x,y]:Path{{183,592},{577,221},{420,374},{665,695}})
        for(int i=0;i<80;i++){
            double dx=pick.uniform(-32,32),dy=pick.uniform(-32,32);
            if(build("ar_oldbuilding_02",x+dx,y+dy,y<430?-15:-2))break;
        }
    // Фасады первого ряда выходят на улицу. Магазины на углах и в
    // коротких просветах разделены хотя бы 26 м. За первым рядом
    // размещаем корпуса с выходом во внутренний переулок.
    for(int row=0;row<2;row++)for(auto [a,b,r]:streets){
        double len=dist(a,b),u=(b.first-a.first)/len,v=(b.second-a.second)/len;
        double angle=deg(atan2(v,u));
        for(int side:{-1,1}){
            string previous;
            for(double t=1;t<len-4;){
                bool corner=t<17||t>len-19;
                bool placed=false;
                for(int trial=0;trial<6&&!placed;trial++){
                    string key;
                    if(trial==0&&!row&&corner&&pick.range(3)==0)key=pick.range(2)?"ar_shop_05":"ar_cafe_01";
                    else if(!trial&&!row&&pick.range(4)==0)key=pick.choice(r<5?terraced:town);
                    else if(!row&&trial==5)key=pick.range(2)?"ar_shop_05":"ar_cafe_01";
                    else if(!row&&trial==4)key=pick.range(2)?"ar_cafe_02":"ar_mechet_01_side";
                    else key=pick.choice(slim);
                    if(key==previous)continue;
                    auto [w,h,dx,dy]=sizes.at(key);
                    double d=side*(r+h+.76+row*11.25);
                    double x=a.first+u*(t+w)-v*d,y=a.second+v*(t+w)+u*d;
                    bool reverse=key=="ar_oldbuilding_01"||key=="ar_shop_05";
                    bool faceBack=(side>0)!=reverse;
                    if(row)faceBack=!faceBack;
                    if(build(key,x,y,angle+(faceBack?180:0))){
                        t+=2*w+pick.uniform(.7,1.35);
                        previous=key;placed=true;
                    }
                }
                if(!placed)t+=1.2;
            }
        }
    }
    // В глубине квартала сохраняем азимут соседних улиц. Выбираем место
    // для крупных домов с двором, затем узких домов и малых заведений.
    for(int pass=0;pass<3;pass++){
        int n=pass==0?5600:pass==1?480000:550000;
        for(int i=0;i<n;i++){
            if(local>=1120&&outer>=445)break;
            int x=22+pick.range(districtSize-44),y=22+pick.range(districtSize-44);
            if(!playable(x,y)&&outer>=445)continue;
            double angle=(y<430?-15.:y<555?-7.:-2.)+90*pick.range(4);
            auto key=pass==0?pick.choice(pick.range(2)?town:terraced):
                pass==1?pick.choice(compact):pick.choice(shops);
            build(key,x,y,angle);
        }
    }
    cout<<"Street blocks: "<<local<<" inside before access check, "<<commercial
        <<" shops and cafes, "<<outer<<" outside\n";
    REQUIRE(commercial*100<=local*12);
}
}
