#pragma once
#include "mog93_io.h"
#include <random>
#include <functional>
#include <charconv>
namespace mog::builder {
constexpr double pi=3.14159265358979323846;
inline double rad(double d){return d*(pi/180);}
inline double deg(double d){return d*(180/pi);}
inline double dist(Point a,Point b){return hypot(a.first-b.first,a.second-b.second);}
using Path=vector<Point>;

// MT19937 с инициализацией массивом из одного слова. Отбрасываем числа вне
// интервала, чтобы сохранить порядок выборок на разных реализациях STL.
struct Rng {
    uint32_t v[624]; int cursor=624;
    explicit Rng(uint32_t seed){
        v[0]=19650218;
        for(unsigned i=1;i<624;i++)v[i]=1812433253u*(v[i-1]^(v[i-1]>>30))+i;
        int i=1;
        for(int pass=0;pass<2;pass++)for(int k=624-pass;k;k--){
            v[i]=(v[i]^((v[i-1]^(v[i-1]>>30))*(pass?1566083941u:1664525u)))+(pass?-i:seed);
            if(++i==624){v[0]=v[623];i=1;}
        }
        v[0]=0x80000000u;
    }
    uint32_t next(){
        if(cursor==624){
            for(int i=0;i<624;i++){
                auto a=(v[i]&0x80000000u)|(v[(i+1)%624]&0x7fffffffu);
                v[i]=v[(i+397)%624]^(a>>1)^((a&1)?0x9908b0dfu:0);
            }
            cursor=0;
        }
        auto n=v[cursor++];n^=n>>11;n^=(n<<7)&0x9d2c5680u;n^=(n<<15)&0xefc60000u;return n^(n>>18);
    }
    int range(int n){
        REQUIRE(n>0);int bits=0,a;for(int k=n;k;k>>=1)bits++;
        do a=next()>>(32-bits);while(a>=n);
        return a;
    }
    double random(){auto a=next()>>5;auto b=next()>>6;return (a*67108864.+b)/9007199254740992.;}
    double uniform(double a,double b){return a+(b-a)*random();}
    string choice(const Strings& items){return items.at(range(int(items.size())));}
};

inline void word(Bytes& b,uint32_t x){auto p=(const unsigned char*)&x;b.insert(b.end(),p,p+4);}
inline void textz(Bytes& b,const string& s){b.insert(b.end(),s.begin(),s.end());b.push_back(0);}
struct Item;
struct Field {
    Bytes raw;
    Field()=default;
    Field(int i){word(raw,0);word(raw,i);}
    Field(double d){float f=float(d);uint32_t x;memcpy(&x,&f,4);word(raw,1);word(raw,x);}
    Field(const string& s){word(raw,2);textz(raw,s);}
    Field(const char* s):Field(string(s)){}
    Field(const Item&);
};
// Порядок имён важен для побайтового сравнения. Поля без изменений берём
// из исходных карт вместе с их типами, в том числе вложенные структуры.
struct Item {
    vector<pair<string,Field>> fields;
    Field& operator[](const string& k){
        for(auto& f:fields)if(f.first==k)return f.second;
        return fields.emplace_back(k,Field{}).second;
    }
    void erase(string k){for(auto i=fields.begin();i!=fields.end();++i)if(i->first==k){fields.erase(i);break;}}
    void append(Bytes& b)const{
        word(b,uint32_t(fields.size()));
        for(auto& [key,v]:fields){textz(b,key);REQUIRE(!v.raw.empty());b.insert(b.end(),v.raw.begin(),v.raw.end());}
    }
    static void skip(Dta& in,int depth=0){
        REQUIRE(depth<64);
        switch(in.number()){
            case 0:case 1:in.number();break;
            case 2:in.str();break;
            case 4:for(auto n=in.number();n;n--){in.str();skip(in,depth+1);}break;
            default:throw runtime_error("Bad template");
        }
    }
    static Item copy(const Bytes& b,const Record& r){
        Item out;Dta in{b,r.begin+8};
        for(auto n=in.number();n;n--){
            auto k=in.str();auto off=in.off;skip(in);
            out[k].raw.assign(b.begin()+off,b.begin()+in.off);
        }
        REQUIRE(in.off==r.end);return out;
    }
};
inline Field::Field(const Item& v){word(raw,4);v.append(raw);}
inline Item xyz(double x,double y,double z){return {{{"x",x},{"y",y},{"z",z}}};}
inline Item rotation(double angle){auto a=rad(angle)/2;return {{{"x",0.},{"y",0.},{"z",sin(a)},{"w",cos(a)}}};}
inline string opt(const Record& r,string k){return r.text.count(k)?r.str(k):"";}
inline bool has(const Record& r,string k){return r.text.count(k)||r.value.count(k);}
inline double height(const Bytes& vt,double x,double y){
    int i=int(nearbyint(x)),j=int(nearbyint(y));
    REQUIRE(i>=0&&i<1024&&j>=0&&j<1024);
    return get<float>(vt,8+4*(j*1024+i));
}
inline double cents(double x){
    // Десятичное округление до сантиметра, в том числе вблизи полуцелых.
    char buf[64];auto result=to_chars(buf,buf+63,x,chars_format::fixed,2);
    REQUIRE(result.ec==errc{});*result.ptr=0;return strtod(buf,nullptr);
}
struct Frame {
    Point origin;double angle;
    Point operator()(double u,double v)const{
        double c=cos(rad(angle)),s=sin(rad(angle));
        return {cents(origin.first+c*u-s*v),cents(origin.second+s*u+c*v)};
    }
};
inline const Frame central{{354,346},18},east{central(0,210),8},shore{{681,704},26},west{{481,191},-5};
struct Zone{string name;double x,y,r;};
inline const vector<Zone> zones{
    {"mog100_base",640,90,24},{"mog101_pad",640,130,16},{"mog102_lz",464,234,40},
    {"mog103_hotel",354,346,40},{"mog104_super61",268,461,40},{"mog105_super64",571,490,35},
    {"mog106_convoy",553,140,30},{"mog107_stadium",244,865,48},{"mog108_market",309,293,20},
    {"mog109_alley",378,501,18},{"mog110_road",257,741,18},{"mog111_lz2",421,368,40},
    {"mog113_south",665,521,20},{"mog116_pad",640,170,16},{"mog117_pad",640,210,16},
    {"mog118_mg",397,213,32},{"mog119_cross",332,413,26},{"mog120_k4",553,262,30},{"startpoint",640,90,2}
};
struct Street{Point a,b;double width;};
struct Facade{Path wall,doors;int covers=0;double width=0;};
struct Builder {
    const Bytes& terrain;fs::path base;
    int id=100,count=0;
    Bytes data=Bytes(8,0);
    map<string,Item> models,roads,sounds;
    Item anchor,link,circle,pad,wood,cement,border,wire,squad;
    map<string,Facade> boxes;
    vector<Street> streets;
    const Facade& facade(const string& key){
        if(boxes.count(key))return boxes.at(key);
        auto& f=boxes[key];auto p=base/"scripts/lboxes/models/buildings"/(key+".lbox");
        if(!fs::exists(p)){f.covers=8;return f;}
        ifstream file(p);REQUIRE(file);
        for(string line;getline(file,line);){
            istringstream row(line);Strings a;
            for(string s;getline(row,s,'\t');)a.push_back(s);
            if(a.size()<2)continue;
            if(a[1]=="cover")f.covers++;
            if(a[1]=="fence"&&!f.width)f.width=stod(a.at(5));
            if(a.size()>=4&&(a[1]=="cover"||a[1]=="entry"||a[1]=="window_entry")){
                double x,y,z;istringstream pos(a[3]);REQUIRE(pos>>x>>y>>z);
                if(z<2)(a[1]=="cover"?f.wall:f.doors).emplace_back(x,y);
            }
        }
        return f;
    }
    void push(const Item& d){word(data,0);word(data,0x415444);d.append(data);count++;}
    const Bytes& binary(){
        uint32_t head[2]={1,uint32_t(count)};memcpy(data.data(),head,8);return data;
    }
    double z(double x,double y)const{return height(terrain,x,y);}
    Item pos(double x,double y)const{return xyz(x,y,z(x,y));}
    int point(Point p){auto d=anchor;d["entity_id"]=id;d["position"]=pos(p.first,p.second);push(d);return id++;}
    void road(string style,const Path& path){
        string ids;
        for(auto p:path){if(!ids.empty())ids+=' ';ids+=to_string(point(p));}
        auto d=roads.at(style);d["points_id"]=ids;push(d);
        for(size_t i=1;i<path.size();i++)streets.push_back({path[i-1],path[i],style[0]=='2'?10.:style.find("offroad")!=string::npos?4.:6.});
    }
    int place(const string& model,double x,double y,double angle=0,string name=""){
        auto d=models.at(model);
        d["entity_id"]=id;d["orientation"]=rotation(angle);d["position"]=pos(x,y);
        d["tractor_link_id"]=0;d["trailer_link_id"]=0;d.erase("name");
        if(!name.empty())d["name"]=name;
        if(!starts(model,{"us_","airport_"}))d["team"]="civilian";
        push(d);return id++;
    }
    int place(const string& model,Point p,double angle=0,string name=""){return place(model,p.first,p.second,angle,name);}
    void decal(string name,double x,double y,double sx,double sy,double angle=0){
        auto d=pad;d["texture"]="decals/"+name;d["position"]=pos(x,y);
        d["orientation"]=rotation(angle);d["scale"]=xyz(sx,sy,0);push(d);
    }
    void fence(Point a,Point b,bool concrete=false){
        int first=point(a),last=point(b);auto d=concrete?cement:wood;
        d["team"]="civilian";d["fence_link_id1"]=first;d["fence_link_id2"]=last;push(d);
    }
    void squads();
    void avenues();
    void houses();
    void decorate();
    void build();
    void check(const vector<Record>& records);
};
}
