// Обзор игровых MLD. На одном листе у каждой модели три проекции.
#include "population_view.h"

namespace mesh {
struct Example {
    string id;
    wstring name, detail;
    int first=0,last=0;
};
struct WeaponSheet {
    string file;
    wstring title;
    vector<Example> rows;
};
const vector<WeaponSheet> sheets={
    {"snipers",L"Снайперские винтовки",{
        {"wto_sdmr",L"SDM-R",L"Длинная оптика"},
        {"wto_m21",L"М-21",L"Деревянная ложа"},
        {"m24",L"М-24",L"Складные сошки"},
        {"wto_magnum",L"Магнум",L".338 Lapua Magnum"},
        {"wto_qmf",L"Q Mini Fix",L"Оптика и глушитель"},
        {"wto_svd",L"СВД",L"ПСО-1"},
        {"svd",L"СВДМ",L"Модернизированная"},
        {"sv94",L"ОСВ-96",L"Крупнокалиберная"},
        {"barret",L"Barrett M99",L"Крупнокалиберная"}}},
    {"rifles",L"Автоматы и пистолеты-пулемёты",{
        {"m4",L"М-4",L"Открытый прицел"},{"m4lcu",L"М-4",L"ACOG"},
        {"wto_colt_model_723",L"Colt Model 723",L"Вариант «Дельты»"},
        {"m16",L"М-16",L"Открытый прицел"},{"wto_m16_acog",L"М-16",L"ACOG"},
        {"hk41",L"HK 41",L"Открытый прицел"},{"wto_hk41_opt",L"HK 41",L"С оптикой"},
        {"wto_ak47",L"АК-47",L"Деревянный приклад"},
        {"ak74m",L"АК-101",L"Открытый прицел"},{"wto_ak74m_opt",L"АК-101",L"С оптикой"},
        {"aksu",L"АКС-74У",L"Укороченный"},{"ar_val_p",L"АС «Вал»",L"С глушителем"},
        {"hkmp5",L"MP5K",L"Пистолет-пулемёт"},{"mp5a2",L"MP5A2",L"Пистолет-пулемёт"}}},
    {"machineguns",L"Пулемёты",{
        {"wto_m60",L"М-60",L"Штатный у союзников"},
        {"minimi",L"М-240",L"Открытый прицел"},{"wto_m240_opt",L"М-240",L"С оптикой"},
        {"wto_m249",L"М-249",L"Открытый прицел"},{"wto_m249_opt",L"М-249",L"С оптикой"},
        {"wto_pk",L"ПК",L"Ранний вариант"},
        {"pk",L"ПКМ",L"Открытый прицел"},{"wto_pkm_opt",L"ПКМ",L"С оптикой"},
        {"wto_rpk",L"РПК-74",L"Деревянный приклад"},
        {"rpk74",L"РПК-74М",L"Открытый прицел"},{"wto_rpk74_opt",L"РПК-74М",L"С оптикой"}}},
    {"launchers",L"Гранатомёты и реактивный огнемёт",{
        {"wto_m79",L"М-79",L"Гренадер"},{"wto_mm1",L"ММ-1",L"Гренадер"},
        {"wto_m320",L"М-320",L"Гренадер"},{"wto_m72",L"M72 LAW",L"Одноразовый"},
        {"gl_smaw",L"SMAW",L"Многоцелевой"},
        {"wto_rpg7",L"РПГ-7",L"Гранатомёт"},
        {"rpg29",L"РПГ-29",L"Вампир"},{"rpoa",L"РПО-А",L"Огнемёт «Шмель»"}}}
};

struct Model {
    vector<V> p,n;
    vector<Face> faces;
    vector<Tex> uv;
    vector<bool> used;
    string material;
    explicit Model(const Example& item){
        auto file=item.id+".mld";
        auto b=read(populationBasis/(item.first?"animations/new/skin":"models/other")/file);
        p=entries<V>(b,"POST"); n=entries<V>(b,"VNRM"); uv=entries<Tex>(b,"UV00");
        auto all=entries<Face>(b,"INDX",3);
        require(p.size()==n.size()&&p.size()==uv.size()&&p.size()>size_t(item.last),file);
        used.resize(p.size(),!item.first);
        if(item.first){
            // После сглаживания колец в конце массива появляются дополнительные вершины.
            fill(used.begin()+item.first,used.begin()+item.last+1,true);
            bool more=true;
            while(more){
                more=false;
                for(auto f:all)if(used.at(f[0])||used.at(f[1])||used.at(f[2]))
                    for(auto i:f)if(!used[i]){used[i]=true;more=true;}
            }
            require(count(used.begin(),used.end(),true)<500,file+" body included");
            for(auto a:{&p,&n})for(auto& v:*a)v={-v[0],v[2],-v[1]};
        }
        for(auto f:all)if(used.at(f[0]))faces.push_back(f);
        auto start=find(b,"people\\")+7;
        material=b.substr(start,b.find(".tga",start)-start);
    }
};

// Ортографическая камера. Размер подбирается без растяжения отдельных осей.
void project(Graphics& g,const Model& m,const Texture& tex,int x0,int y0,int w,int h,
             double angle,double pitch,Color paper){
    const int width=w*2,height=h*2;
    vector<Point> screen(m.p.size());
    double lo=1e6,hi=-lo,bot=lo,top=hi;
    for(size_t i=0;i<m.p.size();++i)if(m.used[i]){
        auto [x,y,z]=m.p[i];
        double u=x*cos(angle)+y*sin(angle),d=y*cos(angle)-x*sin(angle);
        double v=z*cos(pitch)+d*sin(pitch);
        screen[i]={u,-v,d*cos(pitch)-z*sin(pitch)};
        lo=min(lo,u); hi=max(hi,u); bot=min(bot,v); top=max(top,v);
    }
    double scale=min((width-60)/(hi-lo),(height-42)/(top-bot));
    for(auto& q:screen){
        q[0]=width*.5+scale*(q[0]-(lo+hi)*.5);
        q[1]=height*.5+scale*(q[1]+(top+bot)*.5);
    }
    vector<double> depth(width*height,1e8);
    vector<U> rgba(width*height,paper.GetValue());
    for(auto f:m.faces){
        auto p=screen[f[0]],d=screen[f[1]]-p,e=screen[f[2]]-p;
        double det=d[0]*e[1]-e[0]*d[1];
        if(abs(det)<1e-6)continue;
        for(int y=max(0,int(p[1]+min({0.,d[1],e[1]})));y<height&&y<=p[1]+max({0.,d[1],e[1]});y++)
        for(int x=max(0,int(p[0]+min({0.,d[0],e[0]})));x<width&&x<=p[0]+max({0.,d[0],e[0]});x++){
            double dx=x-p[0],dy=y-p[1],s=(dx*e[1]-dy*e[0])/det,t=(dy*d[0]-dx*d[1])/det;
            if(s<0||t<0||s+t>1)continue;
            int k=y*width+x;
            double z=p[2]+s*d[2]+t*e[2];
            if(z>=depth[k])continue;
            auto at=[&](auto& list,int j){return list[f[0]][j]*(1-s-t)+list[f[1]][j]*s+list[f[2]][j]*t;};
            auto c=tex.sample(at(m.uv,0),at(m.uv,1));
            double light=.86+.75*max(0.,-.26*at(m.n,0)-.55*at(m.n,1)+.77*at(m.n,2));
            for(auto& ch:c)ch=clamp(light*ch,0.,255.);
            rgba[k]=Color(c[0],c[1],c[2]).GetValue();
            depth[k]=z;
        }
    }
    Bitmap part(width,height,width*4,PixelFormat32bppARGB,(BYTE*)rgba.data());
    ImageAttributes edges;
    edges.SetWrapMode(WrapModeTileFlipXY);
    g.DrawImage(&part,Rect(x0,y0,w,h),0,0,width,height,UnitPixel,&edges);
}

void drawSheet(const WeaponSheet& s,int number,fs::path dest){
    constexpr int width=2400,rh=306,head=200;
    Bitmap bmp(width,head+rh*s.rows.size()+74);
    Graphics g(&bmp);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Color white(249,250,247),light(234,239,237),dark(22,43,48),muted(69,91,95),accent(239,185,88);
    SolidBrush bg(dark),tint(light),stripe(accent);
    Pen line(Color(198,210,207));
    auto label=[&](wstring text,int x,int y,int size,Color color,bool bold=false){
        SolidBrush ink(color);
        Gdiplus::Font f(L"Segoe UI",size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        g.DrawString(text.c_str(),-1,&f,PointF(x,y),&ink);
    };
    g.Clear(white);
    g.FillRectangle(&bg,0,0,width,138);
    g.FillRectangle(&stripe,0,0,14,138);
    label(s.title,42,29,53,white,true);
    label(L"WARFARE   /   TACTICAL OVERHAUL",1740,49,26,accent,true);
    label(L"0"+to_wstring(number)+L"   /   04",2210,45,29,white,true);
    label(L"ОБРАЗЕЦ",44,153,22,muted,true);
    label(L"ПРОФИЛЬ",363,153,22,muted,true);
    label(L"СО СТОРОНЫ СТВОЛА",1290,153,22,muted,true);
    label(L"С ОБРАТНОЙ СТОРОНЫ",1760,153,22,muted,true);
    int i=0;
    for(auto& item:s.rows){
        int y=head+i*rh;
        Color paper=i%2?white:light;
        if(i%2==0)g.FillRectangle(&tint,0,y,width,rh);
        label(item.name,42,y+102,item.name.size()>12 ? 31 : 39,dark,true);
        label(item.detail,45,y+166,23,muted);
        Model model(item);
        Texture tex(model.material);
        project(g,model,tex,338,y+6,916,rh-12,0,0,paper);
        project(g,model,tex,1264,y+6,460,rh-12,1.12,.25,paper);
        project(g,model,tex,1734,y+6,642,rh-12,pi+.61,.36,paper);
        g.DrawLine(&line,0,y,width,y);
        ++i;
    }
    int bottom=head+rh*i;
    g.DrawLine(&line,0,bottom,width,bottom);
    label(L"Игровые модели MLD   /   Рендер вне игры   /   Масштаб подобран для каждого ракурса",43,bottom+17,24,muted);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    require(bmp.Save((dest/(s.file+".png")).c_str(),&png,nullptr)==Ok,s.file);
    cout<<s.file<<" "<<i<<"\n";
}
}

#include "qmf_sheet.h"

int wmain(int argc,wchar_t**argv){
    using namespace mesh;
    GdiplusStartupInput input;
    ULONG_PTR token;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
    int result=0;
    try{
        require(argc==4,"weapon_sheets BASIS GAME DEST");
        populationBasis=argv[1];populationGame=argv[2];
        fs::create_directories(argv[3]);
        int number=0;
        for(auto& s:sheets)drawSheet(s,++number,argv[3]);
        drawDetail(argv[3],{"wto_qmf",L"Q Mini Fix",L""},"q-mini-fix.png",
                   L"СО СТОРОНЫ ЗАТВОРА",L"СО СТОРОНЫ ПРИКЛАДА");
        drawDetail(argv[3],{"wto_mm1",L"Hawk ММ-1",L""},"mm1.png",
                   L"СО СТОРОНЫ СТВОЛА",L"СО СТОРОНЫ КРЫШКИ БАРАБАНА");
    }catch(const exception& e){cerr<<e.what()<<"\n";result=1;}
    GdiplusShutdown(token);
    return result;
}
