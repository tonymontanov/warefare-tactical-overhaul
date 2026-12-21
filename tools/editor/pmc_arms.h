#pragma once
#include "skin.h"

namespace mesh {
// Положение суставов в позе привязки различается у бойцов в кепках
// и в касках. LBOM хранит обратную ортонормальную матрицу кости.
struct ArmJoint {
    B id;
    Point center{},axis[3]{};
    ArmJoint(const Skin& s,string name){
        auto dir=find(s.src,"LCBN")+20;
        U i=0;
        for(;i<get(s.src,dir-8);++i){
            auto frame=get(s.src,dir+4*i);
            if(name==s.src.c_str()+get(s.src,frame+8))break;
        }
        require(i<get(s.src,dir-8),name);
        id=B(i);
        auto m=find(s.src,"LBOM")+16+i*64;
        for(int j=0;j<3;j++){
            for(int k=0;k<3;k++)axis[j][k]=get<float>(s.src,m+k*16+j*4);
            center=center-axis[j]*get<float>(s.src,m+48+4*j);
        }
    }
};

inline double ramp(double x,double from,double to){
    double t=clamp((x-from)/(to-from),0.,1.);
    return t*t*(3-2*t);
}

// Удаляем кисти, сохраняя сечение манжеты рукава и разрывы UV.
// На длинных рёбрах около суставов вводим дополнительные сечения.
inline void armTopology(Skin& s){
    vector<H> remap(s.p.size(),65535);
    U count=0;
    for(U i=0;i<s.p.size();i++){
        if(s.p[i][2]>1.20&&abs(s.p[i][0])>(s.cap?.39:.78))continue;
        remap[i]=H(count);
        s.p[count]=s.p[i];s.n[count]=s.n[i];s.uv[count]=s.uv[i];
        s.bones[count]=s.bones[i];s.weights[count]=s.weights[i];
        ++count;
    }
    s.p.resize(count);s.n.resize(count);s.uv.resize(count);
    s.bones.resize(count);s.weights.resize(count);
    vector<Face> old;
    old.swap(s.faces);
    map<pair<H,H>,H> split;
    auto midpoint=[&](H a,H b){
        auto key=minmax(a,b);
        if(split.count(key))return split.at(key);
        auto n=unpack(s.n[a])+unpack(s.n[b]);
        H index=H(s.p.size());
        s.p.push_back(pack((unpack(s.p[a])+unpack(s.p[b]))*.5));
        s.n.push_back(norm(n)>.01?pack(unit(n)):s.n[a]);
        s.uv.push_back({(s.uv[a][0]+s.uv[b][0])*.5f,(s.uv[a][1]+s.uv[b][1])*.5f});
        s.bones.push_back(s.bones[a]);s.weights.push_back(s.weights[a]);
        split[key]=index;
        return index;
    };
    for(auto tri:old){
        for(H& i:tri)i=remap[i];
        if(*max_element(tri.begin(),tri.end())==65535)continue;
        vector<Face> pending{tri};
        for(int j=0;j<3;++j){
            H a=tri[j],b=tri[(j+1)%3];
            double x=abs(s.p[a][0]),y=abs(s.p[b][0]);
            if(min(x,y)<.222||abs(x-y)<.054||s.p[a][2]<1.2)continue;
            H m=midpoint(a,b);
            for(auto& f:pending){
                bool done=false;
                for(int k=0;k<3;++k)if(f[k]==a&&f[(k+1)%3]==b){
                    H c=f[(k+2)%3];
                    f={a,m,c};
                    pending.push_back({m,b,c});
                    done=true;break;
                }
                if(done)break;
            }
        }
        s.faces.insert(s.faces.end(),pending.begin(),pending.end());
    }
    if(!s.cap){
        s.ids.clear();
        for(U i=0;i<s.p.size();i++)s.ids.push_back(s.newIds.emplace(unpack(s.p[i]),i).first->second);
    }
}

inline void contractorArms(Skin& s){
    armTopology(s);
    const U original=s.p.size();
    for(int side:{1,-1}){
        string prefix=side>0?"Bip01_L_":"Bip01_R_";
        ArmJoint clav(s,prefix+"Clavicle"),upper(s,prefix+"UpperArm"),
                 lower(s,prefix+"Forearm"),hand(s,prefix+"Hand");
        double shoulder=abs(upper.center[0]),elbow=abs(lower.center[0]),wrist=abs(hand.center[0]);
        auto blend=[&](U i,B a,B b,double t){
            s.bones[i]={a,b,255,255};
            s.weights[i]={float(1-t),float(t),0,0};
        };
        for(U i=0;i<original;++i){
            auto q=unpack(s.p[i]);
            double x=q[0]*side;
            if(x<.145||q[2]<1.32)continue;
            if(x<.22){
                bool sleeve=false;
                for(int j=0;j<4;j++)if(s.weights[i][j]>0&&
                    (s.bones[i][j]==clav.id||s.bones[i][j]==upper.id))sleeve=true;
                if(!sleeve)continue;
            }
            if(x<.31){
                double t=ramp(x,shoulder-.06,shoulder+.07);
                double trunk=.56*(1-ramp(x,.146,.225))*(1-ramp(q[2],1.36,1.51));
                s.bones[i]={B(s.cap?7:0),clav.id,upper.id,255};
                s.weights[i]={float(trunk),float((1-trunk)*(1-t)),float((1-trunk)*t),0};
            }else if(x<wrist-.052){
                blend(i,upper.id,lower.id,ramp(x,elbow-.065,elbow+.065));
            }else blend(i,lower.id,hand.id,ramp(x,wrist-.052,wrist+.008));

            if(x<.225)continue;
            // Наполнить плоские рукава, сузить запястье, оставить рельеф складок.
            auto interpolate=[&](Point a,Point b){
                double t=(x*side-a[0])/(b[0]-a[0]);
                return a+(b-a)*t;
            };
            Point center=x<elbow?interpolate(upper.center,lower.center):interpolate(lower.center,hand.center);
            double dy=q[1]-center[1], dz=q[2]-center[2];
            double len=hypot(dy,dz);
            if(len<.009)continue;
            double radius=.061-.011*ramp(x,.32,elbow)+.003*ramp(x,elbow,.55)
                         -.018*ramp(x,.55,wrist);
            double amount=ramp(x,.225,.335)*(s.cap?.75:.51);
            double scale=1+amount*(radius/len-1);
            q[1]=center[1]+dy*scale;
            q[2]=center[2]+dz*scale;
            s.p[i]=pack(q);
            s.n[i]=pack(unit(unpack(s.n[i])*(1-amount)+Point{0,dy/len,dz/len}*amount));
        }

        if(s.cap){
            // Срез по кольцу верхнего рукава после refine. Убираем совпадающие
            // точки на шве UV, последующие сечения следуют изгибу локтя.
            map<double,H> rim;
            for(U i=0;i<original;++i){
                Point p=unpack(s.p[i]);
                if(side*p[0]>.305&&p[2]>1.2)
                    rim[atan2(side*(p[2]-1.430),p[1]-.060)]=H(i);
            }
            require(rim.size()==8,"unexpected sleeve section");
            array<H,8> prev{};
            int j=0;
            for(auto [angle,i]:rim)prev[j++]=i;
            for(auto [x,r]:vector<Pair>{{.380,.059},{.411,.056},{.437,.055},
                     {.454,.054},{elbow,.055},{.489,.054},{.515,.054},{.551,.055},
                     {.605,.052},{.662,.046},{.705,.042},{.711,.045},{.733,.044},{.733,.019}}){
                Point a=x<elbow?upper.center:lower.center,b=x<elbow?lower.center:hand.center;
                auto center=a+(b-a)*((side*x-a[0])/(b[0]-a[0]));
                array<H,8> next{};
                for(int k=0;k<8;++k){
                    double angle=rim.begin()->first+2*pi*k/8;
                    Point radial={0,cos(angle),side*sin(angle)};
                    auto q=center+radial*r;
                    next[k]=H(s.p.size());
                    s.vertex(q,radial,{(.078+.019*cos(angle)),.625+(x-.37)*.39});
                    blend(next[k],upper.id,lower.id,ramp(x,elbow-.078,elbow+.078));
                }
                for(int k=0;k<8;++k){
                    int t=(k+1)%8;
                    s.faces.insert(s.faces.end(),{{prev[k],prev[t],next[t]},{prev[k],next[t],next[k]}});
                }
                prev=next;
            }
        }
        // Ладонь и фаланги в координатах самой кисти, размеры в миллиметрах.
        // У двух гражданских скелетов в палитре нет отдельной кости пальцев.
        B finger=s.cap?hand.id:ArmJoint(s,prefix+"Finger0").id;
        auto rotate=[&](Point p){return hand.axis[0]*p[0]+hand.axis[1]*p[1]+hand.axis[2]*p[2];};
        struct Section {double x,y,z,depth,width;};
        auto tube=[&](vector<Section> sections,int sides,bool bend){
            U start=s.p.size();
            for(U j=0;j<sections.size();++j){
                auto [x,y,z,depth,width]=sections[j];
                auto prev=sections[j?j-1:j],next=sections[min(j+1,U(sections.size()-1))];
                double angle=atan2(next.y-prev.y,next.x-prev.x);
                Point radial={-sin(angle),cos(angle),0};
                for(int k=0;k<sides;k++){
                    double a=2*pi*k/sides;
                    Point offset=radial*(depth*cos(a))+Point{0,0,width*sin(a)};
                    auto q=hand.center+rotate(Point{x,y,z}+offset)*.001;
                    auto normal=unit(rotate(radial*(cos(a)/depth)+Point{0,0,sin(a)/width}));
                    Pair skin=s.cap?Pair{101./320,289./320}:Pair{41./320,103./320};
                    skin[0]+=(x-50)*.00008;
                    skin[1]+=offset[2]*.00018;
                    s.vertex(q,normal,skin);
                    U v=s.p.size()-1;
                    if(bend&&!s.cap)blend(v,hand.id,finger,ramp(x+y,78,110));
                    else blend(v,lower.id,hand.id,ramp(x,-68,-9));
                }
                if(j)for(int k=0;k<sides;k++){
                    H a=H(start+(j-1)*sides+k),b=H(start+(j-1)*sides+(k+1)%sides);
                    H c=H(a+sides),d=H(b+sides);
                    s.faces.insert(s.faces.end(),{{a,b,d},{a,d,c}});
                }
            }
            // Полюс торца даёт кончику пальца собственную осевую нормаль.
            H last=H(s.p.size()-sides);
            for(H first:{H(start),last}){
                Point center{};
                for(int k=0;k<sides;k++)center=center+unpack(s.p[first+k]);
                center=center*(1./sides);
                auto a=unpack(s.p[first])-center,b=unpack(s.p[first+1])-center;
                auto axis=first==last?normal(a,b):normal(b,a);
                H pole=H(s.p.size());
                s.vertex(center+axis*.003,axis,{s.uv[first][0],s.uv[first][1]});
                s.bones[pole]=s.bones[first];
                s.weights[pole]=s.weights[first];
                for(int k=0;k<sides;k++){
                    H u=H(first+k),v=H(first+(k+1)%sides);
                    if(first!=last)swap(u,v);
                    s.faces.push_back({pole,u,v});
                }
            }
        };
        tube({{-54,0,0,20,20},{-30,0,0,24,27},{-9,0,0,28,33},{12,0,0,29,37},
              {32,0,0,26,45},{69,0,0,22,47},{91,1,0,18,42}},12,false);
        for(int k=0;k<4;k++){
            double z=side*(-32+21*k),length=k==3?124:(k==1?143:137);
            if(side<0){
                double grip=k==0?126:(k==3?107:115);
                tube({{77,0,z,17,11},{98,5,z,14,11},{grip,25,z,12,10},
                      {grip-3,46,z,10,10},{grip-24,60,z,8,9},{grip-30,60,z,6,6}},7,true);
            }else tube({{77,0,z,17,11},{101,3,z,14,11},{length-10,23,z,11,10},
                        {length,42,z,9,9},{length-1,48,z,6,6}},7,true);
        }
        tube({{19,5,-29.*side,18,15},{43,17,-47.*side,15,14},
              {68,37,-49.*side,12,12},{81,52,-39.*side,8,9}},8,false);
    }
}
}
