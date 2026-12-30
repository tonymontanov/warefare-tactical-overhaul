// Сравнение материалов «Хьюи» из двух деревьев basis при общем освещении.
// zig c++ -std=c++17 -O1 tools/editor/huey_view.cpp -municode -lshlwapi -lbcrypt -lgdiplus -lgdi32 -o huey_view.exe
// huey_view.exe [guns] <basis до> [basis после] [каталог Warfare] [путь PNG]
#include "ground_view.h"
#include <sstream>

namespace mesh::huey {
fs::path resource(const fs::path& rel){
    auto path=populationBasis/rel;
    return fs::exists(path)?path:populationGame/"basis"/rel;
}
struct Material {
    Texture diffuse;
    unique_ptr<Texture> spec;
    double power=1,intensity=0;
    bool glass=false;
    Material(string tex,bool reflective):diffuse("../"+tex),glass(reflective){}
};
// Слот задаёт MLD. Параметры блеска и карта бликов приходят из MATS.
vector<Material> loadMaterials(const string& id,const Vehicle& model){
    auto paths=paint(model);
    vector<Material> materials;
    vector<string> names;
    istringstream input(read(resource(fs::path("materials/models/vehicles")/(id+".mats"))));
    string row;
    bool glass=false;
    while(getline(input,row)){
        if(row.find("simple/tex_ref_cube")!=string::npos)glass=true;
        auto at=row.find('=');
        if(at==string::npos)continue;
        string key,value;
        istringstream(row.substr(0,at))>>key;
        istringstream(row.substr(at+1))>>value;
        if(key=="Texture"){
            names.push_back(value);
            materials.emplace_back(value,glass);
            glass=false;
        }else if(key=="SpecularMap")materials.back().spec=make_unique<Texture>("../"+value);
        else if(key=="SpecularPower")materials.back().power=stod(value);
        else if(key=="SpecularIntensity")materials.back().intensity=stod(value);
    }
    require(materials.size()==model.materialCount,"material count "+id);
    // Порядок в MATS отличается от MTID. Корпус и стёкла используют одну
    // текстуру, но только у стекла есть аспект RFCM.
    vector<Material> slots;
    for(U i=0;i<paths.size();i++){
        auto mat=get(model.src,get(model.src,52)+20+24*i);
        bool glass=model.src.compare(mat+28,4,"RFCM")==0;
        for(U j=0;j<names.size();j++)if(!_stricmp(paths[i].c_str(),names[j].c_str())&&materials[j].glass==glass){
            slots.push_back(std::move(materials[j]));
            names[j].clear();
            break;
        }
        require(slots.size()==i+1,id+": MLD/MATS texture "+paths[i]);
    }
    return slots;
}
double dot(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
Point filter(const Texture& tex,double u,double v){
    double w=get(tex.b,16),h=get(tex.b,12);
    double x=u*w-.5,y=v*h-.5,tx=x-floor(x),ty=y-floor(y);
    auto row=[&](double k){
        double t=(floor(y)+.5+k)/h;
        return tex.sample((floor(x)+.5)/w,t)*(1-tx)+tex.sample((floor(x)+1.5)/w,t)*tx;
    };
    return row(0)*(1-ty)+row(1)*ty;
}
// Шесть последовательных граней DXT1 в файле ref_maps/desert.dds.
// Масштаб, порядок координат и знаки соответствуют кубическим картам D3D.
struct Reflection {
    vector<Texture> sides;
    Reflection(){
        Texture cube("../ref_maps/desert");
        auto w=get(cube.b,16);
        size_t stride=w*w/2;
        require(cube.b.substr(84,4)=="DXT1"&&w==get(cube.b,12)&&cube.b.size()==128+6*stride,
                "unexpected desert cubemap");
        for(int i=0;i<6;i++){
            sides.push_back(cube);
            sides.back().b=cube.b.substr(0,128)+cube.b.substr(128+i*stride,stride);
        }
    }
    Point sample(Point r)const{
        // В MLD вверх направлена Z, а на грани +Y desert.dds находится небо.
        swap(r[1],r[2]);
        int k=0;
        for(int j:{1,2})if(abs(r[j])>abs(r[k]))k=j;
        auto [x,y,z]=r;
        int face=k*2+(r[k]<0);
        const Pair coords[]={{-z,-y},{z,-y},{x,z},{x,-z},{x,-y},{-x,-y}};
        auto [a,b]=coords[face];
        double d=.5/abs(r[k]);
        return filter(sides[face],.5+a*d,.5+b*d);
    }
};
double mask(const Texture& tex,double u,double v){
    if(tex.b[87]!='5')return 0;
    int w=get(tex.b,16),h=get(tex.b,12);
    int x=int((u-floor(u))*w),y=int((v-floor(v))*h);
    auto bits=get<uint64_t>(tex.b,128+16*((y/4)*(w/4)+x/4));
    double a=(bits&255)/255.,b=((bits>>8)&255)/255.;
    int i=(bits>>(16+3*(y%4*4+x%4)))&7;
    if(i<2)return i?b:a;
    if(a<=b&&i>=6)return i-6;
    return a+(b-a)*(i-1)/(a>b?7.:5.);
}
struct Light {
    Reflection reflection;
    Point view,sun,halfway;
    explicit Light(Point eye):view(eye),sun(unit({-.577,-.577,.577})),halfway(unit(sun+eye)){}
    // Формула света из shaders/3dsmax/tex_color_mask_specular_map.fx.
    Point shade(const Material& mat,Point n,double u,double v,double highlight)const{
        auto rgb=filter(mat.diffuse,u,v);
        if(mat.glass)return rgb+reflection.sample(n*(2*dot(n,view))-view);
        if(!mat.spec)return rgb;
        double alpha=mask(mat.diffuse,u,v);
        rgb=rgb*(1-alpha)+Point{255,255,255}*alpha;
        double light=.30+.70*max(0.,dot(n,sun));
        rgb=rgb*light;
        double value=highlight*mat.intensity*filter(*mat.spec,u,v)[0];
        return rgb+Point{value,value,value};
    }
};
constexpr int width=910,ratio=2;
enum class Frame { aircraft,door,gun,turned };
// Вертлюг вращается относительно своей оси в системе корпуса.
// Дочерний узел ствола наследует тот же поворот, угол возвышения не меняется.
void turnGun(Vehicle& model){
    auto& data=model.src;
    auto joint=model.at("bashnya02").slot;
    for(U pos=get(data,44)+8;data.compare(pos,8,"FRAMSTRF")==0;pos+=92){
        U list=get(data,pos+80);
        if(list==0xffffffff)continue;
        for(U j=0;j<get(data,list+4);j++)if(get(data,list+12+4*j)==joint){
            double angle=-65*pi/180;
            float c=float(cos(angle)),s=float(sin(angle));
            Mat turn={c,s,0,0,-s,c,0,0,0,0,1,0,0,0,0,1};
            put(data,pos+16,mul(turn,get<Mat>(data,pos+16)));
            return;
        }
    }
    throw runtime_error("UH-1H yaw frame");
}
void renderHuey(Graphics& g,const string& id,int left,int top,double yaw,double tilt,Frame frameType,int height){
    Vehicle model(read(resource(fs::path("models/vehicles")/(id+".mld"))));
    if(frameType==Frame::turned)turnGun(model);
    auto mats=loadMaterials(id,model);
    map<U,Mat> transforms;
    locations(model,&transforms);
    Point right={cos(yaw),sin(yaw),0},up={-sin(yaw)*sin(tilt),cos(yaw)*sin(tilt),cos(tilt)};
    Light light({sin(yaw)*cos(tilt),-cos(yaw)*cos(tilt),sin(tilt)});
    auto project=[&](Point q){return Point{dot(q,right),-dot(q,up),dot(q,light.view)};};
    // Вращающиеся диски не выводим, оставляем реальные лопасти в покое.
    auto visible=[](const Part& part){return part.name!="blade01"&&part.name!="blade02";};
    double x0=1.e6,x1=-x0,y0=x0,y1=-x0;
    for(auto& part:model.parts)if(visible(part))for(auto p:part.p){
        auto [x,y,z]=project(worldPoint(transforms.at(part.slot),p));
        x0=min(x0,x);x1=max(x1,x);y0=min(y0,y);y1=max(y1,y);
    }
    const int w=width*ratio,h=height*ratio;
    double scale=.94*min(w/(x1-x0),h/(y1-y0));
    Point center={(x0+x1)/2,(y0+y1)/2,0};
    if(frameType==Frame::gun||frameType==Frame::turned){
        bool cannon=id=="wto_uh1h_m61";
        bool turned=frameType==Frame::turned;
        center=project({turned?.58:cannon?.95:.63,-1.57,turned?1.974:1.831});
        scale=ratio*(turned?265.:294.);
    }else if(frameType==Frame::door){
        center=project({1.05,-.76,1.89});
        scale=ratio*91.;
    }
    vector<U> image(w*h,0xffc7d0d2);
    vector<float> depth(w*h,-1.e6f);
    for(auto& part:model.parts)if(visible(part)){
        auto m=transforms.at(part.slot);
        vector<Point> screen,normals;
        for(auto p:part.p){
            auto [x,y,z]=project(worldPoint(m,p))-center;
            screen.push_back({w*.5+x*scale,h*.5+y*scale,z});
        }
        for(auto n:part.n)normals.push_back(worldPoint(m,n,true));
        for(U j=0;j<part.faces.size();j++){
            auto face=part.faces[j];
            auto p=screen[face[0]],a=screen[face[1]]-p,b=screen[face[2]]-p;
            double det=a[0]*b[1]-a[1]*b[0];
            if(abs(det)<1.e-7)continue;
            int xmax=min(w-1,int(p[0]+max({0.,a[0],b[0]})));
            int ymax=min(h-1,int(p[1]+max({0.,a[1],b[1]})));
            const auto& mat=mats.at(part.material[j]);
            Point highlight{};
            if(mat.spec)for(int i=0;i<3;i++){
                auto n=normals[face[i]];
                if(norm(n)>1.e-8)
                    highlight[i]=pow(clamp(dot(unit(n),light.halfway),0.,1.),mat.power);
            }
            for(int y=max(0,int(p[1]+min({0.,a[1],b[1]})));y<=ymax;y++)
            for(int x=max(0,int(p[0]+min({0.,a[0],b[0]})));x<=xmax;x++){
                double dx=x-p[0],dy=y-p[1];
                double f=(dx*b[1]-dy*b[0])/det,t=(dy*a[0]-dx*a[1])/det;
                if(f<0||t<0||f+t>1)continue;
                double z=p[2]+f*a[2]+t*b[2];
                int k=y*w+x;
                if(z<=depth[k])continue;
                auto interp=[&](const auto& data,int i){
                    return data[face[0]][i]*(1-f-t)+data[face[1]][i]*f+data[face[2]][i]*t;
                };
                Point n={interp(normals,0),interp(normals,1),interp(normals,2)};
                if(norm(n)>1.e-8)n=unit(n);
                double shine=highlight[0]*(1-f-t)+highlight[1]*f+highlight[2]*t;
                auto rgb=light.shade(mat,n,interp(part.uv,0),interp(part.uv,1),shine);
                U px=255;
                for(auto channel:rgb)px=(px<<8)+U(clamp(channel+.5,0.,255.));
                image[k]=px;depth[k]=float(z);
            }
        }
    }
    Bitmap frame(w,h,w*4,PixelFormat32bppARGB,(BYTE*)image.data());
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    require(g.DrawImage(&frame,left,top,width,height)==Ok,"render "+id);
}
void gallery(fs::path before,fs::path after,fs::path output,bool guns){
    for(auto name:{"vertolet_uh1h","vertolet_uh1v","vertolet_uh1v_spec"})
        require(fs::exists(before/"textures/vehicle"/(string(name)+".dds")),string("missing original DDS ")+name);
    Sheet sheet(1);
    int height=guns?460:354,stride=height+54,rows=guns?4:5;
    sheet.image=make_unique<Bitmap>(width*2+72,stride*rows+104);
    Graphics g(sheet.image.get());
    g.Clear(Color(20,30,38));
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Gdiplus::Font heading(L"Segoe UI",30,FontStyleBold,UnitPixel),text(L"Segoe UI",22,FontStyleBold,UnitPixel);
    SolidBrush title(Color(255,215,145)),ink(Color(223,233,238));
    g.DrawString(guns?L"Bell UH-1 «Хьюи»    /    Правый борт и вооружение":L"Bell UH-1 «Хьюи»    /    Окраска и материалы",-1,&heading,PointF(24,12),&title);
    struct View {string id;wstring caption;double yaw,tilt;bool detail;};
    View views[]={
        {"vertolet_uh1h",L"UH-1H",.58,.22,false},
        {"vertolet_uh1v",L"UH-1V",.27,.13,false},
        {"wto_uh1h_m61",L"UH-1H  ·  M61",.46,.18,true},
        {"wto_uh1h_m40",L"UH-1H  ·  M40",.16,.09,true},
        {"vertolet_blackhawk_base",L"UH-60 Black Hawk",.58,.22,false},
        {"vertolet_kiowa_base",L"OH-58 Kiowa",.58,.22,false}
    };
    for(int row=0;row<rows;row++)for(int col=0;col<2;col++){
        auto v=views[guns?2+row/2:row+(row==4?col:0)];
        auto frame=v.detail?Frame::door:Frame::aircraft;
        if(guns){
            bool turned=row%2;
            frame=turned?Frame::turned:Frame::gun;
            v.yaw=turned?-.31:.12;
            v.tilt=turned?.22:.06;
            v.caption+=turned?L"    /    65° вправо":L"    /    По курсу";
        }
        populationBasis=row==4?populationGame/"basis":col?after:before;
        int x=24+(width+24)*col,y=62+stride*row;
        wstring caption=v.caption+(row==4?L"    /    Оригинал игры":col?L"    /    После":L"    /    До");
        g.DrawString(caption.c_str(),-1,&text,PointF(float(x),float(y)),&ink);
        renderHuey(g,v.id,x,y+34,v.yaw,v.tilt,frame,height);
    }
    g.DrawString(L"Модели MLD и текстуры DDS  ·  Освещение и отражения рассчитаны приближённо",-1,&text,PointF(24,63+stride*rows),&ink);
    sheet.write(output);
}
}
int wmain(int argc,wchar_t** argv){
    using namespace mesh;
    try{
        bool guns=argc>=2&&wstring(argv[1])==L"guns";
        if(guns){--argc;++argv;}
        require(argc>=2&&argc<=5,"huey_view [guns] <previous basis> [current basis] [game] [png]");
        if(argc>3)populationGame=argv[3];
        if(argc<=4)fs::create_directories(".wto-local/vehicles");
        auto output=guns?L".wto-local/vehicles/huey-guns.png":L".wto-local/vehicles/huey.png";
        huey::gallery(argv[1],argc>2?argv[2]:L"basis",argc>4?argv[4]:output,guns);
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
}
