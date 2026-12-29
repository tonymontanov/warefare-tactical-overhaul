// Q Mini Fix 5.56, серый вариант с длинным цевьём. Координаты в системе
// Firearm. Профиль коробки, рамки и окон снят с двух боковых видов.
void miniFix(){
    constexpr double pi=3.141592653589793;
    uvLength=.35;
    // У деталей с поперечной осью сохраняем круглое сечение.
    auto pin=[&](Point a,Point b,double r,int tone,int sides=10,int cap=-1){
        auto d=unit(add(b,a,-1));
        auto u=unit(cross(d,abs(d[2])<.9?Point{0,0,1}:Point{0,1,0}));
        auto v=cross(d,u);
        vector<Ring> rings(2);
        for(int i=0;i<sides;i++){
            double angle=2*pi*i/sides;
            auto offset=add(add({},u,r*cos(angle)),v,r*sin(angle));
            for(int j:{0,1})rings[j].push_back(add({},add(j?b:a,offset),.001));
        }
        join(rings,tone,cap,-1);
    };
    auto screw=[&](double x,double y,double z,double r,int tone){
        double d=y>0?1:-1;
        pin({x,y-d*2,z},{x,y+d*.7,z},r,BLACK);
        pin({x,y,z},{x,y+d*1.1,z},r*.77,tone,10);
        pin({x,y+d*.9,z},{x,y+d*1.35,z},r*.35,DARK,6);
    };
    // Обод без лицевой заглушки. Внутренние грани сходятся у линзы
    // или углубления в торце насадки.
    auto lip=[&](double base,double edge,double z,double r,double inner){
        auto circle=[&](double x,double radius){
            Ring points;
            for(int i=0;i<24;i++){
                double a=(i+.5)*pi/12;
                points.push_back({x*.001,radius*.001*cos(a),(z+radius*sin(a))*.001});
            }
            if(edge<base)reverse(points.begin(),points.end());
            return points;
        };
        auto a=circle(base,r),b=circle(edge,r),c=circle(edge,inner),d=circle(base,inner);
        parts.push_back(faces.size());
        for(int i=0;i<24;i++){
            int j=(i+1)%24;
            face({a[i],a[j],b[j],b[i]},DARK);
            face({b[i],b[j],c[j],c[i]},METAL);
            face({c[i],c[j],d[j],d[i]},BLACK);
            face({d[i],d[j],a[j],a[i]},BLACK);
        }
    };

    // Складная рама, две направляющие затыльника и стойки регулируемой щеки.
    loft({{back,-66,15,41},{back+1,-66,16,45},{back+4,-66,17,48},
          {back+8,-66,18,49},{-297,-66,19,49},{-293,-66,18,48},
          {-290,-66,16,44}},RUBBER,16);
    bar(-298,-289,-66,15,43,DARK);
    for(int i=0;i<9;i++)bar(-317,-313,-101+9*i,13,1.3,BLACK);
    for(double z:{-48.,-80.}){
        ring(-294,-224,z,4.6,EDGE);
        ring(-276,-270,z,8,KHAKI);
        ring(-231,-225,z,5.1,METAL);
        for(int i=0;i<7;i++)ring(-256+i*3,-255+i*3,z,4.95,METAL);
    }
    profile({{-272,-101},{-267,-107},{-261,-101},{-261,-31},{-268,-26},{-272,-31}},10,METAL);
    profile({{-267,-107},{-215,-107},{-215,-95},{-264,-95},{-271,-101}},10,METAL);
    profile({{-263,-96},{-254,-96},{-263,-88}},10,METAL);
    bar(-268,-145,-28,10,2.5,METAL);
    bar(-266,-217,-37,10,2.2,METAL);
    bar(-226,-144,-33,10,5.5,METAL);
    profile({{-215,-107},{-143,-65},{-148,-56},{-218,-95}},10,METAL);
    profile({{-157,-64},{-144,-64},{-144,-27},{-156,-31}},10,METAL);
    profile({{-164,-34},{-155,-41},{-155,-31}},10,METAL);
    bar(-149,-79,-60,10,5,METAL);
    bar(-151,-59,-28,10,4.5,METAL);
    profile({{-112,-57},{-104,-57},{-93,-31},{-101,-31}},10,METAL);
    profile({{-79,-65},{-59,-51},{-59,-42},{-82,-56}},10,METAL);
    profile({{-68,-48},{-59,-51},{-59,-27},{-63,-24},{-69,-32}},10,METAL);
    // Небольшие скосы в окнах рамы и фиксатор между направляющими.
    profile({{-145,-38},{-138,-32},{-145,-32}},10,METAL);
    profile({{-145,-56},{-138,-56},{-145,-50}},10,METAL);
    profile({{-109,-56},{-103,-56},{-106,-52}},10,METAL);
    profile({{-105,-33},{-99,-36},{-99,-32}},10,METAL);
    profile({{-100,-32},{-97,-37},{-89,-32}},10,METAL);
    profile({{-263,-75},{-254,-70},{-254,-62},{-263,-57}},8,EDGE);
    pin({-265,-12,-66},{-265,12,-66},6.5,DARK,14);
    pin({-261,0,-66},{-250,0,-66},3.5,METAL);
    for(double x:{-209.,-177.}){
        pin({x,0,-52},{x,0,13},4.75,EDGE);
        pin({x,0,-34},{x,0,-23},7,KHAKI);
    }
    loft({{-238,2,12,4},{-234,3,17,9},{-142,3,17,9},{-124,7,13,6}},RUBBER,10);
    bar(-233,-143,10,15,3,DARK);
    bar(-166,-130,-5,13,4,BLACK,0,4);
    profile({{-224,-32},{-160,-32},{-167,-22},{-216,-22}},14,METAL);
    for(double side:{-1.,1.}){
        screw(-193,14*side,-27,4.6,KHAKI);
        screw(-265,12*side,-66,5.4,KHAKI);
    }
    bar(-59,-22,-37,13,12,DARK);
    pin({-53,0,-52},{-53,0,-22},12,BLACK,14);
    for(double z:{-49.,-29.})pin({-53,0,z},{-53,0,z+4},12.4,METAL,14);

    // Скос за затвором и контур шахты короткого магазина.
    profile({{-20,-56},{65,-56},{141,-46},{138,-10},{-36,-10}},16,METAL);
    profile({{-36,-16},{45,-16},{48,11},{-24,11}},17,METAL);
    profile({{64,-59},{141,-47},{138,-15},{64,-18}},18,GREEN);
    bar(61,143,-58,19,3,METAL,0,11);
    loft({{36,2,18,10},{43,2,20,16},{168,2,20,16},{186,1,19,15}},GREEN,8);
    bar(72,134,-1,3,8.5,BLACK,-18);
    ring(72,133,-1,6,DARK,-17);
    bar(77,130,-4,1.3,1,METAL,-23);
    bar(36,72,-5,5,7,METAL,-17,-5);
    for(double s:{-1.,1.}){
        screw(46,20*s,9,2.6,DARK);
        screw(-1,17*s,-38,5.8,EDGE);
        bar(-12,5,-45,2,3.8,EDGE,19*s,8);
        profile({{58,-55},{69,-53},{72,-43},{69,-39},{58,-39},{54,-46}},3,METAL,17*s);
        screw(64,20*s,-45,3.2,DARK);
    }
    bar(70,102,-46,2,3,DARK,19,1);
    // Рукоятка затвора вынесена вправо. На обратной стороне виден паз.
    pin({20,-14,0},{20,-26,0},8,BLACK,12);
    pin({20,-23,0},{22,-32,-37},4.1,METAL);
    pin({22,-27,-38},{22,-36,-38},7.1,DARK,16);
    pin({22,-35,-38},{22,-38,-38},6.5,METAL,16);
    screw(22,-38,-38,3.3,DARK);
    bar(17,34,-1,1.6,4.6,DARK,17);
    // Скоба состоит из отдельных полос, спуск не доходит до её дна.
    strip({{-34,0,-145,22,14},{-31,0,-136,20,14.4},{-16,0,-97,20,14.6},
           {-4,0,-65,19,14.6},{-4,0,-52,18,14}},RUBBER,-.32);
    bar(-56,-10,-138,15,3,BLACK,0,-15);
    for(int i=0;i<10;i++)bar(-51+i*2,-46+i*2,-130+i*5,14.9,1.2,DARK);
    bar(12,28,-85,6,2.3,METAL,0,-9);
    bar(26,44,-94,6,2.2,METAL);
    bar(42,65,-94,6,2.2,METAL,0,9);
    bar(61,66,-71,6,17,METAL);
    bar(10,16,-70,6,16,METAL);
    bar(32,35,-65,4.2,12,EDGE);
    bar(33,39,-76,4.2,1.7,EDGE,0,-6);
    strip({{108,0,-97,31,12.8},{106,0,-85,31,13},{102,0,-47,31,13}},DARK,.13);
    for(double s:{-1.,1.}){
        bar(78,128,-74,1.3,17,METAL,s*13,6);
        for(int k=0;k<4;k++)bar(80,124,-88+9*k,1.4,1.1,DARK,s*14.1,8);
        bar(127,132,-73,1.6,22,DARK,s*13,0);
    }
    bar(75,144,-100,15,4.2,BLACK,0,9);
    bar(76,144,-96,15,1.5,METAL,0,9);

    // Вдоль ствола идут два ряда сквозных пазов со скошенными углами.
    // Средний пояс закрывает только центральную часть ствола.
    profile({{138,-33},{166,-32},{179,-16},{138,-14}},17,GREEN);
    profile({{138,-16},{197,-15},{193,10},{138,13}},17,GREEN);
    ring(160,545,0,5.1,DARK);
    for(double side:{-1.,1.}){
        screw(156,17*side,-22,4,KHAKI);
        bar(158,516,.4,3.2,3.6,METAL,side*19);
        bar(167,510,14.7,3,2.2,GREEN,side*16);
        bar(176,506,-15,3,2.4,METAL,side*15);
        for(int row:{-1,1})for(int i=0;i<7;i++){
            double x=(row>0?177:187)+i*49.5;
            double z=row>0?8.2:-8.;
            // У закруглённых краёв прорези меняется ширина перемычек.
            strip({{x,side*17,z-5.3,8.7,3.2},{x,side*17,z-3.8,6.1,3.2},
                   {x,side*17,z-2.2,5,3.2},{x,side*17,z+2.2,5,3.2},
                   {x,side*17,z+3.8,6.1,3.2},{x,side*17,z+5.3,8.7,3.2}},GREEN);
            screw(x,20*side,z,2.7,KHAKI);
        }
        profile({{504,13},{515,4},{521,4},{515,15},{510,17}},3.5,GREEN,side*16);
        profile({{500,-17},{506,-17.4},{521,-3},{514,-2}},3.5,METAL,side*16);
        bar(514,521,1,3.2,5,GREEN,side*17);
    }
    bar(157,510,15,16,2,GREEN);
    bar(176,505,-15,15,2,METAL);
    loft({{514,0,13,10},{520,0,12,10},{525,0,10,9}},METAL,12);
    ring(523,542,0,10.6,KHAKI);
    ring(528,531,0,12,EDGE);
    // Короткое медное кольцо отделяет глушитель от гранёного цевья.
    loft({{536,0,14,14},{542,0,20,20},{548,0,21,21},{692,0,21,21},{700,0,19,19}},DARK,24);
    ring(539,543,0,16.5,METAL);
    for(double x:{549.,554.,655.,689.})loft({{x,0,21.5,21.5},{x+1.6,0,21.5,21.5}},METAL,24);
    lip(700,706,0,19,5.3);

    // Короткая планка и две раздельные опоры с поперечными стяжками.
    bar(36,233,17,10,3.5,METAL);
    for(int i=0;i<19;i++)bar(37+i*10.4,43+i*10.4,21.5,10.8,1.8,DARK);
    for(double x:{45.,145.}){
        bar(x-15,x+15,24,16,4.6,DARK);
        bar(x-11,x+11,34,10,9,METAL);
        bar(x-13,x+13,42,13,4.5,BLACK);
        loft({{x-9,62,20,20},{x+9,62,20,20}},BLACK,20);
        for(double s:{-1.,1.}){
            bar(x-9,x+9,63,4,3.8,METAL,s*19);
            screw(x,s*16,24,3.5,KHAKI);
            screw(x,s*22,63,2.6,DARK);
        }
    }
    // Окуляр, объектив, два утопленных стекла и барабаны поправок.
    loft({{-61,62,21,21},{-56,62,22,22},{-16,62,22,22},{-4,62,17,17},
          {25,62,15,15},{168,62,15,15},{197,62,27,27},{232,62,27,27}},DARK,24,0,GLASS,GLASS);
    lip(-61,-68,62,22,18.5);
    lip(232,243,62,27,23.5);
    for(auto [x,r]:vector<array<double,2>>{{-55,23},{-42,23},{-17,22.6},{2,17.4},{12,17.3},{164,16},{197,27.7},{224,27.8}})
        loft({{x,62,r,r},{x+3,62,r,r}},BLACK,24);
    for(int i=0;i<20;i++){
        double a=i*pi/10;
        ring(-41,-18,62+22*cos(a),1.1,BLACK,22*sin(a));
    }
    bar(78,104,62,16,16,DARK);
    pin({91,0,73},{91,0,94},13.8,RUBBER,16);
    pin({91,0,80},{91,0,83},14.4,METAL,16);
    pin({91,0,93},{91,0,96},12,DARK,16);
    for(double s:{-1.,1.}){
        pin({91,11*s,62},{91,29*s,62},13,RUBBER,16);
        pin({91,20*s,62},{91,23*s,62},13.5,METAL,16);
        pin({91,28*s,62},{91,31*s,62},11,DARK,16);
    }
    miniFixUV();
}

void miniFixUV(){
    // Локальная развёртка граней не растягивает сталь поперёк кромок.
    // На стекле координаты радиальные, отражение не зависит от числа сторон.
    for(size_t f=0;f<faces.size();){
        size_t first=faces[f][0],count=2;
        do{f++;count++;}while(f<faces.size()&&faces[f][0]==first);
        auto [x,y,z]=vertices[first];
        int tile=int(uv[first][1]*8);
        if(tile==RUBBER&&x>-.10&&z<-.046)tile=8;
        if(tile==METAL&&x>.068&&x<.149&&z<-.048)tile=9;
        if(tile==DARK&&x>.535)tile=10;
        if(tile==METAL&&x<-.061)tile=12;
        if(tile==DARK&&z>.032)tile=13;
        if(tile==METAL&&x>-.038&&x<.141&&z<.016)tile=11;
        if(tile==GREEN&&x>.14)tile=15;
        auto n=normals[first];
        int mainAxis=0;
        for(int k=1;k<3;k++)if(abs(n[k])>abs(n[mainAxis]))mainAxis=k;
        int a=mainAxis==0?1:0,b=mainAxis==2?1:2;
        double xmin=1,xmax=-1,ymin=1,ymax=-1;
        for(size_t i=first;i<first+count;i++){
            xmin=min(xmin,double(vertices[i][a]));xmax=max(xmax,double(vertices[i][a]));
            ymin=min(ymin,double(vertices[i][b]));ymax=max(ymax,double(vertices[i][b]));
        }
        require(xmax>xmin&&ymax>ymin,"Mini Fix planar UV");
        for(size_t i=first;i<first+count;i++){
            double u=(vertices[i][a]-xmin)/(xmax-xmin),v=(ymax-vertices[i][b])/(ymax-ymin);
            uv[i]={float((tile%4*256+6+244*u)/1024.),float((tile/4*256+6+244*v)/1024.)};
        }
    }
}
