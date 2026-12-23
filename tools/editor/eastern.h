    // Координаты относительно рукояти. Варианты без модернизации
    // получают деревянную фурнитуру, прежние точки хвата и среза.
    void classicAk(){kalash(false,false,true);}
    void classicPk(){belt(true);}
    void classicRpk(){kalash(false,true,true);}
    void eastWood(){
        // У М21 полосы ореха и тёмного бакелита заменяют хаки и зелёную.
        constexpr int bands[]={5,5,2,4,1,0,6,3};
        for(auto& coord:uv){
            int band=int(8*coord[1]);
            coord[1]+=(bands[band]-band)*.125f;
        }
    }
    void eastMagazine(bool heavy,bool shortGun,bool classic){
        bool steel=classic&&!heavy;
        double arc=heavy?.79:steel?.96:shortGun?.59:.40;
        double radius=heavy?318:steel?199:shortGun?291:424;
        auto sweep=[&](double start,double stop,int count,double offset,double width,double depth,int shade){
            vector<Ring> rows;
            for(int i=0;i<=count;++i){
                double a=start+(stop-start)*i/count,c=cos(a),s=sin(a);
                Ring r;
                for(auto [u,y]:array<array<double,2>,4>{{{-width,-depth},{width,-depth},{width,depth},{-width,depth}}}){
                    double length=radius-offset-u;
                    r.push_back({(139+radius-length*c)*.001,y*.001,(-31-length*s)*.001});
                }
                rows.push_back(r);
            }
            join(rows,shade,-1,-1);
        };
        int shade=(shortGun||(classic&&heavy))?GREEN:steel?DARK:RUBBER;
        sweep(arc,0,12,0,34,14,shade);
        for(double x:{-31.,31.})sweep(arc,.022,10,x,2.4,15,DARK);
        if(steel)for(double x:{-20.,-10.,0.,10.,20.})sweep(arc-.08,.07,10,x,2.2,15,METAL);
        if(heavy&&!classic){
            for(int i=0;i<17;i++){
                double a=.055+i*.042;
                sweep(a+.009,a,1,0,29,15.6,METAL);
                sweep(a+.026,a+.021,1,0,10,15.3,DARK);
            }
        }
        if(shortGun)for(int i=0;i<12;i++){
            double a=.048+i*.043;
            sweep(a+.009,a,1,28,5,16,METAL);
        }
        sweep(arc+.015,arc-.012,1,0,36,16,BLACK);
        sweep(.045,.015,1,0,35,16,DARK);
    }
    void eastGrip(int tone,bool beltFed=false){
        if(tone==RUBBER)precisionGrip({{-25,-143,18,14},{-26,-136,22,16},{-22,-125,20,16},
            {-6,-81,19,15},{-1,-65,20,16},{-2,-52,24,16},{-3,-36,25,15}});
        else strip({{-26,0,-141,19,14},{-23,0,-128,21,16},{-4,0,-72,19,15},
                    {-2,0,-58,22,16},{-3,0,-37,25,16}},tone,-.21);
        bar(-46,-5,-138,15,4,BLACK,0,-9);
        if(tone!=KHAKI)for(double s:{-1.,1.}){
            strip({{-24,15*s,-131,13,1.8},{-5,15*s,-73,13,1.8}},DARK);
            for(int i=0;i<8;i++)bar(-36+2*i,-17+2*i,-123+6*i,1.1,1,BLACK,16.5*s,4);
        }
        precisionGuard(16,79,-40,35);
        if(!beltFed){
            bar(78,98,-49,10,11,DARK);
            bar(88,97,-78,5,3,METAL,0,24);
        }
    }
    void eastStock(bool shortGun,bool heavy,bool classic){
        if(shortGun){
            // Треугольная рамка сложена вдоль левой стенки.
            bar(back,-39,-17,18,21,DARK);
            scopeRod({-64,18,-39},{-64,18,3},9,METAL);
            bar(-66,165,-5,5,6,DARK,26,6);
            bar(-66,165,-31,5,6,DARK,26,-48);
            bar(160,172,-39,6,46,RUBBER,26);
            for(double z:{-75.,1.})scopeRod({166,19,z},{166,34,z},4,BLACK);
        }else if(heavy){
            int tone=classic?KHAKI:RUBBER;
            bar(back,back+7,-71,19,51,BLACK,0,1);
            loft({{back+4,-70,20,51},{-155,-61,21,51},{-139,-59,20,51},
                  {-130,-56,20,49},{-128,-45,19,38},{-124,-37,19,31},
                  {-115,-31,18,26},{-95,-27,17,24},{-47,-21,17,21},{-27,-20,17,21}},tone,12);
        }else if(classic){
            strip({{back+27,0,-118,2,19},{back+2,0,-21,2,19}},DARK);
            strip({{back+33,0,-117,7,18},{back+41,0,-111,16,19},
                   {back+126,0,-43,115,19},{back+122,0,-21,119,19}},KHAKI);
            loft({{back+3,-26,18,6},{-135,-16,19,14},{-114,-13,19,14},
                  {-102,-16,18,10},{-91,-16,18,10},{-15,-11,17,15}},KHAKI,12);
        }else{
            bar(back,back+10,-43,20,48,BLACK);
            loft({{back+7,-43,20,48},{-222,-42,21,47},{-132,-27,18,32},
                  {-112,-25,18,29},{-96,-26,17,23},{-52,-18,16,20},{-16,-18,17,21}},RUBBER,12);
            for(double s:{-1.,1.}){
                bar(-175,-66,-44,2.8,14,BLACK,s*17,25);
                bar(-170,-72,-43,2,9,DARK,s*19,23);
                bar(-231,-216,-50,4,8,DARK,s*20);
            }
            bar(-34,-13,-19,20,22,DARK);
        }
    }
    void eastPost(double x){
        ring(x-13,x+13,0,13,DARK);
        bar(x-24,x-5,9,6,7,DARK,0,30);
        bar(x-20,x+8,11,7,3,METAL);
        bar(x+3,x+11,25,6,18,DARK);
        bar(x-8,x+11,37,8,4,METAL);
        bar(x,x+4,45,2,6,BLACK);
        for(double y:{-9.,9.})bar(x-8,x+9,46,2,8,DARK,y);
        scopeRod({x,-10,42},{x,10,42},5,METAL,10,DARK);
    }
    void eastScope(double x,double z,bool longTube){
        double e=x+(longTube?302:214);
        bar(x+50,e-77,-17,5,8,BLACK,24);
        for(double i:{x+59,e-102}){
            bar(i,i+18,20,4,41,DARK,27);
            bar(i-4,i+22,58,18,5,BLACK,13);
            bar(i,i+18,68,11,11,METAL,6);
            ring(i,i+18,z,21,BLACK,6);
            scopeRod({i+9,20,-16},{i+9,34,-16},6,DARK,10,METAL);
        }
        loft({{x,z,21,21},{x+36,z,17,17},{x+58,z,18,18},{x+71,z,15,15},
              {e-67,z,15,15},{e-37,z,23,23},{e,z,23,23}},DARK,12,6,GLASS,GLASS);
        for(double i:{x+4,x+14,x+24,x+47,e-37,e-9})
            ring(i,i+6,z,i>e-40?25:22,BLACK,6);
        double t=(x+e)*.5-4;
        scopeRod({t,6,z+8},{t,6,z+32},12,METAL,12,DARK);
        scopeRod({t,-21,z},{t,29,z},12,DARK,12,METAL);
    }
    void kalash(bool shortGun,bool heavy,bool classic=false){
        bool wood=classic||shortGun,early=classic&&!heavy;
        int furniture=wood?KHAKI:RUBBER;
        eastStock(shortGun,heavy,classic);
        eastGrip(early?KHAKI:shortGun?GREEN:RUBBER);
        eastMagazine(heavy,shortGun,classic);
        // Коробка, крышка и рычаг с отогнутой площадкой.
        double c=shortGun?210:heavy?235:early?265:238;
        double tail=shortGun?-49:heavy?-31:-18;
        bar(tail,c,-18,18,21,DARK);
        bar(tail,101,-40,18,4,BLACK);
        loft({{tail,1,17,4},{tail+14,11,19,14},{tail+25,15,19,17},{164,15,18,17},{c-7,13,16,15}},DARK,12);
        bar(tail,tail+20,11,8,4,BLACK);
        bar(tail+7,158,5,20,2,BLACK);
        profile({{103,3},{c-15,3},{c-15,21},{117,21}},2,BLACK,-18);
        bar(117,c-20,13,2,5,METAL,-19);
        scopeRod({c-26,-17,8},{c-30,-35,7},5,METAL);
        bar(4,110,-16,3,7,METAL,-19,14);
        bar(99,123,-3,6,5,DARK,-22,5);
        scopeRod({7,-24,-15},{7,20,-15},8,DARK,12,EDGE);
        bar(9,112,-13,4,6,METAL,19,4);
        for(double side:{-19.,19.}){
            for(double x:{tail+5,tail+18,69.,171.,193.})scopeRod({x,side*.88,-30},{x,side*1.14,-30},3.5,METAL,8);
            if(early)bar(127,221,-22,2,9,BLACK,side);
            else loft({{118,-23,2,2},{125,-23,2,5},{151,-23,2,5},{158,-23,2,2}},BLACK,8,side);
        }
        double h=shortGun?331:heavy?416:early?435:401,g=shortGun?h+15:h+(early?88:heavy?101:86);
        ring(c-12,end-(shortGun?76:early?9:heavy?33:77),0,heavy?10:8,METAL);
        ring(c-20,early?g-25:g,27,9,DARK);
        if(shortGun){
            for(double x:{26.,103.})ring(x,x+5,15,18,DARK);
            profile({{84,29},{129,29},{115,46},{99,46}},10,BLACK);
            bar(172,187,32,12,6,DARK,0,7);
            bar(c-7,c+14,12,14,9,DARK);
        }else{
            bar(c-20,c+40,23,14,19,DARK);
            bar(c-10,c+13,6,16,9,DARK);
            bar(c-50,c+31,46,9,3,DARK,0,-5);
            bar(c-33,c-14,38,12,9,METAL);
            scopeRod({c-44,-15,47},{c-44,15,47},6,METAL,10,DARK);
        }
        // Цевьё и газовая накладка. На РПК-74М переплетаются продольные
        // канавки внизу и поперечные рёбра верхней накладки.
        double u=c+(shortGun?13:43);
        loft({{c-3,-10,20,19},{c+13,-12,24,22},{c+39,-11,24,20},
              {c+60,-7,22,17},{h-22,-6,22,16},{h-2,-6,20,16}},furniture,12);
        loft({{u,27,16,12},{u+9,27,19,13},{h-18,27,18,13},{h-6,27,16,12}},furniture);
        for(double x:{u,(u+h)*.5-13,h-26})bar(x,x+16,12,17,6,furniture);
        if(!wood||early)bar(u-4,h-7,12,17,4,furniture);
        if(!wood){
            for(double s:{-1.,1.}){
                if(heavy)for(int i=0;i<7;i++)bar(c+10,h-39,-18+i*4,3.8,1.3,DARK,s*20);
                else loft({{c+17,-10,3,4},{c+28,-10,4,8},{h-27,-9,4,7},{h-15,-9,3,3}},DARK,8,s*21);
            }
            for(double x=h-38;x<h-10;x+=7)bar(x,x+3,-6,23,17,BLACK);
            if(heavy)for(double x=u+9;x<h-13;x+=6)loft({{x,27,20,14},{x+2,27,20,14}},DARK);
        }
        bar(h-8,h+2,-4,22,17,DARK);
        ring(h-10,h+1,27,14,METAL);
        ring(g-11,g+11,0,14,DARK);
        if(shortGun){
            eastPost(g);
            loft({{end-89,0,12,12},{end-76,0,14,14},{end-39,0,14,14},
                  {end-29,0,9,9},{end-5,0,17,17},{end,0,17,17}},DARK,12,0,BLACK);
            for(double x:{end-79,end-56,end-41})ring(x,x+5,0,15,METAL);
        }else{
            bar(g-(early?36:14),g+4,28,10,8,DARK,0,-25);
            if(early)for(int j=0;j<4;j++)scopeRod({g-65+j*8,9,28},{g-65+j*8,-9,28},1.6,BLACK,6);
            if(!early)bar(g-14,g+3,18,10,12,DARK);
            scopeRod({g,-15,1},{g,15,1},3,BLACK,8,METAL);
            double sight=end-(heavy?49:early?29:95);
            eastPost(sight);
            ring(h-5,sight+5,-17,2.5,DARK);
            bar(sight-12,sight+9,-15,6,5,DARK);
            if(heavy){
                ring(end-42,end,0,10,DARK,0,BLACK);
                for(double s:{-10.,10.})bar(end-25,end-6,0,2,3,BLACK,s);
                double pivot=sight-32;
                ring(567,578,0,12,DARK);
                bar(568,576,-14,5,6,METAL);
                ring(pivot-14,pivot+12,0,17,DARK);
                eastBipod(pivot,-14,classic?318:302);
            }else if(early)ring(end-17,end,0,9,DARK,0,BLACK);
            else{
                ring(end-88,end-47,0,14,DARK);
                ring(end-51,end-42,0,15,METAL);
                for(double s:{-1.,1.})bar(end-45,end-7,11*s,10,4,DARK);
                ring(end-10,end,0,15,METAL,0,BLACK);
            }
        }
        if(optic)eastScope(-62,84,false);
        if(wood)eastWood();
    }
    void eastBipod(double x,double z,double depth){
        scopeRod({x,-28,z},{x,28,z},12,DARK,12,METAL);
        for(double s:{-1.,1.}){
            scopeRod({x,20*s,z},{x+9,112*s,-depth},7,METAL);
            scopeRod({x,20*s,z},{x+5,73*s,z-(depth+z)*.57},9,DARK);
            scopeRod({x+5,69*s,z-(depth+z)*.53},{x+5,73*s,z-(depth+z)*.57},11,BLACK);
            bar(x-15,x+34,-depth,12,3,BLACK,112*s);
            bar(x-11,x+7,-depth,4,4,DARK,111*s,16);
        }
    }
    void belt(bool classic=false){
        // Разные профили окна и пятки у раннего ПК и полимерного ПКМ.
        int tone=classic?KHAKI:RUBBER;
        bar(back,back+7,-53,19,51,BLACK,0,1);
        loft({{back+4,-53,18,51},{back+22,-52,21,52},{back+36,-50,20,47}},tone);
        loft({{back+18,-14,19,14},{-231,-12,18,12},{-158,-10,17,12},{-46,-17,18,19}},tone,12);
        if(classic){
            loft({{-270,-85,19,18},{-246,-80,18,19},{-221,-73,17,14},
                  {-185,-72,17,14},{-169,-77,18,19},{-155,-75,18,19},{-137,-55,19,22}},tone);
            loft({{-166,-50,15,23},{-151,-41,18,38},{-116,-22,19,21},{-42,-19,18,19}},tone);
            loft({{-269,-49,19,38},{-261,-48,19,31},{-254,-45,17,19},{-249,-43,16,13}},tone);
            loft({{-174,-40,16,11},{-161,-39,16,16},{-152,-38,16,24},{-138,-29,16,24}},tone);
            loft({{-261,-25,16,12},{-249,-20,17,11},{-241,-18,17,8},{-231,-17,17,6}},tone);
            loft({{-185,-18,17,5},{-173,-20,17,9},{-166,-27,17,12}},tone);
            loft({{-188,-63,17,6},{-176,-59,17,7},{-166,-55,17,11}},tone);
            loft({{-259,-60,17,10},{-246,-62,17,6},{-235,-65,17,5}},tone);
            scopeRod({-275,-20,-91},{-275,20,-91},7,DARK,10,METAL);
        }else{
            loft({{-269,-84,18,17},{-223,-73,16,12},{-124,-58,17,13},
                  {-100,-47,18,17},{-86,-32,19,25},{-38,-21,18,19}},tone);
            loft({{-126,-32,16,24},{-107,-32,17,33},{-82,-23,18,23}},tone);
            bar(-263,-157,1,18,5,BLACK);
            bar(-156,-142,-58,8,7,DARK);
            loft({{-269,-52,18,33},{-261,-52,17,26},{-255,-50,17,20}},tone);
        }
        bar(-53,-35,-18,20,21,BLACK);
        eastGrip(RUBBER,true);
        // Коробка, крышка с верхним уступом и боковые штамповки.
        bar(-40,274,-17,24,21,DARK);
        bar(2,118,-39,18,6,BLACK);
        loft({{-36,4,22,6},{-21,12,24,15},{79,13,24,15},
              {94,20,25,20},{200,20,26,21},{236,14,24,15},{270,8,23,11}},DARK);
        bar(-24,261,1,26,2,BLACK);
        bar(19,104,39,10,3,DARK,0,-6);
        bar(37,54,34,13,8,METAL);
        bar(18,28,44,12,5,BLACK);
        for(double s:{-1.,1.}){
            bar(-29,138,-30,3,3,BLACK,s*24);
            bar(-8,127,-15,3,4,METAL,s*24);
            bar(16,119,-23,2,4,BLACK,s*24);
            for(double x:{-16.,9.,105.,222.,249.})
                scopeRod({x,s*23,-25},{x,s*28,-25},4,METAL,8);
        }
        // Узкий короб с крышкой, петлями и поперечной лентой.
        int box=classic?DARK:GREEN;
        double w=classic?45:61;
        strip({{178,0,-183,w-7,52},{178,0,-173,w,58},{178,0,-40,w,58}},box);
        bar(176-w,180+w,-47,61,7,DARK);
        bar(180-w,176+w,-180,57,4,BLACK);
        for(double s:{-1.,1.}){
            for(double x:{185-w,163+w})bar(x,x+8,-120,3,62,box,s*58);
            for(double z:{-72.,-164.})bar(187-w,169+w,z,3,4,box,s*58);
            if(!classic)for(double x:{151.,205.})bar(x,x+7,-118,3,31,DARK,s*58);
            bar(166,190,-102,3,54,classic?RUBBER:KHAKI,s*59);
            bar(166,190,-158,4,9,METAL,s*59);
            bar(163,193,-61,4,4,METAL,s*59);
        }
        bar(129,228,16,35,13,BLACK);
        bar(132,219,31,30,5,METAL);
        for(int i=0;i<6;i++){
            double y=-32-min(i,3)*11,z=16-i*11;
            ring(145,201,z,5.8,classic?EDGE:KHAKI,y);
            loft({{200,z,5,5},{217,z,1.8,1.8}},classic?GREEN:KHAKI,8,y);
            for(double x:{152.,184.})bar(x,x+8,z,8,7,DARK,y);
        }
        bar(137,214,-47,10,9,DARK,-56);
        // Рукоять направлена назад. Ствол ПК имеет продольные долы.
        ring(245,end-(classic?78:46),0,10,METAL);
        ring(266,302,0,16,DARK);
        ring(292,537,0,classic?13:11,METAL);
        if(classic)for(int i=0;i<10;i++){
            double a=6.283185307179586*i/10;
            scopeRod({305,13*cos(a),13*sin(a)},{508,13*cos(a),13*sin(a)},2,DARK,6);
        }
        ring(248,531,-28,9,DARK);
        ring(261,372,-28,13,METAL);
        ring(475,540,-28,12,BLACK);
        bar(256,284,-16,18,19,DARK);
        bar(252,290,39,8,8,DARK,12,-35);
        loft({{181,47,10,10},{191,47,13,13},{241,44,13,13},{258,40,10,10}},classic?GREEN:RUBBER,10,12);
        if(!classic)for(int i=0;i<5;i++)ring(194+i*11,198+i*11,46-i,14,BLACK,12);
        ring(514,556,0,16,DARK);
        bar(531,555,-24,12,8,METAL,0,22);
        ring(466,493,-28,16,DARK);
        eastBipod(481,-35,300);
        eastPost(end-102);
        if(classic){
            ring(end-91,end-73,0,13,BLACK);
            for(int i=0;i<5;i++){
                double a=6.283185307179586*i/5;
                scopeRod({end-75,8*cos(a),8*sin(a)},{end-6,8*cos(a),8*sin(a)},3.5,DARK,8);
            }
            ring(end-8,end,0,11,METAL,0,BLACK);
        }else{
            ring(end-76,end-55,0,13,DARK);
            loft({{end-58,0,12,12},{end-20,0,15,15},{end,0,15,15}},METAL,12,0,BLACK);
            for(double y:{-14.,14.})bar(end-48,end-9,0,2,4,BLACK,y);
        }
        if(optic)eastScope(-77,86,true);
        if(classic)eastWood();
    }
