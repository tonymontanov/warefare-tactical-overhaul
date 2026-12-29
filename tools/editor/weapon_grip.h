#pragma once
#include "mesh_io.h"

namespace mesh {
// Середина обхвата в плоскости симметрии POST (мм), до FRAM.
// У гладкой ложи отмечаем шейку, у пистолетной рукояти — середину
// наклонного сечения ниже скобы. Учитываем смещение оптических версий.
inline const map<string,array<double,2>> grips=[]{
    map<string,array<double,2>> g;
    g["wto_qmf"]=g["wto_colt_model_723"]=g["m4"]=g["m16"]={-228,-41};
    g["m4lcu"]=g["wto_m16_acog"]=g["wto_sdmr"]={-228,-55};
    g["wto_m21"]={-278,-18};
    g["minimi"]=g["wto_m240_opt"]=g["wto_m249"]=g["wto_m249_opt"]={-318,-66};
    g["wto_m60"]={-313,-65};
    g["ak74m"]=g["wto_ak74m_opt"]=g["wto_ak47"]={24,0};
    g["rpk74"]=g["wto_rpk74_opt"]=g["wto_rpk"]={27,0};
    g["aksu"]={-195,-16};
    g["ar_val_p"]={-99,-26};
    g["pk"]=g["wto_pkm_opt"]=g["wto_pk"]={-248,-7};
    g["hk41"]=g["wto_hk41_opt"]=g["mp5a2"]={-145,-7};
    g["hkmp5"]={-121,-8};
    g["shotgun"]={-132,0};
    g["barret"]={-280,-48};
    g["sv94"]={-497,0};
    g["m24"]={-336,-40};
    g["svd"]={-300,-53};
    g["wto_svd"]={-305,-31};
    g["wto_magnum"]={-331,-68};
    g["wto_m79"]={-289,-13};
    g["wto_m320"]={-285,-65};
    g["wto_mm1"]={-286,-63};
    return g;
}();

// Сдвигаем сетку целиком. Исходные матрица и ключи движения остаются
// согласованы между собой, включая масштаб 1,106425 у ВАЛа.
inline void seatWeapon(const string& id,vector<array<float,3>>& vertices,
                       array<float,3> offset,float scale){
    auto [x,z]=grips.at(id);
    for(auto& p:vertices){
        p[0]-=float(x*.001+offset[0]/scale);
        p[1]-=offset[1]/scale;
        p[2]-=float(z*.001+offset[2]/scale);
    }
}

// У этих образцов крайнее кольцо принадлежит дульному срезу.
// Не применяем это правило к миномёту, ПТРК и оружию с наклонным узлом.
inline Bytes muzzleBox(const string& id,const Bytes& data,Bytes box){
    require(grips.count(id),id+" muzzle");
    auto frame=find(data,"FRAM")+16,pos=find(data,"POST")+16;
    auto offset=get<array<float,3>>(data,frame+48);
    float scale=get<float>(data,frame);
    set<array<float,3>> rim;
    for(U i=0;i<get(data,pos-4);++i){
        auto p=get<array<float,3>>(data,pos+i*12);
        if(!rim.empty()&&p[0]>rim.begin()->at(0))rim.clear();
        if(rim.empty()||p[0]==rim.begin()->at(0))rim.insert(p);
    }
    require(rim.size()>=8,id+" muzzle ring");
    string point;
    for(int k=0;k<3;k++){
        double x=offset[k];
        for(auto& p:rim)x+=scale*double(p[k])/rim.size();
        if(k)point+=" ";
        point+=to_string(abs(x)<.0000005?0.:x);
    }
    string marker="sight01\tsight\tpyramid\t";
    auto start=find(box,marker)+marker.size(),end=box.find('\t',start);
    require(end!=string::npos,id+" sight01");
    box.replace(start,end-start,point);
    return box;
}
}
