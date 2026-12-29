// Проверка связей техники и игровых характеристик без запуска движка.
#include "../editor/vehicle_mesh.h"
#include <sstream>

namespace {
using namespace mesh;
struct Sheet {
    fs::path file;
    map<string,map<int,string>> rows;
    explicit Sheet(fs::path p):file(p) {
        auto b=read(p);
        auto stream=SHCreateMemStream((const BYTE*)b.data(),b.size());
        auto create=reinterpret_cast<decltype(&CreateXmlReader)>(
            GetProcAddress(LoadLibraryExW(L"xmllite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32),"CreateXmlReader"));
        IXmlReader* xml=nullptr;
        require(stream && create && create(__uuidof(IXmlReader),(void**)&xml,nullptr)==S_OK);
        require(xml->SetInput(stream)==S_OK);
        stream->Release();
        auto index=[&](const wchar_t* name,int fallback) {
            if(xml->MoveToAttributeByName(name,L"urn:schemas-microsoft-com:office:spreadsheet")!=S_OK)
                return fallback;
            const wchar_t* value;
            require(xml->GetValue(&value,nullptr)==S_OK);
            int n=stoi(value);
            xml->MoveToElement();
            return n;
        };
        XmlNodeType node;
        HRESULT status;
        int count=0,line=0,cell=0;
        map<int,string> row;
        bool data=false,comment=false;
        while((status=xml->Read(&node))==S_OK) {
            const wchar_t* w;
            if(node==XmlNodeType_Element || node==XmlNodeType_EndElement) {
                require(xml->GetLocalName(&w,nullptr)==S_OK);
                wstring tag=w;
                bool open=node==XmlNodeType_Element;
                if(tag==L"Comment") comment=open && !xml->IsEmptyElement();
                if(comment) continue;
                if(tag==L"Table" && open) {line=0;count=index(L"ExpandedRowCount",0);}
                // Листы 2 и 3 exp_levels.xml пусты, Excel оставил размер печати 4.
                if(tag==L"Table" && !open && line) require(line==count,file.string()+" invalid row count");
                if(tag==L"Row" && open) {
                    line=index(L"Index",line+1);
                    cell=0;
                    row.clear();
                }
                if(tag==L"Row" && !open && !row[1].empty())
                    if(!rows.emplace(row[1],row).second) rows[row[1]].clear();
                if(tag==L"Cell" && open) cell=index(L"Index",cell+1);
                if(tag==L"Data") data=open && !xml->IsEmptyElement();
            } else if(data && (node==XmlNodeType_Text || node==XmlNodeType_CDATA)) {
                require(xml->GetValue(&w,nullptr)==S_OK);
                auto len=WideCharToMultiByte(CP_UTF8,0,w,-1,nullptr,0,nullptr,nullptr);
                string text(len,'\0');
                require(len>0 && WideCharToMultiByte(CP_UTF8,0,w,-1,text.data(),len,nullptr,nullptr)==len);
                row[cell]+=text.substr(0,len-1);
            }
        }
        xml->Release();
        require(status==S_FALSE && count && !rows.empty(),file.string()+" invalid table");
    }
    string operator()(string id,int col) {
        auto& value=rows[id][col];
        require(!value.empty(),file.string()+" "+id+" #"+to_string(col));
        return value;
    }
};

vector<string> items(string list) {
    replace(list.begin(),list.end(),',',' ');
    istringstream input(list);
    vector<string> result;
    for(string token;input>>token;) result.push_back(token.substr(0,token.find(':')));
    return result;
}

// В simple/tex_color_mask_specular_map альфа определяет долю цвета стороны.
// Проверяем декодированную маску каждого блока, включая дальние уровни.
void checkOH6Mask(const fs::path& root) {
    auto dds=read(root/"textures/vehicle/wto_oh6_livery.dds");
    require(dds.size()>=128 && dds.substr(0,4)=="DDS " && dds.substr(84,4)=="DXT5","OH-6 needs alpha mask");
    U w=get(dds,16),h=get(dds,12),levels=get(dds,28);
    require(w==512 && h==256 && levels==10,"OH-6 atlas size");
    size_t off=128;
    for(U level=0;level<levels;level++) {
        U blocks=((w+3)/4)*((h+3)/4);
        for(U j=0;j<blocks;j++,off+=16) {
            require(off+16<=dds.size(),"OH-6 truncated atlas");
            auto p=reinterpret_cast<const unsigned char*>(dds.data()+off);
            int alpha[8]={p[0],p[1],0,0,0,0,0,255};
            int n=p[0]>p[1]?7:5;
            for(int i=1;i<n;i++)alpha[i+1]=((n-i)*p[0]+i*p[1])/n;
            unsigned long long bits=0;
            for(int i=7;i>=2;i--)bits=(bits<<8)|p[i];
            for(int i=0;i<16;i++,bits>>=3)
                require(alpha[bits&7]==0,"OH-6 unexpected team color at mip "+to_string(level));
        }
        w=max(1u,w/2); h=max(1u,h/2);
    }
    require(off==dds.size(),"OH-6 atlas length");
}
// Первый видимый треугольник при взгляде вдоль отрицательной полуоси.
// Для X координаты луча задаются в YZ, для Z — в XY.
pair<double,int> firstSurface(const Part& p,int axis,double x,double y) {
    int i=(axis+1)%3,j=(axis+2)%3;
    pair<double,int> hit={-1e9,-1};
    for(size_t k=0;k<p.faces.size();++k) {
        auto f=p.faces[k];
        auto a=unpack(p.p[f[0]]),b=unpack(p.p[f[1]])-a,c=unpack(p.p[f[2]])-a;
        double det=b[i]*c[j]-b[j]*c[i];
        if(det<=1e-10)continue;
        double u=((x-a[i])*c[j]-(y-a[j])*c[i])/det;
        double v=((y-a[j])*b[i]-(x-a[i])*b[j])/det;
        if(u< -1e-7 || v< -1e-7 || u+v>1.0000001)continue;
        double depth=a[axis]+u*b[axis]+v*c[axis];
        if(depth>hit.first)hit={depth,p.material[k]};
    }
    return hit;
}
void checkWindshield(const Part& p,const string& model) {
    for(double y:{-.51,-.36,-.21,-.08,.08,.21,.36,.51})for(double z:{-.451,-.427,-.403,-.379}) {
        auto [front,material]=firstSurface(p,0,y,z);
        bool opaque=material==0;
        // В 12 мм от оси видна перемычка, в 36 мм с обеих сторон уже стекло.
        bool frame=abs(z+.415)<.026;
        require(front>1.3 && opaque==frame,model+" windshield profile at "+to_string(y)+"/"+to_string(z));
    }
}
void checkAircraft(const fs::path& root,const string& model,const string& armament,
                   Sheet& mounts,Sheet& joints,Sheet& guns) {
    auto b=read(root/"models/vehicles"/(model+".mld"));
    auto box=read(root/"scripts/lboxes/models/vehicles"/(model+".lbox"));
    if(model.rfind("wto_",0)==0) {
        istringstream rows(box);
        for(string row;getline(rows,row);)
            require(count(row.begin(),row.end(),'\t')==8,model+" incomplete LBOX record");
    }
    map<U,string> path;
    map<string,U> frames;
    for(U pos=get(b,44)+8;b.compare(pos,8,"FRAMSTRF")==0;pos+=92) {
        U parent=get(b,pos+12),name=get(b,pos+8);
        auto end=b.find('\0',name);
        require(end!=string::npos,model+" frame name");
        string prefix=parent==0xffffffff?"":path.at(parent)+".";
        path[pos]=prefix+b.substr(name,end-name);
        require(frames.emplace(path[pos],pos).second,model+" duplicate "+path[pos]);
    }
    if(model=="wto_kiowa_m249" || model=="wto_kiowa_sdmr") {
        Vehicle body(b);
        auto mats=read(root/"materials/models/vehicles"/(model+".mats"));
        require(body.materialCount==5 && b.find("people\\us_tank_crew.tga")!=string::npos &&
                mats.find("Texture = people/us_tank_crew")!=string::npos,model+" crew material");
        size_t gunnerFaces=0;
        for(auto& part:body.parts)
            gunnerFaces+=count(part.material.begin(),part.material.end(),4);
        require(gunnerFaces==1224,model+" stock gunner");
    }
    // Смена неподвижных лопастей на диск не должна сдвигать втулку.
    if(model.rfind("wto_oh6_",0)==0) {
        auto mats=read(root/"materials/models/vehicles"/(model+".mats"));
        require(b.find("people\\us_tank_crew.tga")!=string::npos &&
                mats.find("Texture = people/us_tank_crew")!=string::npos &&
                fs::exists(root/"textures/people/us_tank_crew.dds"),model+" crew material");
        size_t crewFaces=0;
        Vehicle body(b);
        checkWindshield(body.at("korpus"),model);
        for(auto& part:body.parts)if(part.name=="korpus")
            crewFaces+=count(part.material.begin(),part.material.end(),2);
        require(crewFaces==1224+1188,model+" two stock pilots");
        for(string name:{"blade01","blade02"}) {
            auto rotor=frames.at("korpus."+name);
            auto parked=frames.at("korpus.land_"+name);
            require(b.compare(rotor+64,12,b,parked+64,12)==0,model+" rotor center "+name);
            auto channel=get(b,60);
            for(U clip=0;clip<get(b,channel+4);++clip) {
                auto tracks=get(b,channel+24+20*clip);
                int matched=0;
                for(U k=0;k<get(b,tracks+4);++k) {
                    auto track=tracks+8+k*36;
                    string node=b.c_str()+get(b,track+8);
                    if(node!=name && node!="land_"+name)continue;
                    ++matched;
                    auto keys=get(b,track+16);
                    require(get(b,keys+4)>0,model+" no rotor keys");
                    for(U j=0;j<get(b,keys+4);++j)
                        require(b.compare(rotor+64,12,b,keys+8+j*12,12)==0,model+" displaced "+node);
                }
                require(matched==2,model+" missing rotor channel "+name);
            }
        }
    }
    for(auto& m:items(armament)) {
        for(auto& point:items(mounts(m,4)))
            require(box.find("\n"+point+"\tsight\t")!=string::npos,model+" missing "+point);
        if(m.find("wto_")!=0) continue;
        auto axes=items(mounts(m,3));
        bool fixed=m=="wto_oh6_left"||m=="wto_oh6_right";
        require(axes.size()==2 && guns(mounts(m,2),19)==(fixed?"approach":"move"),model+" "+m+" shot mode");
        auto h=axes[0],v=axes[1];
        auto yaw=joints(h,3),pitch=joints(v,3);
        require(joints(h,2)=="z" && joints(v,2)=="y" &&
                yaw.find("korpus.")==0 && pitch.find(yaw+".")==0 &&
                frames.count(yaw) && frames.count(pitch) &&
                mounts(m,4)==pitch+".sight01",model+" "+m+" aiming frames");
        // У снайпера нулевая ориентация направлена вправо. Проверяем сектор относительно носа.
        auto f=frames.at(yaw);
        auto offset=atan2(double(get<float>(b,f+20)),double(get<float>(b,f+16)))*180/acos(-1.);
        require(abs(offset-(m=="wto_kiowa_sdmr"?-90.:0.))<.01,model+" rest orientation");
        auto origin=box.find("\n"+mounts(m,4)+"\tsight\tpyramid\t");
        require(origin!=string::npos,model+" sight");
        istringstream line(box.substr(origin+1));
        string part,type,shape;
        double x,y,z,qx,qy,qz,qw;
        require(bool(line>>part>>type>>shape>>x>>y>>z>>qx>>qy>>qz>>qw) &&
                abs(atan2(qz,qw)*360/acos(-1.)-offset)<.01,model+" sight orientation");
        double lo=offset+stod(joints(h,4)),hi=offset+stod(joints(h,5));
        if(fixed) {
            require(lo==0 && hi==0 && stod(joints(v,4))==0 && stod(joints(v,5))==0 &&
                    qx==0 && qy==0 && qz==0 && qw==1 && x>0 &&
                    (m=="wto_oh6_left"?y>0:y<0),model+" M134 forward alignment");
            continue;
        }
        double inward=m=="wto_kiowa_sdmr"?10.:15.;
        require(lo<=-90.+.01 && hi>=inward-.01 &&
                stod(joints(v,4))<=-90 && stod(joints(v,5))>=20 &&
                stod(joints(h,7))>0 && stod(joints(v,7))>0,model+" "+m+" firing arc");
    }
}

void checkBtr60(const fs::path& root,Sheet& mounts,Sheet& joints) {
    string gun="wto_btr60_gun",yaw="wto_btr60_hor";
    require(mounts(gun,3)==yaw+",btr70_machine_gun_ver" && joints(yaw,2)=="z" &&
            joints(yaw,3)=="korpus.bashnya" && joints(yaw,4)=="-90" && joints(yaw,5)=="90",
            "BTR-60 front arc");
    for(int col:{6,7,8})require(joints(yaw,col)==joints("btr70_machine_gun_hor",col),"BTR-60 slew");
    require(joints("btr70_machine_gun_hor",4)=="-180" && joints("btr70_machine_gun_hor",5)=="180",
            "BTR-70 full arc");
    auto box=read(root/"scripts/lboxes/models/vehicles/car_btr60.lbox");
    auto marker=[&](int col,string kind) {
        auto key=mounts(gun,col);
        istringstream row(box.substr(find(box,key+"\t")));
        string name,type,shape;
        Point q{};
        require(bool(row>>name>>type>>shape>>q[0]>>q[1]>>q[2]) && type==kind,key);
        return q;
    };
    auto man=marker(5,"man"),sight=marker(4,"sight");
    Vehicle model(read(root/"models/vehicles/car_btr60.mld"));
    auto& b=model.src;
    map<string,U> nodes;
    for(U f=get(b,44)+8;b.compare(f,8,"FRAMSTRF")==0;f+=92)nodes[model.labelAt(f+8)]=f;
    // На месте стрелка лучи должны пройти сквозь крышу и встретить дно проёма.
    const auto& hull=model.at("korpus");
    for(double dx:{-.21,0.,.21})for(double dy:{-.21,0.,.21}) {
        auto [floor,material]=firstSurface(hull,2,man[0]+dx,man[1]+dy);
        require(material>=0 && floor>1.0 && floor<1.6,"BTR-60 blocked hatch or missing interior");
    }
    for(double side:{-1.,1.})
        require(firstSurface(hull,2,man[0],man[1]+side*.36).first>2.043,"BTR-60 hatch rim");
    // Крышка закреплена на корпусе позади стрелка, и её дальний край выше петель.
    auto nearHinge=firstSurface(hull,2,.29,.08).first;
    auto farEdge=firstSurface(hull,2,-.18,.08).first;
    require(nearHinge>2.08 && farEdge>nearHinge+.10,"BTR-60 open hatch lid");
    auto yawNode=nodes.at("bashnya"),pitchNode=nodes.at("turret01");
    require(get(b,yawNode+12)==nodes.at("korpus") && get(b,pitchNode+12)==yawNode,"BTR-60 joint chain");
    auto pivot=unpack(get<V>(b,yawNode+64)),arm=unpack(get<V>(b,pitchNode+64));
    require(hypot(pivot[0]-man[0],pivot[1]-man[1])<.001,"BTR-60 gunner orbits the hatch");
    require(norm(pivot+arm-Point{1.413,0,2.232})<.001 && norm(sight-Point{2.096,0,2.265})<.001,
            "BTR-60 pitch axis or muzzle shifted");
}

void checkVehicles(fs::path root) {
    auto species=root/"scripts/species",locale=root/"locale";
    Sheet cars(species/"cars.xml"),tanks(species/"tanks.xml"),air(species/"helicopters.xml"),
          mounts(species/"gun_mounts.xml"),guns(species/"guns.xml"),ammo(species/"ammunition.xml"),
          joints(species/"joints.xml"),squads(species/"squads.xml"),modules(species/"modules.xml"),
          carNames(locale/"cars.xml"),tankNames(locale/"tanks.xml"),airNames(locale/"helicopters.xml"),
          ammoNames(locale/"ammunition.xml"),missiles(species/"missiles.xml");
    Sheet humans(species/"humans.xml"),squadNames(locale/"squads.xml");
    for(string crew:{"us_tank_crew_01","saudi_tank_crew_01","ar_tank_crew_01"}) {
        squadNames(crew,3);
        for(int col=2;col<=5;col++) humans(squads(crew,col),13);
        for(int col=6;col<=13;col++) require(squads.rows.at(crew)[col].empty(),crew+" extra member");
    }
    for(string id:{"tank_abrams_base","tank_abrams_guidsys","tank_abrams_arm","tank_abrams_muss"}) {
        auto slots=items(tanks(id,38)),stock=items(tanks(id,39));
        require(tanks(id,46)=="us_tank_crew_01",id+" crew");
        auto hatches=tanks(id,69);
        for(string slot:{"1","2"}) {
            string mount="abrams_machine_gun_"+slot;
            require(count(slots.begin(),slots.end(),mount)==1,id+" "+mount);
            auto gun=mounts(mount,2);
            require(gun==(slot=="1"?"mg_browning_m2":"mg_m240"),mount+" weapon");
            require(count(stock.begin(),stock.end(),items(guns(gun,18)).at(0)),id+" "+gun+" ammo");
            for(string action:{"open","close"})
                require(hatches.find("_hatch0"+slot+"_"+action+".mld")!=string::npos,id+" hatch "+slot);
            for(auto& joint:items(mounts(mount,3)))
                require(stod(joints(joint,4))<=0 && stod(joints(joint,5))>=0,joint+" forward fire");
        }
    }
    for(int col:{4,5})
        require(mounts("abrams_machine_gun_1",col)!=mounts("abrams_machine_gun_2",col),"Abrams shared gunner or muzzle");
    for(string gun:{"mg_sgmt","mg_m60","mg_l7a2","cg_l94a1","mg_m240","mg_pkt"})
        require(guns(gun,10)!=guns("mg_browning_m2",10),gun+" uses M2 sound");
    require(cars("car_scud",38)=="scud_gun" && cars("car_scud",39)=="wto_scud_he:1" &&
            mounts("scud_gun",2)=="rl_scud" && mounts("scud_gun",3)=="scud_gun_hor,scud_gun_ver" &&
            mounts("scud_gun",4)=="korpus.bashnya.turret01.sight01","SCUD mount");
    for(string axis:{"hor","ver"}) {
        string id="scud_gun_"+axis;
        bool hor=axis=="hor";
        require(joints(id,2)==(hor?"z":"y") && joints(id,3)==(hor?"korpus":"korpus.bashnya") &&
                joints(id,4)=="0" && joints(id,5)==(hor?"0":"90"),id);
    }
    require(guns("rl_scud",5)=="1" && guns("rl_scud",18)=="wto_scud_he:1","SCUD salvo");
    require(ammo("wto_scud_he",14)=="1800" && ammo("wto_scud_he",21)=="high_parabola" &&
            ammo("wto_scud_he",22)=="rocket" && ammo("wto_scud_he",23)=="wto_scud_rocket" &&
            ammo("wto_scud_he",24)==R"(models\vehicles\ammo\wto_scud.mld)","SCUD ammunition");
    missiles("wto_scud_rocket",4);
    carNames("car_scud",2);
    ammoNames("wto_scud_he",2);
    ammoNames("wto_scud_he",3);
    set<string> checked;
    auto vehicle=[&](string id,int seats,string model="") {
        bool heli=id.find("vertolet_")==0,car=id.find("car_")==0;
        auto& table=heli?air:car?cars:tanks;
        auto& names=heli?airNames:car?carNames:tankNames;
        require(checked.insert(id).second,id);
        names(id,2); names(id,3);
        require(stoi(table(id,heli?11:car?28:27))==seats,id+" seats");
        require(stoi(table(id,heli?37:car?33:31))>0,id+" cost");
        if(model.empty()) model=id;
        require(table(id,heli?43:48)=="models/vehicles/"+model+".mld",id+" mesh");
        if(heli && model.find("wto_")==0) checkAircraft(root,model,table(id,33),mounts,joints,guns);
        string crew=table(id,heli?41:46);
        if(id=="tank_us_leclerc") {
            require(crew=="us_tank_crew_01" && table(id,41)=="usa.tank",id+" allied crew");
            require(names(id,2)=="«Леклерк» (союз.)",id+" allied name");
        } else {
            require(crew==(heli?"us_heli_crew_01":id.find("tank_us_")==0?"saudi_tank_crew_01":"us_btr_crew_01"),id+" crew");
        }
        squads(crew,2);
        auto classes=items(squads(crew,15));
        auto driving=table(id,heli?40:45);
        require(find(classes.begin(),classes.end(),driving)!=classes.end(),id+" driving class "+driving);
        for(auto& module:items(table(id,heli?38:40))) modules(module,2);
        auto stock=items(table(id,heli?34:39));
        set<string> usable;
        for(auto& mount:items(table(id,heli?33:38))) {
            mounts(mount,4);
            for(auto& joint:items(mounts(mount,3))) joints(joint,2);
            auto gun=mounts(mount,2);
            bool loaded=false;
            for(auto& a:items(guns(gun,18))) {
                usable.insert(a);
                if(find(stock.begin(),stock.end(),a)!=stock.end()) loaded=true;
            }
            require(loaded,id+" unloaded "+gun);
        }
        for(auto& a:stock) {
            ammo(a,3);
            require(usable.count(a),id+" unused "+a);
        }
    };
    for(string name:{"challenger2","leclerc","warrior"}) {
        auto id="tank_us_"+name;
        vehicle(id,name=="warrior"?7:0,"tank_"+name);
        for(int col:{2,5,31,38,39,40,45,48})
            require(tanks(id,col)==tanks("tank_"+name,col),id+" donor "+to_string(col));
    }
    vehicle("car_btr60",8);
    vehicle("car_condor",8);
    require(cars("car_condor",38)=="wto_condor_left,wto_condor_right" &&
        mounts("wto_condor_left",2)=="mg_m240" && mounts("wto_condor_right",2)=="mg_m240" &&
        mounts("wto_condor_left",4)=="korpus.bashnya.turret01.sight01" &&
        mounts("wto_condor_right",4)=="korpus.bashnya.turret02.sight01","Condor mounts");
    checkBtr60(root,mounts,joints);
    require(cars("car_btr60",38)=="wto_btr60_gun" && mounts("wto_btr60_gun",2)=="wto_mg_sgmb"
        && guns("wto_mg_sgmb",18)=="ammo_762x54:1200" && cars("car_btr60",39)==guns("wto_mg_sgmb",18)
        && mounts("wto_btr60_gun",5)==mounts("toyota_machine_gun",5),"BTR-60");
    vehicle("car_landrover110",4);
    require(cars("car_landrover110",45)=="vehicle" && cars("car_landrover110",41)=="military.usa",
            "Land Rover crew assignment");
    for(int col:{26,34})
        require(cars("car_landrover110",col)==cars("car_hummer_m240",col) &&
                stoi(cars("car_landrover110",col))>0,"Land Rover fuel/spares");
    vehicle("car_hummer_woodland",6);
    require(cars("car_hummer_woodland",30)=="600" && cars("car_hummer_woodland",38)==cars("car_hummer_m240",38),"Woodland");
    for(string suffix:{"","_arm","_arm2"}) {
        vehicle("car_hummer_m134"+suffix,3);
        vehicle("tank_m113_m134"+suffix,11);
        require(items(cars("car_hummer_m134"+suffix,38)).front()=="wto_hummer_m134","HMMWV"+suffix);
        require(items(tanks("tank_m113_m134"+suffix,38)).front()=="wto_m113_m134","M113"+suffix);
    }
    for(string m:{"wto_hummer_m134","wto_m113_m134"})
        require(mounts(m,2)=="wto_mg_m134",m);
    for(string m:{"wto_oh6_left","wto_oh6_right"})
        require(mounts(m,2)=="wto_air_m134",m);
    for(auto [col,scale]:map<int,double>{{3,.5},{13,1/.85}})
        require(abs(stod(guns("wto_mg_m134",col))-scale*stod(guns("mg_m240",col)))<1e-6,"M134");
    Sheet xp(species/"exp_levels.xml");
    for(int col=2;col<=7;col++){
        auto a=xp(guns("mg_m240",4),col),b=xp(guns("wto_mg_m134",4),col);
        require(abs(stod(a)-2*stod(b))<1e-6 &&
                abs(stod(a.substr(a.find('-')+1))-2*stod(b.substr(b.find('-')+1)))<1e-6,
                "M134 burst period");
    }
    for(string mode:{"base","nurs","ptur","stinger"}) {
        auto id="vertolet_apache_longbow_"+mode;
        vehicle(id,0);
        require(abs(stod(air(id,23))-1.15*stod(air("vertolet_apache_"+mode,23)))<1e-6,id+" vision");
        for(auto& a:items(air(id,34))) if(a!="light_flare") {
            require(a.find("wto_lb_")==0 && abs(stod(ammo(a,14))-1.15*stod(ammo(a.substr(7),14)))<1e-6,id+" "+a);
            for(int col=2;col<=5;col++)
                require(ammoNames(a,col)==ammoNames(a.substr(7),col),a+" stock text");
        }
    }
    for(auto [id,donor]:map<string,string>{{"wto_air_m134","wto_mg_m134"},{"wto_air_m40","gl_mk19"},
            {"wto_mg_sgmb","mg_sgmt"}}) {
        for(int col:{3,4,5,10,11,13,16,19,20}) {
            if(id=="wto_air_m134" && (col==5 || col==19))continue;
            auto source=id=="wto_mg_sgmb" && col==10?"wto_blackhawk_m60":donor;
            require(guns(id,col)==guns(source,col),id+" donor");
        }
        if(id=="wto_air_m134")require(guns(id,5)=="15-24" && guns(id,18)=="wto_air_762:2000",id+" burst");
        xp(guns(id,4),2);
    }
    for(auto [id,donor]:map<string,string>{{"wto_air_762","ammo_762x51"},
            {"wto_air_40mm","ammo_40mm"}}) {
        for(int col:{4,10,22,43,44,45,46,47,48})
            require(ammo(id,col)==ammo(donor,col),id+" damage/recharge");
        for(int col:{2,3,4,5}) {
            auto text=ammoNames(id,col);
            if(id=="wto_air_762")require(text==ammoNames(donor,col),id+" stock text");
        }
        if(id!="wto_air_40mm") {
            xp(ammo(id,4),2);
            auto range=ammo("missile_hydra70",14);
            require(ammo(id,13)=="5" && ammo(id,14)==range && ammo(id,21)=="line",id+" range");
        }
    }
    // Прежний ID остаётся для сохранений. У нового борта и его оружия общий запас с Mk 19.
    const string grenades=guns("gl_mk19",18);
    require(grenades=="ammo_40mm:400" && guns("wto_air_m40",18)==grenades &&
            air("vertolet_huey_m40",34)==grenades+",light_flare:60" &&
            cars("car_hummer_40mm",39)==grenades+",heavy_sg:16" &&
            tanks("tank_m113_40mm_base",39)==grenades+",heavy_sg:8","M40 shared ammunition");
    for(string id:{"kiowa_sdmr","kiowa_m249","oh6_mg","oh6_nurs","huey_m40","huey_m61"}) {
        auto heli="vertolet_"+id;
        bool kiowa=id.rfind("kiowa_",0)==0;
        set<string> valid;
        for(auto& a:items(air(heli,34))) {
            if(a=="light_flare" || a=="missile_hydra70") continue;
            if(kiowa)require(a=="ammo_556",id+" stock ammunition");
            else require(stod(ammo(a,13))<=10 && stod(ammo(a,14))>=120,id+" range "+a);
            istringstream classes(ammo(a,3));
            for(string target;getline(classes,target,',');) valid.insert(target.substr(target.find(':')+1));
        }
        for(auto& target:items(air(heli,31))) require(valid.count(target),id+" unsupported "+target);
        require((kiowa || valid.count("ground")) && valid.count("infantry"),id+" ground targets");
    }
    require(air("vertolet_kiowa_sdmr",33)=="wto_kiowa_sdmr" &&
            air("vertolet_kiowa_sdmr",34)=="ammo_556:240" &&
            guns("wto_air_sdmr",18)=="ammo_556:240","SDM-R only");
    require(air("vertolet_kiowa_m249",34)=="ammo_556:1000,light_flare:60" &&
            guns("wto_air_m249",18)==guns("inf_minimi_optics",18),"M249 ammunition");
    require(airNames("vertolet_kiowa_sdmr",2)==u8"«Кайова Уорриор» (снайп.)" &&
            airNames("vertolet_kiowa_m249",2)==u8"«Кайова Уорриор» (пулемет)" &&
            airNames("vertolet_huey_m61",2)==u8"«Хьюи» (автопушка)" &&
            airNames("vertolet_huey_m40",2)==u8"«Хьюи» (гранатомет)","helicopter display names");
    for(string mode:{"sdmr","m249"}) {
        vehicle("vertolet_kiowa_"+mode,2,"wto_kiowa_"+mode);
        auto gun=mounts("wto_kiowa_"+mode,2);
        require(guns(gun,19)==guns("mg_m60",19),"Kiowa shot mode");
        for(int col:{3,4,5,10,11,13,14,20})
            require(guns(gun,col)==guns(mode=="sdmr"?"inf_m16lcu":"inf_minimi_optics",col),gun);
    }
    vehicle("vertolet_huey_m61",14,"wto_uh1h_m61");
    vehicle("vertolet_huey_m40",14,"wto_uh1h_m40");
    require(mounts("wto_huey_m61",2)==mounts("m163_machine_gun",2) &&
            mounts("wto_huey_m40",2)=="wto_air_m40","Huey");
    auto blackhawk=mounts("black_hawk_machine_gun",2);
    require(blackhawk=="wto_blackhawk_m60" && guns(blackhawk,10)==guns("mg_m240",10) &&
            guns(blackhawk,10)=="tank_gun/cal_762x54","Black Hawk 7.62 sound");
    for(int col=3;col<=20;++col)if(col!=10)
        require(guns.rows.at(blackhawk)[col]==guns.rows.at("mg_m60")[col],"Black Hawk M60 settings");
    for(string variant:{"base","base_script","grenade","ptur","nurs"})
        require(air("vertolet_blackhawk_"+variant,33).find("black_hawk_machine_gun,")==0,variant+" M60");
    require(airNames("vertolet_oh6_base",2)=="OH-6" &&
            airNames("vertolet_oh6_mg",2)==u8"OH-6 (пулемет)" &&
            airNames("vertolet_oh6_nurs",2)==u8"OH-6 (пулемет, НУРС)","OH-6 display names");
    checkOH6Mask(root);
    vehicle("vertolet_oh6_base",4,"wto_oh6_transport");
    vehicle("vertolet_oh6_mg",0,"wto_oh6_mg");
    vehicle("vertolet_oh6_nurs",0,"wto_oh6_attack");
    require(air("vertolet_oh6_mg",33)=="wto_oh6_left,wto_oh6_right,kiowa_flare" &&
            air("vertolet_oh6_nurs",33)=="wto_oh6_left,wto_oh6_right,kiowa_nurs,kiowa_flare" &&
            mounts("wto_oh6_left",4)!=mounts("wto_oh6_right",4),"OH-6");
    cout<<"Vehicle tables OK: "<<checked.size()<<" vehicles + SCUD\n";
}
}

int main(int argc,char** argv) try {
    checkVehicles(argc>1?argv[1]:"basis");
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
