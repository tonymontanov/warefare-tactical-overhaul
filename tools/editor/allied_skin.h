#pragma once
#include "skin.h"
namespace mesh {
inline const map<string,string> originals={
    {"uk_infantry_01","f8a03f58e6dc5867de945092fd59489fcc9123f096e972dc91e688d65c7d17ad"},
    {"uk_infantry_02","90accead13dee51500a253994ad6753ed833deade414a0fced7d08fa80a27013"},
    {"uk_infantry_03","c54b63586d0373f246be8a34707d33c3a08cf17a8d77f97ca3cbd5fb7aa50151"},
    {"us_infantry_01","e4b2dacb68d65b5fc1f0f90d42d2d8a6b33da2be8e7fda3e3136bc9573be9ed8"},
    {"us_infantry_02","359cfd69d6e2d08e14d2d8859bb2e19e82807fc6b9fbc4a4d39413e66af8b947"},
    {"us_sapper_01","174652e351ecff096b4a69af024ca8dfb5999f8b91b60224183ba68b0620502f"},
    {"us_sapper_02","4a40bd2908903d8faba6eaa992cb8d03ad944cd17b1d31c9b67a49d79487558a"},
    {"us_sapper_03","237f2014a877434062587cac05223c14e669635fe30677d30e07d45f11415318"},
};
inline const map<string,vector<Pair>> palette={
    {"uk_infantry_01",{{237,141},{138,217},{63,149},{229,5},{248,32}}},
    {"us_cia_01_high",{{184,49},{71,242},{62,29},{221,151},{213,215}}},
    {"wto_cia",{{52,235},{20,2},{7,159},{82,177},{29,179}}},
    {"us_grnberet_01_high",{{12,51},{205,66},{222,248},{180,180},{162,214}}},
    {"us_infantry_01_high",{{2,2},{138,218},{210,64},{64,85},{131,197}}},
    {"us_sapper_01_m4",{{196,119},{148,93},{59,174},{137,128},{180,198}}},
    {"us_sapper_02_mp5",{{196,119},{69,165},{34,219},{171,94},{205,135}}},
    {"wto_seals_01",{{12,13},{253,174},{132,244},{11,126},{157,227}}},
    {"us_tank_crew",{{223,202},{217,191},{200,225},{217,191},{221,92}}},
    {"wt_delta_01_high",{{85,111},{99,68},{101,77},{96,67},{84,183}}},
    {"wt_delta_02_high",{{79,110},{97,67},{233,8},{97,67},{115,230}}},
    {"wt_rangers_01_high",{{224,247},{195,143},{199,228},{73,139},{168,59}}},
};
struct Uniform:Skin {
    Ring original;
    vector<Face> originalFaces=faces;
    B head,chest;
    explicit Uniform(const Bytes& data):Skin(data,get(data,4)==1){}
    Uniform(const Bytes& data,string group):Skin(data,get(data,4)==1){
        auto pos=data.rfind("people\\");
        require(pos!=string::npos,"missing texture");
        pos+=7;
        colors=palette.at(data.substr(pos,data.find(".tga",pos)-pos));
        for(auto& c:colors)for(auto& x:c)x=(x+.5)/256;
        if(group=="us_cia")offset=800;
        for(auto v:p){
            for(auto& x:v)x*=1000;
            original.push_back(unpack(v)+Point{0,0,offset});
        }
        head=dominant(1700);chest=dominant(1350);
        bind(head);
    }
    B dominant(double z){
        array<double,256> score{};
        for(U i=0;i<original.size();i++){
            auto [x,y,h]=original[i];
            if(abs(x)<130&&abs(h-z)<70)
                for(int j=0;j<4;j++)score[bones[i][j]]+=weights[i][j];
        }
        return max_element(score.begin(),score.end())-score.begin();
    }
    // Луч вдоль оси Y до передней поверхности одежды в исходной позе.
    double front(double x,double z){
        double result=INFINITY;
        for(auto [i,j,k]:originalFaces){
            if(i>=original.size()||j>=original.size()||k>=original.size())continue;
            auto a=original[i],u=original[j]-a,v=original[k]-a;
            double det=u[0]*v[2]-u[2]*v[0];
            if(abs(det)<1e-6)continue;
            double dx=x-a[0],dz=z-a[2];
            double s=(dx*v[2]-dz*v[0])/det,t=(dz*u[0]-dx*u[2])/det;
            if(s>=0&&t>=0&&s+t<=1)result=min(result,a[1]+u[1]*s+v[1]*t);
        }
        require(isfinite(result),"missing surface");
        return result;
    }
    void band(double rx,double ry,double y,double z,int color,double h,double drop){
        Ring prev;
        for(int i=0;i<=24;i++){
            double t=i*(2*pi/24),x=cos(t),v=sin(t),top=z-abs(x)*drop;
            Ring section;
            for(auto [s,k]:vector<Pair>{{0,0},{0,h},{-12,h},{-12,0}})
                section.push_back({(rx+s)*x,y+(ry+s)*v,top+k});
            if(i)bridge(prev,section,color);
            prev=section;
        }
    }
    void goggles(double y,double z,int color){
        solid({0,y-16,z+8},{30,14,20},color,0,5);
        for(double s:{-1.,1.}){
            solid({41*s,y,z},{78,20,56},color,s*.47,12);
            solid({44*s,y-9,z},{67,13,44},0,s*.47,9);
            solid({46*s,y-15,z+12},{46,3,5},1,s*.47,2);
            strap({s*75,y+17,z},{s*100,y+86,z-8},13,24,color);
        }
    }
    void pouch(double x,double z,double w,double h,int color,double depth=45){
        double y=front(x,z),angle=x*.002;
        for(auto [dz,off,width,height,d,c]:vector<array<double,6>>{
            {0,0,w,h,depth*2,double(color)},{h*.28,depth,w+3,h*.39,11,3},
            {-h*.04,depth+6,w*.27,h*.50,6,1},{h*.06,depth+10,15,12,5,0}})
            solid({x+sin(angle)*off,y-cos(angle)*off,z+dz},{width,d,height},c,angle,width>30?6:0,0,width>30);
    }
    void harness(int color,double z){
        for(double s:{-1.,1.}){
            Ring prev;
            for(auto [x,h]:vector<Pair>{{105,1494},{102,1465},{99,1440},{90,1360},{84,1260},{81,z+36}}){
                x*=s;
                double y=front(x,h)-5;
                Ring section={{x-16,y-8,h},{x-16,y+8,h},{x+16,y+8,h},{x+16,y-8,h}};
                if(!prev.empty()){
                    for(int i=0;i<4;i++){
                        int j=(i+3)%4;
                        face({prev[j],prev[i],section[i],section[j]},color);
                    }
                    if(h==1465)face(Ring(prev.rbegin(),prev.rend()),color);
                    if(h==z+36)face(section,color);
                }
                prev=section;
            }
            double x=s*99,y=front(x,1440)-5;
            solid({x,y-8,1440},{41,19,30},1,0,4);
            solid({x,y-17,1440},{27,4,13},0);
        }
    }
    void customize(string group,int i){
        if(group=="wt_rangers")balanceSleeves();
        refine(group=="us_cia");
        if(group=="us_cia"){
            bind(chest);
            double y=front(85,1394);
            solid({85,y-3,1394},{47,20,61},0,.18,4);
            solid({86,y-13,1394},{40,4,51},4,.18);
            solid({85,y-16,1403},{19,4,21},2,.18);
            solid({85,y-16,1384},{28,4,4},2,.18);
            return;
        }
        if(group=="us_green_beret"){
            band(89,115,0,1701,0,11,12);
            solid({30,-112,1741},{45,17,45},2,.34,9);
            solid({33,-122,1742},{23,5,26},4,.34,8);
        } else if(group=="us_seal"){
            band(103,120,-2,1712,2,24,3);
        } else if(group=="us_cia_op"){
            goggles(-69,1685,2);
        } else if(group=="us_tank_crew"){
            band(121,132,-6,1694,2,17,15);
        } else if(group=="wt_delta"){
            band(111,138,-4,1704,1,16,16);
            for(double s:{-1.,1.}){
                solid({s*104,-10,1701},{72,16,25},2,s*pi/2,6);
                for(double y:{-28.,8.})solid({s*114,y,1701},{9,6,9},1,s*pi/2,3);
            }
        } else {
            double y=i==2&&(group=="uk_infantry"||group=="us_sapper")?-24:0;
            band(109,135,y-13,1703,2,19,19);
            if((group=="uk_infantry"&&i==1)||(group=="us_infantry"&&i==2))goggles(y-129,1727,2);
        }
        bind(chest);
        if(group=="us_green_beret"||group=="us_infantry"||group=="us_seal"){
            double z=group=="us_green_beret"&&i==4?1150:1180;
            harness(2,z);
            for(int x:{-81,0,81})pouch(x,z,73,125,2);
        } else if(group=="us_tank_crew"){
            solid({0,front(0,1404),1404},{103,19,26},2,0,5);
            solid({0,front(0,1404)-12,1404},{38,9,31},1,0,4);
            pouch(80,1357,59,86,2,26);
        } else if(group=="us_sapper"){
            pouch(89,1424,63,73,2,29);
            pouch(-89,1424,63,73,2,29);
        } else if(group=="wt_delta"){
            for(int x:{-70,0,70})pouch(x,1170,64,96,2,39);
        } else if(group=="uk_infantry"){
            pouch(81,1368,74,114,2);
            pouch(0,1170,53,102,2,34);
        } else if(group=="wt_rangers"){
            pouch(0,1369,71,85,2,28);
            pouch(0,1166,57,89,2,29);
        } else if(group=="us_cia_op"){
            for(int x:{-105,105})pouch(x,1421,57,83,2,31);
        }
    }
    // У трёх рейнджеров кольца локтей смещены по весам в разные стороны.
    // Разметка как у зелёных беретов с той же сеткой рукава.
    void balanceSleeves(){
        for(U i=0;i<original.size();i++){
            auto [x,y,z]=original[i];
            double r=abs(x);
            B upper=x<0?10:13,lower=x<0?16:14;
            if(r>425&&r<555&&z>1300&&z<1500){
                require(bones[i][0]==upper||bones[i][0]==lower,"unexpected elbow");
                if(r<465||r>500){
                    bones[i]={r<465?upper:lower,255,255,255};
                    weights[i]={1,0,0,0};
                }else{
                    bones[i]={upper,lower,255,255};
                    weights[i]={.5f,.5f,0,0};
                }
            }
            if(r>715&&r<790&&bones[i][0]==lower){
                bool hand=r>766||(y< -30&&y> -37&&r>741)||(r>758&&abs(y)<8&&z<1360);
                bones[i]={lower,B(hand?lower+1:255),255,255};
                weights[i]=hand?Weights{.5f,.5f,0,0}:Weights{1,0,0,0};
            }
        }
    }
    U bodyVertices=0,bodyFaces=0;
    void refine(bool agent){
        // Верхние слои одежды и лицо остаются исходными. У рюкзака
        // us_sapper_03 свой материал, его диапазон переносим целиком.
        U count=get<H>(src,find(src,"MTRG")+8);
        U base=cap?p.size():get<H>(src,find(src,"MTR2")+8);
        bool two=get(src,find(src,"MPMR")+12)==2;
        require(count<=faces.size()&&base<=p.size());
        using Edge=pair<H,H>;
        map<Edge,H> split;
        struct Shift {Point sum{}; U samples=0; double limit=.012;};
        map<pair<V,V>,Shift> shared;
        auto dot=[](Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        // На складках костюма агента нормали соседних вершин местами
        // направлены навстречу друг другу. Оставляем эти грани целыми
        // с обеих сторон шва, иначе интерполяция даёт тёмные треугольники.
        if(agent)for(auto t:faces){
            auto [i,j,k]=t;
            auto d=unpack(p[j])-unpack(p[i]),e=unpack(p[k])-unpack(p[i]);
            Point axis={d[1]*e[2]-d[2]*e[1],d[2]*e[0]-d[0]*e[2],d[0]*e[1]-d[1]*e[0]};
            if(any_of(t.begin(),t.end(),[&](H v){return dot(axis,unpack(n[v]))<=.25*norm(axis);}))
                for(int s=0;s<3;s++)shared[minmax(p[t[s]],p[t[(s+1)%3]])].limit=0;
        }
        for(U f=0;f<count;f++)for(int k=0;k<3;k++){
            auto t=faces[f];
            H a=t[k],b=t[(k+1)%3],c=t[(k+2)%3];
            require(a<base&&b<base&&c<base);
            auto [x,y,z]=(original[a]+original[b])*.5;
            bool legs=z>60&&z<980;
            bool arms=z>1030&&z<1530&&abs(x)>185&&abs(x)<690;
            if(!legs&&!arms)continue;
            Point d=unpack(p[b])-unpack(p[a]);
            double len=norm(d);
            if(len<.024)continue;
            auto& shift=shared[minmax(p[a],p[b])];
            // У длинных узких граней ограничиваем прогиб по высоте
            // треугольника, чтобы контур не перегнулся через соседнее ребро.
            Point side=unpack(p[c])-unpack(p[a]);
            double height=norm(side-d*(dot(side,d)/(len*len)));
            shift.limit=min({shift.limit,len*.16,height*.18});
            if(!split.emplace(minmax(a,b),0).second)continue;
            Point u=unpack(n[a]),v=unpack(n[b]);
            shift.sum=shift.sum+(v*dot(v,d)-u*dot(u,d))*.125;
            shift.samples++;
        }
        // У копий ребра вдоль шва UV одна позиция, свои UV и нормали.
        U before=p.size();
        map<V,U> identity;
        for(auto& [edge,index]:split){
            auto [a,b]=edge;
            auto& shift=shared.at(minmax(p[a],p[b]));
            Point move=shift.sum*(1./shift.samples);
            if(norm(move)<.00025||shift.limit<.00025)continue;
            move=move*min(1.,shift.limit/norm(move));
            auto mid=pack((unpack(p[a])+unpack(p[b]))*.5+move);
            Point axis=unpack(n[a])+unpack(n[b]);
            if(norm(axis)<1e-6)axis=unpack(n[a]);
            map<B,double> influence;
            for(H i:{a,b})for(int j=0;j<4;j++)
                if(weights[i][j]>0)influence[bones[i][j]]+=weights[i][j];
            vector<pair<double,B>> ranked;
            for(auto [bone,w]:influence)ranked.emplace_back(w,bone);
            sort(ranked.rbegin(),ranked.rend());
            if(ranked.size()>4)ranked.resize(4);
            Bones joints={255,255,255,255};
            Weights blend{};
            double total=0;
            for(auto [w,bone]:ranked)total+=w;
            require(total>0&&p.size()<65535);
            for(U j=0;j<ranked.size();j++){
                joints[j]=ranked[j].second;
                blend[j]=ranked[j].first/total;
            }
            index=H(p.size());
            p.push_back(mid);n.push_back(pack(unit(axis)));
            bones.push_back(joints);weights.push_back(blend);
            uv.push_back({(uv[a][0]+uv[b][0])*.5f,(uv[a][1]+uv[b][1])*.5f});
            if(!cap)ids.push_back(identity.emplace(mid,index).first->second);
        }
        vector<Face> old;
        old.swap(faces);
        auto midpoint=[&](H a,H b)->H{
            auto it=split.find(minmax(a,b));
            return it==split.end()?0:it->second;
        };
        for(U f=0;f<count;f++){
            auto [a,b,c]=old[f];
            H ab=midpoint(a,b),bc=midpoint(b,c),ca=midpoint(c,a);
            if(!ab&&!bc&&!ca){faces.push_back(old[f]);continue;}
            if(ab&&bc&&ca){
                faces.insert(faces.end(),{{a,ab,ca},{ab,b,bc},{ca,bc,c},{ab,bc,ca}});
                continue;
            }
            // Начинаем с разделённого ребра после целого.
            while(!ab||ca){
                swap(a,b);swap(b,c);
                swap(ab,bc);swap(bc,ca);
            }
            if(!bc)faces.insert(faces.end(),{{a,ab,c},{ab,b,c}});
            else{
                faces.push_back({ab,b,bc});
                if(norm(unpack(p[a])-unpack(p[bc]))<norm(unpack(p[c])-unpack(p[ab])))
                    faces.insert(faces.end(),{{a,ab,bc},{a,bc,c}});
                else faces.insert(faces.end(),{{a,ab,c},{ab,bc,c}});
            }
        }
        if(!two)return;
        bodyFaces=faces.size();bodyVertices=base+p.size()-before;
        faces.insert(faces.end(),old.begin()+count,old.end());
        auto slide=[&](auto& list){rotate(list.begin()+base,list.begin()+before,list.end());};
        slide(p);slide(n);slide(uv);slide(ids);slide(weights);slide(bones);
        auto remap=[&](U i){return i<base?i:i<before?i+bodyVertices-base:i-before+base;};
        for(auto& t:faces)for(H& j:t)j=H(remap(j));
        for(auto& j:ids)j=remap(j);
    }
    Bytes encode() const {
        Bytes out=Skin::encode();
        if(bodyFaces){
            auto ranges=[&](string tag,U boundary,U total){
                auto pos=find(out,tag);
                put(out,pos+8,H(boundary));
                put(out,pos+16,H(boundary));
                put(out,pos+18,H(total-boundary));
            };
            ranges("MTRG",bodyFaces,faces.size());
            ranges("MTR2",bodyVertices,p.size());
            auto pos=find(out,"MTID")+16;
            for(U i=0;i<bodyFaces;i++)put(out,pos+2*i,H(0));
        }
        return out;
    }
};
}
