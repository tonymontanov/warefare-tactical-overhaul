#pragma once

namespace mesh {
// Один и тот же игровой MLD в профиль и с обеих сторон под углом.
inline void drawDetail(const fs::path& dest,const Example& item,const string& file,
                       const wstring& front,const wstring& back){
    const Model gun(item);
    const Texture paint(gun.material);
    constexpr int width=1800,height=1380;
    Bitmap page(width,height);
    Graphics g(&page);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    Color white(249,250,247),light(234,239,237),dark(22,43,48),muted(69,91,95),accent(239,185,88);
    SolidBrush title(dark),gold(accent),panel(light);
    auto label=[&](const wstring& text,int x,int y,int size,Color color){
        SolidBrush ink(color);
        Gdiplus::Font font(L"Segoe UI",size,FontStyleBold,UnitPixel);
        g.DrawString(text.c_str(),-1,&font,PointF(x,y),&ink);
    };
    g.Clear(white);
    g.FillRectangle(&title,0,0,width,138);
    g.FillRectangle(&gold,0,0,14,138);
    label(item.name,44,20,68,white);
    label(L"WARFARE   /   TACTICAL OVERHAUL",1295,54,24,accent);
    label(L"01    /    ПРОФИЛЬ",48,177,23,muted);
    project(g,gun,paint,38,217,1724,504,0,0,white);
    g.FillRectangle(&panel,0,758,width,530);
    label(L"02    /    "+front,48,790,23,muted);
    label(L"03    /    "+back,948,790,23,muted);
    project(g,gun,paint,25,840,850,405,1.04,.34,light);
    project(g,gun,paint,925,840,850,405,pi+.89,.38,light);
    label(L"Игровая модель MLD    /    Вид вне игры",48,1315,24,muted);
    auto count=to_wstring(gun.faces.size())+L" треугольников";
    label(count,1450,1315,24,muted);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    require(page.Save((dest/file).c_str(),&png,nullptr)==Ok,file);
}
}
