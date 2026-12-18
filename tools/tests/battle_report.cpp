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
    std::puts("C++ benchmark report OK");
}
