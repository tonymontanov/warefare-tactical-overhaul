#pragma once
#include "skin.h"
namespace mesh {
inline const map<string,string> originals={
    {"uk_infantry_01","f8a03f58e6dc5867de945092fd59489fcc9123f096e972dc91e688d65c7d17ad"},
    {"uk_infantry_02","90accead13dee51500a253994ad6753ed833deade414a0fced7d08fa80a27013"},
    {"uk_infantry_03","c54b63586d0373f246be8a34707d33c3a08cf17a8d77f97ca3cbd5fb7aa50151"},
    {"us_infantry_01","e4b2dacb68d65b5fc1f0f90d42d2d8a6b33da2be8e7fda3e3136bc9573be9ed8"},
    {"us_infantry_02","359cfd69d6e2d08e14d2d8859bb2e19e82807fc6b9fbc4a4d39413e66af8b947"},
    {"us_sapper_01","174652e351ecff096b4a69af024ca8dfb5999f8b91b60224183ba68b0620502f"},
    {"us_sapper_02","4a40bd2908903d8faba6eaa992cb8d03ad944cd17b1d31c9b67a49d79487558a"},
    {"us_sapper_03","237f2014a877434062587cac05223c14e669635fe30677d30e07d45f11415318"},
};
inline const map<string,vector<Pair>> palette={
    {"uk_infantry_01",{{237,141},{138,217},{63,149},{229,5},{248,32}}},
    {"us_cia_01_high",{{184,49},{71,242},{62,29},{221,151},{213,215}}},
    {"wto_cia",{{52,235},{20,2},{7,159},{82,177},{29,179}}},
    {"us_grnberet_01_high",{{12,51},{205,66},{222,248},{180,180},{162,214}}},
    {"us_infantry_01_high",{{2,2},{138,218},{210,64},{64,85},{131,197}}},
    {"us_sapper_01_m4",{{196,119},{148,93},{59,174},{137,128},{180,198}}},
    {"us_sapper_02_mp5",{{196,119},{69,165},{34,219},{171,94},{205,135}}},
    {"wto_seals_01",{{12,13},{253,174},{132,244},{11,126},{157,227}}},
    {"us_tank_crew",{{223,202},{217,191},{200,225},{217,191},{221,92}}},
    {"wt_delta_01_high",{{85,111},{99,68},{101,77},{96,67},{84,183}}},
    {"wt_delta_02_high",{{79,110},{97,67},{233,8},{97,67},{115,230}}},
    {"wt_rangers_01_high",{{224,247},{195,143},{199,228},{73,139},{168,59}}},
};
struct Uniform:Skin {
    Ring original;
    B head,chest;
    Uniform(const Bytes& data,string group):Skin(data,get(data,4)==1){
        auto pos=data.rfind("people\\");
        require(pos!=string::npos,"missing texture");
        pos+=7;
        colors=palette.at(data.substr(pos,data.find(".tga",pos)-pos));
        for(auto& c:colors)for(auto& x:c)x=(x+.5)/256;
        if(group=="us_cia")offset=800;
        for(auto v:p){
            for(auto& x:v)x*=1000;
            original.push_back(unpack(v)+Point{0,0,offset});
        }
        head=dominant(1700);chest=dominant(1350);
        bind(head);
    }
    B dominant(double z){
        array<double,256> score{};
        for(U i=0;i<original.size();i++){
            auto [x,y,h]=original[i];
            if(abs(x)<130&&abs(h-z)<70)
                for(int j=0;j<4;j++)score[bones[i][j]]+=weights[i][j];
        }
        return max_element(score.begin(),score.end())-score.begin();
    }
    // Луч вдоль оси Y до передней поверхности одежды в исходной позе.
    double front(double x,double z){
        double result=INFINITY;
        for(auto [i,j,k]:faces){
            if(i>=original.size()||j>=original.size()||k>=original.size())continue;
            auto a=original[i],u=original[j]-a,v=original[k]-a;
            double det=u[0]*v[2]-u[2]*v[0];
            if(abs(det)<1e-6)continue;
            double dx=x-a[0],dz=z-a[2];
            double s=(dx*v[2]-dz*v[0])/det,t=(dz*u[0]-dx*u[2])/det;
            if(s>=0&&t>=0&&s+t<=1)result=min(result,a[1]+u[1]*s+v[1]*t);
        }
        require(isfinite(result),"missing surface");
        return result;
    }
    void band(double rx,double ry,double y,double z,int color,double h,double drop){
        Ring prev;
        for(int i=0;i<=24;i++){
            double t=i*(2*pi/24),x=cos(t),v=sin(t),top=z-abs(x)*drop;
            Ring section;
            for(auto [s,k]:vector<Pair>{{0,0},{0,h},{-12,h},{-12,0}})
                section.push_back({(rx+s)*x,y+(ry+s)*v,top+k});
            if(i)bridge(prev,section,color);
            prev=section;
        }
    }
    void headset(double y,double width,bool mic,int color){
        for(double s:{-1.,1.}){
            double turn=pi*.5*s;
            solid({s*(width-14),y,1621},{68,36,83},0,turn,16);
            solid({s*width,y,1624},{59,20,69},color,turn,15);
            solid({s*(width+11),y,1620},{27,6,37},1,turn,7);
            strap({s*(width+10),y+9,1631},{s*(width-9),y+7,1685},12,8,1);
        }
        if(mic){
            Point mouth={24,y-133,1584},bend={82,y-100,1577};
            strap({width+6,y-8,1614},bend,7,7,0);
            strap(bend,mouth,7,7,0);
            solid(mouth,{39,23,21},0,.29,8);
        }
    }
    void goggles(double y,double z,int color){
        solid({0,y-16,z+8},{30,14,20},color,0,5);
        for(double s:{-1.,1.}){
            solid({41*s,y,z},{78,20,56},color,s*.47,12);
            solid({44*s,y-9,z},{67,13,44},0,s*.47,9);
            solid({46*s,y-15,z+12},{46,3,5},1,s*.47,2);
            strap({s*75,y+17,z},{s*100,y+86,z-8},13,24,color);
        }
    }
    void pouch(double x,double z,double w,double h,int color,double depth=45){
        double y=front(x,z),angle=x*.002;
        for(auto [dz,off,width,height,d,c]:vector<array<double,6>>{
            {0,0,w,h,depth*2,double(color)},{h*.28,depth,w+3,h*.39,11,3},
            {-h*.04,depth+6,w*.27,h*.50,6,1},{h*.06,depth+10,15,12,5,0}})
            solid({x+sin(angle)*off,y-cos(angle)*off,z+dz},{width,d,height},c,angle,width>30?6:0,0,width>30);
    }
    void harness(int color,double z){
        for(double s:{-1.,1.}){
            Ring prev;
            for(auto [x,h]:vector<Pair>{{105,1494},{102,1465},{99,1440},{90,1360},{84,1260},{81,z+36}}){
                x*=s;
                double y=front(x,h)-5;
                Ring section={{x-16,y-8,h},{x-16,y+8,h},{x+16,y+8,h},{x+16,y-8,h}};
                if(!prev.empty()){
                    for(int i=0;i<4;i++){
                        int j=(i+3)%4;
                        face({prev[j],prev[i],section[i],section[j]},color);
                    }
                    if(h==1465)face(Ring(prev.rbegin(),prev.rend()),color);
                    if(h==z+36)face(section,color);
                }
                prev=section;
            }
            double x=s*99,y=front(x,1440)-5;
            solid({x,y-8,1440},{41,19,30},1,0,4);
            solid({x,y-17,1440},{27,4,13},0);
        }
    }
    void customize(string group,int i){
        if(group=="us_cia"){
            solid({81,-10,1628},{19,29,39},0,0,7);
            strap({81,-7,1620},{70,33,1590},6,6,1);
            strap({70,33,1590},{51,31,1520},6,6,1);
            bind(chest);
            double y=front(85,1394);
            solid({85,y-3,1394},{47,20,61},0,.18,4);
            solid({86,y-13,1394},{40,4,51},4,.18);
            solid({85,y-16,1403},{19,4,21},2,.18);
            solid({85,y-16,1384},{28,4,4},2,.18);
            return;
        }
        if(group=="us_green_beret"){
            band(89,115,0,1701,0,11,12);
            solid({30,-112,1741},{45,17,45},2,.34,9);
            solid({33,-122,1742},{23,5,26},4,.34,8);
            headset(4,87,i==1||i==3,2);
        } else if(group=="us_seal"){
            band(103,120,-2,1712,2,24,3);
            headset(0,89,true,2);
        } else if(group=="us_cia_op"){
            goggles(-69,1685,2);
            headset(41,99,true,2);
        } else if(group=="us_tank_crew"){
            headset(0,119,true,2);
            band(121,132,-6,1694,2,17,15);
        } else if(group=="wt_delta"){
            headset(0,107,true,2);
            band(111,138,-4,1704,1,16,16);
            for(double s:{-1.,1.}){
                solid({s*104,-10,1701},{72,16,25},2,s*pi/2,6);
                for(double y:{-28.,8.})solid({s*114,y,1701},{9,6,9},1,s*pi/2,3);
            }
        } else {
            double y=i==2&&(group=="uk_infantry"||group=="us_sapper")?-24:0;
            band(109,135,y-13,1703,2,19,19);
            if((group=="uk_infantry"&&i==1)||(group=="us_infantry"&&i==2))goggles(y-129,1727,2);
            if(group!="us_infantry")headset(y,99,group=="wt_rangers"||group=="us_sapper"||i==1,2);
        }
        bind(chest);
        if(group=="us_green_beret"||group=="us_infantry"||group=="us_seal"){
            double z=group=="us_green_beret"&&i==4?1150:1180;
            harness(2,z);
            for(int x:{-81,0,81})pouch(x,z,73,125,2);
        } else if(group=="us_tank_crew"){
            solid({0,front(0,1404),1404},{103,19,26},2,0,5);
            solid({0,front(0,1404)-12,1404},{38,9,31},1,0,4);
            pouch(80,1357,59,86,2,26);
        } else if(group=="us_sapper"){
            pouch(89,1424,63,73,2,29);
            pouch(-89,1424,63,73,2,29);
        } else if(group=="wt_delta"){
            for(int x:{-70,0,70})pouch(x,1170,64,96,2,39);
        } else if(group=="uk_infantry"){
            pouch(81,1368,74,114,2);
            pouch(0,1170,53,102,2,34);
        } else if(group=="wt_rangers"){
            pouch(0,1369,71,85,2,28);
            pouch(0,1166,57,89,2,29);
        } else if(group=="us_cia_op"){
            for(int x:{-105,105})pouch(x,1421,57,83,2,31);
        }
    }
};
}
