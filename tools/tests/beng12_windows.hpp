#pragma once
// Охрана ворот видна до прибытия колонны. Заставы на обоих обратных
// маршрутах появляются только после встречи с людьми в резиденции.
void city(){
    List posts;
    auto post=[&](List& orders,string id,string proto,string where,string house=""){
        orders.push_back(spawn(id,proto==gun?"car":"squad",proto,where,"terrorists"));
        if(!house.empty())orders.push_back({"a_enterBuildingUnit",unit(id),zone("house_"+house)});
        orders.push_back({"a_changeUnitBehavior",unit(id),"defensive"});
    };
    post(posts,"picket1",rifles,"post2","post2");
    post(posts,"picket2",rifles,"post3","post3");
    post(posts,"picket3",rifles,"post1");
    post(posts,"picket4",rifles,"post4");
    post(posts,"picket5",rifles,"post2");
    post(posts,"picket_truck",gun,"post5");
    event("pickets",{after(0)},posts,"road");

    List ambush;
    for(int i=2;i<=7;++i){
        string z="east"+to_string(i);
        post(ambush,z+"a",i%2==0?gun:rifles,z);
        post(ambush,z+"b",i%2? rpg:rifles,z);
    }
    event("ambush",{after(1)},ambush,"contact");
    List west;
    for(string z:{"west1","west2"})post(west,z,"ar_infantry_small_01",z);
    event("outposts",{after(1)},west,"contact");

    // Указатели к этому моменту погашены. Команда не подсказывает
    // направление, пока машина действительно не свернёт на прежнюю дорогу.
    talk("bypass",{team("usa","bypass")},{},"departure");
    getRule("home_all").actions.push_back(toggle("bypass",false));
}

Command groupAt(string name,string where,bool inside=true){
    return {"c_groupInZone",zone(where),unit(name),inside?"normal":"invert"};
}

// До ворот из центра около 35 секунд хода. Второй эшелон выходит
// ещё во время первого боя. Учитываем потери и отход обеих волн.
void holdVilla(){
    event("hold",{after(1)},{mark("garden"),radio(),msg("hold")},"contact");
    for(int wave=1;wave<=2;wave++){
        string key="raid"+to_string(wave);
        int count=wave+2;
        event(key,{after(wave==1?1:48)},wave==1?List{}:List{radio(),msg("again")},
              wave==1?"hold":"raid1");
        for(int j=0;j<count;++j){
            string id=key+"_"+to_string(j),g=unit(id);
            string origin=j%2?"raid2":"raid1";
            string target=j%2?"garden":"meet";
            event(id,{after(j*3)},{
                {"a_spawnGroupToZone",g,"squad",rifles,zone(origin),"terrorists","none","prm=?"},
                {"a_changeGroupBehavior",g,"defensive"},{"a_moveGroupToZone",g,zone("c3")}},key);
            List storm={{"a_changeGroupBehavior",g,"aggressive"},{"a_moveGroupToZone",g,zone(target)}};
            event(id+"_in",{groupAt(id,"c3")},storm,id);
            // Если отряд пошёл в обход ворот, повторно направляем его к дому.
            add(id+"_push",{after(40)},storm,id);
            add(id+"_fall",{after(95)},{toggle(id+"_in",false),{"a_changeGroupBehavior",g,"defensive"},
                {"a_moveGroupToZone",g,zone(origin)}},id);
            // Считаем только уничтоженных или действительно покинувших
            // квартал. Отменяем вторую ветку до удаления бойцов.
            add(id+"_gone",{groupAt(id,"villa",false)},{toggle(id+"_dead",false),
                {"a_deleteGroup",g},setVar(key+"_routed",1,"increase")},id+"_fall");
            add(id+"_dead",{{"c_killedUnitGroup",g,"normal"}},{toggle(id+"_in",false),
                toggle(id+"_push",false),toggle(id+"_fall",false),toggle(id+"_gone",false),
                setVar(key+"_routed",1,"increase")},id);
        }
        event(key+"_end",{check(key+"_routed",count)}, {},key);
    }
    talk("retreat",{check("raid1_routed",3),check("raid2_routed",4)},
        {hide("garden"),setVar("withdraw"),mark("home")},"raid2_end");
}

void assault(int wave,string from,int delay){
    string key="night"+to_string(wave),end=key+"_end";
    event(key,{after(delay)},{setVar("phase",wave+5),radio(),msg(key)},from);
    // У каждого отделения собственный приказ и участок ограды.
    // При групповом приказе разные точки появления всё равно давали колонну.
    int total=0;
    for(int i=0;i<10;i++){
        string batch=key+"_"+to_string(i);
        event(batch,{after(20*i)},{},key);
        if(i%3==0)for(string s:{"a","b1","m","d"}){
            string stock=batch+"_stock_"+s;
            add(stock,{dead(s,false),inside(s,"base")},{{"a_setUnitAmmoQuantity",unit(s),"100"}},batch);
            add(stock+"_close",{after(10)},{toggle(stock,false)},batch);
        }
        for(int front=0;front<(wave==1?1:2);front++){
            int count=wave==2?2+(i+front)%2:3;
            // В первой волне два расчёта РПГ вместо пяти, затем пять
            // вместо десяти. Место остальных занимают отделения с ПК.
            bool grenadiers=wave==1?(i==3||i==7):(i%2==1&&front==(i/2)%2);
            for(int j=0;j<count;++j){
                int lane=count==2?j*2:j;
                string origin=string(front?"n06":"n07")+(lane==0?"a":lane==1?"":"b");
                string dest=string(front?"n_wing":"e_wing")+to_string(lane+1);
                string who="w"+to_string(wave)+"_"+to_string(front)+"_"+to_string(i)+"_"+to_string(lane);
                string group=unit(who),proto=grenadiers&&j==(i/2)%count?rpg:rifles;
                ++total;
                add(who,{after(0)},{
                    {"a_spawnGroupToZone",group,"squad",proto,zone(origin),"terrorists","none","prm=?"},
                    {"a_changeGroupBehavior",group,"defensive"},{"a_moveGroupToZone",group,zone(dest)}},batch);
                add(who+"_advance",{groupAt(who,"base")},{
                    {"a_changeGroupBehavior",group,"aggressive"},{"a_moveGroupToZone",group,zone(dest)}},who);
                add(who+"_push",{after(32),groupAt(who,"base",false)},{
                    {"a_moveGroupToZone",group,zone(dest)}},who);
                add(who+"_withdraw",{after(80)},{toggle(who+"_advance",false),toggle(who+"_push",false),
                    {"a_changeGroupBehavior",group,"defensive"},{"a_moveGroupToZone",group,zone(origin)}},who);
                add(who+"_exit",{after(20)},{toggle(who+"_dead",false),{"a_deleteGroup",group},
                    setVar(key+"_routed",1,"increase")},who+"_withdraw");
                add(who+"_dead",{{"c_killedUnitGroup",group,"normal"}},{
                    toggle(who+"_advance",false),toggle(who+"_push",false),toggle(who+"_withdraw",false),
                    toggle(who+"_exit",false),setVar(key+"_routed",1,"increase")},who);
            }
        }
    }
    // Не требуем прочёсывать город ради отставших или гарнизонов.
    event(end,{check(key+"_routed",total)},{},key+"_9");
}
void defense(){
    assault(1,"defend",40);
    assault(2,"night1_end",25);
    List barrage,withdraw;
    int index=0;
    for(string target:beng::mortarTargets){
        string s="mortar"+to_string(++index);
        barrage.push_back(spawn(s,"squad","ar_mortar_team_01",s,"terrorists"));
        barrage.push_back({"a_changeUnitBehavior",unit(s),"defensive"});
        barrage.push_back({"a_attackZone",unit(s),beng::areaName(target)});
        withdraw.push_back(stop(s));
        withdraw.push_back({"a_setUnitAmmoQuantity",unit(s),"0"});
        withdraw.push_back({"a_changeUnitBehavior",unit(s),"defensive"});
        withdraw.push_back(moveTo(s,"fallback"));
    }
    event("mortar",{after(15)},barrage,"night2_end");
    withdraw.push_back(radio());withdraw.push_back(msg("mortar"));
    event("cease",{after(120)},withdraw,"mortar");
    assault(3,"mortar",0);
    event("passing",{after(4)},{spawn("van","car","car_minivan","lmi_in"),
        {"a_changeUnitTeam","civilian",unit("van")},moveTo("van","lmi_alt")},"night1_end");
    talk("passing_near",{inside("van","near")},{},"passing");
}
void conclusion(){
    // Прямоугольники маршрута из a3_region. Именованные машины, как в
    // mission3c2 и mission11a, позволяют закрепить место за каждой из них.
    List column={toggle("passing_near",false),mark("end","none"),msg("column")};
    List friends={setVar("friend")},lost;
    for(int i=1;i<=4;i++){
        string n=to_string(i),car="truck"+n,id=unit(car);
        column.push_back(spawn(car,"car",i==1||i==4?gun:"car_toyota_track","convoy"+n));
        column.push_back({"a_changeUnitTeam","civilian",id});
        column.push_back({"a_setUnitPatrolZones",id,
            "bg12_escort1,bg12_escort2,bg12_escort3,bg12_escort4,bg12_end"});
        column.push_back({"a_changeUnitAiType","escort",id});
        friends.push_back({"a_changeUnitTeam","royal_family",id});
        lost.push_back(dead(car));
    }
    event("column",{after(12)},column,"night3_end");
    for(int i=1;i<=4;i++){
        string n=to_string(i),car="truck"+n;
        // У нейтральной стороны escort может собрать колонну и оставить
        // её на месте. На прямом участке у каждой машины своя точка остановки.
        List drive={{"a_changeUnitAiType","script",unit(car)},moveTo(car,"halt"+n)};
        add("depart"+n,{after(2),dead(car,false),inside(car,"entry_e")},drive,"column");
        add("retry"+n,{after(26),dead(car,false),inside(car,"entry_e")},drive,"column");
        add("sighting"+n,{inside(car,"near")},{setVar("seen")},"column");
        add("park"+n,{inside(car,"end")},{setVar("seen"),setVar("arrived")},"column");
        add("close"+n,{after(5),inside(car,"near"),dead(car,false)},{setVar("arrived")},"identified");
    }
    talk("identified",{check("seen")},friends,"column");
    event("convoy_lost",lost,{setVar("failure")},"column");
    for(int stage=0;stage<3;stage++){
        List losses={dead("a"),dead("b1")};
        if(stage)losses.push_back(dead("m"));
        if(stage==2)losses.push_back(dead("d"));
        add("lost"+to_string(stage),losses,{setVar("failure")},stage==0?"start":stage==1?"contact":"ready");
    }
    event("fail",{check("failure")},{toggle("win",false),msg("lost"),{"a_showText","failed"},
        waitFor(4),{"a_endMission","failed"}});
    for(string s:{"a","b1","m","d"})
        add("finish_"+s,{check("arrived"),dead(s,false)},{setVar("finish")},"identified");
    event("win",{check("finish")},{toggle("fail",false),toggle("convoy_lost",false),hide("end"),hide("home"),
          radio(),msg("win"),waitFor(5),{"a_showText","win"},waitFor(3),{"a_endMission","victory"}},"identified");
}
void scenario(){
    rescue();
    city();
    holdVilla();
    populate();
    defense();
    conclusion();
    for(auto& [source,target]:pending)getRule(source).actions.push_back(toggle(target));
}
