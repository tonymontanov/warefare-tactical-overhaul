#pragma once
#include "mesh_io.h"
namespace mesh {
using Point=array<double,3>;
using V=array<float,3>;
using Face=array<H,3>;
enum Shade {BLACK,RUBBER,METAL,EDGE,GREEN,KHAKI,GLASS,DARK};
struct Weapon {
    bool m21;
    float dz=0;
    vector<V> vertices,normals;
    vector<array<float,2>> uv;
    vector<Face> faces;
    using Ring=vector<Point>;
    explicit Weapon(bool sniper):m21(sniper){}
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
            double u=.5+x*.66+y*.28,v=(shade+.5+.77*(-z+y*.45-lo-.5*(hi-lo))/max(.05,hi-lo))/8;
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
                double scale=m21?1:.001;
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
    void rifleSight(bool scope) {
        if(scope) {
            // Отдельная оптика винтовок. У пулемётов свой прицел и основание.
            bar(-207,-41,92,14,5,DARK);
            bar(-190,-63,99,16,6,BLACK);
            for(int x=-186;x<-65;x+=12)bar(x,x+8,105,17,3,METAL);
            profile({{-177,106},{-74,106},{-95,128},{-165,128}},12,DARK);
            loft({{-218,142,17,17},{-211,142,19,19},{-174,142,19,19},
                  {-167,142,15,15},{-109,142,16,16},{-60,142,26,26},
                  {-43,142,26,26}},RUBBER,16,0,GLASS,GLASS);
            for(int x:{-217,-205,-178})ring(x,x+6,142,20,BLACK);
            ring(-152,-119,142,19,DARK);
            bar(-145,-127,161,9,6,BLACK);
            bar(-146,-126,142,24,8,BLACK);
            bar(-128,-56,159,3,2,GREEN,0,11);
            bar(-64,-42,168,7,3,BLACK);
        } else {
            bar(-225,-33,94,14,4,DARK);
            profile({{-213,96},{-192,96},{-167,142},{-190,142}},12,DARK);
            profile({{-185,131},{-42,123},{-42,132},{-189,145}},11,DARK);
            profile({{-54,96},{-34,96},{-41,131},{-53,131}},11,DARK);
            bar(-205,-175,145,14,6,BLACK);
            bar(-203,-193,153,12,4,DARK);
            bar(-196,-179,132,15,8,METAL);
        }
    }
    void rifle(bool compact, bool scope) {
        double end=compact?372:512, a=end-204;
        rifleStock(compact);
        rifleLower();
        loft({{-226,66,17,22},{-212,66,20,25},{-35,66,20,25},
              {-14,66,17,21}},METAL,12);
        bar(-222,-22,50,21,7,DARK);
        bar(-231,-206,87,24,4,BLACK);
        bar(-154,-64,68,21,9,BLACK);
        bar(-151,-67,69,22,6,DARK,-1);
        ring(-158,-60,57,3,METAL,-22);
        profile({{-174,58},{-155,58},{-159,77},{-172,76}},7,DARK,-20);
        bar(-212,-182,58,8,7,DARK,-20,11);
        bar(-215,-208,57,10,9,BLACK,-20);
        bar(-104,-46,27,3,3,DARK,19);
        rifleSight(scope);

        // Короткое цевьё с боковыми планками и длинное с плавным сужением.
        loft({{-26,67,25,26},{-18,67,35,36},{0,67,33,34}},BLACK,12);
        loft({{-2,67,32,34},{a-8,67,26,28},{a,67,25,27}},RUBBER,12);
        int count=compact?8:12;
        for(int i=0;i<count;i++){
            double x=7+(a-16)*i/count,w=34-6*x/a;
            loft({{x,67,w,w+2},{x+7,67,w,w+2}},DARK,12);
            bar(x+1,x+6,68+w,7,2,BLACK);
        }
        if(compact)for(double y:{-31.,31.}) {
            bar(4,a-7,67,3,9,DARK,y);
            for(int x=6;x<a-13;x+=12)bar(x,x+7,67,5,8,BLACK,y);
        }
        ring(a-6,a+2,67,29,BLACK);
        ring(a,end-43,67,10,METAL);
        ring(a+3,a+14,67,15,DARK);
        ring(a+37,a+49,67,15,DARK);
        bar(a+4,a+49,77,10,6,DARK);
        profile({{a+3,82},{a+15,82},{a+39,139},{a+30,139}},6,DARK);
        profile({{a+36,81},{a+49,81},{a+43,140},{a+33,140}},6,DARK);
        bar(a+29,a+46,139,8,4,BLACK);
        for(double y:{-7.,7.})bar(a+30,a+45,148,1.5,7,DARK,y);
        bar(a+35,a+39,146,2,5,BLACK);
        ring(end-51,end-42,67,13,BLACK);
        ring(end-43,end,67,12,DARK);
        for(int x:{-41,-34,-6})ring(end+x,end+x+4,67,13,BLACK);
        for(double y:{-11.,11.})bar(end-28,end-10,67,1.5,2,BLACK,y);
    }
    void tip(double end, double z) {
        ring(end-52,end-36,z,14,DARK);
        ring(end-37,end,z,16,BLACK,0,BLACK);
        for(double x : {end-34,end-10}) {
            ring(x,x+6,z,17,METAL);
        }
        for(double y : {-15,15}) {
            bar(end-28,end-11,z,2,3,DARK,y);
        }
    }
    void support(bool compact, bool scope) {
        double start=compact?-622:-672, end=compact?452:672;
        int tone=compact?GREEN:RUBBER;
        loft({{start+10,17,27,83},{start+47,22,28,78},{-492,52,24,45},{-391,54,22,38},{-336,54,26,48}},tone);
        bar(start,start+17,17,28,89,BLACK);
        bar(start+17,-509,91,21,12,DARK);
        bar(-368,-336,55,28,52,BLACK);
        bar(-345,25,54,36,51,DARK);
        bar(-337,16,89,38,14,METAL);
        bar(-299,14,110,30,8,RUBBER);
        bar(-310,3,118,20,4,DARK);
        bar(-311,-275,126,14,12,BLACK);
        bar(-337,-223,14,38,6,METAL);
        for(double x : {-321,-290,-257,-214,-178,-33}) {
            bar(x,x+9,60,39,7,EDGE);
        }
        bar(-192,-52,91,39,8,BLACK);
        bar(-182,-66,93,40,3,DARK);
        loft({{-346,-108,16,15},{-334,-75,18,50},{-301,-36,18,59},{-271,-4,14,20}},RUBBER);
        bar(-346,-306,-121,17,9,BLACK,0,10);
        bar(-302,-213,-43,10,5,METAL);
        bar(-225,-214,-20,9,24,DARK);
        bar(-267,-257,-9,6,18,DARK);
        loft({{-180,-34,61,65},{-165,-36,73,71},{-46,-36,73,71},{-32,-32,64,63}},GREEN,4);
        bar(-183,-30,18,76,15,RUBBER);
        bar(-175,-42,-95,74,7,DARK);
        for(double x : {-159,-80}) {
            bar(x,x+17,-32,75,60,KHAKI);
            bar(x-2,x+19,-22,77,11,DARK);
        }
        bar(-131,-94,-48,75,12,RUBBER);
        bar(-56,-36,61,52,24,DARK);
        for(double x=-147;x<-59;x+=13) {
            bar(x,x+8,55,46,8,KHAKI);
        }
        double a=compact?119:240;
        double b = end-161;
        ring(4,end-45,69,15,METAL);
        ring(5,b+7,18,14,DARK);
        loft({{13,45,37,44},{a-15,44,35,39},{a,46,31,36}},tone);
        for(double x=25;x<a-11;x+=19) {
            loft({{x,43,39,45},{x+8,43,39,45}},DARK);
        }
        bar(20,a-11,83,21,8,METAL);
        for(double x=31;x<a-23;x+=24) {
            bar(x,x+12,82,23,6,BLACK);
        }
        bar(a-13,a+2,51,34,43,BLACK);
        bar(b-15,b+14,47,19,43,DARK);
        bar(b+1,b+14,113,8,35,BLACK);
        bar(b-10,b+17,148,10,7,METAL);
        bar(b-26,b+9,79,10,9,DARK,0,53);
        for(double sign : {-1,1}) {
            bar(b-24,b+10,22,12,17,DARK,sign*27);
            strip({{b-6,sign*63,-79,8,8},{b-6,sign*27,22,8,8}},METAL);
            strip({{b-6,sign*91,-166,9,10},{b-6,sign*60,-67,9,10}},DARK);
            bar(b-28,b+8,-166,12,6,BLACK,sign*91);
        }
        bar(-15,3,132,12,33,DARK);
        bar(0,109,158,12,9,RUBBER);
        bar(97,112,118,9,42,DARK);
        if(scope) {
            optics(165);
        }
        tip(end,69);
    }
    void marksman() {
        loft({{-.51,-.059,.022,.061},{-.49,-.059,.024,.062}},5);
        loft({{-.49,-.059,.024,.061},{-.30,-.037,.023,.052},{-.253,-.048,.021,.036},{-.216,-.060,.019,.028},{-.172,-.031,.020,.034},{-.132,-.016,.025,.039},{.048,-.010,.026,.031},{.224,.001,.019,.021}},0);
        loft({{-.46,.001,.019,.010},{-.417,.007,.022,.017},{-.302,.010,.022,.018},{-.279,.004,.021,.015}},1);
        bar(-.153,.038,.030,.023,.022,2);
        bar(-.153,-.119,.056,.025,.009,3);
        bar(-.088,.053,.048,.019,.008,4);
        loft({{.034,.026,.024,.016},{.199,.026,.021,.015},{.223,.024,.018,.012}},1);
        bar(.206,.229,.012,.022,.030,3);
        loft({{.225,.028,.011,.011},{.468,.028,.010,.010}},2);
        loft({{.223,.003,.009,.009},{.376,.006,.009,.009}},3);
        bar(.365,.383,.020,.014,.026,2);
        bar(.374,.385,.055,.006,.016,3);
        loft({{.458,.028,.014,.014},{.516,.028,.014,.014}},3,8,0,5);
        for(double x : {.46,.475,.49}) {
            loft({{x,.028,.015,.015},{x+.004,.028,.015,.015}},4);
        }
        loft({{-.061,-.070,.019,.048},{.002,-.079,.019,.054}},2,4);
        bar(-.063,.004,-.124,.021,.007,3);
        for(double x : {-.049,-.032,-.015}) {
            bar(x,x+.005,-.078,.020,.034,3);
        }
        bar(-.145,-.064,-.075,.008,.005,3);
        bar(-.153,-.142,-.061,.009,.017,3);
        bar(-.078,-.069,-.055,.009,.022,3);
        for(double x : {-.100,.010}) {
            bar(x,x+.020,.079,.016,.028,3);
        }
        loft({{-.195,.110,.024,.024},{-.130,.110,.024,.024},{-.115,.110,.016,.016},{.037,.110,.016,.016},{.088,.110,.032,.032},{.128,.110,.032,.032}},3,12,0,6);
        for(auto [x,r]: vector<pair<double,double>>{{-.190,.026},{-.106,.020},{.004,.020},{.117,.034}}) {
            loft({{x,.110,r,r},{x+.010,.110,r,r}},2,12);
        }
        bar(-.056,-.030,.133,.019,.012,2);
    }

    Bytes encode(string id) {
        V offset;
        if(m21){marksman();offset={.210408f,-.000798f,.037809f};}
        else if(id[0]=='m' && id!="minimi"){
            bool scope=id.find("lcu")!=string::npos;
            dz=scope?-.014f:0;
            offset=scope?V{.210408f,-.000798f,.037809f}:V{.222548f,.001396f,.040808f};
            rifle(id[1]=='4',scope);
        } else {
            offset={.295073f,-.00745f,.067455f};
            support(id.find("249")!=string::npos,id.find("_opt")!=string::npos);
        }
        Bytes out;
        auto emit=[&](auto v){
            if constexpr(is_same_v<decltype(v),int>) append(out,U(v));
            else if constexpr(is_same_v<decltype(v),const char*> || is_same_v<decltype(v),Bytes>) out+=v;
            else append(out,v);
        };
        auto write=[&](auto... vs){(emit(vs),...);};
        string name=m21?"wto_m21_marksman_skin":"wto_"+id;
        name.resize(21,'_');
        U null=0xffffffff;
        write("MLMS",2,20,"STRT",68,"RFAR",2,"MSEX",40,56,"MGEO",161,269,333,
              "ANIM",0,null,"VLAR",85,"Anim-1",B(0),"BaseTexture",B(0),"Default Name",B(0),name,B(0),
              m21?"people\\wto_m21_woodgrain01.tga":"people\\wto_infantry_metal1.tga",B(0));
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
        write("VLAR",1,"FRAMSTRF",108,null,array<float,12>{1,0,0,0,0,1,0,0,0,0,1,0},offset,1.f,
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
        write("VLAR",1,"ANTRSTRF",76,47.84f,tail+132,"VLAR",2,0,47.84f,"VLAR",2,offset,offset,
              "VLAR",2,0,47.84f,"VLAR",2,array<float,8>{0,0,0,1,0,0,0,1},"VLAR",1,"FRATSTRF",
              108,tail+28,tail+44,tail+28,tail+92,null,null);
        require(out.size()==tail+176);
        if(!m21) cout<<id<<"  ";
        cout<<n<<" vertices, "<<t<<" triangles\n";
        return out;
    }
};
inline const vector<string> weapons={"m4","m4lcu","m16","m16lcu","minimi","wto_m240_opt","wto_m249","wto_m249_opt","wto_m21"};
}
