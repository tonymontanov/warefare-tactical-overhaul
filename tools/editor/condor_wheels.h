// Condor UR-425. База 3275 мм, одинаковые оси на штатной и сгоревшей машине.
// Знаки осей берём из исходных матриц. В остове задняя пара называется wheel03/04.
static void condorWheelPivots(const Vehicle& v,map<string,V>& pivots){
    auto frames=locations(v);
    set<pair<int,int>> corners;
    for(auto& part:v.parts)if(part.name.find("wheel")!=string::npos){
        const auto& m=frames.at(part.name);
        const int x=m[12]>0?1:-1,y=m[13]>0?1:-1;
        require(corners.emplace(x,y).second,"Condor duplicate wheel");
        pivots[part.name]={1.6375f*x,float(y),.565f};
    }
    require(corners.size()==4,"Condor wheel count");
}

static void condorWheels(Vehicle& v,bool wreck){
    // Сечение от внутренней ступицы к наружному колпаку. Первый размер
    // вдоль оси, второй от центра. Цвет относится к полосе до следующего кольца.
    struct Band { double width,radius; int shade; };
    const vector<Band> section={
        {-143,122,DARK},{-134,223,METAL},{-145,269,BLACK},
        {-166,300,RUBBER},{-187,403,RUBBER},{-178,484,RUBBER},
        {-148,528,BLACK},{-106,543,BLACK},{106,543,BLACK},{148,528,RUBBER},
        {178,484,RUBBER},{187,406,RUBBER},{183,362,DARK},{185,358,RUBBER},
        {180,354,RUBBER},{166,313,BLACK},{159,306,RUBBER},
        {160,292,BLACK},{150,282,EDGE},{164,280,GREEN},{167,266,EDGE},
        {149,257,GREEN},{162,234,GREEN},{185,216,GREEN},{197,188,EDGE},
        {196,160,EDGE},{191,153,GREEN},{220,144,GREEN},{230,130,GREEN},
        {230,105,EDGE},{221,96,METAL},{184,92,EDGE},{171,72,GREEN}
    };
    Weapon wheel(false);wheel.uvLength=.01;
    auto point=[](double width,double radius,double a)->Point{
        return {width*.001,radius*.001*cos(a),radius*.001*sin(a)};
    };
    constexpr int divisions=32;
    Ring before;
    for(size_t j=0;j<section.size();j++){
        auto b=section[j];
        Ring next;
        for(int i=0;i<divisions;i++)next.push_back(point(b.width,b.radius,2*pi*i/divisions));
        if(!j){
            Ring cap=next;
            reverse(cap.begin(),cap.end());
            wheel.face(cap,DARK);
        }else for(int i=0;i<divisions;i++){
            int k=(i+1)%divisions;
            wheel.face({before[i],before[k],next[k],next[i]},section[j-1].shade);
        }
        before=std::move(next);
    }
    wheel.face(before,wreck?METAL:EDGE);

    // Четыре дорожки со смещением через одну. Крайние шашки переходят
    // на плечо покрышки. Рисунок врезан в протектор до основания канавок.
    constexpr int repeats=26;
    for(int i=0;i<repeats;i++)for(int lane=0;lane<4;lane++){
        double center=(lane-1.5)*75,angle=2*pi*(i+.5*(lane%2))/repeats;
        Ring base,top;
        for(auto [u,t]:vector<Pair>{{-46,0},{-24,-54},{24,-54},{46,0},{24,54},{-24,54}}){
            double x=center+u;
            double fall=.58*max(0.,abs(x)-100);
            base.push_back(point(x,538-fall,angle+t/565));
            top.push_back(point(center+.92*u,565-fall,angle+.92*t/565));
        }
        for(size_t j=0;j<top.size();j++){
            size_t k=(j+1)%top.size();
            wheel.face({base[j],base[k],top[k],top[j]},RUBBER);
        }
        wheel.face(top,DARK);
    }
    auto frames=locations(v);
    for(auto& part:v.parts)if(part.name.find("wheel")!=string::npos){
        auto m=frames.at(part.name);
        require(abs(abs(m[12])-1.6375)<.0001 && abs(abs(m[13])-1)<.0001 &&
                abs(m[14]-.565)<.0001,"Condor wheel pivot");
        double side=m[13]>0?1:-1;
        Weapon t=wheel;
        for(auto* arr:{&t.vertices,&t.normals})for(auto& q:*arr)
            q=pack({-side*q[1],side*q[0],q[2]});
        double bottom=1,outer=0;
        for(auto q:t.vertices){
            bottom=min(bottom,double(m[14]+q[2]));
            outer=max(outer,abs(double(m[13]+q[1])));
        }
        require(abs(bottom)<.003&&outer<=1.235,"Condor wheel envelope");
        part.append(t);
    }

    // Балки портальных мостов расположены выше осей ступиц. Крепим их
    // к корпусу, оставляя поворот и вращение шин за узлами движка.
    Weapon under(false);under.uvLength=.01;
    for(double x:{-1637.5,1637.5}){
        Weapon axle(false);axle.uvLength=.01;
        axle.loft({{-827,656,64,64},{-200,656,76,76},{-110,656,141,141},
                   {83,656,145,145},{196,656,76,76},{827,656,64,64}},DARK,10);
        for(double s:{-1.,1.}){
            axle.bar(806*s-53,806*s+53,610,101,132,DARK);
            axle.ring(848*s-39,848*s+39,565,109,METAL);
            axle.bar(705*s-85,705*s+85,727,93,26,METAL);
            axle.bar(705*s-75,705*s+75,898,95,24,DARK);
            for(int i=0;i<5;i++){
                double h=759+i*29;
                axle.strip({{705*s,0,h,68,70},{705*s,0,h+17,68,70}},METAL);
            }
            axle.strip({{705*s,0,736,48,48},{705*s,0,908,48,48}},DARK);
            if(s>0)axle.bar(389,760,514,37,35,DARK,0,110);
            else axle.bar(-760,-389,624,37,35,DARK,0,-110);
        }
        for(auto* arr:{&axle.vertices,&axle.normals})for(auto& q:*arr)
            q=pack({(arr==&axle.vertices?x*.001:0)-q[1],q[0],q[2]});
        v.at("korpus").append(axle);
        for(double s:{-1.,1.}){
            under.bar(x-235,x+235,912,83,49,DARK,s*668);
            under.bar(x-206,x+11,848,28,30,METAL,s*722,-176);
        }
    }
    v.at("korpus").append(under);
}
