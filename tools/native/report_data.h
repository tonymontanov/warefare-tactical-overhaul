#pragma once
#include <map>
#include <set>
#include <ctime>
#include <iomanip>
#include <filesystem>
#include <iostream>
#include <cstdlib>
#include <cstdint>
#include <cctype>
namespace reports {
using namespace std;
using Text=vector<string>;
using Table=vector<Text>;
using Numbers=vector<double>;
string num(double d,int digits=4,bool fixedWidth=false){
    char b[384];
    snprintf(b,sizeof b,"%.*f",digits,d);
    string s=b;
    if(!fixedWidth && digits){
        while(s.back()=='0')s.pop_back();
        if(s.back()=='.')s.pop_back();
    }
    return s;
}
string show(double n,int p=2){return n<0?"-":num(n,p,true);}
Text split(const string &s){
    istringstream in(s);
    Text t;
    for(string k;in>>k;)t.push_back(k);
    return t;
}
string join(const Text &t,const string &sep=" "){
    string s;
    for(const auto &v:t){if(!s.empty())s+=sep;s+=v;}
    return s;
}
void append(Text &a,const Text &b){a.insert(a.end(),b.begin(),b.end());}
struct Row {
    map<string,double> data;
    map<string,string> raw;
    string time;
    long long seconds=0;
    double get(const string &k,double fallback=-1)const{
        auto i=data.find(k);return i==data.end()?fallback:i->second;
    }
    double operator[](const string &k)const{return get(k);}
    string str(const string &k,string alt="-")const{
        auto i=raw.find(k);return i==raw.end()?alt:i->second;
    }
    bool has(const string &keys)const{
        for(auto &k:split(keys))if(get(k)<0)return false;
        return true;
    }
    void merge(const Row &r){
        for(auto &p:r.data)data[p.first]=p.second;
        for(auto &p:r.raw)raw[p.first]=p.second;
    }
    string mask()const{return get("affinity")>0?num(get("affinity")):"-";}
    bool scene()const{
        return !get("skipped",0)&&get("scene_parts_n")>0&&get("scene_parts_n")==get("scene_n")&&
            get("scene_n")==get("to_present_n")&&has("scene_start_ms scene_main_ms scene_layers_ms scene_end_ms");
    }
    bool frames()const{return get("frames")>0&&get("avg_ms")>0&&!get("truncated");}
};
struct Event:Row{
    string tag,msg;
    explicit Event(const string &line,bool hw=false){
        auto pos=line.find("[wto.dll] ");
        if(pos==string::npos&&!hw)return;
        msg=hw?line:line.substr(pos+10);
        istringstream in(msg);
        if(!hw)in>>tag;
        string token;
        while(in>>token){
            auto p=token.find('=');
            if(p==string::npos)continue;
            auto k=token.substr(0,p),v=token.substr(p+1);
            raw[k]=v;
            char *end=nullptr;
            double n=strtod(v.c_str(),&end);
            if(end!=v.c_str()&&!*end&&isfinite(n))data[k]=n;
        }
        if(line.size()>=19&&line[4]=='-'&&(hw||tag=="perf:")){
            tm t{};
            if(sscanf(line.c_str(),"%d-%d-%d %d:%d:%d",&t.tm_year,&t.tm_mon,&t.tm_mday,&t.tm_hour,&t.tm_min,&t.tm_sec)==6){
                t.tm_year-=1900;--t.tm_mon;
                seconds=_mkgmtime(&t);
                time=line.substr(11,8);
            }
        }
    }
    bool starts(const string &s)const{return msg.rfind(s,0)==0;}
};
using Log=vector<Event>;
Log parse(istream &in,bool latest=true,bool hw=false){
    Log events;
    Text pending;
    for(string s;getline(in,s);){
        if(!s.empty()&&s.back()=='\r')s.pop_back();
        if(latest&&s.find("[wto.dll] version ")!=string::npos)pending.clear();
        if(!hw&&s.find("[wto.dll] ")==string::npos)continue;
        if(latest)pending.push_back(std::move(s));else events.emplace_back(s,hw);
    }
    for(auto &line:pending)events.emplace_back(line,hw);
    return events;
}
using Rows=vector<Row>;
template<class F> bool every(const Rows &g,F f){return all_of(g.begin(),g.end(),f);}
double sum(const Rows &g,string k){long double s=0;for(auto&r:g)s+=r[k];return double(s);}
double median(Numbers v){
    if(v.empty())return -1;
    sort(v.begin(),v.end());
    return (v[v.size()/2]+v[(v.size()-1)/2])/2;
}
string med(const Rows &g,string k){
    Numbers a;for(auto&r:g){if(r[k]<0)return "-";a.push_back(r[k]);}
    return num(median(a));
}
string total(const Rows &g,string k,bool largest=false){
    double t=0;for(auto&r:g){if(r[k]<0)return "-";t=largest?max(t,r[k]):t+r[k];}
    return num(t);
}
Rows latest(const Log &l){
    Rows g;
    for(auto &e:l)if(e["game_s"]>=0){
        if(e.starts("perf: map="))g.push_back(e);
        else if(!g.empty()&&g.back()["map"]==e["map"]&&g.back()["game_s"]==e["game_s"])g.back().merge(e);
    }
    return g;
}
vector<Rows> groupRows(const Rows &rows,bool views){
    vector<Rows> groups;bool fresh=true;
    const Row *prev=nullptr;
    for(auto &r:rows){
        if(!views){groups.push_back({r});continue;}
        bool good=prev&&r.frames()&&r.scene()&&r.mask()==prev->mask()&&r.seconds>prev->seconds&&
                  r.seconds-prev->seconds<=12&&r["game_s"]>(*prev)["game_s"];
        if(good)for(auto k:{"pid","map","camera_x","camera_y"})
            if(!r.data.count(k)||!prev->data.count(k)||r[k]!=(*prev)[k])good=false;
        if(good){
            if(fresh)groups.emplace_back();
            groups.back().push_back(r);
        }
        prev=&r;fresh=!good;
    }
    return groups;
}
const string sceneKeys="scene_start_ms scene_main_ms scene_layers_ms scene_end_ms";
const string mainKeys="main_prepare_ms main_before_draw_ms main_draw_ms main_after_draw_ms";
const string activeKeys="active_manager_ms active_lists_ms";
const string shadeKeys="shadow_prepare_ms shadow_draw_ms shadow_finish_ms";
const Text passKeys={"pass43840","pass48400","pass44fc0"};
bool validPass(const Row &r,bool shade){
    double n=r["before_parts_n"],elapsed=0;
    if(!r.frames()||!r.scene()||n!=r["main_parts_n"]||n!=r["scene_parts_n"])return false;
    for(auto &p:passKeys){
        double c=r[p+"_n"],t=r[p+"_ms"];
        if(c<0||c>n||t<0||(!c&&t))return false;
        elapsed+=t;
    }
    if(elapsed>r["main_before_draw_ms"]+.00201)return false;
    if(!shade)return true;
    return r["pass48400_n"]>0&&r["shadow_parts_n"]==r["pass48400_n"]&&r.has(shadeKeys)&&
        abs(r["shadow_prepare_ms"]+r["shadow_draw_ms"]+r["shadow_finish_ms"]-r["pass48400_ms"])<=.00201;
}
Table windows(const Log &log,const Log &hw,bool views,string mode){
    Table out;
    for(const auto &g:groupRows(latest(log),views)){
        auto &r=g.front();
        if(!r.frames())continue;
        double frames=sum(g,"frames"),ms=0;
        for(auto &a:g)ms+=a["frames"]*a["avg_ms"];
        ms/=frames;
        Text t={r.time,num(r["map"]),num(r["game_s"])};
        auto cols=[&](string keys,bool enabled){
            for(auto &k:split(keys))t.push_back(enabled?show(sum(g,k)/frames):"-");
        };
        bool shade=mode=="--shadows",passes=shade||mode=="--passes";
        if(passes||views){
            append(t,{r.str("camera_x"),r.str("camera_y")});
            if(passes){
                if(!every(g,[&](auto &a){return validPass(a,shade);}))continue;
                append(t,{r.mask(),num(g.size()),num(frames)});
                if(shade)t.push_back(num(sum(g,"shadow_parts_n")));
                t.push_back(show(1000/ms));
                if(shade){
                    cols("pass48400_ms "+shadeKeys,true);
                    bool lists=every(g,[](auto &a){return a["shadow_lists_n"]==a["shadow_parts_n"]&&a.has("shadow_input shadow_output");});
                    for(auto k:{"shadow_input","shadow_output"})t.push_back(lists?show(sum(g,k)/sum(g,"shadow_parts_n"),1):"-");
                }else{
                    double rest=sum(g,"main_before_draw_ms");
                    t.push_back(show(rest/frames));
                    for(auto&p:passKeys){double v=sum(g,p+"_ms");t.push_back(show(v/frames));rest-=v;}
                    t.push_back(show(max(0.,rest)/frames));
                    for(auto&p:passKeys)t.push_back(num(sum(g,p+"_n")));
                }
                out.push_back(t);continue;
            }
            append(t,{num(g.size()),r.mask(),show(1000/ms),show(ms)});
        }else{
            append(t,{num(r["units"]),show(1000/ms),show(ms)});
            auto phase=[&](string k,string count,bool ok=true){t.push_back(ok&&r[count]>0?show(r[k]/frames):"-");};
            for(string p:{"sim","ai","active","visibility","present"})phase(p+"_total_ms",p=="sim"?"sim_ticks":p+"_calls");
            for(string p:{"to_present","to_step"})phase(p+"_ms",p+"_n",!r.get("skipped",0));
            for(auto p:{"pre_scene_ms","scene_to_present_ms"})phase(p,"scene_n",!r.get("skipped",0)&&r["scene_n"]==r["to_present_n"]);
            double gpu=0,n=0;
            for(auto&s:hw)if(s.data.count("pid")&&s["pid"]==r["pid"]&&s["gpu3d_peak_pct"]>=0&&s.seconds<=r.seconds&&s.seconds>r.seconds-frames*ms/1000){
                gpu+=s["gpu3d_peak_pct"];++n;
            }
            append(t,{show(r["simulation_thread_pct"]),show(r["process_pct"]),n?show(gpu/n):"-",r.mask(),r.str("camera_x"),r.str("camera_y")});
        }
        cols(sceneKeys,r.scene());
        cols(mainKeys,every(g,[](auto &a){return a.scene()&&a["main_parts_n"]==a["scene_parts_n"]&&a.has(mainKeys);}));
        cols(activeKeys,every(g,[](auto &a){return a["active_parts_n"]>0&&a["active_parts_n"]==a["active_calls"]&&
            a["active_calls"]==a["sim_ticks"]&&a.has(activeKeys);}));
        out.push_back(t);
    }
    return out;
}
struct Frames {
    vector<unsigned> times;
    Rows slows;
    bool complete=true;
    Text score(string name){
        sort(times.rbegin(),times.rend());
        size_t n=times.size();
        auto fps=[&](size_t k){return num(1e6*k/accumulate(times.begin(),times.begin()+k,0.),2);};
        auto over=[&](unsigned x){return num(count_if(times.begin(),times.end(),[&](unsigned a){return a>x;}));};
        Text t={name,num(n),fps(n),fps((n+99)/100),fps((n+999)/1000),over(100000),over(200000),num(times.front()/1000.)};
        double count=sum(slows,"matched");
        t.push_back(complete?num(count):"-");
        for(auto &k:{"total_ms","sim_ms","scene_ms"})t.push_back(complete&&count?num(sum(slows,k)/count,2):"-");
        return t;
    }
};
Table pacing(const Log &log){
    vector<Frames> g;
    bool done=false;size_t windows=0,expected=0;
    const Row *slow=nullptr;
    for(auto&e:log){
        if(e.starts("bench: load "))expected=e.starts("bench: load 12_01")?3:1;
        if(e.starts("bench: view ")){
            if(done||(!g.empty()&&windows<2)||!e.starts("bench: view "+to_string(g.size()+1)+" at "))return {};
            g.emplace_back();windows=0;
        }
        if(e.starts("bench: complete"))done=true;
        if(g.empty()||done)continue;
        if(e.tag=="slow:"){
            if(!e.has("matched total_ms sim_ms scene_ms"))return {};
            slow=&e;
        }
        if(e.tag=="pacing:"){
            auto v=split(e.msg);
            if(v.size()<5||v[1]!="n="+to_string(v.size()-4)||v[2]!="truncated=0"||v[3]!="us")return {};
            for(size_t i=4;i<v.size();++i){
                auto x=strtoull(v[i].c_str(),nullptr,10);
                if(!x||x>4294967295ULL||v[i].find_first_not_of("0123456789")!=string::npos)return {};
                if(windows)g.back().times.push_back(unsigned(x));
            }
            if(windows++){if(slow)g.back().slows.push_back(*slow);else g.back().complete=false;}
            slow=nullptr;
        }
    }
    if(!done||windows<2||(expected&&g.size()!=expected))return {};
    Table out;Frames all;
    for(auto &a:g){
        out.push_back(a.score(num(out.size()+1)));
        all.times.insert(all.times.end(),a.times.begin(),a.times.end());
        all.slows.insert(all.slows.end(),a.slows.begin(),a.slows.end());all.complete&=a.complete;
    }
    out.push_back(all.score("All"));return out;
}
Table phases(const Log &log){
    Table out;int view=0;Numbers peak;
    map<int,Rows> draws;
    for(auto&e:log){
        if(e.starts("bench: view "))++view;
        if(e.starts("bench: complete"))view=0;
        if(!view||(e.tag!="sim_peak:"&&e.tag!="main_parts:"))continue;
        bool sim=e.tag=="sim_peak:";
        auto keys=split(sim?"before_ms ai_ms active_ms visibility_ms after_ms":"objects_ms batches_ms aux_ms other_ms");
        Numbers p={e["total_ms"],double(view),e["game_s"]};
        for(auto&k:keys){if(e[k]<0)return {};p.push_back(e[k]);}
        if(abs(accumulate(p.begin()+3,p.end(),0.)-p[0])>.0031)return {};
        if(sim&&!e.data.count("game_s"))return {};
        if(sim)peak=max(peak,p);else draws[view].push_back(e);
    }
    if(!peak.empty()){
        out.push_back(split("Peak_ms View WindowEnd_s Before AI Active Visibility After"));
        out.emplace_back();for(double n:peak)out.back().push_back(num(n));
    }
    if(!draws.empty())out.push_back(split("View Samples Mean_ms Objects Batches Aux Other"));
    for(auto&[index,g]:draws){
        Text t={num(index),num(g.size())};
        for(auto k:{"total_ms","objects_ms","batches_ms","aux_ms","other_ms"})t.push_back(num(sum(g,k)/g.size()));
        out.push_back(t);
    }
    return out;
}
}
