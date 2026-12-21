#pragma once
namespace reports {
namespace checks {
Log fixture(const Text& rows,bool hw=false){
    string input;
    for(auto &s:rows)input+=(hw?"":"2026-12-14 00:01:10 [wto.dll] ")+s+"\n";
    istringstream in(input);return parse(in,true,hw);
}
string changed(string s,string a,string b){
    size_t i=s.find(a);assert(i!=string::npos);return s.replace(i,a.size(),b);
}
bool contains(const Table&t,string word){
    for(auto &r:t)if(join(r).find(word)!=string::npos)return true;
    return false;
}
void timing(){
    Frames f;f.times={100000,200000,300000};
    assert(join(f.score("All"))=="All 3 5 3.33 3.33 2 1 300 0 - - -");
    Text route={"version 0.73"};
    string us="pacing: n=500 truncated=0 us";
    for(int i=1;i<500;i++)us+=" 50000";
    for(int i=1;i<=3;i++)append(route,{"bench: view "+num(i)+" at 2","pacing: n=1 truncated=0 us 999999",us+" "+num(i*100000)});
    assert(pacing(fixture(route)).empty());
    route.push_back("bench: complete");
    assert(join(pacing(fixture(route)).back())=="All 1500 19.88 12.5 4 2 1 300 - - - -");
    Text partial={route[0],"bench: load 12_01",route[1],route[2],route[3],route.back()};
    assert(pacing(fixture(partial)).empty());
    partial[1]="bench: load 4_10";partial.insert(partial.end()-2,"slow: matched=1 total_ms=130 sim_ms=60 scene_ms=40");
    assert(contains(pacing(fixture(partial)),"1 130 60 40"));
    for(string bad:{"n=2 truncated=0 us 1","n=1 truncated=1 us 1","n=1 truncated=0 us 0"}){
        auto a=route;a.insert(a.end()-1,"pacing: "+bad);assert(pacing(fixture(a)).empty());
    }
    route.push_back("version 0.74");assert(pacing(fixture(route)).empty());
    Text parts={"version 0.85","bench: view 1 at 2","sim_peak: game_s=19.5 total_ms=201 before_ms=2 ai_ms=3 active_ms=190 visibility_ms=5 after_ms=1","main_parts: total_ms=11 objects_ms=5 batches_ms=3 aux_ms=1 other_ms=2","main_parts: total_ms=13 objects_ms=7 batches_ms=3 aux_ms=1 other_ms=2"};
    auto rows=phases(fixture(parts));
    assert(join(rows[1])=="201 1 19.5 2 3 190 5 1"&&join(rows[3])=="1 2 12 6 3 1 2");
    for(string bad:{"version 0.85","main_parts: total_ms=12"}){
        parts.push_back(bad);assert(phases(fixture(parts)).empty());parts.pop_back();
    }
}
void probes(){
    Text a;
    for(int i=1;i<=3;i++)append(a,{"bench: view "+num(i)+" at 1","active_sample: calls=10 groups=1 timer_ms=1 loop_ms=12 flush_ms=2","active_group: vt=003100AA fn=001000BB calls=10 ms=11.500","active_sample: calls=10 groups=1 timer_ms=1 loop_ms=99 flush_ms=2"});
    auto run=[&](Text extra={},string mode="",bool complete=true){
        auto b=a;b.insert(b.begin()+2,extra.begin(),extra.end());
        if(complete)b.push_back("bench: complete");
        return active(fixture(b),mode);
    };
    assert(run({},"",false).empty());
    auto g=run();
    assert(g.size()==6&&join(g[0])=="1 ALL - 1 10 1 12 2"&&join(g[5])=="3 003100AA 001000BB 1 10 - 11.5 -");
    Text base={"active_parts: p18_n=10 p18_ms=4.123 p20_ms=10 heal_checks=2","active_parts: p28_n=10 p28_ms=6.000","active_state: machine=00324D08 state=003100AA calls=9 ms=5.250","active_state: machine=003100BB state=00000002 calls=10 ms=0.750"};
    auto aiRows=run(base);
    for(auto k:{"Human Driver 1 10 - 4.123 -","Human Medkit 1 2 - - -","AI/00324D08 003100AA 1 9 - 5.25 -","AI/003100BB 00000002 1 10 - 0.75 -"})assert(contains(aiRows,k));
    auto b=base;b.pop_back();append(b,{"active_state: machine=00327900 state=80000104 calls=6 ms=0.500","active_state: machine=00327900 state=80000000 calls=4 ms=0.250","active_nested: fn=00214AB0 calls=3 ms=0.600","active_nested: parent=00214AB0 fn=00213E10 calls=8 ms=0.520"});
    auto nested=run(b);
    for(auto k:{"AI/00327900 00000002 1 10 - 0.75 -","AI/00215210 00214AB0 1 3 - 0.6 -","AI/00214AB0 00213E10 1 8 - 0.52 -"})assert(contains(nested,k));
    b.push_back("active_nested: parent=00214AB0 fn=00213A50 calls=4 ms=0.320");assert(!contains(run(b),"AI/00214AB0"));
    b.push_back("active_nested: fn=002147D0 calls=1 ms=0.800");assert(!contains(run(b),"AI/00215210"));
    base.push_back("active_state: machine=00324D08 state=00000001 calls=2 ms=1.000");assert(!contains(run(base),"AI/"));
    auto check=[&](string mode,string item,string want,string from,string to){
        auto result=run({item},mode);
        assert(result.size()==1&&join(result[0])==want);
        assert(run({item},mode,false).empty());
        auto invalid=run({changed(item,from,to)},mode);
        if(mode=="--bounds")assert(invalid.size()==1&&invalid[0][2]=="1");else assert(invalid.empty());
    };
    check("--inverse","inverse: calls=10 hits=4 mismatch=1 disabled=1 replay=5 original_us=1.25 cache_us=0.5","1 1 1 10 4 40 1 1 5 250 100","hits=4","hits=11");
    check("--walk","active_walk: scope=2 walks=2 lists=90 spheres=35 hits=10 details=7 missing=1 total_ms=5 objects_ms=4 exact_ms=3","1 Mode4 1 0 2 90 35 10 7 1 1 1 3","hits=10","hits=3");
    check("--walk-groups","walk_group: scope=2 filter=0031D9E4 getter=00015320 shape=0001D620 calls=6 matched=4 positive=2 unstable=0 ms=0.5 matched_ms=0.3","1 2 0031D9E4 00015320 0001D620 2 6 4 2 0 0.25 0.15","positive=2","positive=5");
    check("--bounds","active_bounds: calls=10 out=5 in=2 disagree=1 replay=5 original_us=0.1 fast_us=0.14","1 1 0 10 5 2 1 5 20 28","out=5","out=11");
    Text seg=b;
    seg.resize(7);
    for(int m:{0,4})for(int i=0;i<3;i++)seg.push_back("active_segment: mode="+num(m)+" site="+num(i)+" calls="+num(4-i)+" ms=0.1 repeats=1 changed=0 overflow=0 rejected=1");
    assert(contains(run(seg,"--segments"),"1 4 0 1 0.1 4 1 1 0 0"));
    seg.back()=changed(seg.back(),"calls=2","calls=3");assert(run(seg,"--segments").empty());
    seg.pop_back();assert(run(seg,"--segments").empty());
    a.push_back("version 0.61 loaded");assert(run().empty());
}
void draw(){
    string detail="shadow_sample: total_ms=8 skin_n=2 skin_ms=3 material_n=4 material_ms=1 same=1 static_n=4 static_ms=2",batch="shadow_stream: batches=2 meshes=30 bytes=2048 vertices=42 triangles=14 total_ms=4 setup_ms=0.1 fill_ms=2 copy_ms=1 pack_ms=0.5 submit_ms=0.3 draw_ms=0.6 checked=12",boxes="shadow_prep: total_ms=5 boxes=100 large=5 box_ms=1 state_ms=0.1 collect_ms=1 four=15 four_ms=0.3 one=23 one_ms=2 keys=50 lookup_ms=1 adds=50 append_ms=0.2 corners=24 repeats=2 failed=0";
    auto run=[&](string line,string mode,bool complete=true){
        Text t;
        for(int i=1;i<=3;++i)append(t,{"bench: view "+num(i)+" at 1",line,changed(detail,"same=1","same=5")});
        if(complete)t.push_back("bench: complete");
        return shadows(fixture(t),mode);
    };
    string p="--shadow-prep",s="--shadow-stream",m="--main-stream",d="--shadow-samples";
    assert(run(boxes,p,false).empty()&&run(batch,s,false).empty()&&run(detail,d,false).empty());
    assert(run(changed(boxes,"adds=50","adds=51"),p).empty());
    string clip=boxes+" matched=4 emitted=19 overflow=1 clip_failed=0";
    assert(contains(run(clip,p),"- 5 4 80 19 1 0"));
    assert(contains(run(changed(clip,"matched=4","matched=0 bypassed=4"),p),"4 5 0 0 19 1 0"));
    assert(contains(run(changed(clip,"matched=4","matched=6"),p),"- - - - - -"));
    string mainBatch=changed(batch,"shadow_stream","main_stream");
    assert(run(batch,m).empty()&&run(mainBatch,s).empty()&&run(batch,s)==run(mainBatch,m));
    assert(run(changed(batch,"copy_ms=1","copy_ms=3"),s).empty());
    assert(contains(run(detail+" tail552e0_ms=0.1 tail538b0_ms=0.5",d),"0.1 0.5"));
    for(int i=1;i<=3;++i){
        assert(contains(run(boxes,p),num(i)+" 1 0 5 100 5 1 0.1 1 15 0.3 23 2 50 1 50 0.2 24 2 0 - - - - - - -"));
        assert(contains(run(batch,s),num(i)+" 1 0 2 30 2048 42 14 4 0.1 2 1 0.5 0.3 0.6 1 12"));
        assert(contains(run(detail,d),num(i)+" 1 8 2 3 4 1 1 4 2 - -"));
    }
}
void windowTests(){
    string sample="perf: map=2 game_s=30.1 units=350 frames=200 avg_ms=50 truncated=0 sim_ticks=200 sim_total_ms=4000",
        cpu="cpu: map=2 game_s=30.1 pid=7 simulation_thread_pct=95 process_pct=135",
        gap="gaps: map=2 game_s=30.1 to_present_n=200 to_present_ms=5000 skipped=0",
        camera="camera: map=2 game_s=30.1 camera_x=-32.25 camera_y=80",
        scene=gap+" scene_n=200 scene_parts_n=200 pre_scene_ms=1000 scene_to_present_ms=4000 scene_start_ms=200 scene_main_ms=3000 scene_layers_ms=600 scene_end_ms=200";
    auto gpu=fixture({"2026-12-14 00:01:00 pid=7 gpu3d_peak_pct=100","2026-12-14 00:01:05 pid=8 gpu3d_peak_pct=90",
        "2026-12-14 00:01:06 pid=7 gpu3d_peak_pct=-1","2026-12-14 00:01:08 pid=7 gpu3d_peak_pct=35","2026-12-14 00:01:10 pid=7 gpu3d_peak_pct=45"},true);
    auto simple=windows(fixture({sample,"version 0.52 loaded",sample,cpu,gap,changed(sample,"truncated=0","truncated=1")}),gpu,false,"");
    assert(simple.size()==1&&join(simple[0])=="00:01:10 2 30.1 350 20.00 50.00 20.00 - - - - 25.00 - - - 95.00 135.00 40.00 - - - - - - - - - - - - -");
    auto run=[&](string line,string mode=""){return windows(fixture({sample,cpu,camera,line}),gpu,false,mode);};
    assert(contains(run(scene),"5.00 20.00")&&contains(run(scene),"-32.25 80 1.00 15.00 3.00 1.00"));
    assert(contains(run(scene+" scene_n=199"),"25.00 - - - 95.00"));
    assert(contains(run(scene+" skipped=1"),"80 - - - - - - - - - -"));
    assert(run(scene+" affinity=0")[0][18]=="-"&&run(scene+" affinity=1")[0][18]=="1");
    auto full=scene+" main_parts_n=200 main_prepare_ms=600 main_before_draw_ms=200 main_draw_ms=1800 main_after_draw_ms=400 active_calls=200 active_parts_n=200 active_manager_ms=2200 active_lists_ms=300";
    assert(contains(run(full),"3.00 1.00 9.00 2.00 11.00 1.50"));
    auto pass=full+" before_parts_n=200 pass43840_n=0 pass43840_ms=0 pass48400_n=200 pass48400_ms=150 pass44fc0_n=50 pass44fc0_ms=30";
    string p="--passes",s="--shadows";
    assert(contains(run(pass,p),"1.00 0.00 0.75 0.15 0.10 0 200 50")&&run(full,p).empty());
    for(string bad:{"before_parts_n=199","pass43840_ms=1","pass44fc0_n=201","pass48400_ms=171","skipped=1","truncated=1"})
        assert(run(pass+" "+bad,p).empty());
    assert(contains(run(pass+" pass48400_ms=170.001",p),"0.00 0 200 50"));
    auto shadow=pass+" shadow_parts_n=200 shadow_prepare_ms=30 shadow_draw_ms=118 shadow_finish_ms=2 shadow_lists_n=200 shadow_input=1000 shadow_output=1300";
    assert(contains(run(shadow,s),"0.75 0.15 0.59 0.01 5.0 6.5")&&run(pass,s).empty());
    assert(contains(run(shadow+" shadow_lists_n=199",s),"0.01 - -"));
    for(string bad:{"shadow_parts_n=199","pass48400_n=0","shadow_draw_ms=117","shadow_finish_ms=-1","skipped=1","truncated=1","main_before_draw_ms=120"})
        assert(run(shadow+" "+bad,s).empty());
    assert(!run(shadow+" shadow_draw_ms=118.002",s).empty());
    auto views=[&](string mode,Text extra){
        Log log;
        for(auto &a:extra){
            auto e=fixture({sample,cpu,camera,shadow+" "+a});
            for(auto &r:e){r.seconds+=log.size()/4*10;r.data["game_s"]+=log.size()/4*10;}
            log.insert(log.end(),e.begin(),e.end());
        }
        return windows(log,{},true,mode);
    };
    assert(contains(views("",{"","","frames=100 avg_ms=100"}),"15.00 66.67 1.33 20.00 4.00 1.33"));
    assert(contains(views("",{"","","frames=100"}),"14.67 2.00"));
    assert(contains(views("",{"","","main_parts_n=199"}),"- - - - 11.00 1.50"));
    assert(contains(views("",{"","","sim_ticks=201"}),"3.00 1.00 9.00 2.00 - -"));
    auto masks=views("",{"affinity=1","affinity=1","affinity=15","affinity=15"});
    assert(masks.size()==2&&masks[0][6]=="1"&&masks[1][6]=="15");
    assert(contains(views(p,{"","","frames=100"}),"1.33 0.00 1.00 0.20 0.13 0 400 100"));
    assert(contains(views(s,{"","","frames=100 shadow_parts_n=100 pass48400_n=100 shadow_lists_n=100"}),"1.00 0.20 0.79 0.01 6.7 8.7"));
}
void archive(){
    for(auto n:{"0","-1","1.24","-0.1e+9","2E-3"})assert(Manifest::number(n));
    for(auto n:{"","-","00","1.","+1","1e-","2E","1.0x"})assert(!Manifest::number(n));
    auto root=filesystem::temp_directory_path()/("wto-archive-"+num(GetCurrentProcessId()));
    assert(filesystem::create_directory(root));
    auto write=[&](string path,string bytes){ofstream(root/path,ios::binary)<<bytes;};
    map<string,string> variants;
    for(string k:{"C","CPP"}){write(k+".dll",k);variants[k]=object({{"sha256","\""+digest(k)+"\""}});}
    write("manifest.json","\xef\xbb\xbf"+object({{"variants",object(variants)}}));
    write("session.json",R"({"order":["CPP","C","C","CPP"],"motion":false,"benchLight":true})");
    string test;
    for(int i=0;i<4;i++){
        Text lines={order[i]=="C"?"geometry: C":"geometry: C++17","pacing: benchmark light","version 0.79 loaded; engine access: ok","bench: load 12_01"};
        for(int v=1;v<=3;v++){
            lines.push_back("bench: view "+num(v)+" at "+num(42*v));
            for(int us:{500000,50000})append(lines,{"perf: map=1 frames=1 units=365 truncated=0 sim_total_ms=21 active_total_ms=13","pacing: n=1 truncated=0 us "+num(us),"cpu: map=1 pid=1 affinity=15 thread_mask=15","gaps: map=1 main_draw_ms=10 shadow_prepare_ms=3 shadow_draw_ms=6"});
        }
        lines.push_back("bench: complete");string log="[wto.dll] "+join(lines,"\n[wto.dll] ")+"\n";
        write(num(i+1)+"-"+order[i]+".log",log);if(i==1)test=log;
    }
    ostringstream out;
    assert(compare(root,out));
    Manifest results;assert(results.load(root/"results.json"));
    assert((results.values[{"means","C","fps"}]=="20"&&results.values[{"means","CPP","main_draw_ms"}]=="10"&&results.values[{"runs","0","views","All","frames"}]=="3"));
    for(auto &p:Table{{"affinity=15","affinity=1"},{"geometry: C","geometry: C++17"},{"bench: complete",""},{"frames=1","frames=2"},{"units=365","units=-1"},{"truncated=0","truncated=1"},{"version 0.79","version 0.78"},{"benchmark light","benchmark detailed"}}){
        string s=test;
        for(size_t pos=0;(pos=s.find(p[0],pos))!=string::npos;pos+=p[1].size())s.replace(pos,p[0].size(),p[1]);
        write("2-C.log",s);assert(!compare(root,out));
    }
    write("2-C.log",test);write("CPP.dll","changed");assert(!compare(root,out));
    for(auto name:{"C.dll","CPP.dll","manifest.json","session.json","results.json","1-CPP.log","2-C.log","3-C.log","4-CPP.log"})filesystem::remove(root/name);
    filesystem::remove(root);
}
void all(){timing();probes();draw();windowTests();archive();puts("Battle reports and build comparison OK");}
}
}
