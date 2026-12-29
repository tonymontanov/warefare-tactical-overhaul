#pragma once
#include "skin.h"
#include "pmc_arms.h"
namespace mesh {
struct Contractor:Skin {
    enum { graphite,black,shade,cloth,tape,edge,metal,rubber,capcloth };
    Contractor(const Bytes& data,int variant,const Bytes& donor,bool distant=false):Skin(data,variant==4||variant==5){
        pmc=true;
        for(int i=0;i<8;i++)colors.push_back({496./512,(24+16.*i)/512});
        colors.push_back(variant==4?Pair{26.5/320,211.5/320}:Pair{8.5/320,5.5/320});
        if(cap){
            // Оставляем родные корпус, рукава и кисти. У дальнего варианта
            // сохраняем исходное число сечений рукавов и низкую детализацию.
            require(p.size()==260&&faces.size()==282,"PMC torso");
            faces.erase(remove_if(faces.begin(),faces.end(),[&](Face tri){
                for(auto i:tri)if(p[i][2]<1.02f||p[i][2]>1.534f)return true;
                return false;
            }),faces.end());
            compact();
            if(!distant)refine();
        }else lowerCollar();
        if(variant==3){
            // При замене каски на шапку часть треугольников стянули в точку.
            // Удаляем их лишь при одинаковой привязке во всех позах.
            auto collapsed=[&](Face tri){
                auto [a,b,c]=tri;
                return p[a]==p[b]&&p[a]==p[c]&&bones[a]==bones[b]&&bones[a]==bones[c]
                    &&weights[a]==weights[b]&&weights[a]==weights[c];
            };
            faces.erase(remove_if(faces.begin(),faces.end(),collapsed),faces.end());
        }
        if(!distant)contractorArms(*this);
        if(cap)transfer(donor);
        equipment(variant,distant);
        if(cap)for(auto& t:uv)t[0]*=.5f;
        compact();
    }
    // У исходного жилета два кольца и дубли обоих на шве затылка.
    // Порядок вершин между вариантами различается.
    void lowerCollar(){
        set<H> rim;
        for(H i=0;i<p.size();i++){
            auto& [x,y,z]=p[i];
            if(abs(x)<.096 && y<.143 && z>1.507 && z<1.585 &&
               bones[i][1]==4 && weights[i][0]>.999){
                rim.insert(i);
                z-=.023f+.022f*ramp(y,-.032,.137);
                x*=.78f;
                y=.043f+.78f*(y-.043f);
            }else if(abs(x)<.106 && y>.03 && z>1.515 && z<1.547){
                x*=.91f;
                y=.043f+.88f*(y-.043f);
                z-=.020f;
            }
        }
        require(rim.size()==34,"PMC collar seam");
        // Разрез только по UV. Положение и веса обеих сторон шва совпадают.
        map<H,H> seam;
        int strips=0;
        for(auto& f:faces){
            bool edge=false,head=false;
            for(H i:f){
                edge|=rim.count(i)>0;
                auto [x,y,z]=p[i];
                head|=!rim.count(i) && abs(x)<.068 && y>-.010 && z>1.549 &&
                      z<1.615 && uv[i][1]*320>61;
            }
            if(!edge||!head)continue;
            ++strips;
            for(auto& i:f){
                if(!seam.count(i)){
                    auto [x,y,z]=p[i];
                    seam[i]=H(p.size());
                    p.push_back(p[i]);n.push_back(n[i]);
                    bones.push_back(bones[i]);weights.push_back(weights[i]);
                    uv.push_back(neckUV(x,y,z));
                }
                i=seam.at(i);
            }
        }
        require(strips==32,"PMC neck strip");
    }
    // Участок под линией волос. У 01 здесь продолжается ткань маски.
    Tex neckUV(float x,float y,float z) const {
        float u=.87f+.53f*(y-.045f)+.12f*x;
        return {float(cap)+u,.168f+.10f*(1.60f-z)};
    }
    static float dot(V a,V b){
        return double(a[0]*b[0])+double(a[1]*b[1])+double(a[2]*b[2]);
    }
    static V subtract(V a,V b){for(int i=0;i<3;i++)a[i]-=b[i];return a;}
    static V normalize(V a){
        float len=sqrt(dot(a,a));
        for(auto& x:a)x/=len;
        return a;
    }
    // У бойцов в кепках другая поза привязки и другая нумерация костей.
    // Переносим ноги и лицо через локальную систему каждой влияющей кости.
    void transfer(const Bytes& data){
        Skin src(data,false);
        require(src.p.size()==1415 && src.faces.size()==2168,"PMC donor");
        map<B,pair<ArmJoint,ArmJoint>> joints;
        for(string name:{"Spine","Pelvis","L_Thigh","R_Thigh","L_Calf","R_Calf",
                         "L_Foot","R_Foot","L_Toe0","R_Toe0","Head"}){
            ArmJoint a(src,"Bip01_"+name),b(*this,"Bip01_"+name);
            joints.emplace(a.id,make_pair(a,b));
        }
        vector<H> remap(src.p.size(),65535);
        for(auto f:src.faces){
            bool legs=true,head=true;
            for(H i:f){
                legs &= src.p[i][2]<1.008f;
                head &= src.uv[i][1]<.211f && src.uv[i][0]>.53f && src.p[i][2]>1.54f;
            }
            if(!legs&&!head)continue;
            for(auto& i:f){
                if(remap[i]==65535){
                    Point q{},axis{};
                    Bones ids={255,255,255,255};
                    Weights blend=head?Weights{1,0,0,0}:src.weights[i];
                    int used=0;
                    for(int k=0;k<4;k++)if(blend[k]>0){
                        B id=head?5:src.bones[i][k];
                        const auto& a=joints.at(id).first;
                        const auto& b=joints.at(id).second;
                        auto rot=[&](Point v){
                            Point t{};
                            for(int l=0;l<3;l++){
                                auto r=a.axis[l];
                                t=t+b.axis[l]*(r[0]*v[0]+r[1]*v[1]+r[2]*v[2]);
                            }
                            return t;
                        };
                        q=q+(rot(unpack(src.p[i])-a.center)+b.center)*blend[k];
                        axis=axis+rot(unpack(src.n[i]))*blend[k];
                        // Нулевые веса исходника иногда стоят до первой кости.
                        // Пустые слоты 255 оставляем только в конце четвёрки.
                        ids[used]=b.id;
                        if(used!=k)swap(blend[k],blend[used]);
                        used++;
                    }
                    // У донора затылок заканчивался плоской ступенью над
                    // высоким воротником. Сводим задний край к сечению шеи.
                    if(head){
                        double taper=ramp(q[1],.025,.100)*ramp(q[2],1.658,1.596);
                        q[1]-=.019*taper;
                        q[0]*=1-.12*taper;
                    }
                    remap[i]=H(p.size());
                    p.push_back(pack(q));n.push_back(pack(unit(axis)));
                    bones.push_back(ids);weights.push_back(blend);
                    uv.push_back({1+clamp(src.uv[i][0],.001f,.999f),src.uv[i][1]});
                }
                i=remap[i];
            }
            faces.push_back(f);
        }
    }
    void compact(){
        vector<bool> seen(p.size());
        for(auto f:faces)for(H i:f)seen[i]=true;
        vector<H> mapTo(p.size());
        H count=0;
        for(U i=0;i<p.size();i++)if(seen[i]){
            mapTo[i]=count;
            p[count]=p[i];n[count]=n[i];uv[count]=uv[i];
            bones[count]=bones[i];weights[count]=weights[i];++count;
        }
        for(auto& f:faces)for(auto& i:f)i=mapTo[i];
        p.resize(count);n.resize(count);uv.resize(count);bones.resize(count);weights.resize(count);
        if(!cap){
            ids.resize(count);
            newIds.clear();
            for(U i=0;i<count;i++)ids[i]=newIds.emplace(unpack(p[i]),i).first->second;
        }
    }
    void refine(){
        // Общий сдвиг на швах UV исключает разрывы после деления граней.
        map<pair<H,H>,H> edges;
        map<pair<V,V>,vector<V>> shifts;
        for(auto tri:faces)for(U i=0;i<3;i++)edges[minmax(tri[i],tri[(i+1)%3])]=0;
        for(auto& [edge,index]:edges){
            auto [i,j]=edge;
            auto a=p[i],b=p[j],u=n[i],v=n[j],delta=subtract(b,a);
            V shift;
            for(int k=0;k<3;k++)shift[k]=(v[k]*dot(v,delta)-u[k]*dot(u,delta))/9;
            float scale=min(1.f,.012f/max(1e-8f,sqrt(dot(shift,shift))));
            if(min(a[2],b[2])<.02f||abs(a[0])>.68f||abs(b[0])>.68f)scale=0;
            for(auto& x:shift)x*=scale;
            shifts[minmax(a,b)].push_back(shift);
        }
        for(auto& [edge,index]:edges){
            auto [i,j]=edge;
            auto a=p[i],b=p[j];
            require(p.size()<65535);
            index=H(p.size());
            V q{},axis{};
            for(int k=0;k<3;k++)axis[k]=n[i][k]+n[j][k];
            auto& shift=shifts.at(minmax(a,b));
            for(int k=0;k<3;k++){
                for(auto& s:shift)q[k]+=s[k];
                q[k]=.5f*(a[k]+b[k])+q[k]/shift.size();
            }
            p.push_back(q);n.push_back(normalize(axis));
            uv.push_back({(uv[i][0]+uv[j][0])*.5f,(uv[i][1]+uv[j][1])*.5f});
            vector<pair<B,double>> pairs;
            for(H vertex:{i,j})for(int k=0;k<4;k++){
                B id=bones[vertex][k];double w=weights[vertex][k];
                if(w==0)continue;
                auto it=find_if(pairs.begin(),pairs.end(),[&](auto x){return x.first==id;});
                if(it==pairs.end())pairs.emplace_back(id,w);
                else it->second+=w;
            }
            stable_sort(pairs.begin(),pairs.end(),[](auto a,auto b){return a.second>b.second;});
            if(pairs.size()>4)pairs.resize(4);
            double sum=0;
            for(auto item:pairs)sum+=item.second;
            Bones ids={255,255,255,255};
            Weights blend{};
            for(U k=0;k<pairs.size();k++){
                ids[k]=pairs[k].first;blend[k]=pairs[k].second/sum;
            }
            bones.push_back(ids);weights.push_back(blend);
        }
        vector<Face> old;
        faces.swap(old);
        for(auto [a,b,c]:old){
            H i=edges.at(minmax(a,b)),j=edges.at(minmax(b,c)),k=edges.at(minmax(c,a));
            faces.insert(faces.end(),{{a,i,k},{i,b,j},{k,j,c},{i,j,k}});
        }
        Ring average(p.size());
        for(auto tri:faces){
            auto [a,b,c]=tri;
            auto u=subtract(p[b],p[a]),v=subtract(p[c],p[a]);
            V axis{};
            for(int i=0;i<3;i++){
                int j=(i+1)%3,k=(i+2)%3;
                axis[i]=u[j]*v[k]-u[k]*v[j];
            }
            auto direction=unpack(normalize(axis));
            for(auto vertex:tri)average[vertex]=average[vertex]+direction;
        }
        for(U i=0;i<p.size();i++)if(abs(p[i][0])>.68f)n[i]=pack(unit(average[i]));
    }
    // Сечения мягких деталей. Сохраняем просвет в горловине и у края каски.
    void band(double y,vector<Point> profile,int color,int sides=16,double ripple=0,bool lid=false){
        Ring prev;
        for(auto [w,d,z]:profile){
            Ring next;
            for(int j=0;j<sides;j++){
                double a=2*pi*j/sides;
                next.push_back({w*cos(a),y+d*sin(a),z+ripple*(sin(a)+.38*sin(3*a+z*.04))});
            }
            if(!prev.empty())bridge(next,prev,color);
            prev=next;
        }
        if(lid)face(prev,color);
    }
    void equipment(int variant,bool low){
        int steps=low?12:20;
        bind(cap?13:5);
        if(cap){
            // Тулья с околышем, изогнутый козырёк и кнопка.
            auto first=p.size();
            band(9,{{80,92,1688},{97,115,1688},{98,115,1720},{92,108,1751},
                    {76,89,1778},{42,53,1793},{12,14,1797}},capcloth,steps,-4,true);
            if(!low){
                band(9,{{98,115,1691},{99,116,1697}},capcloth,steps,-4);
                solid({0,9,1797},{18,18,8},capcloth,0,3);
            }
            // Развёртка шести клиньев кепки, шов строго по центру затылка.
            for(U k=first;k<p.size();k++){
                auto [x,y,z]=p[k];
                double a=atan2(x,.009-y);
                if(abs(x)<1.e-6&&y>.009&&z<1.791){
                    U j=first+4*((k-first)/4);
                    a=copysign(pi,p[j][0]+p[j+2][0]);
                }
                uv[k]={float((381+109*a/pi)/512),float((196+132*ramp(z,1.797,1.688))/512)};
                if(z>1.699&&z<1.795)
                    n[k]=pack(unit({x,y-.009,(z-1.715)*1.1}));
            }
            first=p.size();
            Ring prev;
            int m=low?4:9;
            for(int i=-m;i<=m;i++){
                double t=double(i)/m,x=t*80,y=-108+50*t*t,z=1696-18*t*t;
                Ring section={{x,-183+54*t*t,z-6},{x,-183+54*t*t,z+1},{x,y,z+6},{x,-40,z+5},{x,-40,z-5}};
                if(prev.empty())face(section,capcloth);
                else bridge(prev,section,capcloth);
                prev=section;
            }
            face(Ring(prev.rbegin(),prev.rend()),capcloth);
            for(U k=first;k<p.size();k++){
                auto [x,y,z]=p[k];
                double t=x/.08;
                uv[k]={float((381+109*t)/512),float((341+47*clamp((-y-.044)/(.139-.054*t*t),0.,1.))/512)};
            }
            for(double s:{-1.,1.}){
                solid({s*80,14,1649},{73,22,86},graphite,s*pi/2,15);
                solid({s*95,14,1649},{58,17,68},variant==4?shade:graphite,s*pi/2,12);
                if(!low){
                    solid({s*104,14,1649},{30,6,40},black,s*pi/2,8);
                    solid({s*96,15,1691},{14,11,45},graphite,s*pi/2,3);
                }
            }
        }
        if(cap||variant==2||variant==3){
            double y=cap?-90:-72;
            for(double s:{-1.,1.}){
                solid({s*36,y,1653},{68,10,37},black,s*.39,9);
                if(!low)solid({s*37,y-5,1652},{57,8,27},graphite,s*.39,8);
                strap({s*65,y+11,1662},{s*81,29,1656},8,10,black);
            }
            solid({0,y-12,1663},{25,10,10},black,0,3);
        }
        if(variant==4&&!low){
            Point end={29,-110,1598},bend={82,-72,1604};
            strap({95,-5,1631},bend,6,6,graphite);
            strap(bend,end,6,6,graphite);
            solid(end,{31,18,18},black,0,6);
        }
        if(variant==2){
            // Боковая направляющая FAST повторяет вырез у виска.
            for(double s:{-1.,1.}){
                strap({94*s,-49,1730},{108*s,12,1736},13,18,graphite);
                strap({108*s,12,1736},{102*s,77,1729},13,18,graphite);
                strap({102*s,77,1729},{84*s,126,1701},13,18,graphite);
                for(double y:{-10.,20.,50.})
                    solid({s*111,y,1734},{9,7,9},metal,s*pi/2,3);
            }
            solid({0,-100,1744},{56,23,56},graphite,0,11);
            solid({0,-114,1745},{37,9,40},black,0,6);
            solid({0,-120,1741},{22,5,21},metal,0,3);
        }
        if(variant==3){
            auto first=p.size();
            band(30,{{78,98,1674},{88,105,1679},{89,105,1702},{83,99,1706}},graphite,steps,-4);
            for(U k=first;k<p.size();k++){
                auto [x,y,z]=p[k];
                uv[k]={.73f+.92f*x+.18f*y,.038f+.58f*(1.70f-z)};
            }
        }
        if(cap){
            // Шея плавно следует за головой при стрельбе лёжа и с колена.
            auto first=p.size();
            band(29,{{55,60,1480},{46,50,1530},{45,51,1576},{54,61,1636}},shade,steps,5,true);
            for(U k=first;k<p.size();k++){
                auto [x,y,z]=p[k];
                float t=float(ramp(z,1.50,1.59));
                bones[k]={7,13,255,255};weights[k]={1-t,t,0,0};
                uv[k]=neckUV(x,y,z);
                if(z>1.50f&&z<1.62f)n[k]=pack(unit({x,y-.029,.002}));
            }
            bind(7);
            first=p.size();
            band(32,{{61,64,1450},{70,73,1483},{66,68,1497},{70,72,1504},
                     {63,67,1512},{64,67,1522},{55,59,1528},{41,46,1523}},shade,steps,9,true);
            for(U k=first;k<p.size();k++){
                auto [x,y,z]=p[k];
                // Низкая горловина из той же ткани, что и рубашка.
                uv[k]={.13f+.55f*x,.715f+.35f*(1.52f-z)};
            }
            bind(3);
            band(47,{{142,100,990},{177,130,1000},{190,156,1030},{171,145,1052},{146,117,1100}},shade,steps);
        }
        bind(cap?3:1);
        auto belt=p.size();
        double h=cap?1023:988;
        // Прямые участки пояса идут вдоль боков, пряжка выступает спереди.
        Ring prev;
        for(auto [width,depth,z]:vector<Point>{{180,116,h-25},{202,137,h-21},{202,137,h+20},{181,115,h+24}}){
            Ring next;
            for(int j=0;j<steps;j++){
                double a=2*pi*j/steps;
                auto corner=[](double t){return copysign(pow(abs(t),.71),t);};
                next.push_back({width*corner(cos(a)),(cap?39.:45.)+(depth+(cap?34.:0.))*corner(sin(a)),z});
            }
            if(!prev.empty())bridge(next,prev,rubber);
            prev=next;
        }
        double y=cap?-135:-95;
        solid({0,y,h},{62,15,41},graphite,0,5);
        if(!low){
            solid({0,y-9,h},{43,6,24},metal,0,4);
            for(double s:{-1.,1.})solid({s*72,y+9,h},{17,11,47},shade,s*.25,2);
        }
        if(cap)for(U k=belt;k<p.size();k++){
            bones[k]={3,7,255,255};weights[k]={.63f,.37f,0,0};
        }
        bind(cap?7:0);
        for(double s:{-1.,0.,1.}){
            double x=74*s,y=(cap?-147:-127)+abs(s)*8,a=s*.19;
            auto panel=[&](double d,double z,Point size,int c,double bevel){
                solid({x+sin(a)*d,y-cos(a)*d,z},size,c,a,bevel);
            };
            panel(0,1186,{71,64,146},shade,9);
            auto first=p.size();
            panel(16,1174,{67,39,118},cloth,7);
            panel(30,1231,{70,24,66},tape,9);
            for(U k=first;k<p.size();k++){
                auto [px,py,pz]=p[k];
                uv[k]={float((cap?.155:.785)+.45*(px-x/1000)+.07*py),
                       float((cap?.23:.47)+.53*(1.19-pz))};
            }
            if(!low){
                panel(42,1205,{63,5,7},edge,2);
                panel(41,1174,{18,9,76},shade,3);
                panel(47,1163,{24,5,21},graphite,4);
                panel(50,1163,{13,3,7},tape,2);
            }
        }
        if(low)return;
        // Клапаны набедренных карманов следуют повороту бедра.
        for(int s:{-1,1}){
            bind(ArmJoint(*this,s>0?"Bip01_L_Thigh":"Bip01_R_Thigh").id);
            double a=s*1.41,x=cap?249:203,y=cap?58:37,z=cap?661:636;
            auto first=p.size();
            solid({s*x,y,z},{123,40,153},cloth,a,14);
            solid({s*(x+18),y-3,z+46},{126,14,55},tape,a,9);
            for(U k=first;k<p.size();k++){
                auto [px,py,pz]=p[k];
                double u=274+.14*(py*1000-y)+.065*(abs(px)*1000-x);
                double v=239+.13*(z-pz*1000);
                uv[k]={float(cap+u/320),float(v/320)};
            }
            solid({s*(x+24),y-4,z+21},{106,7,5},shade,a,2);
        }
    }
};
}
