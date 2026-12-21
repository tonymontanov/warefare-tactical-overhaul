#pragma once
#include "report_data.h"
#include <wincrypt.h>
namespace reports {
using Path=filesystem::path;
string readFile(const Path &path){
    ifstream in(path,ios::binary);
    if(!in)return {};
    return {istreambuf_iterator<char>(in),istreambuf_iterator<char>()};
}
string digest(const string &bytes){
    HCRYPTPROV provider=0;
    HCRYPTHASH hash=0;
    if(!CryptAcquireContextW(&provider,nullptr,nullptr,PROV_RSA_AES,CRYPT_VERIFYCONTEXT))return {};
    BYTE raw[32];DWORD length=32;
    string s;
    if(CryptCreateHash(provider,CALG_SHA_256,0,0,&hash)&&bytes.size()<=MAXDWORD&&
       CryptHashData(hash,reinterpret_cast<const BYTE*>(bytes.data()),DWORD(bytes.size()),0)&&
       CryptGetHashParam(hash,HP_HASHVAL,raw,&length,0)&&length==32){
        const char *digits="0123456789abcdef";
        for(auto b:raw){s+=digits[b>>4];s+=digits[b&15];}
    }
    if(hash)CryptDestroyHash(hash);
    CryptReleaseContext(provider,0);
    return s;
}
// Неизвестные поля манифеста сохраняем в исходной записи. Ключи и индексы
// массивов доступны по полному пути, например {"variants","CPP","sha256"}.
struct Manifest {
    string src;
    size_t i=0;
    map<Text,string> values;
    char peek(){
        while(i<src.size()&&isspace((unsigned char)src[i]))++i;
        return i<src.size()?src[i]:0;
    }
    bool take(char c){if(peek()!=c)return false;++i;return true;}
    bool quoted(){
        if(!take('"'))return false;
        while(i<src.size()){
            char c=src[i++];
            if(c=='"')return true;
            if((unsigned char)c<32)return false;
            if(c=='\\'){
                if(i==src.size())return false;
                char e=src[i++];
                if(e=='u'){
                    for(int j=0;j<4;j++)if(i>=src.size()||!isxdigit((unsigned char)src[i++]))return false;
                }else if(!strchr("\"\\/bfnrt",e))return false;
            }
        }
        return false;
    }
    static bool number(const string &s){
        size_t pos=0;
        auto digits=[&]{
            size_t start=pos;
            while(pos<s.size()&&s[pos]>='0'&&s[pos]<='9')++pos;
            return pos>start;
        };
        if(s[pos]=='-')++pos;
        if(s[pos]=='0')++pos;
        else if(!digits())return false;
        if(s[pos]=='.'){++pos;if(!digits())return false;}
        if(s[pos]=='e'||s[pos]=='E'){
            ++pos;
            if(s[pos]=='+'||s[pos]=='-')++pos;
            if(!digits())return false;
        }
        return pos==s.size();
    }
    bool value(Text path){
        if(path.size()>64||!peek())return false;
        size_t start=i;
        char c=peek();
        if(c=='{'||c=='['){
            ++i;
            char end=c=='{'?'}':']';
            size_t index=0;
            if(!take(end)){
                do{
                    string key=to_string(index++);
                    if(c=='{'){
                        peek();size_t k=i;
                        if(!quoted())return false;
                        key=src.substr(k+1,i-k-2);
                        if(!take(':'))return false;
                    }
                    path.push_back(key);
                    if(!value(path))return false;
                    path.pop_back();
                }while(take(','));
                if(!take(end))return false;
            }
        }else if(c=='"'){
            if(!quoted())return false;
        }else{
            while(i<src.size()&&!strchr(",}] \t\r\n",src[i]))++i;
            string scalar=src.substr(start,i-start);
            if(scalar!="true"&&scalar!="false"&&scalar!="null"&&!number(scalar))return false;
        }
        return values.emplace(path,src.substr(start,i-start)).second;
    }
    bool load(const Path &file){
        src=readFile(file);
        if(src.substr(0,3)=="\xef\xbb\xbf")src.erase(0,3);
        return peek()=='{'&&value({})&&!peek()&&i==src.size();
    }
};
const Text order={"CPP","C","C","CPP"};
const Text metrics=split("frames fps low1 low01 over100 over200 max_ms");
const Text durations=split("sim_total_ms active_total_ms main_draw_ms shadow_prepare_ms shadow_draw_ms");
string object(const map<string,string> &fields){
    Text words;
    for(auto&kv:fields)words.push_back("\""+kv.first+"\":"+kv.second);
    return "{"+join(words,",")+"}";
}
struct Run {
    string build,version,pid,mask,thread,json;
    Table scores;
    map<string,double> means;
    bool session(const string &bytes,string key){
        istringstream input(bytes);
        auto log=parse(input,false);
        auto one=[&](string prefix){
            string answer;int n=0;
            for(auto&e:log)if(e.starts(prefix)){++n;answer=e.msg.substr(prefix.size());}
            return n==1?answer:"";
        };
        auto info=one("version ");
        build=key;version=info.substr(0,info.find(' '));
        if(version.empty()||version.find_first_not_of("0123456789.-")!=string::npos||info.find("engine access: ok")==string::npos||
           one("geometry: ")!=(key=="CPP"?"C++17":"C")||one("pacing: benchmark ")!="light"||one("bench: load ")!="12_01"||
           bytes.find("mismatch,")!=string::npos||bytes.find("cache disabled")!=string::npos)return false;
        scores=pacing(log);
        if(scores.size()!=4)return false;
        vector<Rows> views;
        bool done=false;
        for(auto&e:log){
            if(e.starts("cpu: map=")){
                if(e["pid"]<1||e["affinity"]<1||e["thread_mask"]<1)return false;
                auto p=num(e["pid"]),m=num(e["affinity"]),t=num(e["thread_mask"]);
                if(!pid.empty()&&(p!=pid||m!=mask||t!=thread))return false;
                pid=p;mask=m;thread=t;
            }
            if(e.starts("bench: complete"))done=true;
            if(done)continue;
            if(e.starts("bench: view "))views.emplace_back();
            if(views.empty())continue;
            auto&v=views.back();
            if(e.starts("perf: map="))v.push_back(e);
            if(v.empty())continue;
            if(e.starts("gaps: map="))v.back().merge(e);
            if(e.starts("cpu: map="))v.back().data["cpu_checked"]=1;
        }
        if(views.size()!=3||pid.empty())return false;
        Rows all;
        for(auto&g:views){
            if(g.size()<2)return false;
            g.erase(g.begin());
            for(auto&r:g){
                if(r["cpu_checked"]!=1||r["units"]<0||r["truncated"]||r["frames"]<=0||!r.has(join(durations)))return false;
                all.push_back(r);
            }
        }
        views.push_back(all);
        map<string,string> output;
        for(int i=0;i<4;i++){
            const auto &v=views[i];double n=sum(v,"frames");
            if(scores[i][1]!=num(n))return false;
            Text units;for(auto&r:v)units.push_back(num(r["units"]));
            map<string,string> row={{"windows",num(v.size())},{"units","["+join(units,",")+"]"}};
            for(size_t j=0;j<metrics.size();++j)row[metrics[j]]=scores[i][j+1];
            for(auto &k:durations)row[k]=num(sum(v,k)/n,3);
            output[scores[i][0]]=object(row);
            if(i==3)for(auto &kv:row)if(kv.first!="units"&&kv.first!="frames"&&kv.first!="windows")means[kv.first]=atof(kv.second.c_str());
        }
        string sha=digest(bytes);if(sha.empty())return false;
        json=object({{"build","\""+key+"\""},{"pid",pid},{"version","\""+version+"\""},{"affinity",mask},
            {"thread_mask",thread},{"views",object(output)},{"logSha256","\""+sha+"\""}});
        return true;
    }
};
bool compare(const Path &root,ostream &out){
    Manifest m,s;
    if(!m.load(root/"manifest.json")||!s.load(root/"session.json")||s.values[{"motion"}]!="false"||
        s.values[{"benchLight"}]!="true"||s.values[{"order","4"}]!=""||s.values[{"order"}].substr(0,1)!="[")return false;
    for(int i=0;i<4;i++)if(s.values[{"order",num(i)}]!="\""+order[i]+"\"")return false;
    for(string key:{"CPP","C"}){
        string expected=m.values[{"variants",key,"sha256"}];
        for(auto&c:expected)c=char(tolower((unsigned char)c));
        auto bytes=readFile(root/(key+".dll"));
        if(bytes.empty()||expected.size()!=66||expected!="\""+digest(bytes)+"\"")return false;
    }
    Run runs[4];Text json;
    for(int i=0;i<4;++i){
        auto &r=runs[i];
        if(!r.session(readFile(root/(num(i+1)+"-"+order[i]+".log")),order[i])||
            r.mask!=runs[0].mask||r.thread!=runs[0].thread||r.version!=runs[0].version)return false;
        json.push_back(r.json);
    }
    map<string,string> means;
    for(int i=0;i<2;++i){
        map<string,string> row;
        for(auto&kv:runs[i].means)row[kv.first]=num((kv.second+runs[3-i].means[kv.first])/2,3);
        means[order[i]]=object(row);
    }
    ofstream results(root/"results.json",ios::binary);
    results<<object({{"manifest",m.src},{"parameters",s.src},{"runs","["+join(json,",")+"]"},{"means",object(means)}})<<"\n";
    results.close();
    if(!results)return false;
    out<<"Build PID View1 View2 View3 FPS Low1% Low0.1% >100ms >200ms\n";
    for(auto&r:runs){
        out<<r.build<<" "<<r.pid;
        for(int i=0;i<3;i++)out<<" "<<r.scores[i][2];
        for(int i=2;i<=6;i++)out<<" "<<r.scores[3][i];
        out<<"\n";
    }
    return true;
}
}
