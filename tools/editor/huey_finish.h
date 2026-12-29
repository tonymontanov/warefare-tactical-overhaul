#pragma once
// Включается внутри mesh::air. Исходная развёртка UH-1V общая для четырёх машин.
namespace huey {
Texture original(string id,int size){
    auto path=fs::path("textures/vehicle")/(id+".dds");
    auto backup=game.parent_path()/"_wto_vanilla"/"basis"/path;
    Texture t("../vehicle/"+id);
    t.b=read(fs::exists(backup)?backup:game/path);
    require(get(t.b,16)==U(size)&&get(t.b,12)==U(size)&&
            t.b.substr(84,4)==(size==512?"DXT5":"DXT1"),"UH-1V donor "+id);
    return t;
}
// Точная маска фонаря и окон обеих дверей по треугольникам glass.
vector<bool> windows(const Vehicle& v){
    vector<bool> glass(512*512);
    for(auto& p:v.parts)for(size_t i=0;i<p.faces.size();i++)if(p.material[i]==1){
        auto uv=[&](int k){auto q=p.uv[p.faces[i][k]];return Point{q[0]*512.,q[1]*512.,0};};
        auto a=uv(0),b=uv(1),c=uv(2);
        auto cross=[](Point a,Point b){return a[0]*b[1]-a[1]*b[0];};
        double d=cross(b-a,c-a);
        if(abs(d)<1e-6)continue;
        for(int y=max(0,int(min({a[1],b[1],c[1]})));y<min(512.,max({a[1],b[1],c[1]}));y++)
        for(int x=max(0,int(min({a[0],b[0],c[0]})));x<min(512.,max({a[0],b[0],c[0]}));x++){
            Point q={x+.5,y+.5,0};
            double s=cross(q-a,c-a)/d,t=cross(b-a,q-a)/d;
            if(s>=0&&t>=0&&s+t<=1)glass[y*512+x]=true;
        }
    }
    require(count(glass.begin(),glass.end(),true)>8000,"UH-1 glass UV");
    return glass;
}
Bytes encode(const Texture& source,Image img){
    Bytes out=source.b.substr(0,128);
    bool diffuse=out[87]=='5';
    const Bytes mask("\0\1\0\0\0\0\0\0",8);
    for(int w=get(out,16);w;w/=2){
        Bytes blocks;
        dxt1(blocks,img,w,w);
        if(diffuse)for(size_t i=0;i<blocks.size();i+=8){
            out+=mask;out.append(blocks,i,8);
        }else out+=blocks;
        if(w==1)break;
        Image half;
        for(int y=0;y<w;y+=2)for(int x=0;x<w;x+=2){
            RGB c{};
            for(int j:{0,1})for(int i:{0,1})for(int k=0;k<3;k++)c[k]+=img[(y+j)*w+x+i][k];
            for(int& v:c)v=(v+2)/4;
            half.push_back(c);
        }
        img=std::move(half);
    }
    require(out.size()==source.b.size(),"UH-1 mip chain");
    return out;
}
void deckAtlas(const Texture& diffuse,const Texture& gloss){
    Texture crew("us_tank_crew");
    Image rgb,reflection;
    auto palette=colors;
    palette[0]={22,23,24};palette[1]={44,46,48};palette[2]={87,91,92};
    palette[3]={139,140,134};palette[4]={83,87,56};palette[5]={149,132,91};
    palette[7]={68,74,78};palette[8]={56,60,44};palette[9]={64,69,63};
    palette[10]={66,64,46};palette[11]={32,36,32};palette[12]={40,44,33};
    palette[15]={147,46,30};palette[18]={178,136,68};
    for(int y=0;y<512;y++)for(int x=0;x<512;x++){
        RGB c={30,30,30};
        int spec=10;
        if(y<256&&x<256){
            auto q=crew.sample(x/256.,y/256.);
            for(int i=0;i<3;i++)c[i]=clamp(int(q[i]*.91),0,255);
        }else if(y>=256){
            int tile=(y-256)/64*8+x/64,u=x%64,v=y%64;
            c=palette[tile];
            bool metal=tile<4||tile==7||tile==18;
            int grain=((x*431+y*121+x*y*11)%17)-8;
            int d=min({u,v,63-u,63-v});
            int wear=metal&&d>=3&&d<7?max(0,22+grain*3):0;
            int tone=metal?int(4*sin(v*1.65)+6*cos(v*.19)+grain*.7)+wear:
                int(grain*.65+4*sin(u*.17+v*.23)+3*cos(v*.47));
            if(tile==9||tile==10||tile==5){
                tone+=((u+v)%2?4:-4);
                if(d<9)tone-=10;
                if(d==10&&(u+v)%5<3)tone+=18;
            }
            for(int& channel:c)channel=clamp(channel+tone,0,255);
            spec=metal?(tile==0?21:tile==1?47:66)+wear:14;
        }
        rgb.push_back(c);
        if(!(x%2||y%2))reflection.push_back({spec,spec,spec});
    }
    emit("textures/vehicle/wto_huey_station.dds",encode(diffuse,std::move(rgb)));
    emit("textures/vehicle/wto_huey_station_spec.dds",encode(gloss,std::move(reflection)));
}
void finish(){
    auto src=original("vertolet_uh1v",512),spec=original("vertolet_uh1v_spec",256);
    deckAtlas(src,spec);
    auto file=fs::path(mld)/"vertolet_uh1v.mld";
    auto stock=game.parent_path()/"_wto_vanilla"/"basis"/file;
    Vehicle donor(read(fs::exists(stock)?stock:game/file));
    auto glass=windows(donor);
    Image h,v,shine;
    auto pixel=[](double r,double g,double b){
        auto byte=[](double x){return clamp(int(x+.5),0,255);};
        return RGB{byte(r),byte(g),byte(b)};
    };
    auto sample=[&](int x,int y){return src.sample(clamp(x,0,511)/512.,clamp(y,0,511)/512.);};
    require(sample(230,150)[0]>80&&sample(230,150)[1]<40,"UH-1V medical marking");
    for(int y=0;y<512;y++)for(int x=0;x<512;x++){
        auto raw=sample(x,y);
        bool door=x>=211&&x<=248&&y>=134&&y<=170;
        bool roof=x>=464&&y>=227&&y<278&&(raw[0]-raw[1]>75||raw[2]>145);
        auto paint=[&](int u,int w){
            auto c=sample(u,w);
            return .28*c[0]+.59*c[1]+.13*c[2];
        };
        int u=door?x-39:roof?x-49:x;
        int w=roof?257+(y-227)/3:y;
        double l=paint(u,w);
        double local=(paint(u-2,w)+paint(u+2,w)+paint(u,w-2)+paint(u,w+2))*.25;
        double edge=clamp((l-local)*.44,-24.,24.);
        // Тёплая олива Black Hawk, светлая пыль на кромках, тёмный низ балки.
        double tone=8+.52*l+edge;
        double wear=clamp((l-157)/62.,0.,1.);
        RGB color=pixel(tone+3+wear*34,tone+2+wear*29,tone*.81+wear*39);
        if(l<3)color={0,0,0};
        if(y>=470||(x>=367&&y>=384)){
            double metal=l*.83+edge;
            color=pixel(metal,metal+2,metal+3);
        }
        if(glass[y*512+x]){
            double top=y>=275?281:y>=75&&x>=130?80:y>=75?76:y>=43?48:9;
            double sky=clamp(1.-(y-top)/(y>=275?80.:50.),0.,1.);
            double stripe=exp(-pow((remainder(x+.52*y,61.)-7)/9.,2));
            double g=l*.64+sky*(25+stripe*24);
            color=pixel(g*.88,g+4,g*1.10+6);
        }
        h.push_back(color);
        if(roof||(door&&(raw[0]-raw[1]>75||raw[2]>155)))
            color=pixel(raw[0]*.91,raw[1]*.91,raw[2]*.91);
        v.push_back(color);
    }
    // В штатном шейдере сила блика умножается на красный канал карты.
    for(int y=0;y<256;y++)for(int x=0;x<256;x++){
        double old=spec.sample(x/256.,y/256.)[0];
        double s=old*.42+max(0.,old-70)*.19;
        if(y>=235||(x>=184&&y>=192))s=old*.81;
        shine.push_back(pixel(s,s,s));
    }
    emit("textures/vehicle/vertolet_uh1h.dds",encode(src,std::move(h)));
    emit("textures/vehicle/vertolet_uh1v.dds",encode(src,std::move(v)));
    emit("textures/vehicle/vertolet_uh1v_spec.dds",encode(spec,std::move(shine)));
    // Сохраняем исходные оси дверей и винтов. Новые детали неподвижны.
    Paint colors("vertolet_uh1h");
    Body cabin(donor,colors);
    auto& hull=donor.at("korpus");
    size_t originalFaces=hull.faces.size();
    cabin.tube({3.007,0,2.638},{3.38,0,1.966},.027,2);
    for(double s:{-1.,1.}){
        // Нижняя кромка лобового стекла, ось, рычаг и щётка.
        cabin.tube({3.371,0,1.981},{3.35,.416*s,1.977},.016,0);
        cabin.tube({3.35,.416*s,1.977},{3.184,.807*s,1.898},.016,0);
        cabin.tube({3.184,.807*s,1.898},{2.99,.99*s,1.871},.016,0);
        cabin.tube({3.33,.16*s,1.96},{3.394,.16*s,2.008},.032,2);
        cabin.tube({3.394,.16*s,2.008},{3.205,.404*s,2.23},.014,1);
        cabin.tube({3.326,.394*s,2.025},{3.062,.413*s,2.454},.014,0);
        // Тонкая окантовка нижнего остекления по опорным точкам исходной сетки.
        Ring edge={{3.13,1.045*s,1.568},{3.38,.958*s,1.57},{3.71,.838*s,1.57},
                   {3.936,.596*s,1.57},{4.062,.274*s,1.57},{4.063,.182*s,1.57}};
        for(size_t i=1;i<edge.size();i++)cabin.tube(edge[i-1],edge[i],.017,1);
        cabin.tube(edge.back(),{4.061,.177*s,1.26},.019,1);
        cabin.tube({4.061,.177*s,1.26},{3.939,.174*s,.99},.019,1);
    }
    Bytes model=donor.encode();
    Vehicle check(model);
    require(check.at("korpus").faces.size()>originalFaces&&check.parts.size()==donor.parts.size(),"UH-1 cabin");
    emit(file.generic_string(),model);
    substitute(model,"vertolet_uh1v.tga","vertolet_uh1h.tga");
    require(mesh::paint(Vehicle(model))[0]=="vehicle/vertolet_uh1h","UH-1H paint");
    emit(mld+"vertolet_uh1h.mld",model);
}
}
