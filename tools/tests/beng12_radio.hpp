#pragma once
#include <filesystem>
#include <cstdint>

// Короткий щелчок тангенты и полосовой шум. PCM, моно, 22 050 Гц.
// Целочисленная обработка даёт один и тот же WAV в разных сборках.
void radioTrack(bool write,int seconds){
    const string dir="basis/sounds/radio",file=dir+"/beng12"+(seconds?to_string(seconds):"")+".wav";
    const int rate=22050,n=seconds?seconds*rate:4600;
    string wave;
    auto put=[&](uint32_t value,int bytes=4){
        while(bytes--){wave+=char(value&255);value>>=8;}
    };
    wave+="RIFF";put(36+2*n);wave+="WAVEfmt ";put(16);
    put(1,2);put(1,2);put(rate);put(rate*2);put(2,2);put(16,2);
    wave+="data";put(2*n);
    uint32_t seed=20120911;
    int lo=0,hi=0;
    for(int i=0;i<n;++i){
        seed=1664525u*seed+1013904223u;
        int noise=int(seed>>16)-32768;
        lo+=(noise-lo)/10;
        hi+=(noise-hi)/2;
        int envelope=min(21,min(i/3,(n-i)/50));
        if(i<220)envelope+=min(i,220-i)/2;
        if(i>1300)envelope=1;
        if(i>=n-800&&i<n-600)envelope+=min(i-n+800,n-600-i)/3;
        put((hi-lo)*envelope/100,2);
    }
    if(write){
        filesystem::create_directories(dir);
        ofstream out(file,ios::binary);
        if(!(out<<wave))throw runtime_error(file);
    }
    ifstream in(file,ios::binary);
    if(string(istreambuf_iterator<char>(in),{})!=wave)throw runtime_error(file);
}

void radioSound(bool write){for(int n:{0,4,5,6})radioTrack(write,n);}
