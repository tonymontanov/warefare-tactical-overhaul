#pragma once
#include "report_data.h"
namespace reports {
const string prep="total_ms boxes large box_ms state_ms collect_ms four four_ms one one_ms keys lookup_ms adds append_ms";
const string stream="batches meshes bytes vertices triangles total_ms setup_ms fill_ms copy_ms pack_ms submit_ms draw_ms";
const string skin="total_ms skin_n skin_ms material_n material_ms same static_n static_ms";
const string tails="tail552e0_ms tail538b0_ms";
Table shadows(const Log &l,string mode){
    bool done=false,isPrep=mode=="--shadow-prep",isSkin=mode=="--shadow-samples";
    string keys=isPrep?prep:isSkin?skin:stream;
    string tag=isPrep?"shadow_prep:":isSkin?"shadow_sample:":mode=="--main-stream"?"main_stream:":"shadow_stream:";
    vector<Rows> groups;
    vector<int> bad;
    for(auto&e:l){
        if(e.starts("bench: view ")){
            if(!e.starts("bench: view "+to_string(groups.size()+1)+" at "))return {};
            groups.emplace_back();bad.push_back(0);
        }
        if(e.starts("bench: complete"))done=true;
        if(done||groups.empty()||e.tag!=tag)continue;
        Row r=e;
        bool ok=e.has(keys);
        if(isPrep)ok=ok&&e["large"]<=e["boxes"]&&e["keys"]==e["adds"]&&
            e["lookup_ms"]+e["append_ms"]<=e["one_ms"]+.00016&&
            e["box_ms"]+e["state_ms"]+e["collect_ms"]+e["four_ms"]+e["one_ms"]<=e["total_ms"]+.00031;
        else if(isSkin){
            bool tail=e.data.count("tail552e0_ms")||e.data.count("tail538b0_ms");
            ok=ok&&(!tail||e.has(tails))&&e["same"]<=e["material_n"]&&e["material_n"]==e["static_n"]&&
                e["skin_ms"]+e["material_ms"]+e["static_ms"]+e.get("tail552e0_ms",0)+e.get("tail538b0_ms",0)<=e["total_ms"]+.00301;
        }else{
            double rem=e["total_ms"]-e["setup_ms"]-e["fill_ms"]-e["submit_ms"]-e["draw_ms"];
            ok=ok&&!e.get("invalid",0)&&e["copy_ms"]+e["pack_ms"]<=e["fill_ms"]+.00016&&rem>=-.00026;
            r.data["other_ms"]=max(0.,rem);
        }
        if(ok)groups.back().push_back(r);else if(!isSkin)++bad.back();
    }
    Table out;
    if(!done||groups.size()!=3)return {};
    for(int i=0;i<3;i++){
        auto &g=groups[i];
        if(g.empty()){if(!bad[i])return {};continue;}
        Text t={num(i+1),num(g.size())};
        if(!isSkin)t.push_back(num(bad[i]));
        for(auto&k:split(keys+(isSkin?" "+tails:isPrep?"":" other_ms")))t.push_back(med(g,k));
        if(isPrep){
            append(t,{total(g,"corners"),total(g,"repeats"),bad[i]?"-":total(g,"failed",true),total(g,"bypassed")});
            if(every(g,[](auto &r){return r.has("matched emitted overflow clip_failed")&&r["clip_failed"]<=1&&
                r.get("bypassed",0)>=0&&r.get("bypassed",0)+r["matched"]+r["overflow"]<=r["large"];})){
                double a=sum(g,"large"),b=sum(g,"matched");
                append(t,{num(a),num(b),a?num(100*b/a,2):"0",total(g,"emitted"),total(g,"overflow"),total(g,"clip_failed",true)});
            }else t.insert(t.end(),6,"-");
        }else if(!isSkin)t.push_back(total(g,"checked"));
        out.push_back(t);
    }
    return out;
}
struct Sample{
    Row r;
    map<string,Row> states,groups,shapes,aux;
    Text stateOrder,groupOrder,shapeOrder;
    void put(map<string,Row> &m,Text &order,string key,const Row &row){
        if(!m.count(key))order.push_back(key);
        m[key]=row;
    }
    bool complete()const{
        double n=0,ms=0;
        for(auto&item:groups){n+=item.second["calls"];ms+=item.second["ms"];}
        return groups.size()==min(5.,r["groups"])&&n<=r["calls"]&&ms<=r["loop_ms"]+.00301;
    }
    void add(const Event &e){
        auto hex=[&](string key){
            string v=e.str(key);return v.size()==8&&v.find_first_not_of("0123456789ABCDEF")==string::npos;
        };
        if(e.tag=="active_parts:")r.merge(e);
        else if(e.tag=="inverse:"||e.tag=="active_bounds:")aux[e.tag]=e;
        else if(e.tag=="active_walk:"&&e.has("scope walks lists spheres hits details missing total_ms objects_ms exact_ms"))
            aux["walk"+e.str("scope")]=e;
        else if(e.tag=="active_segment:"&&e.has("mode site calls ms repeats changed overflow rejected"))
            aux["segment"+e.str("mode")+":"+e.str("site")]=e;
        else if(e.tag=="walk_group:"&&e.has("scope calls matched positive unstable ms matched_ms")&&
            e["scope"]<=2&&hex("filter")&&hex("getter")&&hex("shape")&&max(e["positive"],e["unstable"])<=e["matched"]&&
            e["matched"]<=e["calls"]&&e["matched_ms"]<=e["ms"])
            put(shapes,shapeOrder,e.str("scope")+" "+e.str("filter")+" "+e.str("getter")+" "+e.str("shape"),e);
        else if(e.has("calls ms")){
            if(e.tag=="active_group:"&&hex("vt")&&hex("fn"))put(groups,groupOrder,e.str("vt")+" "+e.str("fn"),e);
            if(e.tag=="active_state:"&&hex("machine")&&hex("state"))put(states,stateOrder,e.str("machine")+" "+e.str("state"),e);
            if(e.tag=="active_nested:"&&hex("fn"))put(states,stateOrder,"@"+e.str("parent","00215210")+" "+e.str("fn"),e);
        }
    }
};
struct Buckets{
    Text order;
    map<string,Rows> items;
    void add(string key,const Row &r){if(!items.count(key))order.push_back(key);items[key].push_back(r);}
    void emit(Table &out,string view,string prefix,size_t count=0){
        stable_sort(order.begin(),order.end(),[&](auto &a,auto &b){return sum(items[a],"ms")>sum(items[b],"ms");});
        for(auto &key:order){
            auto &g=items[key];
            Text t={view};append(t,split(prefix+key));
            if(count){
                t.push_back(num(count));
                for(auto k:{"calls","matched","positive","unstable"})t.push_back(total(g,k));
                for(auto k:{"ms","matched_ms"})t.push_back(num(sum(g,k)/count));
            }else append(t,{num(g.size()),med(g,"calls"),"-",med(g,"ms"),"-"});
            out.push_back(t);
        }
    }
};
void ai(const Sample &s,Buckets &states){
    double counts[2]{},aux=0,ms=0,totalMs=0;
    int terms=0;
    for(auto &k:s.stateOrder)if(k[0]!='@'){
        auto &r=s.states.at(k);
        string state=k.substr(9);
        bool detail=k.find("00327900 80000")==0&&state[5]<='7'&&state[6]=='0'&&state[7]<='5';
        counts[detail||state=="00000002"]+=r["calls"];
        totalMs+=r["ms"];++terms;
        if(detail){aux+=r["calls"];ms+=r["ms"];}
    }
    if(max(counts[0],counts[1])>s.r.get("p28_n",0)||totalMs>s.r.get("p28_ms",0)+.00051*(terms+1))return;
    for(auto&k:s.stateOrder)if(k[0]!='@')states.add(k,s.states.at(k));
    if(!aux)return;
    Row combined;combined.data={{"calls",aux},{"ms",ms}};
    states.add("00327900 00000002",combined);
    map<string,pair<double,int>> limits={{"00215210",{ms,terms}}};
    for(string parent:{"00215210","002147D0","00214AB0"}){
        if(!limits.count(parent))continue;
        Text keys;double elapsed=0;
        for(auto&k:s.stateOrder)if(k.find("@"+parent+" ")==0){keys.push_back(k);elapsed+=s.states.at(k)["ms"];}
        auto [limit,n]=limits[parent];
        if(elapsed>limit+.00051*(n+keys.size()))continue;
        for(auto&k:keys){
            auto &item=s.states.at(k);
            states.add(k.substr(1),item);
            limits[k.substr(10)]={item["ms"],1};
        }
    }
}
void activeView(Table&out,string v,const vector<Sample>&samples,string mode){
    Rows complete;Buckets groups,states,shapes;
    map<string,Rows> probes;
    for(auto&s:samples){
        for(auto&kv:s.aux)probes[kv.first].push_back(kv.second);
        for(auto&k:s.shapeOrder)shapes.add(k,s.shapes.at(k));
        if(!s.complete())continue;
        complete.push_back(s.r);
        for(auto&k:s.groupOrder)groups.add(k,s.groups.at(k));
        ai(s,states);
        int n=0;
        for(auto&kv:s.aux)if(kv.first.find("segment")==0)++n;
        if(n!=6)continue;
        for(string m:{"0","4"}){
            auto it=s.states.find(m=="0"?"@002147D0 00213E10":"@00214AB0 00213E10");
            if(it==s.states.end())continue;
            Rows parts;
            for(int i=0;i<3;++i){
                auto p=s.aux.find("segment"+m+":"+num(i));
                if(p==s.aux.end())break;
                auto&r=p->second;
                if(r["changed"]>r["repeats"]||r["repeats"]+r["overflow"]>r["calls"]||r["rejected"]>r["calls"]||
                   (i&&parts.back()["calls"]-parts.back()["rejected"]!=r["calls"]))break;
                parts.push_back(r);
            }
            if(parts.size()==3&&sum(parts,"ms")<=it->second["ms"]+.00201)
                for(int i=0;i<3;++i)probes["valid"+m+num(i)].push_back(parts[i]);
        }
    }
    if(mode=="--inverse"){
        Rows g;double n=0,a=0,b=0;
        for(auto&r:probes["inverse:"])if(r.has("calls hits mismatch disabled replay original_us cache_us")&&
            r["hits"]<=r["calls"]&&r["replay"]<=r["calls"]&&r["disabled"]<=1){
            g.push_back(r);
            if(r["replay"]){n+=r["replay"];a+=r["original_us"];b+=r["cache_us"];}
        }
        double c=sum(g,"calls"),h=sum(g,"hits");
        if(!g.empty())out.push_back({v,num(g.size()),num(samples.size()-g.size()),num(c),num(h),num(c?100*h/c:0,2),
            total(g,"mismatch"),total(g,"disabled",true),num(n),n?num(1000*a/n,2):"-",n?num(1000*b/n,2):"-"});
    }else if(mode=="--bounds"){
        auto &rows=probes["active_bounds:"];if(rows.empty())return;
        Rows g;Numbers a,b;double n=0;
        for(auto&r:rows)if(r.has("calls out in disagree")&&r["out"]+r["in"]<=r["calls"]){
            g.push_back(r);
            double t=r["replay"];
            if(t>0&&t<=r["calls"]&&min(r["original_us"],r["fast_us"])>0){
                n+=t;a.push_back(r["original_us"]*1000/t);b.push_back(r["fast_us"]*1000/t);
            }
        }
        out.push_back({v,num(g.size()),num(rows.size()-g.size()),total(g,"calls"),total(g,"out"),total(g,"in"),total(g,"disagree"),
            num(n),n?num(median(a),2):"-",n?num(median(b),2):"-"});
    }else if(mode=="--walk-groups")shapes.emit(out,v,"",samples.size());
    else if(mode=="--walk"){
        for(int i=0;i<3;++i){
            auto &rows=probes["walk"+num(i)];Rows g;
            for(auto&r:rows)if(r["missing"]<=r["details"]&&r["details"]<=r["hits"]&&r["hits"]<=r["spheres"]&&
                r["exact_ms"]<=r["objects_ms"]&&r["objects_ms"]<=r["total_ms"])g.push_back(r);
            double n=g.size();if(!n)continue;
            Text t={v,i==0?"Other":i==1?"Mode0":"Mode4",num(n),num(rows.size()-n)};
            for(auto k:{"walks","lists","spheres","hits","details","missing"})t.push_back(num(sum(g,k)/n,1));
            append(t,{num((sum(g,"total_ms")-sum(g,"objects_ms"))/n),num((sum(g,"objects_ms")-sum(g,"exact_ms"))/n),num(sum(g,"exact_ms")/n)});
            out.push_back(t);
        }
    }else if(mode=="--segments"){
        for(string m:{"0","4"})for(int i=0;i<3;++i){
            auto&g=probes["valid"+m+num(i)];if(g.empty())continue;
            Text t={v,m,num(i),num(g.size()),num(sum(g,"ms")/g.size())};
            for(auto k:{"calls","rejected","repeats","changed","overflow"})t.push_back(total(g,k));
            out.push_back(t);
        }
    }else if(!complete.empty()){
        Text t={v,"ALL","-",num(complete.size())};
        for(auto k:{"calls","timer_ms","loop_ms","flush_ms"})t.push_back(med(complete,k));
        out.push_back(t);
        groups.emit(out,v,"");
        for(string label:{"18Driver","1cChassis","20Animation","24Transient","28AI","00Medkit"}){
            bool heal=label=="00Medkit";string p="p"+label.substr(0,2),k=heal?"heal_checks":p+"_n";
            Rows g;
            for(auto&r:complete)if(r[k]>=0&&(heal||(r[p+"_ms"]>=0&&r[p+"_ms"]<=r["loop_ms"])))g.push_back(r);
            if(!g.empty())out.push_back({v,"Human",label.substr(2),num(g.size()),med(g,k),"-",heal?"-":med(g,p+"_ms"),"-"});
        }
        states.emit(out,v,"AI/");
    }
}
Table active(const Log &l,string mode){
    vector<vector<Sample>> views;
    Sample*s=nullptr;bool done=false;
    for(auto&e:l){
        if(e.starts("bench: view ")){
            if(!e.starts("bench: view "+to_string(views.size()+1)+" at "))return {};
            views.emplace_back();s=nullptr;
        }
        if(e.starts("bench: complete"))done=true;
        if(done||views.empty())continue;
        if(e.tag=="active_sample:"){
            s=nullptr;
            if(e.has("calls groups timer_ms loop_ms flush_ms")){
                views.back().emplace_back();s=&views.back().back();s->r=e;
            }
        }else if(s)s->add(e);
    }
    Table out;
    if(done&&views.size()==3)for(int i=0;i<3;i++)activeView(out,num(i+1),views[i],mode);
    return out;
}
}
