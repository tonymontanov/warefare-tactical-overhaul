#define WTO_REPORT_TEST
#include "../native/battle_report.cpp"
#undef NDEBUG
#include <cassert>

int main() {
    assert(reference("static")->avg==23.21 && reference("8_09_reload")->low==21.84 && !reference("unknown"));
    const threads::Sample a{100,{{1,{0,10}},{2,{4,15}},{3,{7,60}}}};
    const threads::Sample b{1100,{{1,{0,7500010}},{2,{5,25}},{3,{7,40}},{4,{8,20}}}};
    const auto usage=threads::delta(a,b);
    assert(usage.size()==1 && usage.at(1)==75 && threads::delta(b,a).empty());
    const auto own=threads::sample(GetCurrentProcessId());
    assert(own.times.count(GetCurrentThreadId()));
    const std::string header="[wto.dll] version 0.90\n[wto.dll] bench: load 8_09\n[wto.dll] bench: view 1 at 1\n";
    const std::string peak="[wto.dll] sim_peak: map=1 game_s=9.7 total_ms=20 before_ms=1 ai_ms=2 active_ms=3 visibility_ms=2 after_ms=12\n";
    const std::string tail="[wto.dll] sim_tail: c1970=1 gap80=1 d95d0=1 eaba0=1 e31b0=1 eae80=1 e1130=1 gap68=1 dc640=1 gapa0=1 final=1 rest=1\n";
    const std::string slow="[wto.dll] slow: matched=1 total_ms=120 sim_ms=100 scene_ms=10\n";
    const std::string times="[wto.dll] pacing: n=3 truncated=0 us 50000 120000 50000\n";
    const std::string draw="[wto.dll] main_parts: total_ms=10 objects_ms=4 batches_ms=3 aux_ms=1 other_ms=2\n";
    const std::string done="[wto.dll] bench: complete\n";
    const std::string prefix=header+peak+tail+draw+slow+times+slow;
    auto parse=[](const std::string &text) {std::istringstream input(text);return read_route(input);};
    auto r=parse(prefix+times+done);
    const std::string split="[wto.dll] gap68: mask=3 fce2=0.1 fd07=0.8 fd35=0 rest=0.1\n";
    const std::string cpu="[wto.dll] cpu: map=1 game_s=20 pid=1 tid=2 wall_s=10 process_pct=121 simulation_thread_pct=95 affinity=15 thread_mask=15\n";
    auto valid=parse(header+peak+tail+split+slow+times+cpu+slow+times+cpu+done);
    assert(valid.valid() && !valid.gap.empty() && valid.views[0].seconds==10 && valid.views[0].simulation==950);
    assert(valid.largestGap==1);
    const std::string first="[wto.dll] tail_calls: fd_n=2 fd_total_ms=5 fd_max_ms=4 fd_step=1 fd_mcycles=-1 dc_n=3 dc_total_ms=2 dc_max_ms=1 dc_step=3 dc_mcycles=2 logic=04970000 method=04B08410 table=04C92850\n";
    const std::string second="[wto.dll] tail_calls: fd_n=0 fd_total_ms=0 fd_max_ms=0 fd_step=0 fd_mcycles=0 dc_n=1 dc_total_ms=6 dc_max_ms=6 dc_step=1 dc_mcycles=7.5 logic=04970000 method=00000000 table=00000000\n";
    auto measure=[&](const std::string &row) {
        return parse(header+peak+tail+split+row+slow+times+peak+tail+split+second+slow+times+done);
    };
    auto measured=measure(first);
    const std::string parts="[wto.dll] trigger_parts: fd_step=1 total_ms=4 update=3 queue=0 list1=0 list2=0 list3=0 list4=0 extra=0 rest=1\n";
    auto detailed=measure(first+parts);
    assert(detailed.valid() && detailed.calls.breakdowns==1 && !detailed.calls.triggerPeak.empty());
    const std::string id="[wto.dll] trigger_id: fd_step=1 raw=16777218 actions=4\n";
    assert(measure(first+parts+id).calls.triggerId.find("low24=2")!=std::string::npos);
    assert(!measure(first+id).valid() && !measure(first+parts+id+id).valid());
    assert(!measure(first+parts+std::string(id).replace(id.find("step=1"),6,"step=2")).valid());
    assert(!measure(parts).valid() && !measure(first+parts+parts).valid());
    assert(!measure(first+std::string(parts).replace(parts.find("step=1"),6,"step=2")).valid());
    assert(!measure(first+std::string(parts).replace(parts.find("rest=1"),6,"rest=2")).valid());
    assert(!measure(first+std::string(parts).replace(parts.find("total_ms=4"),10,"total_ms=5")).valid());
    auto larger=std::string(first).replace(first.find("max_ms=4"),8,"max_ms=5");
    auto missing=parse(header+peak+first+parts+slow+times+peak+larger+slow+times+done);
    assert(missing.valid() && missing.calls.triggerPeak.empty());
    assert(measured.valid() && measured.calls.fd.count==2 && measured.calls.fd.peak==4);
    assert(measured.calls.fd.cycles==-1 && measured.calls.method==0x04B08410 && measured.calls.fd.end==9.7);
    assert(measured.calls.dc.count==4 && measured.calls.dc.total==8 && measured.calls.dc.cycles==7.5);
    assert(!measure(first+first).valid() && !measure(first.substr(0,first.size()-3)+"\n").valid());
    assert(!measure(std::string(first).replace(first.find("max_ms=4"),8,"max_ms=6")).valid());
    assert(!parse(header+peak+tail+"[wto.dll] gap68: mask=3 fce2=0 fd07=0 fd35=1 rest=0\n"+slow+times+slow+times+done).valid());
    assert(!parse(header+peak+split+tail+slow+times+slow+times+done).valid());
    assert(!parse(header+peak+tail+split+split+slow+times+slow+times+done).valid());
    assert(r.valid() && !r.tail.empty() && r.views[0].draws==1);
    assert(r.matches("8_09") && !r.matches("8_09_reload") && !r.matches("motion"));
    assert(r.views[0].frames.us.size()==3 && r.views[0].frames.slow[0]==1);
    assert(!parse(prefix+times).valid());
    assert(!parse(prefix+times+done+header).valid());
    assert(!parse(prefix+"[wto.dll] pacing: n=3 truncated=1 us 5 6 7\n"+done).valid());
    assert(!parse(prefix+"[wto.dll] pacing: n=3 truncated=0 us 5 6\n"+done).valid());
    assert(!parse(prefix+"[wto.dll] pacing: n=1 truncated=0 us -1\n"+done).valid());
    assert(!parse(header+tail+peak+slow+times+slow+times+done).valid());
    assert(!parse(header+peak+tail+"[wto.dll] main_parts: total_ms=5\n"+slow+times+slow+times+done).valid());
    assert(!parse(header+peak+tail+slow+times+done).valid());
    assert(parse(prefix+times+done+prefix+times+done).valid());
    const std::string session="[wto.dll] version 0.96\n";
    const std::string frame="[wto.dll] perf: map=1 game_s=23 units=10 squads=9 vehicles=1 frames=5 avg_ms=20 p95_ms=25 max_ms=30 truncated=0 sim_ticks=4 sim_total_ms=44 sim_avg_ms=11 sim_max_ms=18 present_calls=5 present_total_ms=1 present_avg_ms=0.2 present_max_ms=0.3 ai_calls=4 ai_total_ms=2 active_calls=4 active_total_ms=32 visibility_calls=4 visibility_total_ms=8 active_parts_n=4 active_manager_ms=31 active_lists_ms=1\n";
    auto battle=[](const std::string &text) {std::istringstream input(text);return read_battle(input);};
    auto last=battle(session+frame+frame+session+frame+"[wto.dll] perf: map=2\n"+header+frame+done);
    assert(last.rows.size()==1 && last.skipped==1 && last.rows[0].active/last.rows[0].ticks==8);
    assert(battle(header+frame+done).rows.empty());
    assert(battle(session+frame+session).rows.empty());
    assert(battle(session+std::string(frame).replace(frame.find("truncated=0"),11,"truncated=1")).skipped==1);
    assert(battle(session+std::string(frame).replace(frame.find("active_calls=4"),14,"active_calls=3")).skipped==1);
    std::puts("C++ benchmark report OK");
}
