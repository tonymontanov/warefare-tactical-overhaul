#pragma once
#include <cstdint>
#include <cmath>
namespace mesh {
// PCG64 и зиккурат с 256 областями. Начальное состояние и порядок
// выборки нужны для повторяемого зерна на всех уровнях детализации.
struct Grain {
    using Word=std::uint64_t;
    using Wide=unsigned __int128;
    Wide state,inc;
    double edge[256],pdf[256];
    static constexpr double tail=3.6541528853610088;
    explicit Grain(std::uint32_t seed) {
        std::uint32_t factor=0x43b0d7e5;
        auto mix=[&](std::uint32_t x){
            x^=factor; factor*=0x931e8875; x*=factor;
            return x^(x>>16);
        };
        std::uint32_t pool[4]={mix(seed),mix(0),mix(0),mix(0)};
        for(int i=0;i<4;i++) for(int j=0;j<4;j++) if(i!=j) {
            std::uint32_t x=0xca01f9dd*pool[j]-0x4973f715*mix(pool[i]);
            pool[j]=x^(x>>16);
        }
        factor=0x8b51f9dd;
        Word a[4]{};
        for(int i=0;i<8;i++){
            std::uint32_t x=pool[i%4]^factor;
            factor*=0x58f38ded; x*=factor;
            a[i/2]|=Word(x^(x>>16))<<(32*(i%2));
        }
        inc=(((Wide(a[2])<<64)|a[3])<<1)|1;
        state=((Wide(a[0])<<64)|a[1])+inc;
        next();
        double area=.004928673233974655;
        edge[255]=tail;
        pdf[255]=std::exp(-.5*tail*tail);
        for(int i=254;i>0;i--){
            pdf[i]=pdf[i+1]+area/edge[i+1];
            edge[i]=std::sqrt(-2*std::log(pdf[i]));
        }
        edge[0]=area/pdf[255];pdf[0]=1;
    }
    Word next(){
        state=state*((Wide(0x2360ed051fc65da4ULL)<<64)|0x4385df649fccf645ULL)+inc;
        Word x=Word(state)^Word(state>>64);
        int n=state>>122;
        return (x>>n)|(x<<((64-n)&63));
    }
    double uniform(){ return double(next()>>11)*0x1p-53; }
    double normal(){
        for(;;){
            Word r=next(),bits=(r>>9)&0xfffffffffffffULL;
            int k=r&255;
            double x=bits*0x1p-52*edge[k];
            if(r&256)x=-x;
            if(std::abs(x)<(k==0?tail:k==1?0:edge[k-1]))return x;
            if(!k) {
                for(;;){
                    double d=-std::log1p(-uniform())/tail;
                    if(-2*std::log1p(-uniform())>d*d)return (bits&256)?-tail-d:tail+d;
                }
            }
            if(pdf[k]+(pdf[k-1]-pdf[k])*uniform()<std::exp(-.5*x*x))return x;
        }
    }
};

}
