#pragma once
#include "mesh_io.h"
#include "weapon_grip.h"
namespace mesh {
using Point=array<double,3>;
using V=array<float,3>;
using Face=array<H,3>;
enum Shade {BLACK,RUBBER,METAL,EDGE,GREEN,KHAKI,GLASS,DARK};
struct Weapon {
    bool m21;
    double uvLength=.66;
    float dz=0;
    vector<V> vertices,normals;
    vector<array<float,2>> uv;
    vector<Face> faces;
    using Ring=vector<Point>;
    explicit Weapon(bool sniper):m21(sniper){}
    using P=Point;
    vector<size_t> parts;
    static P add(P p,P v,double k=1) {
        for(int i=0;i<3;i++)p[i]+=v[i]*k;
        return p;
    }
    static P cross(P a,P b){
        return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    }
    static P unit(P a) {
        double d=sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]);
        require(d>1e-8,"empty axis");
        for(double& f:a)f/=d;
        return a;
    }
    // У каждой детали должен быть путь к корпусу. Проверяем разделяющие
    // плоскости выпуклых оболочек по нормалям граней и попарным произведениям направлений рёбер.
    void checkAssembly(const string& id) {
        require(!parts.empty() && parts.front()==0,id+" empty assembly");
        struct Hull {vector<P> points,axes,edges;};
        vector<Hull> hulls(parts.size());
        auto dot=[](P a,P b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];};
        auto insert=[&](vector<P>& values,P d){
            if(dot(d,d)<1.e-24)return;
            d=unit(d);
            for(P a:values)if(abs(dot(a,d))>.99999999)return;
            values.push_back(d);
        };
        for(size_t j=0;j<parts.size();j++){
            Hull& h=hulls[j];
            set<V> points;
            for(size_t t=parts[j];t<(j+1<parts.size()?parts[j+1]:faces.size());++t){
                P p[3];
                for(int l=0;l<3;l++){
                    V v=vertices[faces[t][l]];
                    p[l]={v[0],v[1],v[2]};
                    if(points.insert(v).second)h.points.push_back(p[l]);
                }
                P a=add(p[1],p[0],-1),b=add(p[2],p[0],-1);
                insert(h.axes,cross(a,b));
                for(auto e:{a,b,add(a,b,-1)})insert(h.edges,e);
            }
        }
        auto connected=[&](const Hull& a,const Hull& b){
            auto separates=[&](P d){
                auto interval=[&](const Hull& h){
                    double lo=1e9,hi=-1e9;
                    for(auto p:h.points){double x=dot(p,d);lo=min(lo,x);hi=max(hi,x);}
                    return pair<double,double>{lo,hi};
                };
                auto [l,r]=interval(a);auto [s,t]=interval(b);
                return max(l,s)-min(r,t)>1.e-6*sqrt(dot(d,d));
            };
            for(auto& h:{&a,&b})for(P n:h->axes)if(separates(n))return false;
            for(auto u:a.edges)for(auto v:b.edges)if(separates(cross(u,v)))return false;
            return true;
        };
        vector<size_t> queue={0};
        vector<bool> seen(parts.size());seen[0]=true;
        for(size_t i=0;i<queue.size();i++)for(size_t j=1;j<parts.size();j++)
            if(!seen[j] && connected(hulls[queue[i]],hulls[j])){
                seen[j]=true;queue.push_back(j);
            }
        for(size_t j=1;j<parts.size();j++)if(!seen[j]){
            auto p=hulls[j].points[0];
            cerr<<id<<" detached "<<j<<" "<<p[0]<<" "<<p[1]<<" "<<p[2]<<"\n";
        }
        require(queue.size()==parts.size(),id+" disconnected assembly");
    }
    void face(const Ring& p,int shade) {
        size_t start=vertices.size();
        require(p.size()>=3 && start+p.size()<65536);
        Point a{},b{},n{};
        for(int i=0;i<3;i++){a[i]=p[1][i]-p[0][i]; b[i]=p[2][i]-p[0][i];}
        for(int i=0;i<3;i++) n[i]=a[(i+1)%3]*b[(i+2)%3]-a[(i+2)%3]*b[(i+1)%3];
        double d=sqrt(n[0]*n[0]+n[1]*n[1]+n[2]*n[2]);
        require(isfinite(d) && d>0);
        double lo=1e6,hi=-1e6,sum=0;
        for(auto [x,y,z]:p){lo=min(lo,-z+y*.45); hi=max(hi,-z+y*.45);sum+=z;}
        for(auto [x,y,z]:p){
            double u=.5+x*uvLength+y*.28,v=(shade+.5+.77*(-z+y*.45-lo-.5*(hi-lo))/max(.05,hi-lo))/8;
            if(shade==GLASS){u=.5+y*2;v=(shade+.5-(z-sum/p.size())*10)/8;}
            if(m21){
                u=shade==6?.5+.60*y:.5+.86*x;
                v=shade==6?.8125-.60*(z-.110):(shade+.5+.37*sin(z*12+y*21))/8;
            }
            require(isfinite(x)&&isfinite(y)&&isfinite(z)&&u>0&&u<1&&v>0&&v<1);
            vertices.push_back({float(x),float(y),float(z)+dz});
            normals.push_back({float(n[0]/d),float(n[1]/d),float(n[2]/d)});
            uv.push_back({float(u),float(v)});
        }
        for(unsigned i=1;i+1<p.size();++i) faces.push_back({H(start),H(start+i),H(start+i+1)});
    }
    void join(vector<Ring>& rings,int shade,int cap,int rear) {
        parts.push_back(faces.size());
        auto first=rings.front();
        reverse(first.begin(),first.end());
        face(first,rear<0?shade:rear);
        for(size_t j=1;j<rings.size();++j){
            auto& a=rings[j-1];auto& b=rings[j];
            for(size_t i=0;i<a.size();i++){
                size_t k=i?i-1:a.size()-1;
                face({a[k],a[i],b[i],b[k]},shade);
            }
        }
        face(rings.back(),cap<0?shade:cap);
    }
    void loft(vector<array<double,4>> rows,int shade,int sides=8,double y=0,int cap=-1,int rear=-1) {
        constexpr double pi=3.141592653589793;
        vector<Ring> rings;
        for(auto [x,z,w,h]:rows) {
            Ring r;
            for(int i=0;i<sides;i++){
                double angle=(i+.5)*2*pi/sides;
                double c=cos(angle)/cos(pi/sides),s=sin(angle)/cos(pi/sides);
                // Верхняя грань прямоугольника должна быть строго горизонтальна.
                if(sides==4 && i==1) s=sin(pi/4)/cos(pi/4);
                double scale=.001;
                r.push_back({x*scale,(y+w*c)*scale,(z+h*s)*scale});
            }
            rings.push_back(r);
        }
        join(rings,shade,cap,rear);
    }
    void bar(double x,double end,double z,double w,double h,int shade,double y=0,double rise=0) {
        loft({{x,z,w,h},{end,z+rise,w,h}},shade,4,y);
    }
    void ring(double x,double end,double z,double r,int shade,double y=0,int cap=-1) {
        loft({{x,z,r,r},{end,z,r,r}},shade,8,y,cap);
    }
    void strip(vector<array<double,5>> rows,int shade,double baseSlope=0) {
        vector<Ring> rings;
        for(auto [x,y,z,w,h]:rows){
            Ring r;
            for(auto [a,b]:vector<array<double,2>>{{-w,-h},{w,-h},{w,h},{-w,h}})
                r.push_back({(x+a)*.001,(y+b)*.001,(z+(rings.empty()?a*baseSlope:0))*.001});
            rings.push_back(r);
        }
        join(rings,shade,-1,-1);
    }
    void optics(double z) {
        bar(-190,-50,z-37,17,8,DARK);
        for(double x : {-178,-91}) {
            bar(x,x+24,z-25,13,10,METAL);
        }
        loft({{-230,z,20,20},{-216,z,22,22},{-181,z,22,22},{-168,z,17,17},{-106,z,18,18},{-64,z,27,27},{-39,z,27,27}},DARK,12,0,GLASS,GLASS);
        for(auto [x,r]: vector<pair<double,double>>{{-228,23},{-216,24},{-184,23},{-108,20},{-51,29}}) {
            ring(x,x+8,z,r,BLACK);
        }
        bar(-162,-132,z+20,12,8,METAL);
        bar(-159,-135,z,24,10,METAL);
        bar(-174,-91,z+16,3,3,GREEN);
        bar(-75,-40,z+26,8,2,RUBBER);
    }
    // Выпуклый контур в профиль, обход от нижней кромки против часовой стрелки.
    void profile(initializer_list<array<double,2>> outline,double width,int shade,double y=0) {
        vector<Ring> sides(2);
        for(auto [x,z]:outline) {
            sides[0].push_back({x*.001,(y+width)*.001,z*.001});
            sides[1].push_back({x*.001,(y-width)*.001,z*.001});
        }
        join(sides,shade,-1,-1);
    }
    void rifleStock(bool compact) {
        if(compact) {
            ring(-425,-216,67,15,METAL);
            loft({{-445,67,20,22},{-424,67,22,23},{-297,67,20,20},{-290,67,18,17}},RUBBER,12);
            profile({{-444,-44},{-405,-32},{-302,48},{-294,67},{-445,68}},16,RUBBER);
            profile({{-452,-49},{-438,-45},{-442,89},{-452,91}},22,BLACK);
            profile({{-394,0},{-331,34},{-310,49},{-402,47}},13,DARK);
            profile({{-382,18},{-367,15},{-314,31},{-318,39}},17,BLACK);
            for(double y:{-16.,16.}) {
                bar(-430,-417,24,2,18,BLACK,y);
                bar(-411,-397,16,2,4,BLACK,y);
                bar(-420,-313,57,4,3,DARK,y);
            }
        } else {
            loft({{-502,21,21,71},{-481,23,23,69},{-298,55,20,36},
                  {-244,65,18,25},{-220,66,17,22}},RUBBER,12);
            profile({{-506,-53},{-494,-49},{-500,92},{-512,92}},21,BLACK);
            bar(-493,-468,-48,6,5,DARK,0,4);
        }
        ring(-234,-218,67,21,BLACK);
        ring(-224,-217,67,22,DARK);
    }
    void rifleLower() {
        // Шейка рукоятки, расширение ладони и наклон пятки.
        strip({{-244,0,-84,25,13},{-236,0,-65,25,15},{-211,0,-6,23,15},
               {-202,0,12,23,14},{-199,0,26,22,14}},RUBBER,-.32);
        profile({{-273,-80},{-220,-97},{-214,-85},{-267,-72}},16,BLACK);
        for(int i=0;i<5;i++)
            bar(-259+i*5,-220+i*5,-64+i*12,15.5,1.4,DARK,0,-12);
        profile({{-216,23},{-193,14},{-43,14},{-43,49},{-225,48}},16,METAL);
        bar(-192,-119,-22,8,3,DARK,0,-3);
        profile({{-199,-24},{-188,-25},{-177,17},{-192,17}},8,DARK);
        profile({{-160,-9},{-151,-13},{-143,13},{-156,16}},4,BLACK);
        bar(-157,-144,-10,4,2,BLACK,0,-5);
        // Нижняя кромка горловины повторяет наклон магазина.
        profile({{-123,-26},{-49,-11},{-41,44},{-121,44}},20,METAL);
        bar(-126,-46,-26,21,3,DARK,0,16);
        strip({{-62,0,-140,33,13},{-75,0,-92,32,13},{-83,0,-52,32,13},
               {-85,0,4,32,13}},DARK,.32);
        for(double x:{-21.,-7.,7.,21.})
            strip({{-63+x,0,-137+x*.32,3,14},{-75+x,0,-92,3,14},
                   {-83+x,0,-52,3,14},{-85+x,0,-9,3,14}},METAL);
        bar(-99,-25,-152,15,4,BLACK,0,24);
        for(double y:{-17.,17.}){
            bar(-204,-195,33,2,4,BLACK,y);
            bar(-190,-168,28,2,3,DARK,y,5);
            bar(-145,-135,27,2,4,BLACK,y);
            bar(-123,-114,39,4,10,DARK,y);
        }
    }
#include "allied_weapons.h"
#include "sniper_us.h"
    Bytes encode(string id) {
        V offset;
        if(m21){marksman();offset={.210408f,-.000798f,.037809f};}
        else if(id=="wto_sdmr"){
            dz=-.014f;
            offset={.210408f,-.000798f,.037809f};
            rifle(false,true,true);
        } else if(id=="wto_colt_model_723"){
            offset={.222548f,.001396f,.040808f};
            rifle(true,false,false,true);
        } else if(id=="m4" || id=="m4lcu" || id=="m16" || id=="wto_m16_acog"){
            bool scope=id=="m4lcu" || id=="wto_m16_acog";
            dz=scope?-.014f:0;
            offset=scope?V{.210408f,-.000798f,.037809f}:V{.222548f,.001396f,.040808f};
            rifle(id[1]=='4',scope);
        } else {
            offset={.295073f,-.00745f,.067455f};
            support(id.find("249")!=string::npos,id.find("_opt")!=string::npos);
        }
        return serialize(id,offset);
    }
    Bytes serialize(string id,V offset,float duration=47.84f,float scale=1.f,float qw=1.f) {
        checkAssembly(id);
        if(grips.count(id))seatWeapon(id,vertices,offset,scale);
        Bytes out;
        auto emit=[&](auto v){
            if constexpr(is_same_v<decltype(v),int>) append(out,U(v));
            else if constexpr(is_same_v<decltype(v),const char*> || is_same_v<decltype(v),Bytes>) out+=v;
            else append(out,v);
        };
        auto write=[&](auto... vs){(emit(vs),...);};
        const bool wood=m21 || id=="wto_m79" || id=="wto_svd" || id=="aksu" ||
                        id=="wto_ak47" || id=="wto_pk" || id=="wto_rpk";
        string name=m21?"wto_m21_marksman_skin":id=="wto_colt_model_723"?"Colt Model 723":id=="wto_m16_acog"?id:"wto_"+id;
        if(id=="wto_qmf")name="Q Mini Fix";
        name.resize(21,'_');
        U null=0xffffffff;
        write("MLMS",2,20,"STRT",68,"RFAR",2,"MSEX",40,56,"MGEO",161,269,333,
              "ANIM",0,null,"VLAR",85,"Anim-1",B(0),"BaseTexture",B(0),"Default Name",B(0),name,B(0),
              id=="wto_colt_model_723"?"people\\wto_delta93_camo001.tga":
              id=="wto_qmf"?"people\\wto_qmf_finish_0001.tga":
              wood?"people\\wto_m21_woodgrain01.tga":"people\\wto_infantry_metal1.tga",B(0));
        require(out.size()==161);
        U n=vertices.size(),t=faces.size();
        require(n<65536 && t<65536);
        for(auto [i,j,k]:faces){
            require(i<n&&j<n&&k<n,id+" face index");
            auto a=vertices[i],b=vertices[j],c=vertices[k],axis=normals[i];
            double orientation=0,length=0;
            for(int d=0;d<3;d++){
                int u=(d+1)%3,v=(d+2)%3;
                orientation+=axis[d]*((b[u]-a[u])*(c[v]-a[v])-(b[v]-a[v])*(c[u]-a[u]));
                length+=axis[d]*axis[d];
            }
            require(orientation>0 && abs(sqrt(length)-1)<1.001e-5,id+" face orientation");
        }
        write("VLAR",1,"FRAMSTRF",108,null,array<float,12>{scale,0,0,0,0,scale,0,0,0,0,scale,0},offset,1.f,
            317,"OPTS",261,"VLAR",0,"VLAR",1,"MSPCSTRF",108,"TRLT",n,4,null,365,
            "OPTS",null,"RFAR",1,"MSPC",277,"VLAR",1,"MSMTSTRF",95,445,
            "OPTS",null,"RFAR",8,"MPEB",Bytes(32,0),"STROSTRF",130,"VLAR",1,
            "OPTNSTRF",83,409,"VLAR",1,"MSASSMPLOPTS",421);
        require(out.size()==469);
        U slot=377;
        auto block=[&](string tag,U count){
            put(out,slot,U(out.size()));slot+=4;
            write(tag,U(out.size()+8),"VLAR",count);
        };
        block("POST",n);for(auto p:vertices)emit(p);
        block("INDX",3*t);for(auto p:faces)emit(p);
        block("MTID",t);emit(Bytes(t*2,0));
        block("MPMR",1);write("MTRG",0,H(t));
        block("MPM2",1);write("MTR2",0,H(n));
        block("UV00",n);for(auto p:uv)emit(p);
        map<V,U> ids;
        block("IDNT",n);for(U i=0;i<n;++i) emit(ids.emplace(vertices[i],i).first->second);
        block("VNRM",n);for(auto p:normals)emit(p);
        U tail=out.size();
        put(out,60,tail);
        if(duration==0)write("VLAR",1,"ANTRSTRF",76,0,tail+28,"VLAR",0);
        else write("VLAR",1,"ANTRSTRF",76,duration,tail+132,"VLAR",2,0,duration,"VLAR",2,offset,offset,
              "VLAR",2,0,duration,"VLAR",2,array<float,8>{0,0,0,qw,0,0,0,qw},"VLAR",1,"FRATSTRF",
              108,tail+28,tail+44,tail+28,tail+92,null,null);
        require(out.size()==tail+(duration==0?36:176));
        if(!m21) cout<<id<<"  ";
        cout<<n<<" vertices, "<<t<<" triangles\n";
        return out;
    }
};
inline const vector<string> weapons={"m4","m4lcu","wto_colt_model_723","m16","wto_m16_acog","minimi","wto_m240_opt","wto_m249","wto_m249_opt","wto_m21","wto_sdmr"};
}
