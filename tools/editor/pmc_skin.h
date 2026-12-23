#pragma once
#include "skin.h"
#include "pmc_arms.h"
namespace mesh {
struct Contractor:Skin {
    Contractor(const Bytes& data,int variant,bool distant=false):Skin(data,variant==4||variant==5){
        pmc=true;
        if(cap){
            trousers();
            if(distant)return;
            colors={{205,242},{26,211},{49,54},{49,62},{68,36},{8,5}};
            refine();
        }else colors={{199,162},{202,157},{228,143},{215,141},{193,131},{224,148}};
        for(auto& c:colors)for(auto& x:c)x=(x+.5)/320;
        if(variant==3){
            // При замене каски на шапку часть треугольников стянули в точку.
            // Удаляем их лишь при одинаковой привязке во всех позах.
            auto collapsed=[&](Face tri){
                auto [a,b,c]=tri;
                return p[a]==p[b]&&p[a]==p[c]&&bones[a]==bones[b]&&bones[a]==bones[c]
                    &&weights[a]==weights[b]&&weights[a]==weights[c];
            };
            faces.erase(remove_if(faces.begin(),faces.end(),collapsed),faces.end());
        }
        contractorArms(*this);
        equipment(variant);
    }
    static float dot(V a,V b){
        return double(a[0]*b[0])+double(a[1]*b[1])+double(a[2]*b[2]);
    }
    static V subtract(V a,V b){for(int i=0;i<3;i++)a[i]-=b[i];return a;}
    static V normalize(V a){
        float len=sqrt(dot(a,a));
        for(auto& x:a)x/=len;
        return a;
    }
    // У 04 и 05 один крой, но разные номера вершин на швах UV.
    // Сужаем вокруг оси каждой ноги до подразделения ближней сетки.
    void trousers(){
        require(p.size()==260 && faces.size()==282,"PMC trousers source");
        int cuffs=0,knees=0;
        for(auto& q:p){
            auto [x,y,z]=q;
            float side=x<0?-1.f:1.f;
            if(z<.02f && y>.18f){
                q[1]=.168f;
            }else if(z>.09f && z<.20f && (abs(x)<.20f || abs(x)>.305f)){
                bool rear=y>.10f;
                q[0]=side*(abs(x)<.20f?.187f:.309f);
                q[1]=rear?.183f:.033f;
                q[2]=rear?.172f:.177f;
                ++cuffs;
            }else if(z>.47f && z<.57f){
                float centre=side>0?.169f:-.162f;
                q[0]=centre+.73f*(x-centre);
                q[1]=.042f+.76f*(y-.042f);
                ++knees;
            }else if(z>.84f && z<.89f && abs(x)>.15f){
                q[0]-=side*.013f;
            }
        }
        require(cuffs==10 && knees==14,"PMC trouser rings");
        // Под краем штанины ботинок уже. Разделяем сечения, сохраняя
        // исходные швы и одинаковую привязку их дубликатов к скелету.
        map<H,H> ankle;
        for(H i=0;i<260;i++)if(p[i][2]>.17f && p[i][2]<.18f){
            auto [x,y,z]=p[i];
            ankle[i]=H(p.size());
            float centre=x>0?.251f:-.251f;
            p.push_back({centre+.76f*(x-centre),.106f+.72f*(y-.106f),z-.026f});
            uv.push_back(uv[i]);
            n.push_back(n[i]);
            bones.push_back(bones[i]);
            weights.push_back(weights[i]);
        }
        vector<Face> hem;
        for(auto& f:faces){
            if(min({p[f[0]][2],p[f[1]][2],p[f[2]][2]})>.10f)continue;
            for(int j=0;j<3;j++){
                H a=f[j],b=f[(j+1)%3];
                if(ankle.count(a)&&ankle.count(b)){
                    H u=ankle.at(a),v=ankle.at(b);
                    hem.push_back({a,b,v});
                    hem.push_back({v,u,a});
                }
            }
            for(auto& i:f)if(ankle.count(i))i=ankle.at(i);
        }
        require(hem.size()==16,"PMC cuffs");
        faces.insert(faces.end(),hem.begin(),hem.end());
        Ring average(p.size());
        for(auto [a,b,c]:faces)if(min({p[a][2],p[b][2],p[c][2]})<.90f){
            auto axis=normal(unpack(p[b])-unpack(p[a]),unpack(p[c])-unpack(p[a]));
            for(auto i:{a,b,c})average[i]=average[i]+axis;
        }
        for(U i=0;i<p.size();i++)if(p[i][2]<.90f && norm(average[i])>1e-6)
            n[i]=pack(unit(average[i]));
    }
    void refine(){
        // Новые координаты козырька храним в double до упаковки файла.
        map<H,Point> visor;
        for(U i=0;i<p.size();i++)if(p[i][1]<-.18f&&p[i][2]>1.65f){
            visor[i]={p[i][0],-.168,1.688};
            p[i]=pack(visor[i]);
        }
        auto point=[&](H i){return visor.count(i)?visor.at(i):unpack(p[i]);};
        // Общий сдвиг на швах UV исключает разрывы после деления граней.
        map<pair<H,H>,H> edges;
        map<pair<V,V>,vector<V>> shifts;
        map<pair<V,V>,Ring> precise;
        for(auto tri:faces)for(U i=0;i<3;i++)edges[minmax(tri[i],tri[(i+1)%3])]=0;
        for(auto& [edge,index]:edges){
            auto [i,j]=edge;
            auto a=p[i],b=p[j],u=n[i],v=n[j],delta=subtract(b,a);
            if(visor.count(i)||visor.count(j)){
                Point diff=point(j)-point(i);
                auto projection=[&](V axis){
                    return unpack(axis)*(axis[0]*diff[0]+axis[1]*diff[1]+axis[2]*diff[2]);
                };
                Point shift=(projection(v)-projection(u))*(1./9);
                precise[minmax(a,b)].push_back(shift*min(1.,.012/max(1e-8,norm(shift))));
                continue;
            }
            V shift;
            for(int k=0;k<3;k++)shift[k]=(v[k]*dot(v,delta)-u[k]*dot(u,delta))/9;
            float scale=min(1.f,.012f/max(1e-8f,sqrt(dot(shift,shift))));
            if(min(a[2],b[2])<.02f||abs(a[0])>.68f||abs(b[0])>.68f)scale=0;
            for(auto& x:shift)x*=scale;
            shifts[minmax(a,b)].push_back(shift);
        }
        for(auto& [edge,index]:edges){
            auto [i,j]=edge;
            auto a=p[i],b=p[j];
            require(p.size()<65535);
            index=H(p.size());
            V q{},axis{};
            for(int k=0;k<3;k++)axis[k]=n[i][k]+n[j][k];
            if(visor.count(i)||visor.count(j)){
                auto& shift=precise.at(minmax(a,b));
                Point sum{};
                for(auto s:shift)sum=sum+s;
                q=pack((point(i)+point(j))*.5+sum*(1./shift.size()));
            }else{
                auto& shift=shifts.at(minmax(a,b));
                for(int k=0;k<3;k++){
                    for(auto& s:shift)q[k]+=s[k];
                    q[k]=.5f*(a[k]+b[k])+q[k]/shift.size();
                }
            }
            p.push_back(q);n.push_back(normalize(axis));
            uv.push_back({(uv[i][0]+uv[j][0])*.5f,(uv[i][1]+uv[j][1])*.5f});
            vector<pair<B,double>> pairs;
            for(H vertex:{i,j})for(int k=0;k<4;k++){
                B id=bones[vertex][k];double w=weights[vertex][k];
                if(w==0)continue;
                auto it=find_if(pairs.begin(),pairs.end(),[&](auto x){return x.first==id;});
                if(it==pairs.end())pairs.emplace_back(id,w);
                else it->second+=w;
            }
            stable_sort(pairs.begin(),pairs.end(),[](auto a,auto b){return a.second>b.second;});
            if(pairs.size()>4)pairs.resize(4);
            double sum=0;
            for(auto item:pairs)sum+=item.second;
            Bones ids={255,255,255,255};
            Weights blend{};
            for(U k=0;k<pairs.size();k++){
                ids[k]=pairs[k].first;blend[k]=pairs[k].second/sum;
            }
            bones.push_back(ids);weights.push_back(blend);
        }
        vector<Face> old;
        faces.swap(old);
        for(auto [a,b,c]:old){
            H i=edges.at(minmax(a,b)),j=edges.at(minmax(b,c)),k=edges.at(minmax(c,a));
            faces.insert(faces.end(),{{a,i,k},{i,b,j},{k,j,c},{i,j,k}});
        }
        Ring average(p.size());
        for(auto tri:faces){
            auto [a,b,c]=tri;
            auto u=subtract(p[b],p[a]),v=subtract(p[c],p[a]);
            V axis{};
            for(int i=0;i<3;i++){
                int j=(i+1)%3,k=(i+2)%3;
                axis[i]=u[j]*v[k]-u[k]*v[j];
            }
            auto direction=unpack(normalize(axis));
            for(auto vertex:tri)average[vertex]=average[vertex]+direction;
        }
        for(U i=0;i<p.size();i++)if(abs(p[i][0])>.68f)n[i]=pack(unit(average[i]));
    }
    void equipment(int variant){
        bind(cap?13:5);
        if(cap){
            int cloth=variant==4?1:5;
            Ring prev;
            for(int i=-8;i<=8;i++){
                double t=i/8.,x=t*78,y=-124+58*t*t,z=1685-10*t*t;
                Ring section={{x,-195+55*t*t,z-4},{x,-195+55*t*t,z+5},{x,y,z+12},{x,-42,z+14},{x,-42,z-4}};
                if(prev.empty())face(section,cloth);
                else bridge(prev,section,cloth);
                prev=section;
            }
            face(Ring(prev.rbegin(),prev.rend()),cloth);
        }
        double y=cap?-7:39,z=cap?1633:1615,yy=cap?-116:-66,zz=cap?1651:1653;
        bool glasses=cap||variant==2||variant==3;
        for(double s:{-1.,1.}){
            if(cap){
                solid({s*73,y,z},{70,23,81},1,s*1.57,15);
                solid({s*90,y,z},{56,21,68},4,s*1.57,12);
                solid({s*102,y,z},{30,5,39},0,s*1.57,8);
                solid({s*86,y+4,z+43},{15,12,56},1,s*1.57,3);
            }
            if(glasses){
                solid({s*38,yy,zz},{69,11,37},0,s*.42,9);
                solid({s*40,yy-5,zz-1},{59,9,29},1,s*.42,7);
                solid({s*71,yy+60,zz+9},{105,8,11},0,s*1.48,3);
            }
        }
        if(glasses)solid({0,yy-12,zz+8},{25,11,12},0,0,3);
        if(variant==4){
            Point end={25,-135.,1599},bend={78,-105.,1592};
            strap({95,y-14,z-8},bend,7,7,1);
            strap(bend,end,7,7,1);
            solid(end,{37,20,19},0,0,7);
        }
        bind(cap?7:0);
        for(double s:{-1.,0.,1.}){
            double x=70*s,y=(cap?-140:-130)+abs(s)*8,angle=s*.19;
            for(auto [depth,z,w,h,d,c]:vector<array<double,6>>{
                {0,1182,67,139,70,3},{37,1224,68,59,12,2},{39,1170,18,76,7,4},{46,1197,21,18,5,1}})
                solid({x+sin(angle)*depth,y-cos(angle)*depth,z},{w,d,h},c,angle,7,0,c==2||c==3);
        }
    }
};
}
