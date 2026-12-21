// Standalone C++17 reader for the most recent automated route.
// Ignore the first pacing window after each camera change. Keep simulation
// peaks there because the airport stall may occur during the first window.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "thread_profile.h"

namespace {
// Historical observations from 0.90, not pass/fail thresholds.
struct Reference { const char *name; double avg,low; };
constexpr Reference routes90[]={
    {"static",23.21,13.86},{"motion",28.83,16.48},{"4_10_reload",65.39,30.11},
    {"8_09",36.28,18.78},{"8_09_reload",35.82,21.84},{"detailed",21.99,12.22}
};
const Reference *reference(const std::string &key) {
    for (const auto &r:routes90) if (key==r.name) return &r;
    return nullptr;
}
struct Frames {
    std::vector<unsigned> us;
    double slow[4]{};
    void merge(const Frames &other) {
        us.insert(us.end(),other.us.begin(),other.us.end());
        for (int i=0;i<4;i++) slow[i]+=other.slow[i];
    }
    void print(const char *label,const Reference *base=nullptr) {
        std::sort(us.rbegin(),us.rend());
        auto fps=[&](size_t n) {
            return 1e6*n/std::accumulate(us.begin(),us.begin()+n,0.0);
        };
        auto over=[&](unsigned limit) {
            return int(std::count_if(us.begin(),us.end(),[&](unsigned t){return t>limit;}));
        };
        std::printf("%s %zu %.2f %.2f %.2f %d %d %.3f %.0f",label,us.size(),fps(us.size()),
                    fps((us.size()+99)/100),fps((us.size()+999)/1000),
                    over(100000),over(200000),us.front()/1000.,slow[0]);
        if (slow[0]) std::printf(" %.2f %.2f %.2f\n",slow[1]/slow[0],slow[2]/slow[0],slow[3]/slow[0]);
        else std::puts(" - - -");
        if (base) std::printf("Comparison 0.90 %s: FPS %+.2f, Low1%% %+.2f\n",base->name,
            std::round(fps(us.size())*100)/100-base->avg,
            std::round(fps((us.size()+99)/100)*100)/100-base->low);
    }
};

struct View {
    Frames frames;
    unsigned windows=0, draws=0;
    double sums[5]{};
    double seconds=0, process=0, simulation=0;
};

template<size_t N>
bool read_values(std::istringstream &in,const char *const (&keys)[N],double (&values)[N],size_t optionalCounts=N) {
    std::string word;
    for (size_t i=0;i<N;i++) {
        const std::string prefix=std::string(keys[i])+"=";
        if (!(in>>word) || word.compare(0,prefix.size(),prefix)) return false;
        auto digits=word.substr(prefix.size());
        std::istringstream number(digits);
        if (prefix=="table=" || prefix=="method=") {
            unsigned address;
            if (digits.size()!=8 || digits.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos ||
                !(number>>std::hex>>address)) return false;
            values[i]=address;
            continue;
        }
        if (!(number>>values[i]) || !number.eof() || !std::isfinite(values[i])) return false;
        if (i>=optionalCounts) {
            if (values[i]<-1 || values[i]>2147483647 || std::floor(values[i])!=values[i]) return false;
        } else if (values[i]<0) return false;
    }
    return !(in>>word);
}

struct Calls {
    unsigned long long count=0;
    double total=0, peak=0, cycles=0, end=0;
    unsigned step=0;
    bool merge(const Calls &w) {
        if (!w.count) return false;
        const bool update=!count || w.peak>peak;
        count+=w.count;
        total+=w.total;
        if (update) {
            peak=w.peak;
            cycles=w.cycles;
            step=w.step;
            end=w.end;
        }
        return update;
    }
    void print(const char *label) const {
        if (!count) return;
        std::printf("%s calls=%llu total_ms=%.3f mean_us=%.3f max_ms=%.3f peak_mcycles=%.4f window_end_s=%.1f step=%u\n",
            label,count,total,1000*total/count,peak,cycles,end,step);
    }
};

struct CallReport {
    Calls fd,dc;
    Calls pending;
    bool selected=false;
    std::string triggerPeak;
    unsigned idStep=0;
    unsigned actionStep=0,releaseStep=0;
    double actionBudget=0,releaseBudget=0;
    std::string actionPeak,releasePeak;
    std::string spawnCost,deathCost;
    unsigned eventStep=0;
    double eventBudget=0;
    bool spawning=false;
    Calls pendingDc;
    bool selectedDc=false;
    std::string dcPeak;
    unsigned dcWindows=0;
    std::string triggerId;
    unsigned breakdowns=0;
    unsigned logic=0,method=0,table=0;
    bool read(std::istringstream &in,double end) {
        std::string word;
        auto field=[&](const std::string &key,auto &value,bool hex=false) {
            if (!(in>>word) || word.find(key+"=")!=0) return false;
            const auto digits=word.substr(key.size()+1);
            if (std::is_unsigned_v<std::decay_t<decltype(value)>> && digits.find('-')!=std::string::npos)
                return false;
            if (hex && (digits.size()!=8 || digits.find_first_not_of("0123456789ABCDEFabcdef")!=std::string::npos))
                return false;
            std::istringstream number(digits);
            if (hex) number>>std::hex;
            return (number>>value) && number.eof() && std::isfinite(value);
        };
        auto sample=[&](const std::string &prefix,Calls &w) {
            w.end=end;
            return field(prefix+"_n",w.count) && w.count<=4294967295ULL &&
                field(prefix+"_total_ms",w.total) && field(prefix+"_max_ms",w.peak) &&
                field(prefix+"_step",w.step) && field(prefix+"_mcycles",w.cycles) &&
                w.total>=w.peak && w.peak>=0 && (w.cycles>=0 || w.cycles==-1) &&
                (w.count ? w.step>0 : !w.step && !w.total && !w.cycles);
        };
        Calls f,d;
        unsigned base,m,t;
        if (!sample("fd",f) || !sample("dc",d) || !d.count || f.count>d.count ||
            !field("logic",base,true) || !field("method",m,true) || !field("table",t,true) ||
            !base || (f.count ? !m || !t : m || t) || (in>>word)) return false;
        pending=f;
        selected=fd.merge(f);
        if (selected) {
            triggerPeak.clear();
            triggerId.clear();
            actionPeak.clear();
            spawnCost.clear();
            logic=base;
            method=m;
            table=t;
        }
        pendingDc=d;
        selectedDc=dc.merge(d);
        if (selectedDc) {
            dcPeak.clear();
            releasePeak.clear();
            deathCost.clear();
        }
        return true;
    }
    bool queues(std::istringstream &in,const std::string &line) {
        const char *keys[]={"dc_step","total_ms","queue1","queue2","timers","rest","n1","n2","nt"};
        double a[9];
        if (!pendingDc.count || !read_values(in,keys,a,6) || a[0]!=pendingDc.step ||
            a[1]!=pendingDc.peak || std::abs(std::accumulate(a+2,a+6,0.)-a[1])>0.00251)
            return false;
        ++dcWindows;
        releaseStep=pendingDc.step;
        releaseBudget=a[2];
        if (selectedDc) dcPeak=line;
        pendingDc.count=0;
        return true;
    }
    bool trigger(std::istringstream &in,const std::string &line) {
        const char *keys[]={"fd_step","total_ms","update","queue","list1","list2","list3","list4","extra","rest"};
        double a[10];
        // Eight durations and the total are rounded independently to 1 us.
        if (!pending.count || !read_values(in,keys,a) || a[0]!=pending.step ||
            a[1]!=pending.peak || std::abs(std::accumulate(a+2,a+10,0.)-a[1])>0.00451)
            return false;
        ++breakdowns;
        idStep=pending.step;
        actionStep=pending.step;
        actionBudget=a[3];
        if (selected) triggerPeak=line;
        return true;
    }
    bool identify(std::istringstream &in,const std::string &line) {
        const char *keys[]={"fd_step","raw","actions"};
        double a[3];
        if (!idStep || !read_values(in,keys,a) || a[0]!=idStep ||
            a[1]>4294967295. || a[2]>65536 ||
            std::floor(a[1])!=a[1] || std::floor(a[2])!=a[2]) return false;
        const int low=int(unsigned(a[1])&0xffffff);
        if (selected) triggerId=line+" low24="+std::to_string(low>=0x800000 ? low-0x1000000 : low);
        idStep=0;
        return true;
    }
    bool inner(std::istringstream &in,const std::string &line,bool action) {
        const char *ak[]={"fd_step","n","total_ms","peak_ms","index","type","table","method"};
        const char *rk[]={"dc_step","n","total_ms","peak_ms","table","method","check_n","check_ms","check_peak_ms"};
        double a[8],r[9];
        auto integer=[](double x){return x<=4294967295. && x==std::floor(x);};
        if (action) {
            if (!actionStep || !read_values(in,ak,a) || a[0]!=actionStep || !a[1] || !integer(a[1]) ||
                a[2]>actionBudget || a[3]>a[2] || !integer(a[4]) || !integer(a[5]) || !a[6] || !a[7]) return false;
            eventStep=actionStep;
            eventBudget=a[2];
            spawning=true;
            actionStep=0;
            if (selected) actionPeak=line;
        } else {
            if (!releaseStep || !read_values(in,rk,r) || r[0]!=releaseStep || !integer(r[1]) ||
                !integer(r[6]) || (!r[1] && !r[6]) || r[3]>r[2] || r[8]>r[7] ||
                r[2]+r[7]>releaseBudget+0.00101 || (!r[6] && r[7]) ||
                (r[1] ? !r[4] || !r[5] : r[2] || r[4] || r[5])) return false;
            eventStep=releaseStep;
            eventBudget=r[7];
            spawning=false;
            releaseStep=0;
            if (selectedDc) releasePeak=line;
        }
        return true;
    }
    bool event(std::istringstream &in,const std::string &line,bool spawn) {
        const char *sk[]={"step","squad_n","squad_ms","squad_peak","car_n","car_ms","car_peak"};
        const char *dk[]={"step","killed_n","killed_ms","killed_peak","burn_n","burn_ms","burn_peak"};
        double a[7];
        if (!eventStep || spawning!=spawn || !(spawn ? read_values(in,sk,a) : read_values(in,dk,a)) ||
            a[0]!=eventStep || a[2]+a[5]>eventBudget+0.00101 || (!a[1] && !a[4])) return false;
        for (int i:{1,4}) if (a[i]!=std::floor(a[i]) || a[i]>4294967295. ||
            (!a[i] && a[i+1]) || a[i+2]>a[i+1]) return false;
        if (spawn && selected) spawnCost=line;
        if (!spawn && selectedDc) deathCost=line;
        eventStep=0;
        return true;
    }
};

struct Route {
    CallReport calls;
    double callsEnd=-1;
    double matrices=0,previousUs=0,currentUs=0;
    int namesMode=-1;
    double nameCalls=0,skippedCopies=0;
    std::vector<View> views;
    int expected=0;
    bool complete=false, invalid=false, haveSlow=false, havePeak=false;
    Frames window;
    double peak=0, after=0;
    std::string peakLine, tail, currentPeak, gap;
    double gapBudget=-1, largestGap=-1;
    std::string largestGapLine, checkpoint;
    bool matches(const std::string &key) const {
        if (key=="static" || key=="motion" || key=="detailed") return checkpoint=="12_01";
        return checkpoint==key;
    }
    bool consume(const std::string &line) {
        std::istringstream in(line);
        std::string tag, name;
        in>>tag;
        if (tag!="trigger_parts:") calls.pending.count=0;
        if (tag!="trigger_id:") calls.idStep=0;
        if (tag!="trigger_id:" && tag!="action_peak:") calls.actionStep=0;
        if (tag!="release_peak:") calls.releaseStep=0;
        if (tag!="spawn_cost:" && tag!="death_cost:") calls.eventStep=0;
        if (tag!="trigger_parts:" && tag!="trigger_id:" && tag!="action_peak:" && tag!="spawn_cost:" && tag!="dc_parts:") calls.pendingDc.count=0;
        if (tag=="bench:") {
            in>>name;
            if (name=="load") {
                if (!checkpoint.empty() || !(in>>checkpoint)) return false;
                expected=checkpoint=="12_01"?3:1;
            } else if (name=="reload") {
                std::string save;
                if (!(in>>save) || save!=checkpoint || !views.empty()) return false;
                checkpoint+="_reload";
            } else if (name=="view") {
                unsigned n;
                if (complete || haveSlow || !(in>>n>>name) || name!="at" ||
                    n!=views.size()+1 || n>3) return false;
                views.emplace_back();
                callsEnd=-1;
                gapBudget=-1;
                havePeak=false;
            } else if (name=="complete") {
                if (complete || haveSlow) return false;
                complete=true;
            } else if (name=="cancelled:") return false;
            return true;
        }
        if (views.empty() || complete) return true;
        View &v=views.back();
        if (tag=="inverse_cpp:") {
            const char *keys[]={"n","previous_us","current_us","mismatch"};
            double a[4];
            if (!read_values(in,keys,a) || !a[0] || a[0]>4096 || a[0]!=std::floor(a[0]) || a[3]) return false;
            matrices+=a[0];
            previousUs+=a[1];
            currentUs+=a[2];
        } else if (tag=="names:") {
            const char *keys[]={"enabled","handle","base","lookup","skip_handle","skip_base","skip_lookup"};
            double a[7];
            if (!read_values(in,keys,a) || (a[0]!=0 && a[0]!=1) ||
                (namesMode>=0 && namesMode!=a[0])) return false;
            namesMode=int(a[0]);
            for (int i=1;i<=3;++i) {
                if (a[i+3]>a[i] || (!namesMode && a[i+3]) || a[i]>4294967295. ||
                    std::floor(a[i])!=a[i] || std::floor(a[i+3])!=a[i+3]) return false;
                nameCalls+=a[i];
                skippedCopies+=a[i+3];
            }
        } else if (tag=="cpu:" && v.windows>1) {
            const char *keys[]={"map","game_s","pid","tid","wall_s","process_pct","simulation_thread_pct","affinity","thread_mask"};
            double a[9];
            if (read_values(in,keys,a) && a[4]>0) {
                v.seconds+=a[4];
                v.process+=a[4]*a[5];
                v.simulation+=a[4]*a[6];
            }
        } else if (tag=="slow:") {
            const char *keys[]={"matched","total_ms","sim_ms","scene_ms"};
            if (haveSlow || !read_values(in,keys,window.slow)) return false;
            haveSlow=true;
        } else if (tag=="pacing:") {
            unsigned n;
            if (!haveSlow || std::sscanf(line.c_str(),"pacing: n=%u",&n)!=1 || !n || n>8192) return false;
            if (!(in>>name) || name!="n="+std::to_string(n) || !(in>>name) || name!="truncated=0" ||
                !(in>>name) || name!="us") return false;
            for (unsigned i=0;i<n;i++) {
                long long t;
                if (!(in>>t) || t<1 || t>4294967295LL) return false;
                window.us.push_back(unsigned(t));
            }
            if (in>>name) return false;
            if (v.windows++) v.frames.merge(window);
            window=Frames{};
            haveSlow=havePeak=false;
            callsEnd=-1;
            gapBudget=-1;
        } else if (tag=="sim_peak:") {
            const char *keys[]={"map","game_s","total_ms","before_ms","ai_ms","active_ms","visibility_ms","after_ms"};
            double a[8];
            if (!read_values(in,keys,a) || std::abs(std::accumulate(a+3,a+8,0.)-a[2])>0.0031) return false;
            havePeak=true;
            callsEnd=a[1];
            gapBudget=-1;
            after=a[7];
            currentPeak="view="+std::to_string(views.size())+" "+line;
            if (a[2]>peak) {
                peak=a[2];
                peakLine=currentPeak;
                tail.clear();
                gap.clear();
            }
        } else if (tag=="sim_tail:") {
            const char *keys[]={"c1970","gap80","d95d0","eaba0","e31b0","eae80","e1130","gap68","dc640","gapa0","final","rest"};
            double a[12];
            if (!havePeak || !read_values(in,keys,a) ||
                std::abs(std::accumulate(a,a+12,0.)-after)>0.0066) return false;
            if (currentPeak==peakLine) tail=line;
            gapBudget=a[7];
            havePeak=false;
        } else if (tag=="gap68:") {
            const char *keys[]={"mask","fce2","fd07","fd35","rest"};
            double a[5];
            if (gapBudget<0 || !read_values(in,keys,a) ||
                (a[0]!=0 && a[0]!=3 && a[0]!=7) ||
                (!a[0] && (a[1] || a[2])) || (a[0]!=7 && a[3]) ||
                std::abs(std::accumulate(a+1,a+5,0.)-gapBudget)>0.0026) return false;
            if (currentPeak==peakLine) gap=line;
            if (gapBudget>largestGap) {
                largestGap=gapBudget;
                largestGapLine=currentPeak+" "+line;
            }
            gapBudget=-1;
        } else if (tag=="tail_calls:") {
            if (callsEnd<0 || !calls.read(in,callsEnd)) return false;
            callsEnd=-1;
        } else if (tag=="trigger_parts:") {
            if (!calls.trigger(in,line)) return false;
            calls.pending.count=0;
        } else if (tag=="trigger_id:") {
            if (!calls.identify(in,line)) return false;
        } else if (tag=="dc_parts:") {
            if (!calls.queues(in,line)) return false;
        } else if (tag=="action_peak:" || tag=="release_peak:") {
            if (!calls.inner(in,line,tag=="action_peak:")) return false;
        } else if (tag=="spawn_cost:" || tag=="death_cost:") {
            if (!calls.event(in,line,tag=="spawn_cost:")) return false;
        } else if (tag=="main_parts:") {
            const char *keys[]={"total_ms","objects_ms","batches_ms","aux_ms","other_ms"};
            double a[5];
            if (!read_values(in,keys,a) || std::abs(std::accumulate(a+1,a+5,0.)-a[0])>0.00026) return false;
            for (int i=0;i<5;i++) v.sums[i]+=a[i];
            ++v.draws;
        }
        return true;
    }

    bool valid() const {
        return !invalid && complete && expected && int(views.size())==expected && peak>0 &&
            std::all_of(views.begin(),views.end(),[](const View &v){return !v.frames.us.empty();});
    }
    void print(const Reference *base=nullptr) {
        Frames all;
        std::puts("View Frames FPS Low1% Low0.1% >100ms >200ms Max_ms Matched SlowAvg_ms SlowSim_ms SlowScene_ms");
        int index=0;
        for (auto &v:views) {
            all.merge(v.frames);
            v.frames.print(std::to_string(++index).c_str());
        }
        all.print("All",base);
        std::puts(peakLine.c_str());
        if (!tail.empty()) std::puts(tail.c_str());
        if (!gap.empty()) std::puts(gap.c_str());
        if (largestGap>=0 && largestGapLine!=peakLine+" "+gap)
            std::printf("Largest sampled gap68 %.3f ms: %s\n",largestGap,largestGapLine.c_str());
        if (base && largestGap<0) std::puts("No gap68 breakdown available");
        calls.fd.print("FD35");
        if (calls.breakdowns) std::printf("FD35 windows_with_parts=%u %s\n",calls.breakdowns,
            calls.triggerPeak.empty() ? "peak breakdown unavailable" : calls.triggerPeak.c_str());
        if (!calls.triggerId.empty()) std::puts(calls.triggerId.c_str());
        if (!calls.actionPeak.empty()) std::puts(calls.actionPeak.c_str());
        if (!calls.spawnCost.empty()) std::puts(calls.spawnCost.c_str());
        if (calls.fd.count) std::printf("FD35 logic=%08X method=%08X table=%08X\n",
            calls.logic,calls.method,calls.table);
        calls.dc.print("DC640");
        if (calls.dcWindows) std::printf("DC640 windows_with_parts=%u %s\n",calls.dcWindows,
            calls.dcPeak.empty() ? "peak breakdown unavailable" : calls.dcPeak.c_str());
        if (!calls.releasePeak.empty()) std::puts(calls.releasePeak.c_str());
        if (!calls.deathCost.empty()) std::puts(calls.deathCost.c_str());
        if (matrices) std::printf("Inverse replay n=%.0f previous_ns=%.2f current_ns=%.2f\n",
            matrices,1000*previousUs/matrices,1000*currentUs/matrices);
        if (namesMode>=0) std::printf("Names enabled=%d calls=%.0f no_copy=%.0f\n",namesMode,nameCalls,skippedCopies);
        index=0;
        for (const auto &v:views) {
            ++index;
            if (v.seconds>0) std::printf("CPU view=%d process_pct=%.2f simulation_pct=%.2f other_pct=%.2f\n",
                index,v.process/v.seconds,v.simulation/v.seconds,(v.process-v.simulation)/v.seconds);
            if (!v.draws) continue;
            std::printf("MainDraw view=%d samples=%u total/objects/batches/aux/other_ms",index,v.draws);
            for (double sum:v.sums) std::printf(" %.4f",sum/v.draws);
            std::puts("");
        }
    }
};

// Keep the last ordinary session even when automated routes were run afterwards.
struct Battle {
    struct Window {
        double map,seconds,units,frames,ms,maximum,ticks,sim,active,visibility;
    };
    std::vector<Window> rows;
    unsigned skipped=0;
    void add(std::istringstream &in) {
        const char *keys[]={"map","game_s","units","squads","vehicles","frames","avg_ms","p95_ms",
            "max_ms","truncated","sim_ticks","sim_total_ms","sim_avg_ms","sim_max_ms","present_calls",
            "present_total_ms","present_avg_ms","present_max_ms","ai_calls","ai_total_ms","active_calls",
            "active_total_ms","visibility_calls","visibility_total_ms","active_parts_n","active_manager_ms","active_lists_ms"};
        double a[27];
        if (!read_values(in,keys,a) || !a[5] || !a[6] || a[9] || !a[10] ||
            a[20]!=a[10] || a[22]!=a[10]) {
            ++skipped;
            return;
        }
        rows.push_back({a[0],a[1],a[2],a[5],a[6],a[8],a[10],a[11],a[21],a[23]});
    }
    bool print() const {
        std::puts("Map Game_s Units Frames FPS Max_ms Sim_ms/step Active_ms/step Visibility_ms/step");
        double frames=0,ms=0;
        for (const auto &w:rows) {
            std::printf("%.0f %.1f %.0f %.0f %.2f %.3f %.3f %.3f %.3f\n",w.map,w.seconds,
                w.units,w.frames,1000/w.ms,w.maximum,w.sim/w.ticks,w.active/w.ticks,w.visibility/w.ticks);
            frames+=w.frames;
            ms+=w.frames*w.ms;
        }
        std::printf("Windows=%zu skipped=%u frames=%.0f FPS=%.2f\n",rows.size(),skipped,frames,ms?1000*frames/ms:0);
        return !rows.empty();
    }
};

Battle read_battle(std::istream &input) {
    Battle last,current;
    bool ordinary=false;
    std::string line;
    while (std::getline(input,line)) {
        const auto pos=line.find("[wto.dll] ");
        if (pos==std::string::npos) continue;
        std::istringstream in(line.substr(pos+10));
        std::string tag;
        in>>tag;
        if (tag=="version") {
            if (ordinary) last=std::move(current);
            current=Battle{};
            ordinary=true;
        } else if (tag=="bench:") ordinary=false;
        else if (ordinary && tag=="perf:" && line.find("perf: map=",pos)!=std::string::npos) current.add(in);
    }
    if (input.bad()) return {};
    return ordinary ? current : last;
}

Route read_route(std::istream &input) {
    Route route;
    std::string line;
    const std::string marker="[wto.dll] ";
    while (std::getline(input,line)) {
        auto pos=line.find(marker);
        if (pos==std::string::npos) continue;
        line.erase(0,pos+marker.size());
        if (line.compare(0,8,"version ")==0) route=Route{};
        else if (!route.invalid && !route.consume(line)) route.invalid=true;
    }
    if (input.bad()) route.invalid=true;
    return route;
}
}

#include "report_cli.h"
#ifndef WTO_REPORT_TEST
int main(int argc,char **argv) {
    if (argc>=2 && (std::string(argv[1])=="--report" || std::string(argv[1])=="--compare")) return reports::cli(argc,argv);
    if (argc==3 && std::string(argv[1])=="--threads") return threads::watch(argv[2]);
    const auto *base=argc==3 ? reference(argv[2]) : nullptr;
    const bool battle=argc==3 && std::string(argv[2])=="--battle";
    if (argc!=2 && !base && !battle) {std::fputs("Usage: battle_report.exe wto_log.txt [route|--battle]\n",stderr);return 2;}
    std::ifstream input(argv[1]);
    if (!input) {std::fputs("Cannot open log\n",stderr);return 2;}
    if (battle) return read_battle(input).print()?0:1;
    auto route=read_route(input);
    if (!route.valid()) {std::fputs("Incomplete or invalid last benchmark\n",stderr);return 1;}
    if (base && !route.matches(base->name)) {std::fputs("Wrong checkpoint for comparison\n",stderr);return 1;}
    route.print(base);
    return 0;
}
#endif
