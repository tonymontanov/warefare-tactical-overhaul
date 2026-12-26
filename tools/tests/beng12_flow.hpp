#pragma once
// Модель условий и счётчиков. Перемещения, урон и высадка задаются тестом.
struct Mission {
    int time=0;
    vector<int> since;
    // Игра запоминает каждое выполненное c_variableOperations, пока триггер
    // не выключен. Проверка местоположения и посадки остаётся текущей.
    vector<set<Command>> latched;
    map<string,int> values, fired;
    set<string> killed;
    map<string,string> position, mounted, owners;
    List effects;
    Mission():latched(rules.size()){
        for(auto& r:rules)since.push_back(r.initial?0:-1);
    }
    void require(bool condition,string detail){
        if(!condition)throw runtime_error(to_string(time)+"s, P"+to_string(values["phase"])+": "+detail);
    }
    bool test(const Command& c,int elapsed){
        auto& op=c[0];
        if(op=="c_triggerTimeOut")return elapsed>=stoi(c[1]);
        if(op=="c_variableOperations"){
            int x=values[c[1]],v=stoi(c[3]);
            if(c[2]=="equal")return x==v;
            if(c[2]=="less")return x<v;
            if(c[2]=="greater")return x>v;
        }
        if(op=="c_unitLoadToTransport")return mounted[c[1]]==c[2];
        if(op=="c_unitTeam")return (owners[c[1]]==c[2])==(c[3]=="normal");
        if(op=="c_killedUnit"||op=="c_killedUnitGroup")return (killed.count(c[1])>0)==(c[2]=="normal");
        if(op=="c_unitInZone"||op=="c_teamInZone"||op=="c_groupInZone"){
            const auto& p=position[c[2]];
            bool here=p==c[1]||(c[1]==zone("town")&&!p.empty())
                ||(c[1]==zone("villa")&&(p==zone("inside")||p==zone("meet")));
            return (here&&!killed.count(c[2]))==(c[3]=="normal");
        }
        throw runtime_error(op);
    }
    void apply(Command c){
        if(c[0]=="a_setVariable"){
            int n=stoi(c[3]);
            if(c[2]=="set")values[c[1]]=n;
            else values[c[1]]+=c[2]=="increase"?n:-n;
        }else if(c[0]=="a_switchTriggerState"){
            int i=ids.at(c[2])-100;
            since.at(i)=c[1]=="activate"?time:-1;
            latched.at(i).clear();
        }else effects.push_back(c);
    }
    void step(int seconds=0){
        time+=seconds;
        for(int pass=0;pass<15;++pass){
            bool changed=false;
            for(size_t i=0;i<rules.size();++i){
                if(since[i]<0)continue;
                auto& r=rules[i];
                bool ready=true;
                for(auto& c:r.conditions){
                    if(c[0]=="c_variableOperations"){
                        if(test(c,time-since[i]))latched[i].insert(c);
                        if(!latched[i].count(c))ready=false;
                    }else if(!test(c,time-since[i]))ready=false;
                }
                if(!ready)continue;
                latched[i].clear();
                ++fired[r.name];
                if(!r.repeat)since[i]=-1;
                for(auto& c:r.actions)apply(c);
                changed=true;
            }
            if(!changed)return;
        }
        throw runtime_error("loop at "+to_string(time));
    }
    void place(string who,string where){position[unit(who)]=zone(where);}
    void lost(string who){killed.insert(unit(who));}
    int hits(Command cmd){return int(count(effects.begin(),effects.end(),cmd));}
};
void testDefenseOrders(){
    for(int i=1;i<=4;i++){
        string n=to_string(i),car="truck"+n,id=unit(car);
        auto& actions=getRule("column").actions;
        auto at=actions.begin();
        for(auto& expected:List{
            spawn(car,"car",i==1||i==4?gun:"car_toyota_track","convoy"+n),
            {"a_changeUnitTeam","civilian",id},
            {"a_setUnitPatrolZones",id,"bg12_escort1,bg12_escort2,bg12_escort3,bg12_escort4,bg12_end"},
            {"a_changeUnitAiType","escort",id}}){
            at=find(at,actions.end(),expected);
            if(at==actions.end())throw runtime_error("Wrong escort configuration "+car);
            ++at;
        }
        auto a=beng::areas.at("CONVOY"+n),b=beng::areas.at("HALT"+n);
        if(a.x-b.x!=198||a.x!=670+i*15||abs(a.y-b.y)>3)
            throw runtime_error("Incorrect escort spacing "+car);
        if(getRule("depart"+n).actions.back()!=moveTo(car,"halt"+n))
            throw runtime_error("Incorrect assembly point "+car);
    }
    for(auto& rule:rules){
        for(const auto& cmd:rule.actions){
            if(cmd==hide("home")&&rule.name!="win"&&rule.name!="fail")
                throw runtime_error("headquarters flag removed early");
        }
    }
}
void clearVilla(Mission& m){
    m.require(m.fired["contact"]==1&&!m.fired["retreat"],"contact before search");
    m.step(1);m.step(1);
    m.require(m.fired["ambush"]&&m.fired["outposts"]&&m.hits(mark("garden"))==1,"search and roadblocks");
    for(int w=1;w<=2;++w){
        string key="raid"+to_string(w);
        m.require(m.fired[key]==1&&!m.fired["retreat"],"wave before evacuation");
        for(int i=0;i<w+2;++i){
            string id=key+"_"+to_string(i);
            if(i)m.step(3);
            m.require(m.fired[id]==1&&m.hits({"a_moveGroupToZone",unit(id),zone("c3")})==1,"approach from center");
            m.place(id,"c3");m.step();
            m.require(m.fired[id+"_in"]&&!m.fired["retreat"],"gate crossed");
            if(i==w+1){
                auto stalled=m;
                stalled.place(id,"villa");stalled.step(100);
                stalled.require(!stalled.fired[key+"_end"],"no survivors left inside");
                stalled.place(id,"raid2");stalled.step();
                stalled.require(stalled.fired[key+"_end"]==1,"attackers retreated");
            }
            m.lost(id);m.step();
        }
        m.require(m.fired[key+"_end"]==1,"all routed");
        if(w==1){
            m.step(41);m.require(!m.fired["raid2"]&&!m.fired["retreat"],"no early relief");
            m.step(1);
        }
    }
    m.require(m.fired["retreat"]==1&&m.hits(hide("garden"))==1&&m.hits(mark("home"))==1,"evacuation after search");
}
void testRoutes(){
    auto count=[](string key,string prototype){
        int n=0;
        for(auto& c:getRule(key).actions)if(c[0]=="a_spawnUnitToZone"&&c[3]==prototype)++n;
        return n;
    };
    if(count("pickets",rifles)!=5||count("pickets",gun)!=1||count("pickets",rpg)||
       count("outposts","ar_infantry_small_01")!=2||count("outposts",rpg)||count("outposts",gun)||
       count("ambush",rpg)!=3||count("ambush",gun)!=3)
        throw runtime_error("Wrong roadblock strength");
}
void testMission(){
    testRoutes();
    testDefenseOrders();
    Mission m;
    for(string who:{"a","b1"})m.place(who,"base");
    m.place("m","villa");m.step();m.step(2);
    m.require(!m.fired["road"],"before departure");
    auto fatal=m;fatal.lost("a");fatal.lost("b1");fatal.step();
    fatal.require(fatal.fired["fail"]&&!fatal.fired["road"],"defeat at start");
    auto byCar=m;
    byCar.place("a","turn");byCar.step();byCar.step(1);
    byCar.place("a","base");byCar.step();byCar.step(4);
    byCar.require(!byCar.fired["road"],"short pedestrian exit");
    byCar.position[unit("a")]="";byCar.owners[unit("v1")]="usa";
    byCar.place("v1","base");byCar.step();byCar.step(1);
    byCar.mounted[unit("a")]=unit("v1");byCar.step();byCar.step(15);
    byCar.require(!byCar.fired["road"],"boarding at base");
    byCar.place("v1","turn");byCar.step();
    byCar.require(byCar.fired["road"]==1,"driving out");
    byCar.place("v1","villa");byCar.step();
    byCar.place("a","inside");byCar.step();
    byCar.require(!byCar.fired["contact"],"boarding lock");
    byCar.mounted.clear();byCar.step(1);byCar.step(1);clearVilla(byCar);
    byCar.require(byCar.fired["retreat"]&&!byCar.fired["departure"],"entered C");
    byCar.position[unit("m")]="";byCar.place("v9","villa");byCar.owners[unit("v9")]="usa";byCar.step();
    byCar.mounted[unit("m")]=unit("v9");byCar.step();byCar.step(8);
    byCar.require(!byCar.fired["departure"],"seating at villa");
    byCar.place("v9","west");byCar.step();byCar.place("v9","base");byCar.step();
    byCar.require(byCar.fired["home_all"],"return in new car");
    m.place("a","turn");m.step();m.step(3);
    m.require(m.hits({"a_showDialog",unit("road")})==1,"route");
    m.position["usa"]=zone("base");m.step();
    m.require(!m.fired["houses_road_center"],"central force activated at HQ");
    m.position["usa"]=zone("center");m.step();
    m.require(m.fired["center"]==1&&m.fired["houses_road_center"]==1,"foreign fighters");
    m.position["usa"]=zone("approach");m.place("a","villa");m.step();
    m.place("v1","meet");m.step(1);
    m.require(!m.fired["contact"]&&m.fired["fire"],"empty truck");
    m.place("a","meet");m.step();
    m.require(!m.fired["contact"],"passing C on foot");
    m.place("a","inside");m.step();
    m.require(m.hits(take("m"))==1&&m.values["phase"]==3,"contact");
    m.place("a","villa");clearVilla(m);
    auto east=m;
    east.position["usa"]=zone("bypass");east.step();
    east.require(!east.fired["bypass"],"no warning before leaving");
    east.place("a","bypass");east.step();east.step(3);east.step(2);
    east.require(east.hits({"a_showDialog",unit("bypass")})==1,"one warning on east road");
    east.position["usa"]=zone("hills");east.step();
    east.require(east.fired["houses_contact_hills"]==1,"east road defended");
    m.position["usa"]=zone("west1");m.step();
    m.require(!m.fired["bypass"]&&!m.fired["houses_contact_hills"],"west road clear of eastern positions");
    m.require(m.fired["retreat"]&&!m.fired["departure"],"still at villa");
    int arrows=0;
    for(const auto& [key,area]:beng::areas)if(key.find("GUIDE")==0){
        auto id=beng::areaName(key);
        m.require(m.hits({"a_setZonesCapture",id,"player"})==1&&
                  m.hits({"a_switchZoneState","activate",id})==1&&
                  m.hits({"a_switchZoneState","deactivate",id})==1,"route "+id);
        ++arrows;
    }
    m.require(arrows>=14&&arrows<=20,"route arrows");
    m.place("a","west");m.step();m.step(3);m.step(1);
    m.require(m.fired["ambush"]&&!m.fired["home_all"],"squad left at base");
    m.place("a","base");m.step();
    auto blocked=m;blocked.step(30);blocked.step(40);
    blocked.require(blocked.hits(take("d"))==1&&blocked.fired["night1"],"blocked gate");
    auto unlucky=m;unlucky.lost("d");unlucky.step();unlucky.step(40);
    unlucky.require(!unlucky.hits(take("d"))&&unlucky.fired["night1"],"snipers killed at gate");
    m.place("d","gate");m.step();
    m.require(m.hits(take("d"))==1,"sniper transfer");
    auto battle=m;
    fatal=m;
    for(string s:{"a","b1","m"})fatal.lost(s);
    fatal.step();fatal.require(!fatal.fired["fail"],"Delta still alive");
    fatal.lost("d");fatal.step();fatal.require(fatal.fired["fail"],"last defender fell");
    // Даже при мгновенном разгроме каждого эшелона последний штурм и
    // шесть миномётных расчётов должны начать бой одновременно.
    for(int stage=1;stage<=3;stage++){
        string key="night"+to_string(stage);
        m.step(stage==1?40:stage==2?25:15);
        m.require(m.fired[key]==1&&m.fired[key+"_0"]==1,key+" first line");
        if(stage==3){
            m.require(m.fired["mortar"]==1,"simultaneous barrage");
            int guns=0;
            for(auto& c:m.effects)if(c[0]=="a_attackZone"&&c[1].find(unit("mortar"))==0)++guns;
            m.require(guns==6,"six mortar targets");
        }
        int squads=0,grenadiers=0;
        for(int batch=0;batch<10;batch++){
            if(batch){
                m.step(19);
                m.require(!m.fired[key+"_"+to_string(batch)],"echelon interval");
                if(stage==3&&batch==6)m.require(!m.fired["cease"],"119 s barrage");
                m.step(1);
            }
            if(stage==3&&batch==6){
                m.require(m.fired["cease"]==1,"120 s barrage");
                for(int n=1;n<=6;n++){
                    string mortar="mortar"+to_string(n);
                    m.require(m.hits(moveTo(mortar,"fallback"))==1&&
                        m.hits({"a_setUnitAmmoQuantity",unit(mortar),"0"})==1,"mortars withdraw");
                }
            }
            for(int front=0;front<(stage==1?1:2);front++){
                string prefix="w"+to_string(stage)+"_"+to_string(front)+"_"+to_string(batch)+"_";
                set<string> origins,targets;
                for(int lane=0;lane<3;++lane){
                    string who=prefix+to_string(lane);
                    if(!ids.count(who))continue;
                    const auto& orders=getRule(who).actions;
                    for(auto& c:orders){
                        if(c[0]=="a_spawnGroupToZone"){
                            m.require(c[1]==unit(who)&&m.hits(c)==1&&(c[3]==rpg||c[3]==rifles),"assault squad");
                            ++squads;grenadiers+=c[3]==rpg;origins.insert(c[4]);
                        }
                        if(c[0]=="a_moveGroupToZone")targets.insert(c[2]);
                    }
                    m.lost(who);
                }
                size_t expected=stage==2?2+(batch+front)%2:3;
                m.require(origins.size()==expected&&targets.size()==expected,key+" independent approaches");
            }
            m.step();
            m.require(m.fired[key+"_end"]==(batch==9),key+" progress");
        }
        m.require(squads==(stage==1?30:stage==2?50:60)&&grenadiers==(stage==1?2:5),key+" strength");
    }
    battle.step(40);battle.position["terrorists"]=zone("truce");
    battle.place("w1_0_0_0","base");battle.step();
    battle.require(battle.hits({"a_changeGroupBehavior",unit("w1_0_0_0"),"aggressive"})==1,"assault reaches fence");
    battle.require(battle.hits({"a_setUnitAmmoQuantity",unit("a"),"100"})==1
        && !battle.hits({"a_setUnitAmmoQuantity",unit("m"),"100"}),"base supply only");
    for(int sec=1;sec<=280;sec++)battle.step(1);
    battle.require(battle.fired["night1_end"]==1&&battle.hits({"a_deleteGroup",unit("w1_0_9_0")})==1,
        "retreat despite surviving machine gunners and nearby garrisons");
    m.step(12);
    m.require(m.fired["column"]&&!m.fired["win"]&&!m.values["friend"],"neutral convoy");
    auto crash=m;
    for(int i=1;i<=4;i++){
        string n=to_string(i),car="truck"+n;
        crash.lost(car);m.place(car,"entry_e");
        m.require(m.hits({"a_changeUnitTeam","civilian",unit(car)})==1,"neutral "+car);
    }
    crash.step();crash.require(crash.fired["fail"]&&!crash.fired["win"],"escort lost");
    m.step(2);
    auto retry=m;retry.step(26);
    for(int i=1;i<=4;i++){
        string n=to_string(i);
        m.require(m.hits(moveTo("truck"+n,"halt"+n))==1,"formation "+n);
        retry.require(retry.fired["retry"+n]&&!retry.fired["win"],"stalled escort "+n);
    }
    m.place("truck1","near");m.step();
    m.require(m.values["friend"]&&!m.fired["win"]&&
        m.hits({"a_changeUnitTeam","royal_family",unit("truck1")})==1,"identified");
    fatal=m;
    for(string s:{"a","b1","m","d"})fatal.lost(s);
    fatal.place("truck1","end");fatal.step();
    fatal.require(fatal.fired["fail"]&&!fatal.fired["win"],"loss precedence");
    auto stopped=m;stopped.step(5);
    stopped.require(stopped.fired["win"]==1,"surviving truck outside a blocked gate");
    m.place("truck1","end");m.step();m.step(60);
    m.require(m.hits({"a_endMission","victory"})==1,"one victory");
    cout<<"Beng12: rescue, city, defense, mortars, convoy and defeat OK\n";
}
void testReferences(){
    ifstream in("basis/spawns/beng12.spawn",ios::binary);
    if(!in)throw runtime_error("Missing beng12.spawn");
    string data(istreambuf_iterator<char>(in),{});
    // Сверяем начальные группы и реальный состав. Одной ссылки на
    // us_cia_team_01 недостаточно, в таблице у него вооружённые бойцы.
    auto countInMap=[&](string key,int expected){
        int n=0;
        for(auto i=data.find(key);i!=string::npos;i=data.find(key,i+key.size()))++n;
        if(n!=expected)throw runtime_error(key+": "+to_string(n)+" records in spawn");
    };
    countInMap("tanks.txt#tank_bmp1",0);
    countInMap("squads.txt#us_pmc_escort",0);
    countInMap("squads.txt#us_pmc_team",3);
    countInMap("squads.txt#us_pmc_team_01__rinf_m16__tinf_mp5a2",1);
    countInMap("squads.txt#"+delta,1);
    countInMap("squads.txt#us_cia_team_01",4);
    countInMap("humans.txt#us_cia_op_",0);
    for(int i=1;i<=3;i++)countInMap("humans.txt#wto_beng12_staff_0"+to_string(i),4);
    string messages=read("basis/locale/messages.xml"),flags=read("basis/locale/strres.xml");
    string cars=read("basis/scripts/species/cars.xml"),people=read("basis/scripts/species/squads.xml");
    string ammo=read("basis/scripts/species/ammunition.xml");
    string dialogs=read("basis/locale/dialogs.xml"),tanks=read("basis/scripts/species/tanks.xml");
    set<string> names, sites, lines;
    auto requireId=[](const string& text,string id){
        if(text.find(">"+id+"<")==string::npos)throw runtime_error("Missing ID: "+id);
    };
    for(auto& r:rules)for(auto& a:r.actions){
        if(a[0]=="a_spawnUnitToZone"||a[0]=="a_spawnGroupToZone"){
            names.insert(a[1]);
            requireId(a[2]=="car"?cars:a[2]=="tank"?tanks:people,a[3]);
        }
        if(a[0]=="a_explosion"||a[0]=="a_smoke")requireId(ammo,a[1]);
        if(a[0]=="a_showDialog"){
            requireId(dialogs,a[1]+"$1");requireId(dialogs,a[1]+"$2");
            requireId(messages,a[1]+"$");
        }
        if(a[0]=="a_showMessage"){
            requireId(messages,a[1]+"$");
            lines.insert(a[1]);
        }
        if(a[0]=="a_showZoneIcon"||a[0]=="a_showUnitIcon")
            for(string suffix:{"","_desc","_add"})requireId(flags,a[3]+suffix);
    }
    for(auto& r:rules)for(auto list:{&r.conditions,&r.actions})for(auto& cmd:*list){
        if(cmd[0]=="a_showMessage"||cmd[0]=="a_showDialog")continue;
        for(auto& p:cmd){
            if(cmd[0]=="a_setUnitPatrolZones"&&p==cmd.at(2)){
                istringstream chain(p);
                for(string point;getline(chain,point,',');)sites.insert(point);
                continue;
            }
            if(p=="startpoint"||p.find("bg12_")==0)sites.insert(p);
            if(p.find("beng12_")==0&&p.find("beng12_flag_")!=0&&!names.count(p))sites.insert(p);
        }
    }
    for(auto& [key,area]:beng::areas)if(beng::missionArea(key)&&!sites.count(beng::areaName(key)))
        throw runtime_error("Unused mission zone: "+key);
    for(auto& name:sites)if(data.find(string("name\0\2\0\0\0",9)+name+'\0')==string::npos)
        throw runtime_error("Missing spawn name: "+name);
    cout<<sites.size()<<" spawn references and "<<lines.size()<<" messages OK\n";
}
