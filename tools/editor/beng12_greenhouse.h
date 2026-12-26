#pragma once
#include "weapon_mesh.h"
#include "beng12_city.h"

namespace beng {
// Плёночный тоннель длиной 18 м. Текстура включает швы плёнки, стойки
// и нижний ряд затенённых грядок. Профиль закруглён, каркас выступает наружу.
inline void greenhouse(Files& files){
    mesh::Weapon model(false);
    auto shell=[&](double x,double end,double offset,int shade){
        vector<mesh::Weapon::Ring> rings;
        for(double u:{x,end}){
            mesh::Weapon::Ring ring;
            auto vertex=[&](double y,double z){ring.push_back({u/32,y/32,z/32});};
            vertex(-3-offset,-.35);vertex(3+offset,-.35);
            for(int i=0;i<=12;i++)vertex((3+offset)*cos(i*pi/12),1.2+(2.2+offset)*sin(i*pi/12));
            rings.push_back(ring);
        }
        model.join(rings,shade,shade,shade);
    };
    shell(-9.,9.,0,1);
    for(int i=-9;i<=9;i+=2)shell(i-.035,i+.035,.045,2);
    for(size_t i=0;i<model.vertices.size();i++){
        auto& p=model.vertices[i];
        for(auto& k:p)k*=32;
        auto& uv=model.uv[i];
        if(uv[1]>.25)uv={.98f,.95f};
        else {
            double u=abs(model.normals[i][0])>.9?.5+p[1]/6.:.5+p[0]/18.;
            uv={float(.01+.98*u),float(.03+.82*(3.4-p[2])/3.75)};
        }
    }
    auto mld=model.serialize("beng12_greenhouse",{0,0,0},0.f);
    string old="people\\wto_infantry_metal1.tga",path="buildings\\beng12_greenfilm.tga";
    REQUIRE(old.size()==path.size());
    mld.replace(mld.find(old),old.size(),path);
    files["basis/models/buildings/beng12_greenhouse.mld"]=Bytes(mld.begin(),mld.end());
    Image sheet(512,256);Rng rng(9112012);
    for(int y=0;y<256;y++)for(int x=0;x<512;x++){
        int d=rng.range(11)-5+int(5*sin(.15*x+.025*y)+3*sin(.8*x+.03*y));
        int g=int(76*clamp((y-72.)/140,0.,1.));
        sheet.pixels[y*512+x]=rgb(y>220?0x51605c:abs(y-125)<2||abs(y-195)<2?0x7d8c83:0xc9d8c7)+(d-g)*0x10101;
    }
    files["basis/textures/buildings/beng12_greenfilm.tga"]=tga(sheet);
    string mat="wto_beng12_greenhouse\tsimple/tex_only\r\nTexture = buildings/beng12_greenfilm\r\n.\r\n"
               "#wto_beng12_greenhouse\r\n{\r\n\tmaterial_type = \"none\"\r\n\tcursor_transparent = \"0\"\r\n"
               "\tphysics_transparent = \"0\"\r\n\tlogic_transparent = \"0\"\r\n}\r\n";
    files["basis/materials/models/buildings/beng12_greenhouse.mats"]=Bytes(mat.begin(),mat.end());
    string box="version\t1\t\t\t\t\t\t\t\r\npassblocker01\tpassblocker\tbox\t0 0 0\t0 0 0 1\t18 6 0.25\t\t\t\r\n";
    files["basis/scripts/lboxes/models/buildings/beng12_greenhouse.lbox"]=Bytes(box.begin(),box.end());
}
}
