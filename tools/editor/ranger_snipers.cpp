// Из корня проекта: ranger_snipers [write] [preview.png].
#include "allied_skin.h"
#include "population_view.h"
#include "weapon_atlas.h"
namespace mesh {
const string cloth="wt_snipers_01_high";
const fs::path skins="basis/animations/new/skin";
const fs::path atlasPath="basis/textures/people/"+cloth+".dds";
double ramp(double a,double b,double v){
    double t=clamp((v-a)/(b-a),0.,1.);
    return t*t*(3-2*t);
}
// Под полями панамы одна круговая развёртка. За швом повторяем край
// текстуры, чтобы треугольники на затылке не пересекали лицо.
constexpr int period=368;
constexpr double density=.7;
void paintHead(Image& pixels){
    Bitmap face(L"tools/editor/ranger_face.png");
    require(face.GetWidth()==384 && face.GetHeight()==352,"ranger_face.png");
    Image strip(512*224);
    for(int y=0;y<224;y++)for(int x=0;x<512;x++){
        double s=remainder(x+.5-256,period)/density;
        double d=abs(s),h=(y+.5-24)/.8; // миллиметры от линии лба
        double grain=sin(d*.71+h*.31)*sin(h*.88-d*.23);
        double line=112+8*ramp(174,245,d)+3*cos(.14*d)+6*grain;
        double hair=ramp(77,102,d)*(1-ramp(line-12,line+13,h));
        double shadow=.76+.24*ramp(18,67,h)-.24*ramp(118,164,h);
        Point neck{158,119,90},crop{49,42,33};
        auto rgb=(neck*(1-hair)+crop*hair)*(shadow+.12*grain);
        // Мазки остаются асимметричными. Уши укладываются на боковые грани.
        if(d<136 && h<170){
            double u=d<=66?2.23*d:147.18+.63*(d-66);
            double v=h*2.09;
            double ear=ramp(87,111,d)*(1-ramp(122,136,d))*ramp(41,58,h)*(1-ramp(91,106,h));
            double weight=max(ear,(1-ramp(65,99,d))*(1-ramp(149,168,h)));
            Color c;
            require(face.GetPixel(clamp(int(192+copysign(u,s)),0,383),
                                  clamp(int(v),0,351),&c)==Ok,"face pixel");
            Point paint{double(c.GetRed()),double(c.GetGreen()),double(c.GetBlue())};
            double light=.3*paint[0]+.5*paint[1]+.2*paint[2];
            paint=(paint*.71+Point{light,light,light}*.16+Point{15,14,8})*(1-.22*ear);
            rgb=paint*weight+rgb*(1-weight);
        }
        for(int k=0;k<3;k++)strip[y*512+x][k]=clamp(int(rgb[k]),0,255);
    }
    // Уровень детализации соответствует ткани и снаряжению рейнджера.
    auto scaled=resizeAxis(resizeAxis(strip,512,256,224,false),224,112,256,true);
    for(int y=0;y<224;y++)for(int x=0;x<512;x++){
        auto& dst=pixels[(160+y)*1024+512+x];
        for(int k=0;k<3;k++)
            dst[k]=(2*scaled[y/2*256+x/2][k]+strip[y*512+x][k])/3;
    }
}
Bytes fabric(){
    Texture uniform("wt_rangers_01_high"),hat("wto_seals_01");
    Image pixels(1024*512);
    for(int y=0;y<512;y++)for(int x=0;x<1024;x++){
        auto rgb=(x<512?uniform:hat).sample((x%512+.5)/512,(y+.5)/512);
        // Пыльные зелёно-песочные тона, матовая ткань и затенённая разгрузка.
        double light=.3*rgb[0]+.5*rgb[1]+.2*rgb[2];
        double d=.5+.5*sin(.117*x+1.9*sin(.12*y)+sin(.31*y))*cos(.12*y+sin(.095*x));
        double t=(x<512?.77:.88)+.085*(d-.5);
        if(rgb[1]>rgb[0]&&x<512)t=.94;
        RGB color{};
        for(int k=0;k<3;k++){
            double f=.55*rgb[k]+.45*light;
            color[k]=clamp(int(4+t*f*array<double,3>{1.03,1.02,.87}[k]),0,255);
        }
        pixels[y*1024+x]=color;
    }
    paintHead(pixels);
    Bytes out=uniform.b.substr(0,128);
    put(out,16,1024);put(out,20,262144);put(out,28,11);
    for(int i=0;i<11;i++){
        int w=1024>>i,h=max(1,512>>i);
        auto data=resizeAxis(resizeAxis(pixels,1024,w,512,false),512,h,w,true);
        dxt1(out,data,w,h);
    }
    return out;
}
map<string,B> joints(const Bytes& data){
    map<string,B> result;
    for(U j=0;j<get(data,find(data,"LBOM")+12);j++)
        result[label(data,get(data,find(data,"LCBN")+20+4*j))]=B(j);
    return result;
}
Bytes build(const Bytes& base,const Bytes& seal,bool low){
    Uniform model(base),ranger(base),scout(seal);
    model.p.clear();model.n.clear();model.uv.clear();model.faces.clear();
    model.ids.clear();model.weights.clear();model.bones.clear();
    auto root=joints(base);
    map<V,U> twins;
    auto join=[&](Uniform& src,bool head){
        map<B,B> remap;
        for(auto [key,b]:joints(src.src))if(root.count(key))remap[b]=root.at(key);
        map<int,H> used;
        for(auto f:src.faces){
            Point center{};
            for(auto i:f)center=center+unpack(src.p[i])*(1./3.);
            if((abs(center[0])<.165&&center[2]>1.536)!=head)continue;
            bool face=head && src.uv[f[0]][0]<.4;
            for(auto& i:f){
                auto p=src.p[i];
                double x=1000*p[0]+.35,y=1000*p[1]+10;
                bool seam=face && y>0 && (center[0]+.00035)*x<0;
                auto [it,add]=used.emplace(i+(seam?src.p.size():0),H(model.p.size()));
                if(add){
                    model.p.push_back(p);model.n.push_back(src.n[i]);
                    model.ids.push_back(twins.emplace(p,it->second).first->second);
                    auto uv=src.uv[i];uv[0]=.5f*(clamp(uv[0],.001f,.999f)+head);
                    if(face){
                        double a=atan2(x,-y);
                        double t=ramp(.56,1.31,abs(a));
                        double u=768+density*x*(1-t)+period*(a/(2*pi)*t);
                        if(seam)u-=copysign(double(period),x);
                        double v=184+.8*(1720-1000*p[2]);
                        require(u>516 && u<1020 && v>164 && v<380,"head UV");
                        uv={float(u/1024),float(v/512)};
                    }
                    model.uv.push_back(uv);
                    auto bones=src.bones[i];
                    for(int j=0;j<4;j++)if(bones[j]!=255){
                        require(remap.count(bones[j]),"missing bone "+to_string(bones[j]));
                        bones[j]=remap.at(bones[j]);
                    }
                    model.bones.push_back(bones);model.weights.push_back(src.weights[i]);
                }
                i=it->second;
            }
            model.faces.push_back(f);
        }
    };
    join(ranger,false);join(scout,true);
    for(auto c:palette.at("wt_rangers_01_high"))model.colors.push_back({(c[0]+.5)/512,(c[1]+.5)/256});
    model.bind(root.at(root.count("Bip01_Neck")?"Bip01_Neck":"Bip01_Head"));
    // Плотный воротник закрывает стык маски и бронежилета при поворотах головы.
    Ring prev;
    for(auto [w,h,z]:vector<Point>{{88,90,1450},{115,111,1497},{108,117,1512},{117,113,1527},{97,97,1542},{102,100,1555},{89,86,1579},{65,67,1588}}){
        Ring next;
        int n=low?8:20;
        for(int i=0;i<n;i++){
            double a=2*pi*i/n;
            next.push_back({w*cos(a),h*sin(a)-6,z+10*sin(2*a)+4*cos(3*a)+9*sin(a)});
        }
        if(!prev.empty()){
            U start=model.p.size();
            model.bridge(next,prev,2);
            for(U k=start;k<model.p.size();k++){
                auto [x,y,t]=model.p[k];
                model.uv[k]={.185f+.32f*x+.1f*y,.76f+.62f*(t-1.54f)};
            }
        }
        prev=next;
    }
    auto data=model.encode();
    string t="wt_rangers_01_high";require(t.size()==cloth.size());
    data.replace(find(data,t),t.size(),cloth);
    return data;
}
}
int main(int argc,char** argv){
    using namespace mesh;
    try{
        bool write=argc>1&&string(argv[1])=="write";
        auto emit=[&](fs::path p,const Bytes& b){if(write)save(p,b);else require(read(p)==b,p.string());};
        Sheet sheet(3);
        emit(atlasPath,fabric());
        for(int i=0;i<2;i++){
            string tail=i?"_lod1.mld":".mld";
            auto base=read(skins/("wt_rangers_01"+tail)),seal=read(skins/("us_seal_01"+tail));
            auto data=build(base,seal,i);
            Uniform check(data);
            cout<<check.p.size()<<" vertices "<<check.faces.size()<<" triangles\n";
            for(int j=0;j<3;j++){
                string name=vector<string>{"st_shoot_m24","sit_shoot_m16","lay_shoot_m16"}[j];
                auto clip=read(populationGame/"basis/animations/new/anim"/(name+".mld"));
                Uniform frame(data);pose(frame,clip);
                double longest=0;
                for(auto f:frame.faces)for(int k=0;k<3;k++)
                    longest=max(longest,norm(unpack(frame.p[f[k]])-unpack(frame.p[f[(k+1)%3]])));
                require(longest < (i?.49:.42),"pose edge");
                cout<<name<<" max edge "<<longest<<endl;
                if(j==0 || (!i&&j==1))for(int c=0;c<2;c++)render(*sheet.image,c,i?2:j,c?data:seal,clip,j?-1.05:.6,j?730:596,{0,0,j?.67:.93});
            }
            emit(skins/("wt_snip_01"+tail),data);
        }
        if(argc>2)sheet.write(argv[2]);
    }catch(exception&e){cerr<<e.what()<<endl;return 1;}
}
