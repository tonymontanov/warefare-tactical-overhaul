#pragma once
#include "mog93_builder.h"
namespace mog::builder {
inline vector<array<double,4>> samples(Point a,Point b,double step,double margin){
    double dx=b.first-a.first,dy=b.second-a.second,len=dist(a,b);
    vector<array<double,4>> out;if(len<=2*margin)return out;
    int n=max(1,int((len-2*margin)/step)+1);
    for(int i=0;i<n;i++){
        double k=.5+(i-(n-1)/2.)*step/len;
        out.push_back({a.first+k*dx,a.second+k*dy,dx/len,dy/len});
    }
    return out;
}
inline void Builder::decorate(){
    auto records=Dta{binary()}.parse();Rng rng(931003);
    map<int,Point> points;
    for(auto& d:records)if(d.kind=="$spline_point")points[d.num("entity_id")]=d.xy();
    vector<Street> paths;vector<array<double,4>> fronts;
    map<pair<int,int>,vector<array<double,3>>> occupied;
    auto reserve=[&](double x,double y,double r){occupied[{int(x/16),int(y/16)}].push_back({x,y,r});};
    auto clear=[&](double x,double y,double radius){
        if(x<=20||x>=989||y<=18||y>=1006||(514<x&&x<729&&y<291)||
           (158<x&&x<289&&777<y&&y<952)||(736<x&&x<862&&592<y&&y<760))return false;
        for(int i=int(x/16)-1;i<=int(x/16)+1;i++)for(int j=int(y/16)-1;j<=int(y/16)+1;j++)
            for(auto [a,b,r]:occupied[{i,j}])if((x-a)*(x-a)+(y-b)*(y-b)<(r+radius)*(r+radius))return false;
        return z(x,y)>14.5;
    };
    auto put=[&](string model,double x,double y,double radius,double angle){
        if(!clear(x,y,radius))return 0;
        reserve(x,y,radius);return place(model,x,y,angle);
    };
    for(auto& d:records){
        if(d.kind=="$spline_decal"&&opt(d,"road_type")!="footway"){
            Path path;for(auto i:words(d.str("points_id")))path.push_back(points.at(stoi(i)));
            string t=d.str("texture");
            double width=t.find("offroad")!=string::npos?3.2:t.find("/2road")!=string::npos?9.5:5.3;
            for(size_t i=1;i<path.size();i++){
                auto a=path[i-1],b=path[i];if(dist(a,b)<1)continue;
                paths.push_back({a,b,width});
                for(auto s:samples(a,b,2,0))reserve(s[0],s[1],width);
            }
        }else if(d.kind=="$fence"){
            auto a=points.at(d.num("fence_link_id1")),b=points.at(d.num("fence_link_id2"));
            for(auto s:samples(a,b,1,0))reserve(s[0],s[1],.65);
        }else if(d.kind=="trigger_zones"||d.kind=="squads"||d.kind=="humans"){
            auto [x,y]=d.xy();reserve(x,y,d.kind=="trigger_zones"?10:4);
        }else if(d.kind=="buildings"){
            auto [x,y]=d.xy();
            if(starts(d.sys,{"ar_house_","ar_chenini_","ar_oldbuilding_","ar_shop_","ar_cafe_"})){
                auto& f=facade(d.sys);
                double angle=2*atan2(d.num("orientation.z"),d.num("orientation.w")),c=cos(angle),s=sin(angle);
                double reach=f.wall.empty()?8:0;for(auto [u,v]:f.wall)reach=max(reach,hypot(u,v));
                reserve(x,y,min(12.,reach+.3));
                for(auto [u,v]:f.doors)reserve(x+c*u-s*v,y+s*u+c*v,2.8);
                fronts.push_back({x,y,angle,reach});
            }else reserve(x,y,starts(d.sys,{"ar_mechet_","ar_hotel","ar_administration","ar_hospital"})?13:2.5);
        }
    }
    // Разрывы бордюров у перекрёстков. Провода связывают существующие опоры.
    for(auto [a,b,w]:paths){
        if(dist(a,b)<14||max(a.first,b.first)>825)continue;
        double heading=deg(atan2(b.second-a.second,b.first-a.first));
        if(w>4&&min(a.first,b.first)<624)for(int side:{-1,1}){
            vector<Path> runs(1);
            for(auto [x,y,u,v]:samples(a,b,3,5)){
                double X=x-v*side*(w+.65),Y=y+u*side*(w+.65);
                if(clear(X,Y,.25))runs.back().emplace_back(X,Y);
                else if(!runs.back().empty())runs.emplace_back();
            }
            for(auto& run:runs)if(run.size()>=5){
                int first=point(run.front()),last=point(run.back());auto d=border;
                d["points_id"]=to_string(first)+" "+to_string(last);
                d["texture"]=w>6?"roads/footways/border_04":"roads/footways/border_03";push(d);
            }
        }
        int old=0;double px=0,py=0;
        if(w>4)for(auto [x,y,u,v]:samples(a,b,18,7)){
            double X=x-v*(w+1.6),Y=y+u*(w+1.6);
            if(int eid=put("com_pole_02",X,Y,.85,heading-90)){
                if(old&&hypot(X-px,Y-py)<42){
                    auto d=wire;d["position"]=xyz((px+X)/2,(py+Y)/2,(z(px,py)+z(X,Y))/2+4);
                    d["power_line_link_id1"]=old;d["power_line_link_id2"]=eid;push(d);
                }
                old=eid;px=X;py=Y;
            }
            put(w>6?"com_street_lamp01":"com_street_lamp03",x+v*(w+1.2),y-u*(w+1.2),.75,heading+90);
        }
        for(auto [x,y,u,v]:samples(a,b,17,7)){
            if((x>505&&y<290)||y<=26||y>=995)continue;
            double offset=(2*rng.range(2)-1)*w*.85,strength=rng.uniform(.47,.94);
            auto t=rng.choice({"sand12","sand14","sand15","sand17","black13","black15"});
            decal(t,x+v*offset,y-u*offset,strength,strength*.82,heading+(rng.range(47)-23));
        }
    }
    const Strings cars{"car_fiat_old","car_mazda_old","car_plymouth_old_01","car_plymouth_old_02","car_minivan_old"};
    const Strings carts{"ar_handcart_01","ar_handcart_02","paperstall_01","paperstall_02"};
    const Strings shade{"tr_leafstree_02","tr_leafstree_03","tr_palm01_01","tr_palm03_01"};
    const Strings rubble{"stroyka_trash_01","stroyka_trash_02","stroyka_trash_wood_01",
                        "stroyka_trash_armatura_02","com_barrel_old_01","com_refuse_bin01"};
    // Порядок выборок фиксирован, модель выбирается перед углом поворота.
    auto random_put=[&](const Strings& set,double x,double y,double r){
        auto name=rng.choice(set);put(name,x,y,r,rng.range(360));
    };
    for(auto [a,b,w]:paths)for(auto [x,y,u,v]:samples(a,b,8,4)){
        int side=rng.range(2)*2-1;
        double angle=deg(atan2(v,u))+180*rng.range(2),distance=w+rng.uniform(3.4,5.4);
        double X=x+side*v*distance,Y=y-side*u*distance,r=rng.random();
        if(r<.13){auto m=rng.choice(cars);put(m,X,Y,3.3,angle+(rng.range(27)-13));}
        else if(r<.35)random_put(shade,X,Y,1.8);
        else if(r<.52)put(rng.choice(carts),X,Y,1.65,angle);
        else if(r<.73)random_put(rubble,X,Y,1.35);
        else for(int i:{-1,0,1})random_put({"tr_bush04a","tr_bush04c","tr_bush02b"},X+i*u*2.9,Y+i*v*2.9,1.25);
    }
    const Strings market{"ar_basket_01","ar_vase_01","ar_pot_01","ar_cart_wheel","sack_dark_01"};
    const Strings yard{"ar_cart_wheel","sack_dark_01","com_oilcan_01","sack_pale_01","ar_vase_01","ar_handcart_02","ar_vase_02","com_chair_01"};
    for(auto [x,y,angle,reach]:fronts){
        auto& goods=hypot(x-309,y-293)<125?market:yard;
        for(int j=0;j<5;j++){
            double phi=angle+array<double,4>{0,pi/2,pi,-pi/2}[rng.range(4)],u=cos(phi),v=sin(phi);
            double span=reach+rng.uniform(1.7,3.4),off=rng.uniform(-4,4);
            double X=x+span*u-off*v,Y=y+span*v+off*u;
            if(!j)random_put(shade,X,Y,1.9);
            else if(put(rng.choice(goods),X,Y,.95,deg(phi))){random_put(goods,X-2.1*v,Y+2.1*u,.8);break;}
        }
    }
    for(int i=0;i<205;i++){
        int x=90+rng.range(730),y=24+rng.range(976);if(200<x&&x<615&&150<y&&y<780)continue;
        for(int n=2+rng.range(4);n;n--){
            double X=x+rng.uniform(-9,9),Y=y+rng.uniform(-9,9);
            random_put({"tr_drytree_01","tr_bush02a","tr_palm05_01","tr_palm02_02","tr_bush04a"},X,Y,2.1);
        }
    }
    struct Sound {string name;int x,y;};
    for(auto [name,x,y]:vector<Sound>{{"muezzin\\001",333,523},{"human\\flag\\001",205,830},
        {"human\\flag\\002",598,91},{"technical\\generator\\004",611,228},{"technical\\machine\\005",805,681},
        {"human\\metal\\009",780,632},{"human\\netting\\001",312,298},{"human\\metal\\013",301,278},
        {"technical\\electro\\002",637,260},{"human\\metal\\003",545,258}}){
        auto d=sounds.at(name);d["position"]=xyz(x,y,z(x,y)+4);d["entity_id"]=id++;push(d);
    }
    decal("mog93_k4",553,262,1.65,1.65);
}
}
