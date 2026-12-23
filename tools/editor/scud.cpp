// Снаряд СКАДа. Сохраняем структуру одноузловой ракеты движка и берём
// геометрию, развёртку и нормали самой ракеты с пусковой установки.
#include "vehicle_mesh.h"
namespace mesh {
void projectile(const fs::path& game,bool write) {
    auto root=game/"basis/models/vehicles";
    Vehicle launcher(read(root/"car_scud.mld"));
    Vehicle bullet(read(root/"ammo/missile01.mld"));
    auto& p=bullet.at("missile01");
    auto slot=p.slot;
    p=launcher.at("turret01");
    p.slot=slot;p.name="missile01";
    fill(p.material.begin(),p.material.end(),0);
    // В исходном снаряде хвост расположен у начала оси X, нос смотрит вперёд.
    V lo=p.p.front(),hi=lo;
    for(auto q:p.p)for(int j=0;j<3;j++){
        lo[j]=min(lo[j],q[j]);hi[j]=max(hi[j],q[j]);
    }
    require(hi[0]-lo[0]>10 && hi[0]-lo[0]<12,"unexpected missile length");
    for(auto& q:p.p)for(int j=0;j<3;j++)q[j]-=j?(lo[j]+hi[j])/2:lo[j];
    string old="vehicle\\vertolet_blackhawk.tga",tex="vehicle\\car_scud.tga";
    auto where=bullet.src.find(old);
    require(where!=string::npos,"texture reference");
    tex.resize(old.size(),0);
    bullet.src.replace(where,old.size(),tex);
    auto bytes=bullet.encode();
    Vehicle check(bytes);
    require(check.at("missile01").faces.size()==p.faces.size(),"missile export");
    auto file="basis/models/vehicles/ammo/wto_scud.mld";
    if(write)save(file,bytes);
    require(read(file)==bytes,"SCUD projectile mismatch");
    cout<<"SCUD: "<<p.faces.size()<<" triangles, length "<<hi[0]-lo[0]<<endl;
}
}
int main(int argc,char** argv){
    try{
        mesh::require(argc==2 && (std::string(argv[1])=="write" || std::string(argv[1])=="verify"),"scud write|verify");
        mesh::projectile("D:/Games/Warfare",std::string(argv[1])=="write");
        return 0;
    }
    catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
