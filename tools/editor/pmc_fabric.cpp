// Из корня репозитория. Сборка и проверка через models.ps1 -Mode pmc_fabric.
#include "population_view.h"
#include "weapon_atlas.h"
namespace mesh {
const string names[]={"press_helmet","press_fast","press_beanie","cap_01_high","cap_02_high","press_helmet2"};
const fs::path people="textures/people",skin="animations/new/skin";
Bytes original(fs::path rel){
    string cmd="git show 1940cd73bdfecd4766976163866aafe69c9f52c6:basis/"+rel.generic_string();
    FILE* pipe=_popen(cmd.c_str(),"rb");
    require(pipe!=nullptr,cmd);
    Bytes b;
    char buf[8192];
    while(auto n=fread(buf,1,sizeof buf,pipe))b.append(buf,n);
    require(_pclose(pipe)==0,cmd);
    return b;
}
double ease(double t,double a,double b){
    t=clamp((t-a)/(b-a),0.,1.);
    return t*t*(3-2*t);
}
Point mix(Point a,Point b,double t){return a*(1-t)+b*t;}
// Верх головы и затылок на исходной развёртке общие с висками.
// Ориентиры даны в пикселях старого атласа, не в координатах портрета.
Point head(Bitmap& faces,int id,double x,double y,Point old,double grain){
    double s=x-376,d=abs(s);
    double hair=ease(d,27,34)*ease(y,81+grain*2,74+grain*2);
    Point crop=id==4?Point{80,60,41}:id==6?Point{64,54,46}:Point{40,32,28};
    auto base=mix({139,94,71},crop,hair)*(1+.12*grain);
    double ear=ease(d,39,44)*ease(d,53,48)*ease(y,49,54)*ease(y,75,70);
    double u=d<25?d*8.15:204+(d-25)*3.95;
    double v=y<54?235+(y-54)*8.2:y<65?235+(y-54)*12:367+(y-65)*10.7;
    auto sample=[&](int k,double a,double b){
        Color c;
        int cx=clamp(int(317+copysign(a,s)),6,620),cy=clamp(int(b),8,618);
        Point total{};
        for(int dx:{-1,1})for(int dy:{-1,1}){
            require(faces.GetPixel(k%2*627+cx+dx,k/2*627+cy+dy,&c)==Ok,"PMC portrait");
            total=total+Point{double(c.GetRed()),double(c.GetGreen()),double(c.GetBlue())};
        }
        return total*.25;
    };
    int tile[]={0,1,0,2,1,3,3};
    auto rgb=sample(tile[id],u,v);
    if(id==5)rgb=mix(rgb,sample(0,u,v),.52);
    rgb=mix(base,rgb,ease(d,38,27)*ease(y,29,39)*ease(y,93,86));
    if(ear>0)rgb=mix(rgb,sample(tile[id],276+2*(d-46),300+14*(y-62)),ear*.83);
    double l=.32*rgb[0]+.5*rgb[1]+.18*rgb[2];
    rgb=mix(rgb,{l,l,l},.18)*((.62+.3*ease(y,39,59))*(1-.35*ease(y,78,94)));
    if(id==3){
        // Отворот использует и боковые участки выше старой линии шапки.
        if(y<43)return Point{31,32,34}*(1+.10*grain+.13*sin(3.2*x)+.035*sin(1.7*y));
        if(y<71&&old[0]<72&&old[2]>=old[0]*.78)return old;
    }
    if(id==1){
        double line=57+.33*d;
        double seam=y-line;
        Point mask=Point{76,72,48}*(.96+.12*sin(seam*.93+.17*d)+.05*grain
            -.22*ease(seam,3,1)-.37*ease(y,75,92));
        rgb=mix(rgb,mask,ease(seam,-.5,.5));
    }
    return rgb;
}
// Шесть клиньев, околыш, люверсы и параллельные швы козырька.
// Угол по ширине развёртки, разрез на затылке.
Point capFabric(int id,double x,double y,double grain){
    Point fabric=id==4?Point{41,55,77}:Point{178,151,108};
    double l=1+.052*grain+.031*sin(x*3.1+y*2.9);
    auto seam=[&](double dist,double along){
        l-=.26*ease(abs(dist),.95,.19);
        l+=.14*ease(abs(abs(dist)-1.4),.84,.22)*ease(abs(remainder(along,3.8)),1.9,1.1);
    };
    if(y<335){
        double panel=remainder(x-381,218./6);
        l+=.06*cos(panel*.17)-.16*ease(y,314,331);
        seam(panel,y);
        seam(y-319,x*3);
        double eyelet=hypot((abs(panel)-17.5)*2.65,y-247);
        l+=.27*ease(abs(eyelet-3),1.4,.4)-.63*ease(eyelet,2.4,1.2);
        // Пустая панель велкро на передней паре клиньев.
        double edge=max((abs(x-381)-15)*2.25,abs(y-288)-18);
        if(id==5&&edge<1.){
            l=.78+.09*grain+.12*ease(abs(edge+3),1.5,.5)-.28*ease(abs(edge),1.4,.6);
        }
    }else{
        double offset=388-y;
        l+=.09*ease(offset,20,1)-.23*ease(offset,1,0);
        if(offset<26)seam(remainder(offset-3,6.),x);
    }
    return fabric*l;
}
Point textile(int id,bool cap,double x,double y,Point c,double grain){
    if(cap&&x>=268&&x<494&&y>=192&&y<392)return capFabric(id,x,y,grain);
    bool pants=!cap&&x>=244&&y>=293&&y<487;
    if(pants){
        // Разгрузка затемняет пояс, от сгиба колена расходятся косые складки.
        const Point tones[]={{},{146,130,101},{115,109,91},{144,122,87},
                             {124,118,101},{149,135,105},{133,120,90}};
        double h=y,u=x-244;
        double l=.31*c[0]+.54*c[1]+.15*c[2];
        double phase=h+.13*u+3*sin(.07*u+.04*h)+1.4*cos(.1*u-.13*h);
        double fold=.057*sin(.52*phase)+.036*cos(.98*phase)+.04*cos(phase*.23);
        double seam=remainder(u-2,64);
        double light=.79+.21*ease(h,300,335)-.14*ease(h,436,484);
        light+=fold*(.4+ease(abs(h-402),40,8)+ease(h,435,460));
        light+=.025*sin(.45*u+.04*h)-.13*ease(abs(seam),1.6,.6)+.075*ease(abs(seam-2),1.,0.);
        return tones[id]*((.35+.65*l/189.)*light+.024*grain);
    }
    bool vest=cap?(x<255&&y<145):(x>=244&&y>=96&&y<282);
    bool sleeve=cap?(x<163&&y>=303&&y<456):(x<244&&y<274);
    if(vest&&c[0]>63&&c[0]>=c[2]*1.18){
        double row=remainder(y-(cap?96:208),cap?6.5:7.);
        double stitch=ease(abs(row),1.1,.35)*ease(remainder(x,3.),.0,.6);
        c=mix(c,Point{c[1],c[1],c[1]},.18)*(.84+.04*row-.13*stitch+.04*grain);
    }else if(sleeve&&!(c[0]>c[1]*1.26&&c[1]>c[2])){
        double line=y+6*sin(x*.05+y*.034)+.1*x;
        c=(c+Point{8,9,9})*(1+.085*sin(.43*line)+.046*sin(.88*line)+.04*grain);
    }else if(!cap&&x<244&&y>=430){
        c=c*(.68+.13*ease(y,509,476)+.06*grain);
    }else if(cap&&x>258&&x<380&&y>95&&y<173){
        c=(c+Point{5,6,6})*(.9+.045*grain-.16*ease(abs(x-322+.28*(y-105)),1.6,.6));
    }
    if(cap&&id==4&&y>=425&&x>124&&x<201)c=mix(c,{161,111,85},.66);
    if(!cap&&x>22&&x<116&&y>136&&y<212&&c[0]>c[1]*1.3)c=c*1.13;
    return c;
}
Bytes build(Bitmap& faces,int id,Texture& uniform,Texture& donor){
    bool doubleWidth=id==4||id==5;
    int width=doubleWidth?2048:1024;
    Image pixels(width*1024);
    Point webbing=id==5?Point{82,85,58}:Point{132,109,76};
    Point colors[]={{47,49,46},{26,26,23},webbing*.62,webbing,webbing*.83,
                    webbing*1.18,{90,91,84},{45,39,32}};
    for(int j=0;j<1024;j++)for(int i=0;i<width;i++){
        bool cap=doubleWidth&&i<1024;
        double x=(i%1024+.5)*.5,y=(j+.5)*.5;
        auto& src=(doubleWidth&&!cap)?donor:uniform;
        auto c=src.sample(x/512,y/512);
        double grain=sin(x*4.3+y*2.7)*cos(.64*y-x*1.12)+.42*cos(x*2.3-y*1.7);
        if(x>=484&&x<508&&y>=16&&y<144)c=colors[int(y/16)-1];
        else if(!cap&&x>=270&&x<480&&y<96)c=head(faces,id,x,y,c,grain);
        else c=textile(id,cap,x,y,c,grain);
        for(int k=0;k<3;k++)pixels[j*width+i][k]=clamp(int(c[k]+.5),0,255);
    }
    auto out=uniform.b.substr(0,128);
    put(out,12,1024);put(out,16,width);put(out,20,width*512);put(out,28,doubleWidth?12:11);
    for(int w=width,h=1024;;w/=2,h=max(1,h/2)){
        dxt1(out,pixels,w,h);
        if(w==1)break;
        pixels=resizeAxis(resizeAxis(pixels,w,w/2,h,false),h,max(1,h/2),w/2,true);
    }
    return out;
}
// Сравнение всегда берёт старую текстуру из Git вместе со старой сеткой.
void preview(fs::path basis,fs::path tmp){
    Bitmap page(4*(W+10)+10,6*(Ht+10)+72);
    {
        Graphics g(&page);
        g.Clear(Color(16,23,29));
        Gdiplus::Font font(L"Segoe UI",22,FontStyleBold,UnitPixel);
        SolidBrush gray(Color(193,204,215));
        const wchar_t* labels[]={L"До",L"После",L"Вид со спины",L"Лицо и экипировка"};
        for(int i=0;i<4;i++)g.DrawString(labels[i],-1,&font,PointF(24+i*(W+10),15),&gray);
    }
    auto anim=read(populationGame/"basis/animations/new/anim/st_aware_m16.mld");
    auto root=local(anim,get(anim,get(anim,60)+24)+8);
    for(int i=0;i<6;i++){
        auto file=skin/("us_pmc_0"+to_string(i+1)+".mld");
        populationBasis=tmp;
        render(page,0,i,original(file),anim,.91,625,{0,0,.91});
        populationBasis=basis;
        auto data=read(basis/file);
        render(page,1,i,data,anim,.91,625,{0,0,.91});
        render(page,2,i,data,anim,3.54,625,{0,0,.91});
        Skin model(data,get(data,4)==1);
        pose(model,anim);
        Point focus{};
        int count=0;
        for(auto p:model.p)if(p[2]>1.59){focus=focus+unpack(p);count++;}
        require(count>0,"head");
        focus=focus*(1./count)-Point{root[12],root[13],0};
        focus[2]=1.57;
        render(page,3,i,data,anim,1.21,2090,focus);
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    fs::create_directories(".wto-local/people");
    require(page.Save(L".wto-local/people/pmc.png",&png,nullptr)==Ok,"pmc.png");
}
}
int wmain(int argc,wchar_t** argv){
    using namespace mesh;
    try{
        require(argc==5,"pmc_fabric <verify|write> <basis> <game> <temp>");
        bool write=wstring(argv[1])==L"write";
        fs::path basis=argv[2],tmp=argv[4];
        populationGame=argv[3];
        Sheet startup(1);
        Bitmap faces(L"tools/editor/pmc_faces.png");
        require(faces.GetWidth()==1254&&faces.GetHeight()==1254,"pmc_faces.png");
        populationBasis=tmp;
        vector<Texture> sources;
        vector<fs::path> paths;
        for(auto& suffix:names){
            auto name="wto_pmc_"+suffix;
            auto path=people/(name+".dds");
            paths.push_back(path);
            save(tmp/path,original(path));
            sources.emplace_back(name);
        }
        map<fs::path,Bytes> changed;
        for(int i=0;i<6;i++){
            auto path=basis/paths[i];
            auto data=build(faces,i+1,sources[i],sources[2]);
            auto present=read(path);
            cout<<names[i]<<" "<<data.size()<<endl;
            if(present!=data){
                require(write&&present==sources[i].b,"unexpected atlas "+path.string());
                changed.emplace(path,std::move(data));
            }
        }
        // У кепок другая ширина атласа. Обе сетки должны использовать
        // правую половину для ног до замены хотя бы одной текстуры.
        for(string id:{"04","05"})for(string lod:{"","_lod1"}){
            auto b=read(basis/skin/("us_pmc_"+id+lod+".mld"));
            Skin model(b,true);
            for(U i=0;i<model.p.size();i++)if(model.p[i][2]<.45f)
                require(model.uv[i][0]>.5f,"build pmc_skin before pmc_fabric");
        }
        for(auto& [path,data]:changed)save(path,data);
        if(write)preview(basis,tmp);
    }catch(exception& e){cerr<<e.what()<<endl;return 1;}
}
