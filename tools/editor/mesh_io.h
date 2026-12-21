#pragma once
#define NOMINMAX
#include <windows.h>
#include <bcrypt.h>
#include <shlwapi.h>
#include <xmllite.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstring>
namespace mesh {
namespace fs=std::filesystem;
using namespace std;
using Bytes=string;
using U=uint32_t;
using H=uint16_t;
using B=uint8_t;
inline void require(bool ok,string why="invalid mesh") {
    if(!ok) throw runtime_error(why);
}
inline Bytes read(fs::path p) {
    ifstream in(p,ios::binary|ios::ate);
    require(bool(in),"cannot open "+p.string());
    auto size=in.tellg();
    require(size>=0 && size<INT_MAX,p.string());
    Bytes bytes(size,0);
    in.seekg(0);
    require(bool(in.read(bytes.data(),size)),p.string());
    return bytes;
}
inline void save(fs::path p,const Bytes& data) {
    fs::create_directories(p.parent_path());
    ofstream out(p,ios::binary);
    out.write(data.data(),data.size());
    out.close();
    require(bool(out),p.string());
}
template<class T=U> T get(const Bytes& data,size_t off) {
    require(off<=data.size() && sizeof(T)<=data.size()-off,"truncated field");
    T t;
    memcpy(&t,data.data()+off,sizeof t);
    return t;
}
template<class T> void put(Bytes& data,size_t off,T t) {
    require(off<=data.size() && sizeof(T)<=data.size()-off);
    memcpy(data.data()+off,&t,sizeof t);
}
template<class T> void append(Bytes& data,T t) {
    data.append(reinterpret_cast<const char*>(&t),sizeof t);
}
inline string sha(const Bytes& b) {
    BCRYPT_ALG_HANDLE alg=nullptr;
    unsigned char hash[32];
    require(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0);
    BCRYPT_HASH_HANDLE h=nullptr;
    require(BCryptCreateHash(alg,&h,nullptr,0,nullptr,0,0)==0);
    require(BCryptHashData(h,(PUCHAR)b.data(),b.size(),0)==0);
    auto result=BCryptFinishHash(h,hash,32,0);
    BCryptDestroyHash(h);
    BCryptCloseAlgorithmProvider(alg,0);
    require(result==0);
    string s;
    for(auto byte:hash) {
        const char* hex="0123456789abcdef";
        s+=hex[byte/16];
        s+=hex[byte%16];
    }
    return s;
}
inline size_t find(const Bytes& b,string tag) {
    auto p=b.find(tag);
    require(p!=string::npos,"missing "+tag);
    return p;
}
inline void expect(const Bytes& b,size_t p,string tag) {
    require(b.compare(p,tag.size(),tag)==0,"missing "+tag+" at "+to_string(p));
}
inline string numbered(string group,int index) {
    return group+"_"+(index<10?"0":"")+to_string(index);
}
inline const vector<pair<string,int>> groups={
    {"uk_infantry",3},{"us_cia",1},{"us_cia_op",1},{"us_green_beret",4},
    {"us_infantry",2},{"us_sapper",3},{"us_seal",1},{"us_tank_crew",4},
    {"wt_delta",6},{"wt_rangers",3}
};
}
