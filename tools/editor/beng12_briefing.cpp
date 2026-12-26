// Схема для окна брифинга. Игровая X направлена вниз, Y вправо.
#include "mog93_io.h"
#include <gdiplus.h>

namespace {
using namespace mog;
using namespace Gdiplus;
constexpr int sizePx = 321;
constexpr float metres = 1024;
constexpr float scale = sizePx / metres;
PointF project(const Record& r) {
    auto [x,y] = r.xy();
    return PointF(y*scale,x*scale);
}

void compose(Graphics& g, const vector<Record>& records) {
    map<int,PointF> points;
    map<string,PointF> zones;
    for (auto& r : records) {
        if (r.kind == "$spline_point") points.emplace(r.num("entity_id"), project(r));
        if (r.kind == "trigger_zones" && r.text.count("name"))
            zones.emplace(r.str("name"), project(r));
    }
    g.ScaleTransform(3,3);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0xff182c36));
    Pen grid(Color(0xff29404a), .45f), fence(Color(0xffad956a), .8f);
    for (int i=0; i<=metres; i+=104) {
        float a = i * scale;
        g.DrawLine(&grid,a,0.f,a,321.f);
        g.DrawLine(&grid,0.f,a,321.f,a);
    }
    SolidBrush block(Color(0xff44606a)), tree(Color(0xff344f49));
    for (auto& r : records) {
        if (r.kind=="buildings") {
            auto p = project(r);
            if (starts(r.sys,{"tr_"})) g.FillEllipse(&tree,p.X-1,p.Y-1,2.f,2.f);
            else if (starts(r.sys,{"ar_","us_mil","airport_","container_","beng12_greenhouse"})) {
                auto state=g.Save();
                g.TranslateTransform(p.X,p.Y);
                g.RotateTransform(-114.59156f*atan2(r.num("orientation.z"),r.num("orientation.w")));
                g.FillRectangle(&block,-2.25f,-1.7f,4.5f,3.4f);
                g.Restore(state);
            }
        } else if (r.kind=="$fence") {
            g.DrawLine(&fence,points.at(r.num("fence_link_id1")),points.at(r.num("fence_link_id2")));
        } else if (r.kind=="$spline_decal") {
            vector<PointF> path;
            for (auto& id : words(r.str("points_id"))) path.push_back(points.at(stoi(id)));
            if (path.size()<2) continue;
            bool minor = r.str("texture").find("offroad")!=string::npos;
            Pen road(Color(minor?0xff64747a:0xffa3b1ad),minor?1.55f:3.0f);
            road.SetLineJoin(LineJoinRound);
            g.DrawLines(&road,path.data(),path.size());
        }
    }
    // Контур доступной территории берём из тех же отрезков, что и при движении.
    vector<PointF> boundary;
    for(auto& r:records)if(r.kind=="$passblock")
        boundary.push_back(points.at(r.num("passblock_link_id1")));
    REQUIRE(boundary.size()>=4&&boundary.size()<=32);
    GraphicsPath outside(FillModeAlternate);
    outside.AddRectangle(RectF(0.f,0.f,321.f,321.f));
    outside.AddPolygon(boundary.data(),int(boundary.size()));
    SolidBrush shade(Color(0xff14252e));
    g.FillPath(&shade,&outside);
    Pen border(Color(0xff9caeaa),.8f);
    g.DrawPolygon(&border,boundary.data(),int(boundary.size()));
    FontFamily family(L"Arial");
    SolidBrush paper(Color(0xfff6f1df)), panel(Color(0xf30c1c25));
    auto label=[&](float x,float y,float h,const wchar_t* text,Brush* brush) {
        Font font(&family,h,FontStyleBold,UnitPixel);
        REQUIRE(g.DrawString(text,-1,&font,PointF(x,y),brush)==Ok);
    };
    auto pin=[&](const char* zone,const wchar_t* title,ARGB color,float width,float offset) {
        auto p=zones.at(zone);
        Pen circle(Color(color),2.f);
        SolidBrush accent{Color(color)};
        float left=p.X-width/2, top=p.Y+offset;
        g.DrawLine(&circle,p.X,p.Y,p.X,top+9);
        g.FillRectangle(&panel,left,top,width,19.f);
        g.FillRectangle(&accent,left,top,2.f,19.f);
        label(left+5,top+2,12,title,&paper);
        g.FillEllipse(&panel,p.X-7,p.Y-7,14.f,14.f);
        g.DrawEllipse(&circle,p.X-7,p.Y-7,14.f,14.f);
        g.FillEllipse(&accent,p.X-2.5f,p.Y-2.5f,5.f,5.f);
    };
    pin("bg12_c1",L"ДИПМИССИЯ",0xffffad60,95,-50);
    pin("bg12_home",L"БАЗА",0xff61e2dc,46,42);
    g.FillRectangle(&panel,0,0,321,28);
    label(8,5,14,L"БЕНГАЗИ",&paper);
    label(205,7,11,L"11.09.12    21:42",&paper);
    Pen ruler(Color(0xfff6f1df),1.4f);
    g.DrawLine(&ruler,13.f,305.f,13+200*scale,305.f);
    for(int i=0;i<3;i++) g.DrawLine(&ruler,13+i*100*scale,301.f,13+i*100*scale,306.f);
    label(20,287,10,L"200 м",&paper);
    label(296,275,11,L"С",&paper);
    g.DrawLine(&ruler,302,291,302,308);
    g.DrawLine(&ruler,302,291,298,298);
    g.DrawLine(&ruler,302,291,306,298);
}

void render(bool write) {
    auto input=load("basis/spawns/beng12.spawn");
    Bitmap image(3*sizePx,3*sizePx,PixelFormat32bppARGB);
    { Graphics canvas(&image); compose(canvas,Dta{input}.parse()); }
    Bytes bytes{0,0,2,0,0,0,0,0,0,0,0,0,65,1,65,1,32,8};
    for (int y=sizePx-1;y>=0;--y) for (int x=0;x<sizePx;++x) {
        int b=0,g=0,r=0;
        for(int j=0;j<3;j++) for(int i=0;i<3;i++) {
            Color c;
            REQUIRE(image.GetPixel(3*x+i,3*y+j,&c)==Ok);
            b+=c.GetB(); g+=c.GetG(); r+=c.GetR();
        }
        for(int v:{b,g,r}) bytes.push_back((v+4)/9);
        bytes.push_back(255);
    }
    fs::path file="basis/textures/ui/pictures/BriefingMaps/beng12.tga";
    if(write) {
        ofstream out(file,ios::binary);
        REQUIRE(out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size()));
    }
    REQUIRE(load(file)==bytes);
    cout<<"beng12 briefing OK"<<endl;
}
}

int main(int argc,char** argv) {
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if (Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 1;
    int status=0;
    try {
        REQUIRE(argc==1 || (argc==2 && string(argv[1])=="--write"));
        render(argc==2);
    } catch (const std::exception& e) { cerr<<e.what()<<endl; status=1; }
    Gdiplus::GdiplusShutdown(token);
    return status;
}
