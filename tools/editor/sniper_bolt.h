    // Профиль и габариты в локальных координатах относительно хвата GunSpec.
    // Короткие цилиндры поперёк ствольной коробки и барабаны оптики.
    void boltPin(double x,double y,double z,double r,double h,int tone,bool upright=false) {
        vector<Ring> rr(2);
        for(int j=0;j<2;++j)for(int i=0;i<10;++i){
            double a=6.283185307179586*(i+.5)/10;
            double u=r*cos(a),v=r*sin(a),d=j?h:-h;
            rr[j].push_back({.001*(x+u),.001*(y+(upright?v:d)),.001*(z+(upright?d:-v))});
        }
        join(rr,tone,-1,-1);
    }
    void boltHandle(double x,double z,double dx,double reach){
        boltPin(x,-19,z,6,9,METAL);
        strip({{x+dx,-reach,z-40,4,4},{x,-31,z-18,5,4},{x,-24,z,6,4}},METAL);
        double t=x+dx;
        loft({{t-13,z-40,5,5},{t-9,z-40,11,11},{t,z-40,13,13},
              {t+9,z-40,11,11},{t+13,z-40,5,5}},BLACK,12,-reach);
    }
    // Два раздельных кольца, окуляр, барабаны и передняя бленда.
    void boltGlass(double x,double z,double k,double foot,int tone,int rim) {
        auto tube=[&](double l,double r,double radius,int shade){
            loft({{x+l*k,z,radius*k,radius*k},{x+r*k,z,radius*k,radius*k}},shade,16);
        };
        loft({{x-161*k,z,21*k,21*k},{x-153*k,z,23*k,23*k},{x-95*k,z,18*k,18*k},
              {x-84*k,z,15*k,15*k},{x+81*k,z,15*k,15*k},{x+152*k,z,27*k,27*k},
              {x+225*k,z,27*k,27*k},{x+231*k,z,25*k,25*k}},tone,16,0,GLASS,GLASS);
        tube(-160,-151,24,rim);
        tube(-146,-139,24,BLACK);
        tube(-97,-90,20,rim);
        tube(174,178,28,BLACK);
        tube(216,230,29,rim);
        tube(-19,19,19,METAL);
        for(double s:{-1.,1.}){
            double a=x+s*60*k;
            bar(a-15,a+15,foot,14,4,BLACK);
            bar(a-9,a+9,(z+foot-8)*.5,12,(z-foot-8)*.5,DARK);
            boltPin(a,0,foot+5,4,15,METAL);
            tube(s*60-8,s*60+8,19,rim);
        }
        boltPin(x,0,z,14*k,22*k,DARK);
        for(double s:{-1.,1.})boltPin(x,s*25*k,z,15*k,5*k,rim);
        boltPin(x,0,z+21*k,14*k,6*k,DARK,true);
        boltPin(x,0,z+31*k,16*k,6*k,rim,true);
        boltPin(x,0,z+36*k,13*k,2*k,METAL,true);
    }
    void boltGuard(double x,double z,double w,int tone){
        // Скоба с округлёнными углами и открытым просветом.
        for(double s:{-1.,1.}){
            double p=x+s*w;
            bar(p-2,p+2,z-9,7,12,tone);
            strip({{p-s*9,0,z-29,3,7},{p,0,z-20,2,7}},tone);
        }
        bar(x-w+7,x+w-7,z-29,7,2,tone);
        strip({{x-2,0,z-22,2,3},{x-8,0,z-13,2,4},{x-7,0,z+4,3,4}},BLACK);
    }
    void remington24() {
        // Цельная ложа с узкой шейкой и скруглёнными сечениями.
        loft({{back+34,-68,18,57},{back+45,-68,22,60},{-218,-62,23,53},
              {-108,-50,21,41},{-72,-47,21,38},{-52,-49,19,38},{-34,-57,19,31},
              {2,-48,18,25},{44,-34,19,23},{82,-27,22,28},{204,-27,24,28},
              {265,-24,24,24},{535,-22,23,23},{577,-22,22,22},{582,-22,20,20}},RUBBER,12);
        loft({{-77,-71,14,14},{-60,-80,18,25},{-27,-85,21,30},
              {-12,-86,20,29},{-4,-75,18,26},{15,-60,17,14},{34,-51,12,6}},RUBBER,12);
        strip({{back+24,0,-134,14,19},{back+12,0,-12,12,20}},BLACK);
        ring(back+16,back+43,-67,17,DARK);
        ring(back+23,back+33,-67,21,METAL);
        for(double z:{-101.,-32.})ring(back+14,back+47,z,6,BLACK);
        boltPin(-184,0,-113,5,7,METAL,true);
        bar(-208,-165,-122,5,3,DARK,0,10);
        bar(39,218,-52,12,4,DARK);
        boltGuard(74,-55,31,DARK);
        loft({{42,0,11,11},{47,0,14,14},{83,0,15,15},{86,0,18,18},
              {248,0,18,18},{266,0,16,16},{end-7,0,12,12},{end,0,11,11}},DARK,16,0,BLACK);
        for(double y:{-16.,16.})bar(120,201,4,2,7,BLACK,y);
        bar(124,198,5,2,4,METAL,-17);
        boltHandle(78,2,-13,43);
        ring(63,84,0,16,BLACK);
        bar(end-59,end-29,14,8,4,BLACK);
        boltGlass(177,50,1.08,20,DARK,BLACK);
        // Пара сложенных вперёд сошек.
        bar(466,543,-46,16,5,BLACK);
        for(double s:{-1.,1.}){
            double y=s*16;
            boltPin(509,y,-58,17,7,BLACK);
            boltPin(509,y,-58,6,9,METAL);
            ring(501,709,-62,9,DARK,y);
            ring(519,572,-62,11,BLACK,y);
            ring(570,671,-51,5,BLACK,y);
            for(int i=0;i<10;++i)ring(578+i*9,581+i*9,-51,6,METAL,y);
            loft({{689,-62,11,11},{704,-62,12,12},{713,-62,16,16},{719,-62,15,15}},BLACK,12,y);
        }
    }
    void lapua() {
        // Рама AW. Промежуток между гребнем и перемычкой под большой палец сквозной.
        loft({{back,-70,18,70},{back+12,-70,22,71},{back+40,-70,22,68}},BLACK,12);
        bar(back+33,back+51,-70,22,68,DARK);
        loft({{back+46,-56,22,45},{-183,-56,24,45},{-106,-29,24,18},
              {-48,-27,23,16},{-8,-29,21,18},{34,-23,21,22},{118,-23,24,23},
              {235,-28,26,23},{448,-29,23,23},{462,-28,21,21}},GREEN,12);
        bar(back+43,-153,-55,20,44,GREEN);
        bar(back+40,-247,-111,18,23,GREEN);
        loft({{back+46,-7,16,8},{back+57,-4,20,12},{-162,-4,19,12},{-151,-7,17,8}},BLACK,12);
        // Внутренний овал утоплен с обеих сторон. Каждый сектор замкнут
        // отдельно, чтобы не перекрывать проём треугольниками торца.
        const vector<array<double,2>> outline={{-6,-72},{6,-46},{-12,-28},{-52,-28},
            {-81,-27},{-120,-29},{-153,-37},{-169,-54},{-171,-78},{-169,-98},
            {-148,-112},{-121,-130},{-90,-134},{-55,-143},{-18,-150},{-11,-144}};
        for(size_t i=0;i<outline.size();i++){
            size_t j=(i+1)%outline.size();
            vector<Ring> rr;
            for(double y:{20.,13.,-13.,-20.}){
                auto point=[&](size_t k,bool inner)->Point{
                    auto [x,z]=outline[k];
                    if(inner){
                        double u=(x+80)/34,v=(z+75)/26;
                        double a=(abs(y)>15?1.26:1.)/sqrt(u*u+v*v);
                        x=-80+34*u*a;
                        z=-75+(26*v+3*u)*a;
                    }
                    return {x*.001,y*.001,z*.001};
                };
                rr.push_back({point(i,false),point(j,false),point(j,true),point(i,true)});
            }
            join(rr,GREEN,-1,-1);
        }
        bar(-18,77,-49,18,7,GREEN);
        profile({{55,-81},{182,-71},{243,-52},{233,-25},{51,-23}},22,GREEN);
        boltGuard(25,-55,32,GREEN);
        bar(75,173,-89,16,25,BLACK,0,8);
        bar(72,175,-114,18,3,METAL,0,8);
        bar(66,70,-88,6,12,DARK);
        for(double y:{-22.,22.}){
            bar(232,432,-21,3,5,GREEN,y);
            for(auto p:vector<array<double,2>>{{-265,-33},{-215,-33},{-138,-33},{80,-32},{179,-42},{301,-36},{416,-36}}){
                boltPin(p[0],y,p[1],6,3,BLACK);
                boltPin(p[0],y,p[1],3,4,METAL);
            }
        }
        ring(-10,245,0,17,BLACK);
        bar(-9,248,14,15,5,DARK);
        bar(76,179,1,18,10,METAL);
        bar(80,175,-4,19,3,BLACK);
        boltHandle(39,1,-29,46);
        boltGlass(110,55,1.1,21,BLACK,DARK);
        loft({{232,0,17,17},{456,0,15,15},{505,0,13,13},{end-62,0,12,12}},DARK,16);
        bar(457,490,-17,22,35,BLACK);
        bar(388,489,19,11,4,BLACK);
        for(int i=0;i<10;i++)bar(390+i*10,396+i*10,24,11,2,DARK);
        boltPin(474,0,-38,5,23,METAL);
        boltPin(474,0,-20,5,23,METAL);
        ring(end-74,end-38,0,18,BLACK);
        ring(end-42,end-28,0,19,METAL);
        for(double s:{-1.,1.})bar(end-32,end-1,s*14,10,3,DARK);
        ring(end-22,end-18,0,17,BLACK);
        ring(end-7,end,0,17,BLACK);
    }
