#pragma once
#define NOMINMAX
#include <windows.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <vector>

namespace mog {
using namespace std;
namespace fs=std::filesystem;
using Bytes=vector<unsigned char>;
using Strings=vector<string>;
using Point=pair<double,double>;
#define REQUIRE(expr) do { if(!(expr)) throw runtime_error(string(__FILE__)+" "+to_string(__LINE__)+" "+#expr); } while(0)
inline Bytes load(fs::path p) {
    ifstream in(p,ios::binary|ios::ate);
    if(!in) throw runtime_error("Cannot open "+p.string());
    Bytes b(in.tellg()); in.seekg(0);
    REQUIRE(in.read((char*)b.data(),b.size())); return b;
}
template<class T> T get(const Bytes& b,size_t at) {
    REQUIRE(at<=b.size() && sizeof(T)<=b.size()-at);
    T x; memcpy(&x,b.data()+at,sizeof x); return x;
}
inline Strings words(string s) {
    istringstream in(s); Strings v;
    while(in>>s) v.push_back(s);
    return v;
}
inline bool starts(const string& s,initializer_list<string> prefixes) {
    for(auto& p:prefixes) if(s.find(p)==0) return true;
    return false;
}
struct Record {
    map<string,string> text;
    map<string,double> value;
    string kind,sys;
    size_t begin=0,end=0;
    string str(string k)const{return text.at(k);}
    double num(string k)const{return value.at(k);}
    Point xy()const{return {num("position.x"),num("position.y")};}
};
struct Dta {
    const Bytes& b;
    size_t off=0;
    unsigned number(){auto n=get<unsigned>(b,off);off+=4;return n;}
    string str(){
        size_t a=off;
        while(off<b.size() && b[off]) ++off;
        REQUIRE(off<b.size()); return string((const char*)b.data()+a,off++-a);
    }
    void fields(Record& r,string prefix,int depth=0) {
        REQUIRE(depth<64);
        for(unsigned n=number();n;--n){
            auto key=prefix+str();
            switch(number()){
            case 0:r.value[key]=number();break;
            case 1:r.value[key]=get<float>(b,off);off+=4;break;
            case 2:r.text[key]=str();break;
            case 4:fields(r,key+".",depth+1);break;
            default:throw runtime_error("Unknown DTA type");
            }
        }
    }
    vector<Record> parse(){
        REQUIRE(number()==1);
        vector<Record> result;
        for(unsigned n=number();n;--n){
            Record r;r.begin=off;
            REQUIRE(number()==0 && number()==0x415444);
            fields(r,"");r.end=off;
            string id=r.str("script_id");auto h=id.find('#');REQUIRE(h!=string::npos);
            r.sys=id.substr(h+1);id.resize(h);r.kind=id.substr(id.rfind('/')+1);
            if(r.kind.size()>=4 && r.kind.substr(r.kind.size()-4)==".txt")r.kind.resize(r.kind.size()-4);
            result.push_back(move(r));
        }
        REQUIRE(off==b.size());return result;
    }
};
inline vector<Record> spawn(){auto b=load("basis/spawns/mog93.spawn");return Dta{b}.parse();}
inline string utf8(const wchar_t* w){
    int n=WideCharToMultiByte(CP_UTF8,0,w,-1,nullptr,0,nullptr,nullptr); REQUIRE(n>0);
    string s(n,0); WideCharToMultiByte(CP_UTF8,0,w,-1,s.data(),n,nullptr,nullptr);s.pop_back();return s;
}
struct Node {
    string name,text;
    map<string,string> attrs;
    vector<Node> children;
    string attr(string a,string d="")const{auto it=attrs.find(a);return it==attrs.end()?d:it->second;}
    string child(string n)const{for(auto& x:children)if(x.name==n)return x.text;return {};}
    Strings cmd()const{Strings a{child("Name")};for(auto& x:children)if(x.name=="Param")a.push_back(x.text);return a;}
    const Node* find(string n)const{
        if(name==n)return this;
        for(auto& x:children)if(auto p=x.find(n))return p;
        return nullptr;
    }
};
template<class T> struct Com {T* p=nullptr;~Com(){if(p)p->Release();}T* operator->(){return p;}};
inline Node xml(const fs::path& file){
    Com<IStream> in; Com<IXmlReader> reader;
    REQUIRE(SUCCEEDED(SHCreateStreamOnFileW(file.c_str(),STGM_READ,&in.p)));
    REQUIRE(SUCCEEDED(CreateXmlReader(__uuidof(IXmlReader),(void**)&reader.p,nullptr)));
    REQUIRE(SUCCEEDED(reader->SetInput(in.p)));
    auto field=[&](bool name){
        LPCWSTR w;
        REQUIRE(SUCCEEDED(name?reader->GetLocalName(&w,nullptr):reader->GetValue(&w,nullptr)));
        return utf8(w);
    };
    Node doc;vector<Node*> stack{&doc};
    XmlNodeType t;HRESULT hr;
    while((hr=reader->Read(&t))==S_OK){
        auto& cur=*stack.back();
        if(t==XmlNodeType_Element){
            auto& node=cur.children.emplace_back();node.name=field(true);
            bool empty=reader->IsEmptyElement();
            if(reader->MoveToFirstAttribute()==S_OK){
                do{node.attrs[field(true)]=field(false);}while(reader->MoveToNextAttribute()==S_OK);
                reader->MoveToElement();
            }
            if(!empty)stack.push_back(&node);
        }else if(t==XmlNodeType_EndElement){REQUIRE(stack.size()>1);stack.pop_back();}
        else if(t==XmlNodeType_Text||t==XmlNodeType_CDATA)cur.text+=field(false);
    }
    REQUIRE(hr==S_FALSE && stack.size()==1 && doc.children.size()==1);
    return move(doc.children.front());
}
using Row=map<int,string>;
inline vector<Row> rows(string name){
    auto doc=xml("basis/"+name+".xml"); auto table=doc.find("Table");REQUIRE(table);
    vector<Row> out;int index=0;
    for(auto& r:table->children)if(r.name=="Row"){
        int n=stoi(r.attr("Index",to_string(index+1)));REQUIRE(n>index);index=n;
        Row row;int col=0;
        for(auto& c:r.children)if(c.name=="Cell"){
            col=stoi(c.attr("Index",to_string(col+1)));row[col]=c.child("Data");
            col+=stoi(c.attr("MergeAcross","0"));
        }
        out.push_back(move(row));
    }
    REQUIRE(index<=stoi(table->attr("ExpandedRowCount")));return out;
}
inline map<string,Row> byid(string name){
    map<string,Row> out;
    for(auto& r:rows(name))if(!r[1].empty())out[r[1]]=r;
    return out;
}
}
