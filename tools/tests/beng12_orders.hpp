#pragma once
// Только для изолированной копии. Вариант XML выводится в stdout.
namespace rehearsal {
Command camera(string code){return {"a_setCameraForZone",zone(code),"480","28","310"};}
void route(const string& mode){
    event("test_board",{after(3)},{
        {"a_loadCrewToTransport",unit("a"),unit("v1")},
        {"a_loadCrewToTransport",unit("b1"),unit("v2")}
    });
    for(string car:{"v1","v2"}){
        string who=car=="v1"?"a":"b1",from="test_board";
        int delay=car=="v1"?12:18;
        vector<string> way={"end","south","fork","ring","turn","c1"};
        if(mode=="shortcut")way={"path1","path2","path3","ring","turn","c1"};
        if(mode=="basic")way={"join","west","bend","c1"};
        // Через главные ворота во двор. Оставляем второй полосе проезд.
        way.push_back(car=="v1"?"patio":"load");
        for(auto& z:way){
            string key="test_drive_"+car+"_"+z;
            List actions={moveTo(car,z)};
            if(car=="v1"&&from!="test_board")actions.push_back(camera(from.substr(from.rfind('_')+1)));
            event(key,from=="test_board"?List{after(delay)}:List{inside(car,from.substr(from.rfind('_')+1))},
                actions,from);
            from=key;
        }
        event("test_exit_"+car,{inside(car,way.back())},{
            stop(car),{"a_unloadCrew",unit(car)},waitFor(8),{"a_moveUnitToBuilding",unit(who),"bg12_house_c"},
            setVar("test_off_"+car)
        },from);
    }
}
void withdraw(bool reuse=false,bool split=false){
    event("test_view",{after(1)},{camera("load")},"smoke");
    map<string,string> rides={{"v8","a"},{"v9","m"},{"v10","b1"}};
    List ready={after(2)},orders;
    if(reuse){
        rides={{"v1","a"},{"v2","b1"},{"v8","m"}};
        for(string v:{"v1","v2"})ready.push_back(check("test_off_"+v));
    }
    for(auto& [car,who]:rides)
        orders.push_back({"a_loadCrewToTransport",unit(who),unit(car)});
    event("test_return",ready,orders,"retreat");
    for(auto& [car,who]:rides){
        string from="test_return",prev;
        vector<string> way={"load","c1","post5","bend","west","join","lmi_alt","gate"};
        if(split&&car=="v9")way={"load","c1","turn"};
        for(auto& dest:way){
            string key="test_back_"+car+"_"+dest;
            List actions={moveTo(car,dest)};
            if(split&&car=="v9"&&dest=="turn")actions.push_back(camera("bypass"));
            else if(car=="v8"&&!prev.empty())actions.push_back(camera(prev));
            event(key,{prev.empty()?aboard(who,car):inside(car,prev)},actions,from);
            prev=dest;
            from=key;
        }
        event("test_drop_"+car,{inside(car,"base")},{stop(car),{"a_unloadCrew",unit(car)}},from);
    }
}
void base(){
    event("test_base",{after(2)},{camera("home")},"home_all");
    // Приказ занять корпус высаживает экипаж даже на другом конце карты.
    // Дожидаемся прибытия и высадки каждого отряда независимо от головного.
    for(auto& [who,house]:map<string,string>{{"a","a1"},{"b1","a3"},{"m","a4"},{"d","a2"}}){
        List conditions={after(3)};
        if(who!="d"){
            conditions.push_back(inside(who,"base"));
            conditions.push_back(foot(who));
        }
        event("test_defend_"+who,conditions,{{"a_moveUnitToBuilding",unit(who),zone("house_"+house)}},"ready");
    }
    event("test_field",{after(62)},{camera("field")},"night1");
    event("test_yard",{after(42)},{camera("yard")},"test_field");
    event("test_column",{after(10)},{camera("gate")},"column");
}
}
int main(int argc,char** argv){
    try{
        string mode=argc>1?argv[1]:"route";
        rehearsalMode=mode!="dialogs";
        scenario();
        if(mode=="route"||mode=="shortcut"||mode=="east"||mode=="basic"||mode=="dialogs"){
            rehearsal::route(mode);rehearsal::withdraw(mode=="route");rehearsal::base();
        }else if(mode=="withdraw"||mode=="split"){
            // Начинаем проверку выезда непосредственно из резиденции.
            // Засады и гарнизоны города остаются действующими.
            List enter={{"a_enterBuildingUnit",unit("a"),"bg12_house_c"},
                        {"a_enterBuildingUnit",unit("b1"),"bg12_house_toc"},
                        rehearsal::camera("van")};
            event("test_cleared",{after(5)},enter);
            if(mode=="split"){
                // Для выезда двумя дорогами имитируем уже взятые главные ворота.
                // Восточное кольцо, обе засады и штурм остаются боевыми.
                getRule("pickets").actions={logEvent("test_gate_cleared")};
            }
            rehearsal::withdraw(false,mode=="split");rehearsal::base();
        }else if(mode=="center"){
            // Проверяем ложное срабатывание у штаба после активации засад.
            // Затем занимаем незарезервированный дом на внутреннем перекрёстке.
            event("test_hq",{after(3)},{{"a_enterBuildingUnit",unit("a"),zone("house_a1")},
                {"a_enterBuildingUnit",unit("b1"),zone("house_a3")},setVar("road")});
            const auto occupied=[](string name){
                for(auto& rule:rules)for(auto& a:rule.actions)
                    if(a[0]=="a_enterBuildingUnit"&&a[2]==name)return true;
                return false;
            };
            for(auto& h:district::buildings)if(h.seats>=4&&district::range(h,"CENTER")<35&&!occupied(h.name)){
                event("test_center",{after(22)},{rehearsal::camera("center"),
                    {"a_enterBuildingUnit",unit("b1"),h.name}},"road");
                break;
            }
            if(!ids.count("test_center"))throw runtime_error("No free house at center");
        }else if(mode=="sidearms"){
            // Изолируем гарнизон. У остальных сил нет патронов, а союзные
            // сотрудники в окнах A1–A4 получают штатную цель на территории.
            event("test_init",{after(2)},{{"a_setUnitAmmoQuantity",unit("a"),"0"},
                {"a_setUnitAmmoQuantity",unit("b1"),"0"},
                {"a_setCameraForZone",zone("a1"),"167","16","270"}});
            event("test_intruder",{after(11)},{
                spawn("intruder","squad","ar_infantry_small_01","phone","terrorists"),
                {"a_setUnitAmmoQuantity",unit("intruder"),"0"},
                {"a_setCameraForZone",zone("phone"),"225","41","320"}});
            event("test_stopped",{dead("intruder")},{},"test_intruder");
        }else if(mode=="staff"){
            // Осмотр моделей до входа в здания и в позе у окна.
            auto& actions=getRule("start").actions;
            actions.erase(remove_if(actions.begin(),actions.end(),[](auto& c){
                return c[0]=="a_enterBuildingUnit"&&c[1]==unit("staff1");
            }),actions.end());
            event("test_people",{after(2)},{{"a_setCameraForUnit",unit("staff1"),"139","42","320"}});
            event("test_window",{after(16)},{{"a_enterBuildingUnit",unit("staff1"),zone("house_a1")},
                {"a_setCameraForZone",zone("a1"),"165","15","320"}});
            int t=22;
            for(int angle:{0,90,180,270}){
                event("test_wall"+to_string(angle),{after(t)},{
                    {"a_setCameraForZone",zone("a1"),"167","16",to_string(angle)}});
                t+=6;
            }
        }else if(mode=="survey"){
            // Осмотр в самой игре, без изменения боевого сценария.
            int time=3;
            for(string area:{"home","safe","store","field","path2","turn","load","meet","garden","van","post2","gate"}){
                List actions;
                if(area=="load")actions={{"a_enterBuildingUnit",unit("a"),"bg12_house_c"}};
                actions.push_back({"a_setCameraForZone",zone(area),"330","44","310"});
                event("test_look_"+area,{after(time)},actions);
                time+=6;
            }
        }else if(mode=="siege"||mode=="bypass"||mode=="ring"){
            event("test_init",{after(4)},{{"a_enterBuildingUnit",unit("a"),"bg12_house_c"},
                {"a_enterBuildingUnit",unit("b1"),"bg12_house_toc"},rehearsal::camera("meet")});
            event("test_south",{after(5)},{rehearsal::camera("c3")},"raid1");
            event("test_garden",{after(16)},{rehearsal::camera("garden")},"raid1");
            event("test_rear",{after(10)},{rehearsal::camera("c3")},"raid2");
            event("test_house",{after(20)},{rehearsal::camera("meet")},"raid2");
            if(mode=="ring"){
                // Для проверки развилки не требуется везти фургон под огнём
                // целого поста, который в этом прогоне игрок ещё не зачищал.
                auto lookout=[&](string key,string area,int delay){
                    for(auto& h:district::buildings){
                        if(h.seats<4||district::range(h,area)>32||district::range(h,"VILLA")<155)continue;
                        bool occupied=false;
                        for(auto& rule:rules)for(auto& a:rule.actions)
                            if(a[0]=="a_enterBuildingUnit"&&a[2]==h.name)occupied=true;
                        if(occupied)continue;
                        event(key,{after(delay)},{{"a_enterBuildingUnit",unit("a"),h.name},
                            {"a_setCameraForUnit",unit("a"),"485","52","300"}},"retreat");
                        return;
                    }
                    throw runtime_error("No test house at "+area);
                };
                lookout("test_fork","BYPASS",3);
                lookout("test_hills","EAST3",45);
                lookout("test_docks","EAST6",75);
            }
            if(mode=="bypass"){
                event("test_east",{after(1)},{{"a_loadCrewToTransport",unit("m"),unit("v9")}},"retreat");
                event("test_evac",{aboard("m","v9")},{moveTo("v9","c1")},"test_east");
                event("test_return_east",{inside("v9","c1")},{moveTo("v9","turn"),rehearsal::camera("bypass")},"test_evac");
            }
        }else if(mode=="arrival"){
            event("test_init",{after(5)},{{"a_enterBuildingUnit",unit("a"),"bg12_house_c"},
                rehearsal::camera("load")});
            event("test_out",{after(3)},{moveTo("a","c1"),
                {"a_loadCrewToTransport",unit("m"),unit("v9")}},"retreat");
            event("test_west",{aboard("m","v9")},{moveTo("v9","west")},"test_out");
        }else if(mode=="defense"||mode=="wave"){
            event("test_init",{after(5)},{take("m"),toggle("lost0",false),toggle("lost1"),
                {"a_enterBuildingUnit",unit("m"),"bg12_house_a4"},
                setVar("home"),toggle("home_all"),mark("home"),hide("c1")});
            if(mode=="wave"){
                auto& orders=getRule("defend").actions;
                auto first=find(orders.begin(),orders.end(),toggle("night1"));
                if(first==orders.end())throw runtime_error("missing night1");
                *first=toggle("mortar");
                event("test_delta",{after(1)},{rehearsal::camera("gate")},"home_all");
                event("test_barrage",{after(4)},{rehearsal::camera("mortar2")},"mortar");
                event("test_front_e",{after(14)},{{"a_setCameraForZone",zone("field"),"520","62","270"}},"mortar");
                event("test_front_n",{after(32)},{{"a_setCameraForZone",zone("n_wing2"),"560","62","270"}},"mortar");
                event("test_front_both",{after(48)},{{"a_setCameraForZone",zone("north"),"690","64","300"}},"mortar");
            }
            rehearsal::base();
        }else if(mode=="mortar"||mode=="column"){
            event("test_init",{after(5)},{hide("c1"),mark("home"),toggle(mode),rehearsal::camera("yard")});
            if(mode=="column"){
                event("test_convoy",{after(1)},{rehearsal::camera("convoy1")},"column");
                event("test_close",{after(4)},{rehearsal::camera("gate")},"test_convoy");
            }
        }else if(mode=="defeat"){
            event("test_loss",{after(8)},{{"a_killUnit",unit("a")},{"a_killUnit",unit("b1")}});
        }else throw runtime_error("unknown mode");
        cout<<xml();return !cout;
    } catch (const exception& e){cerr<<e.what()<<"\n";return 1;}
}
