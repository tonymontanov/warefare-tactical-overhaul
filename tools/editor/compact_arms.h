    // Целик с диоптром и полое кольцо мушки. Внутренний просвет виден с торца.
    void hkSights(double rear,double front,double z){
        bar(rear-21,rear+20,z-19,12,6,BLACK);
        boltPin(rear,0,z-10,13,9,DARK,true);
        boltPin(rear,0,z-3,11,7,METAL,true);
        bar(rear-4,rear+6,z+3,4,3,BLACK);
        ring(front-10,front+12,0,16,DARK);
        profile({{front-13,5},{front+10,5},{front+6,z-8},{front-5,z-8}},8,METAL);
        for(int i=0;i<12;i++){
            auto point=[&](int j){double a=j*6.28318530718/12;return P{front,12*cos(a),z+12*sin(a)};};
            scopeRod(point(i),point(i+1),3,BLACK,6);
        }
        bar(front-3,front+4,z-6,1.8,7,DARK);
    }
    void hk(bool mp,bool small){
        // MP5A2 короче HK. У MP5K задняя крышка и передняя рукоятка.
        double nose=small?end-23:mp?end-76:end-137;
        double mag=mp?111:133,shoulder=small?-36:-78;
        if(!small){
            double heel=mp?-306:back;
            loft({{heel,-49,19,57},{heel+6,-49,23,59},{heel+19,-49,24,58}},BLACK,12);
            loft({{heel+16,-48,23,57},{heel+52,-42,25,51},{-165,-24,24,35},
                  {-115,-12,21,24},{-93,-7,19,23},{-79,-4,20,25},{-59,-4,21,28}},RUBBER,12);
            for(double z:{-40.,-56.})boltPin(heel+49,0,z,5,26,BLACK);
            boltPin(heel+85,0,-12,6,25,DARK);
        }else{
            ring(-42,-24,1,25,BLACK);
            scopeRod({-42,0,-16},{-52,0,-22},4,METAL);
            scopeRod({-52,0,-22},{-41,0,-29},4,METAL);
        }
        double front=mp?147:184;
        loft({{shoulder,-4,19,25},{shoulder+13,-4,22,28},{front-13,-4,22,28},
              {front,1,17,21}},METAL,10);
        bar(shoulder,shoulder+11,-6,23,25,BLACK);
        bar(shoulder+4,front-7,-11,22,9,DARK);
        ring(shoulder+7,nose,16,11,DARK);
        ring(shoulder+12,front-11,13,14,METAL);
        ring(140,nose,0,10,BLACK);
        for(double y:{-21.,21.}){
            bar(shoulder+17,mag-22,-7,3,4,BLACK,y);
            bar(shoulder+15,mag-25,5,2,2,EDGE,y);
        }
        bar(48,mp?105:140,6,4,9,BLACK,-18);
        bar(53,mp?100:135,7,5,6,DARK,-18);
        boltPin(shoulder+16,0,-18,6,24,DARK);
        profile({{-33,-41},{-15,-55},{67,-54},{80,-23},{-34,-21}},18,RUBBER);
        precisionGrip({{-28,-142,23,13},{-30,-137,27,17},{-32,-128,26,18},
                       {-27,-114,23,18},{-9,-84,22,17},{-4,-69,20,16},
                       {-6,-58,22,16},{-9,-49,26,18},{-7,-37,27,17}});
        for(int i=0;i<3;i++)boltPin(12-9*i,0,-67-16*i,6,13,RUBBER);
        precisionGuard(16,mp?87:91,-46,35);
        boltPin(3,0,-30,6,22,METAL);
        for(double y:{-21.,21.})bar(-17,5,-36,3,3,BLACK,y,7);
        bar(mp?82:87,front-5,-35,19,18,DARK);
        for(int x:{69,82})boltPin(x,0,-33,3,21,EDGE);
        if(mp){
            strip({{154,0,-204,18,11},{138,0,-173,19,12},{123,0,-133,19,12},
                   {115,0,-94,19,12},{111,0,-47,19,12}},DARK,.5);
            bar(134,175,-214,13,4,BLACK,0,20);
            for(double dx:{-14.,14.})strip({{153+dx,0,-199+dx*.5,2,12.5},
                    {138+dx,0,-173,2,13},{123+dx,0,-133,2,13},
                    {115+dx,0,-94,2,13},{111+dx,0,-44,2,13}},METAL);
        }else{
            strip({{141,0,-149,35,13},{136,0,-94,36,14},{132,0,-28,36,14}},DARK,.14);
            bar(102,179,-154,15,4,BLACK,0,11);
            for(int j=0;j<4;j++){
                double x=109+16*j;
                strip({{x+8,0,-143.+j*2,3,15},{x,0,-41,3,15}},METAL);
            }
            bar(90,172,-61,20,3,BLACK,0,16);
            for(double x:{97.,112.,127.,142.,157.})boltPin(x,0,-35,3,20,METAL);
        }
        if(small){
            loft({{139,-6,21,24},{166,-8,22,23},{nose,-7,19,20}},BLACK);
            precisionGrip({{204,-132,18,16},{204,-125,22,19},{202,-101,20,18},
                           {201,-56,18,17},{198,-28,22,20},{198,-18,24,21}});
            profile({{226,-66},{235,-70},{240,-63},{245,-5},{226,-12}},16,BLACK);
        }else{
            loft({{front-9,-6,22,24},{front+9,-6,27,26},{nose-21,-1,22,20},
                  {nose-6,1,19,18}},RUBBER,10);
            for(double y:{-1.,1.}){
                bar(front+9,nose-15,-13,2,3,DARK,22*y,8);
                if(!mp)for(int j=0;j<3;j++)
                    bar(nose-109+j*29,nose-92+j*29,3,4,4,BLACK,y*20,-1);
            }
        }
        boltPin(nose-19,0,-4,5,22,METAL);
        double lever=small?163:mp?207:296;
        ring(lever-21,lever+10,16,13,METAL);
        scopeRod({lever,2,18},{lever-3,32,28},6,DARK);
        scopeRod({lever-3,24,26},{lever-4,45,33},8,BLACK);
        hkSights(shoulder+42,nose,48);
        ring(nose-5,end,0,mp?10:9,METAL,0,BLACK);
        if(mp){
            ring(nose+4,nose+16,0,12,DARK);
            ring(end-14,end,0,11,DARK,0,BLACK);
            if(!small)ring(end-48,end-38,0,14,DARK);
        }else{
            ring(end-47,end-38,0,14,BLACK);
            ring(end-41,end,0,12,DARK,0,BLACK);
            for(double y:{-11.,11.})bar(end-34,end-5,0,2,2,BLACK,y);
        }
        if(optic){
            scopeRail(-53,147,30,11);
            boltGlass(34,80,.72,37,DARK,METAL);
        }
    }


    void quiet(){
        // У ВАЛа тонкая верхняя тяга, излом нижней и открытая пятка.
        scopeRod({back+11,0,3},{-47,0,6},6,DARK);
        scopeRod({back+11,0,5},{back,0,-82},8,BLACK);
        scopeRod({back,0,-81},{back+28,0,-78},8,BLACK);
        scopeRod({back+26,0,-78},{-92,0,-19},8,BLACK);
        scopeRod({-95,0,-19},{-41,0,-14},9,DARK);
        scopeRod({back+128,0,-49},{back+126,0,4},5,METAL);
        bar(back+109,back+142,-7,7,5,BLACK);
        boltPin(-54,0,-7,10,25,DARK,true);
        loft({{-55,-6,19,22},{-44,-5,22,25},{119,-5,22,25},{137,-3,20,21}},METAL);
        loft({{-54,12,16,6},{-24,20,20,11},{94,20,20,11},{132,14,18,10}},DARK);
        bar(-41,105,4,3,6,BLACK,-21);
        bar(-47,60,8,2,2,EDGE,-22);
        boltPin(54,0,3,6,32,BLACK);
        bar(-27,91,-12,2,5,DARK,21);
        for(int x:{-34,48,114})boltPin(x,0,-16,3,23,BLACK);
        precisionGrip({{-19,-128,21,14},{-20,-121,24,16},{-18,-104,22,16},
            {-6,-55,19,15},{-6,-41,20,15},{-13,-32,23,16},{-14,-23,25,16}});
        precisionGuard(15,76,-24,39);
        bar(69,132,-26,19,9,BLACK);
        strip({{126,0,-164,29,13},{112,0,-110,29,14},{102,0,-49,29,14},{102,0,-20,29,14}},DARK,.25);
        bar(93,160,-172,15,4,BLACK,0,16);
        for(double x:{-22.,22.})
            strip({{125+x,0,-160+x*.25,2,15},{110+x,0,-110,2,15},{102+x,0,-32,2,15}},BLACK);
        for(int j=0;j<6;j++){
            double x=103+2.7*j;
            bar(x-20,x+20,-56-17*j,15,2,METAL,0,8);
        }
        loft({{121,-4,23,31},{139,-3,26,32},{197,0,25,29},{219,1,23,24}},RUBBER,10);
        for(double y:{-24.,24.})bar(137,207,0,2,4,BLACK,y,4);
        ring(211,end,0,22,DARK,0,BLACK);
        ring(216,307,0,23,METAL);
        ring(301,316,0,24,BLACK);
        ring(end-17,end-7,0,23,BLACK);
        bar(207,299,23,7,5,DARK);
        bar(235,287,29,6,4,METAL,0,3);
        bar(end-36,end-18,29,7,9,DARK);
        for(double y:{-6.,6.})bar(end-34,end-20,40,2,6,BLACK,y);
        // Низкая боковая база и смещённая оптическая ось.
        bar(-19,91,15,5,29,DARK,24);
        bar(-24,92,42,18,5,BLACK,13);
        for(int x:{-12,65})ring(x,x+14,63,18,METAL,8);
        loft({{-136,63,20,20},{-110,63,18,18},{-86,63,15,15},{9,63,15,15},
              {27,63,11,11},{61,63,11,11},{80,63,18,18},{149,63,19,19}},DARK,16,8,GLASS,GLASS);
        for(int x:{-135,-125,-115,130,144})ring(x,x+6,63,20,BLACK,8);
        boltPin(92,8,80,10,11,METAL,true);
        boltPin(92,7,63,10,29,BLACK);
    }
