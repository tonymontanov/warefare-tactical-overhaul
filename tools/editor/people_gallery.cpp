// Из корня проекта собрать C++17 с -lshlwapi -lbcrypt -lgdiplus -lgdi32.
// people_gallery [папка PNG] [папка Warfare]
#include "squad_actor.h"

namespace mesh {
namespace {
constexpr int width=490,height=600,gap=12,header=64;

void view(Graphics& g,const Actor& actor,int x,int y){
    ActorCanvas<14> canvas;
    canvas.scale=46*14;
    canvas.actor(actor);
    int left=canvas.w,right=-1,top=canvas.h,bottom=-1;
    for(int j=0;j<canvas.h;j++)for(int i=0;i<canvas.w;i++){
        if(!canvas.image[j*canvas.w+i])continue;
        left=min(left,i);right=max(right,i);
        top=min(top,j);bottom=max(bottom,j);
    }
    require(right>=left&&bottom>=top,"empty render "+actor.skin);
    int sw=right-left+1,sh=bottom-top+1;
    double fit=min(double(width-34)/sw,double(height-34)/sh);
    int dw=int(fit*sw),dh=int(fit*sh);
    Bitmap frame(canvas.w,canvas.h,canvas.w*4,PixelFormat32bppARGB,
                 reinterpret_cast<BYTE*>(canvas.image.data()));
    Rect box(x+(width-dw)/2,y+(height-dh)/2,dw,dh);
    require(g.DrawImage(&frame,box,left,top,sw,sh,UnitPixel)==Ok,actor.skin);
}

void people(fs::path destination,bool sniper){
    int rows=sniper?3:6;
    Sheet sheet(1);
    sheet.image=make_unique<Bitmap>(2*width+3*gap,header+rows*(height+gap));
    {
        Graphics g(sheet.image.get());
        g.Clear(Color(16,23,29));
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Gdiplus::Font heading(L"Segoe UI",25,FontStyleBold,UnitPixel);
        SolidBrush gold(Color(255,215,145)),panel(Color(151,167,182));
        g.DrawString(sniper?L"Рейнджеры   /   Снайпер с М-21":L"ЧВК   /   Бойцы 01–06 с М-16",
                     -1,&heading,PointF(18,12),&gold);
        const char* shots[]={"st_shoot_m24","sit_shoot_m16","lay_shoot_m16"};
        for(int i=0;i<rows;i++){
            string skin=sniper?"wt_snip_01":"us_pmc_0"+to_string(i+1);
            string pose=sniper?shots[i]:"st_shoot_m16";
            for(int col=0;col<2;col++){
                int x=gap+col*(width+gap),y=header+i*(height+gap);
                g.FillRectangle(&panel,x,y,width,height);
                double angle=sniper?(col?3.45:.48):(col?4.02:.68);
                view(g,{skin,pose,sniper?"wto_m21":"m16",angle,85,103},x,y);
            }
        }
    }
    sheet.write(destination/(sniper?"ranger-snipers.png":"pmc.png"));
}
}
}
int main(int argc,char** argv){
    using namespace mesh;
    try{
        require(argc<=3,"people_gallery [output] [game]");
        fs::path destination=argc>1?argv[1]:"docs/gallery/people";
        if(argc>2)populationGame=argv[2];
        fs::create_directories(destination);
        people(destination,false);
        people(destination,true);
    }catch(const exception& e){cerr<<e.what()<<endl;return 1;}
}
