#pragma once
#include <cmath>
#include <map>
#include <vector>
#include <string>

namespace beng {
struct Area {int x,y,r; double heading=0;};
inline constexpr const char* mortarTargets[]{"SAFE","PHONE","HURT2","MED","SHELTER","STORE"};
// Оси улиц от стоянки через восточную окраину к воротам. Для стрелок
// в .spawn координаты переставляются местами, как в City::pos.
inline const std::vector<Area> outbound{
    {487,632,0},{487,668,0},{711,665,0},{706,283,0},
    {529,335,0},{484,151,0},{370,191,0},{217,233,0},{222,255,0}
};
inline const std::vector<Area> evacuation{
    {298,309,0},{260,274,0},{231,280,0},{217,233,0},{100,268,0},
    {110,502,0},{128,680,0},{395,672,0},{487,668,0},{487,624,0}
};
// Координаты нужны также для планировки домов и проверки проходов.
// В редактор передаём только области, на которые ссылается миссия.
inline bool missionArea(const std::string& id){
    static const std::string ids=
        " startpoint INSIDE TOWN C1 C3 GATE MEET GARDEN HOME BASE VILLA CENTER APPROACH SMOKE WRECK "
        "POST1 POST2 POST3 POST4 POST5 RAID1 RAID2 WEST1 WEST2 EAST2 EAST3 EAST4 EAST5 EAST6 EAST7 "
        "BYPASS HILLS DOCKS N04 N06 N06A N06B N07 N07A N07B FALLBACK "
        "SAFE PHONE HURT2 MED SHELTER STORE LMI_IN LMI_ALT NEAR END ENTRY_E ";
    for(auto prefix:{"GUIDE","ESCORT","CONVOY","HALT","MORTAR","E_WING","N_WING"})
        if(id.find(prefix)==0)return true;
    return ids.find(" "+id+" ")!=std::string::npos;
}
inline bool testArea(const std::string& id){
    static const std::string ids=
        " A1 FIELD NORTH YARD LOAD VAN SOUTH FORK RING TURN PATH1 PATH2 PATH3 BEND JOIN WEST PATIO ";
    return !missionArea(id)&&ids.find(" "+id+" ")!=std::string::npos;
}
// Метры от северо-западного угла. Названия из Spec/zones.csv.
inline const auto areas=[]{
    std::map<std::string,Area> out{
    {"C",{260,320,16}},
    // В гарнизоне проверяются позиции у окон, вплоть до 8,5 м от центра.
    {"INSIDE",{260,320,10}},
    {"TOWN",{416,416,530}},
    {"B",{333,305,12}},
    {"TOC",{342,339,10}},
    {"C1",{220,242,8}},
    {"C3",{260,447,8}},
    {"TURN",{484,151,15}},
    {"RING",{529,335,18}},
    {"FORK",{706,283,16}},
    {"SOUTH",{711,665,15}},
    {"GATE",{487,651,9}},
    {"YARD",{512,610,12}},
    {"A3",{510,577,13}},
    {"A2",{551,587,12}},
    {"A1",{480,603,11}},
    {"A4",{524,630,11}},
    {"PARK_A",{487,624,6}},
    {"PARK_B",{500,639,6}},
    {"BOOM",{415,171,20}},
    {"WAIT",{376,185,15}},
    {"WALK",{280,216,10}},
    {"MEET",{254,320,16}},
    {"PATIO",{239,335,10}},
    {"GARDEN",{267,366,11}},
    {"RAD",{323,346,9}},
    {"LOAD",{231,280,12}},
    {"VAN",{298,319,6}},
    {"BANK",{362,429,14}},
    {"WEST",{110,502,15}},
    {"STOP",{484,151,18}},
    {"HOME",{513,603,34}},
    {"E_IN",{741,664,7}},
    {"D_STEP",{487,668,8}},
    {"SHELTER",{470,629,8}},
    {"MED",{503,619,6}},
    {"STORE",{541,610,6}},
    {"PHONE",{498,600,6}},
    {"FIELD",{639,572,22}},
    {"FAMILY",{679,529,12}},
    {"SWITCH",{556,613,6}},
    {"NORTH",{534,545,14}},
    // Вся зона выхода и место для построения четвёрки вне удара по A3.
    {"A3_EXIT",{513,598,5}},
    {"SAFE",{470,576,10}},
    {"LMI_IN",{741,664,7}},
    {"LMI_ALT",{230,677,8}},
    {"END",{487,668,8}},
    {"HURT1",{513,591,6}},
    {"HURT2",{532,599,6}},
    {"N01",{137,267,8}},
    {"N02",{415,260,10}},
    {"N03",{240,518,10}},
    {"N04",{609,351,7}},
    {"N05",{159,568,9}},
    {"N06",{520,397,9}},
    {"N07",{729,582,9}},
    {"N08",{698,690,6}},
    {"BASE",{513,602,84}},
    {"VILLA",{284,332,135}},
    {"CENTER",{371,508,47}},
    {"PATH1",{395,672,7}},
    {"PATH2",{384,520,7}},
    {"PATH3",{452,476,7}},
    {"MID1",{328,412,7}},
    {"MID2",{338,435,8}},
    {"MID3",{309,464,7}},
    {"MID4",{322,390,7}},
    {"MID5",{392,393,8}},
    {"RAID1",{305,533,10}},
    {"RAID2",{331,489,10}},
    {"POST1",{203,264,6}},
    {"POST2",{186,230,6}},
    {"POST3",{249,214,6}},
    {"POST4",{285,226,6}},
    {"POST5",{202,237,7}},
    {"EAST1",{379,177,9}},
    {"EAST2",{484,151,8}},
    {"EAST3",{507,244,9}},
    {"EAST4",{548,342,8}},
    {"EAST5",{634,286,9}},
    {"EAST6",{706,283,8}},
    {"EAST7",{727,437,10}},
    {"WEST1",{123,465,9}},
    {"WEST2",{184,670,10}},
    // У 2Б14 дальность 70–170 м. Расчёты достают до целей с места.
    {"MORTAR1",{418,495,3}},
    {"MORTAR2",{425,504,3}},
    {"N06A",{469,396,9}},
    {"N06B",{587,395,9}},
    {"N07A",{731,538,10}},
    {"N07B",{725,628,10}},
    {"MORTAR3",{432,506,3}},
    {"MORTAR4",{439,504,3}},
    {"MORTAR5",{418,506,3}},
    {"MORTAR6",{446,506,3}},
    // На каждой стороне три отдельных участка ограды. Соседние отряды
    // не получают общую точку сбора у ворот или во дворе.
    {"E_WING1",{580,559,5}},
    {"E_WING2",{580,594,5}},
    {"E_WING3",{580,632,5}},
    {"N_WING1",{464,548,5}},
    {"N_WING2",{511,547,5}},
    {"N_WING3",{558,546,5}},
    {"CONVOY1",{685,665,2}},
    {"CONVOY2",{700,665,2}},
    {"CONVOY3",{715,665,2}},
    {"CONVOY4",{730,665,2}},
    {"HALT1",{487,668,1}},
    {"HALT2",{502,668,1}},
    {"HALT3",{517,668,1}},
    {"HALT4",{532,667,1}},
    {"ESCORT1",{645,665,5}},
    {"ESCORT2",{605,666,5}},
    {"ESCORT3",{565,667,5}},
    {"ESCORT4",{525,667,5}},
    {"FALLBACK",{367,398,11}},
    {"APPROACH",{220,242,120}},
    {"HIT1",{534,545,1}},
    {"HIT2",{510,577,1}},
    {"D_PARK",{522,681,6}},
    {"BLOCK",{484,151,2}},
    {"SMOKE",{266,309,1}},
    {"WRECK",{199,289,1}},
    {"NEAR",{487,668,55}},
    {"ENTRY_E",{741,664,99}},
    {"ENTRY_W",{230,677,99}},
    {"TRUCE",{512,610,140}},
    {"startpoint",{491,631,2}},
    };
    // Ставим указатели посередине отрезков, оставляя свободными
    // перекрёстки. Последняя стрелка направлена внутрь ворот.
    int serial=0;
    for(size_t i=1;i<outbound.size();++i){
        auto a=outbound[i-1],b=outbound[i];
        double dx=b.x-a.x,dy=b.y-a.y;
        int n=int(std::ceil(std::hypot(dx,dy)/100));
        for(int j=0;j<n;++j){
            double t=(j+.5)/n;
            out.emplace("GUIDE"+std::to_string(++serial),
                Area{int(std::lround(a.x+dx*t)),int(std::lround(a.y+dy*t)),5,
                     std::atan2(dx,dy)*180/std::acos(-1.)});
        }
    }
    out.emplace("BEND",Area{100,268,9});
    out.emplace("JOIN",Area{128,680,10});
    // Сразу за развилкой предупреждаем о блокаде. Гарнизоны открываются
    // двумя участками по мере движения вдоль восточной дороги.
    out.emplace("BYPASS",Area{332,201,45});
    out.emplace("HILLS",Area{517,281,165});
    out.emplace("DOCKS",Area{695,395,159});
    return out;
}();
inline std::string areaName(std::string id){
    if(id=="startpoint")return id;
    for(char& c:id)if('A'<=c&&c<='Z')c+='a'-'A';
    return "bg12_"+id;
}
}
