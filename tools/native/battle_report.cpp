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
bool read_values(std::istringstream &in,const char *const (&keys)[N],double (&values)[N]) {
    std::string word;
    for (size_t i=0;i<N;i++) {
        const std::string prefix=std::string(keys[i])+"=";
        if (!(in>>word) || word.compare(0,prefix.size(),prefix)) return false;
        std::istringstream number(word.substr(prefix.size()));
        if (!(number>>values[i]) || !number.eof() || !std::isfinite(values[i]) || values[i]<0) return false;
    }
    return !(in>>word);
}

struct Route {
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
        if (tag=="cpu:" && v.windows>1) {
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
            gapBudget=-1;
        } else if (tag=="sim_peak:") {
            const char *keys[]={"map","game_s","total_ms","before_ms","ai_ms","active_ms","visibility_ms","after_ms"};
            double a[8];
            if (!read_values(in,keys,a) || std::abs(std::accumulate(a+3,a+8,0.)-a[2])>0.0031) return false;
            havePeak=true;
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

#ifndef WTO_REPORT_TEST
int main(int argc,char **argv) {
    if (argc==3 && std::string(argv[1])=="--threads") return threads::watch(argv[2]);
    const auto *base=argc==3 ? reference(argv[2]) : nullptr;
    if (argc!=2 && !base) {std::fputs("Usage: battle_report.exe wto_log.txt [route]\n",stderr);return 2;}
    std::ifstream input(argv[1]);
    if (!input) {std::fputs("Cannot open log\n",stderr);return 2;}
    auto route=read_route(input);
    if (!route.valid()) {std::fputs("Incomplete or invalid last benchmark\n",stderr);return 1;}
    if (base && !route.matches(base->name)) {std::fputs("Wrong checkpoint for comparison\n",stderr);return 1;}
    route.print(base);
    return 0;
}
#endif
