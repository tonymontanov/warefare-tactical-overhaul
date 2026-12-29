// Методы Weapon. Включаются внутри класса из weapon_mesh.h.
    // Боковая круглая деталь. Обход совпадает с profile, фаска не зависит от стороны.
    void cheek(double x,double y,double z,double r,double half,int shade,int sides=8) {
        vector<Ring> section(2);
        for(int i=0;i<sides;i++){
            double a=6.283185307179586*(i+.5)/sides;
            for(int j=0;j<2;j++)
                section[j].push_back({(x+r*cos(a))*.001,(y+(j?-half:half))*.001,(z+r*sin(a))*.001});
        }
        join(section,shade,-1,-1);
    }
    void carbineStock(){
        ring(-425,-216,67,15,METAL);
        ring(-252,-229,67,18,DARK);
        for(int i=0;i<5;i++)ring(-248+4*i,-246+4*i,67,19,BLACK);
        loft({{-445,67,20,22},{-424,67,22,23},{-297,67,20,20},{-290,67,18,17}},RUBBER,12);
        profile({{-444,-44},{-405,-32},{-302,48},{-294,67},{-445,68}},16,RUBBER);
        profile({{-452,-49},{-438,-45},{-442,89},{-452,91}},22,BLACK);
        for(int i=0;i<11;i++)bar(-454,-450,-41+12*i,20,2,DARK);
        profile({{-392,1},{-376,1},{-327,31},{-318,41},{-394,44}},18,DARK);
        profile({{-387,15},{-361,15},{-315,27},{-318,39},{-381,37}},19,BLACK);
        for(double s:{-1.,1.}){
            for(int i=0;i<4;i++){
                double x=-435+34*i;
                bar(x,x+29,64,3,3,BLACK,s*21);
                bar(x,x+29,73,3,3,BLACK,s*21);
            }
            bar(-433,-425,6,2,20,BLACK,s*16);
            bar(-419,-404,24,2,5,BLACK,s*16);
            cheek(-352,s*19,28,5,1.5,METAL);
        }
        ring(-234,-218,67,21,BLACK);
        ring(-224,-217,67,22,DARK);
    }
    void rifleFurniture(bool compact){
        for(double sign:{-1.,1.}){
            cheek(-200,sign*17,34,6,2,DARK);
            cheek(-139,sign*17,32,4,2,BLACK);
            cheek(-52,sign*20,36,5,2,DARK);
            cheek(-197,sign*17,33,3,2.4,EDGE);
            bar(-199,-177,34,2,2,DARK,sign*18,7);
            bar(-110,-67,6,1,1,EDGE,sign*20,7);
            bar(-110,-77,11,1,1,DARK,sign*20,5);
            bar(-111,-92,16,1,1,DARK,sign*20,3);
        }
        bar(-143,-112,31,3,5,DARK,18);
        bar(-121,-115,40,4,12,DARK,18);
        cheek(-119,19,52,7,4,BLACK);
        bar(-151,-68,74,2,1,EDGE,-21);
        bar(-149,-69,63,2,1,METAL,-22);
        cheek(-129,-21,34,7,4,DARK);
        cheek(-129,-25,34,4,1.5,METAL);
        if(!compact){
            for(double s:{-1.,1.}){
                bar(-495,-471,-43,2,3,BLACK,s*7,-7);
                bar(-474,-468,-43,2,8,BLACK,s*7);
            }
            bar(-477,-470,-50,8,2,DARK);
            for(int i=0;i<12;i++)
                bar(-508-i*.5,-503-i*.5,-45+i*11,21,1.7,DARK);
        }
    }
    void rifleSight(bool scope) {
        if(scope) {
            bar(-207,-41,92,14,5,DARK);
            bar(-190,-63,99,16,6,BLACK);
            for(int x=-186;x<-65;x+=12)bar(x,x+8,105,17,3,METAL);
            profile({{-180,106},{-74,106},{-95,128},{-165,128}},12,DARK);
            // Расширенная передняя часть и обод объектива ACOG.
            loft({{-219,142,17,17},{-215,142,19,19},{-179,142,19,19},
                  {-171,142,15,15},{-109,142,16,16},{-60,142,25,25},
                  {-43,142,25,25}},RUBBER,16,0,GLASS,GLASS);
            for(int x:{-217,-205,-182})ring(x,x+5,142,20,BLACK);
            loft({{-161,142,18,20},{-150,142,21,21},{-132,142,21,21},{-119,142,17,18}},DARK);
            bar(-153,-131,163,9,6,BLACK);
            bar(-151,-133,169,8,2,METAL);
            for(double s:{-1.,1.}){
                cheek(-142,s*21,143,10,5,BLACK,12);
                cheek(-142,s*26,143,7,1.5,METAL);
                bar(-146,-139,142,1,1,BLACK,s*28,2);
                for(double x:{-167.,-100.}){
                    cheek(x,s*15,112,7,4,BLACK);
                    cheek(x,s*19,112,4,2,METAL);
                }
            }
            bar(-128,-56,159,3,2,GREEN,0,11);
            bar(-65,-40,168,7,3,BLACK);
            ring(-63,-59,142,26,DARK);
            loft({{-48,142,26,26},{-42,142,26,26}},BLACK,16,0,GLASS);
        } else {
            bar(-225,-33,94,14,4,DARK);
            profile({{-213,96},{-192,96},{-167,142},{-190,142}},12,DARK);
            profile({{-185,131},{-42,123},{-42,132},{-189,145}},11,DARK);
            profile({{-55,96},{-37,96},{-41,126},{-50,132},{-55,127}},11,DARK);
            bar(-206,-175,145,14,6,BLACK);
            bar(-196,-179,132,15,8,METAL);
            for(double s:{-1.,1.}){
                bar(-208,-191,151,3,6,DARK,10*s);
                cheek(-190,s*15,135,9,3,BLACK);
                cheek(-190,s*18,135,6,2,METAL);
            }
            ring(-205,-198,153,5,DARK,0,BLACK);
        }
    }
    void rifleHandguard(double a,bool compact){
        loft({{-26,67,25,26},{-18,67,35,36},{0,67,33,34}},BLACK,12);
        loft({{-2,67,32,34},{a-8,67,26,28},{a,67,25,27}},RUBBER,12);
        int count=compact?8:18;
        for(int i=0;i<count;i++){
            double x=7+(a-16)*i/count,w=34-6*x/a;
            loft({{x,67,w,w+2},{x+6,67,w,w+2}},DARK,12);
            if(!compact)bar(x+7,x+14,67+w,7,2,BLACK);
        }
        if(compact){
            for(double s:{-1.,1.}){
                bar(4,a-7,67,4,9,DARK,s*31);
                bar(4,a-7,67+s*32,10,4,DARK);
                for(int x=6;x<a-13;x+=12){
                    bar(x,x+7,67,5,8,BLACK,s*31);
                    bar(x,x+7,67+s*35,9,3,BLACK);
                }
            }
        }
        ring(a-6,a+2,67,29,BLACK);
    }
    void deltaSight(){
        // Короткий коллиматор на мостике штатной рукоятки.
        bar(-171,-53,142,12,6,DARK,0,-8);
        bar(-145,-93,150,13,9,BLACK);
        loft({{-193,172,18,18},{-184,172,18,18},{-178,172,16,16},
              {-98,172,16,16},{-81,172,20,20},{-45,172,20,20}},METAL,16,0,GLASS,GLASS);
        for(int x:{-191,-170,-116,-82,-53})ring(x,x+6,172,x<-90?19:21,BLACK);
        bar(-175,-127,191,9,5,DARK);
        for(double s:{-1.,1.})cheek(-150,s*16,172,9,5,DARK,12);
    }
    void rifle(bool compact, bool scope, bool sdm=false, bool delta=false) {
        double end=compact?372:512, a=end-204;
        if(compact && !sdm)carbineStock();
        else rifleStock(compact);
        rifleLower();
        loft({{-226,66,17,22},{-212,66,20,25},{-35,66,20,25},
              {-14,66,17,21}},METAL,12);
        bar(-222,-22,50,21,7,DARK);
        bar(-231,-206,87,24,4,BLACK);
        bar(-154,-64,68,21,9,BLACK);
        bar(-151,-67,69,22,6,DARK,-1);
        ring(-158,-60,57,3,METAL,-22);
        profile({{-174,58},{-155,58},{-159,77},{-172,76}},7,DARK,-20);
        bar(-212,-182,58,8,7,DARK,-20,11);
        bar(-215,-208,57,10,9,BLACK,-20);
        bar(-104,-46,27,3,3,DARK,19);
        if(sdm) sdmScope();
        else {rifleSight(scope);rifleFurniture(compact);}
        if(delta)deltaSight();

        if(sdm) sdmHandguard(a);
        else rifleHandguard(a,compact);
        ring(a,end-43,67,sdm?12:10,METAL);
        ring(a+3,a+14,67,15,DARK);
        ring(a+37,a+49,67,15,DARK);
        bar(a+4,a+49,77,10,6,DARK);
        profile({{a+3,82},{a+15,82},{a+39,139},{a+30,139}},6,DARK);
        profile({{a+36,81},{a+49,81},{a+43,140},{a+33,140}},6,DARK);
        bar(a+29,a+46,139,8,4,BLACK);
        for(double y:{-7.,7.})bar(a+30,a+45,148,1.5,7,DARK,y);
        bar(a+35,a+39,146,2,5,BLACK);
        if(!sdm){
            bar(a+7,a+23,50,6,6,DARK);
            for(double s:{-1.,1.}){
                cheek(a+9,s*13,67,3,2,BLACK);
                cheek(a+43,s*13,67,3,2,BLACK);
                bar(a+10,a+16,42,2,7,DARK,s*6);
            }
            bar(a+10,a+16,36,7,2,BLACK);
            if(delta){
                // Игровая насадка вместо штатного дульного среза.
                loft({{222,67,15,15},{237,67,19,19},{280,67,19,19},
                      {285,67,22,22},{495,67,22,22},{498,67,20,20}},DARK,16,0,BLACK);
                ring(228,235,67,20,BLACK);
                ring(496,499,67,7,BLACK);
                for(int x:{49,113})ring(x,x+22,67,40,KHAKI);
                return;
            }
            if(compact)ring(a+86,a+131,67,11,DARK);
            ring(end-1,end+1,67,8,BLACK);
        }
        ring(end-51,end-42,67,13,BLACK);
        ring(end-43,end,67,12,DARK);
        for(int x:{-41,-34,-6})ring(end+x,end+x+4,67,13,BLACK);
        for(double y:{-11.,11.})bar(end-28,end-10,67,1.5,2,BLACK,y);
    }
    void tip(double end, double z) {
        ring(end-52,end-36,z,14,DARK);
        ring(end-37,end,z,16,BLACK,0,BLACK);
        for(double x : {end-34,end-10}) {
            ring(x,x+6,z,17,METAL);
        }
        for(double y : {-15,15}) {
            bar(end-28,end-11,z,2,3,DARK,y);
        }
    }
    void support(bool compact, bool scope) {
        double start=-672, end=compact?452:672;
        int tone=compact?GREEN:RUBBER;
        if(compact){
            // Литой приклад М249 с коротким гребнем и выраженной шейкой.
            loft({{-613,20,20,67},{-575,20,24,64},{-523,16,24,56},{-494,14,22,44},
                  {-466,24,19,24},{-412,44,19,24},{-361,55,26,44}},RUBBER,12);
            profile({{-620,-54},{-498,-44},{-481,-28},{-487,-9},{-615,8}},18,DARK);
            profile({{-620,-54},{-606,-49},{-605,86},{-620,94}},23,BLACK);
            profile({{-614,72},{-530,71},{-537,81},{-596,94},{-613,94}},15,DARK);
            for(double sign:{-1.,1.}){
                cheek(-598,sign*21,69,8,3,BLACK);
                for(int i=0;i<5;i++)bar(-598+i*14,-592+i*14,13,3,37-i*3,DARK,sign*22);
            }
        }else{
            loft({{-663,19,22,70},{-624,22,26,66},{-525,43,23,43},
                  {-468,51,19,32},{-404,51,19,31},{-359,54,23,43}},RUBBER,12);
            profile({{start,-55},{-656,-52},{-650,91},{start,94}},26,BLACK);
            for(double sign:{-1.,1.})for(int i=0;i<6;i++)
                bar(-649+i*12,-644+i*12,18,3,36-i*3,DARK,sign*(23-i*.35),-5);
            profile({{-658,83},{-602,83},{-643,106},{-661,105}},8,BLACK);
            bar(-652,-617,-49,8,7,DARK);
        }
        bar(-368,-336,55,28,52,BLACK);
        loft({{-352,55,29,44},{-332,55,34,48},{-188,55,34,48},
              {-148,59,34,44},{12,59,34,44},{27,58,27,35}},DARK);
        bar(-337,16,89,38,14,METAL);
        bar(-299,14,110,30,8,RUBBER);
        bar(-310,3,118,20,4,DARK);
        bar(-311,-275,126,14,12,BLACK);
        bar(-337,-223,14,38,6,METAL);
        for(double side:{-1.,1.}){
            bar(-331,11,30,3,4,METAL,side*34);
            bar(-331,-202,74,3,5,BLACK,side*34);
            for(double x:{-319,-288,-245,-214,-178,-31})
                cheek(x,side*35,55,4,2,METAL);
            for(double x:{-319.,-239.,-185.,-41.})cheek(x,side*37,87,4,3,DARK);
            if(compact){
                bar(-319,-215,60,4,6,METAL,side*34);
                bar(-325,-211,44,4,5,BLACK,side*34);
            }else{
                bar(-307,-216,66,2,2,DARK,side*34);
                bar(-265,-235,49,2,2,EDGE,side*34);
            }
        }
        bar(-192,-52,91,39,8,BLACK);
        bar(-182,-66,93,40,3,DARK);
        strip({{-335,0,-119,26,14},{-331,0,-96,25,17},
               {-298,0,-20,22,15},{-288,0,17,23,15}},RUBBER,-.22);
        profile({{-365,-119},{-311,-132},{-305,-118},{-359,-106}},17,BLACK);
        for(int i=0;i<5;i++)bar(-349+i*6,-311+i*6,-92+i*14,17,2,DARK,0,-8);
        bar(-302,-213,-43,10,5,METAL);
        bar(-225,-214,-20,9,24,DARK);
        profile({{-271,-17},{-265,-26},{-256,-30},{-252,-26},{-260,-13},{-263,-13}},6,BLACK);
        bar(-269,-259,-1,6,14,DARK);
        for(double side:{-1.,1.})cheek(-300,side*35,23,6,3,BLACK);
        double depth=compact?151:123;
        strip({{-110,0,-depth,compact?72.:54.,55},{-110,0,-depth+16,75,61},
               {-107,0,11,76,58}},GREEN);
        bar(-183,-30,18,76,15,RUBBER);
        for(double side:{-1.,1.}){
            for(double x:{-160,-78}){
                bar(x,x+15,-depth*.45,3,depth*.44,compact?DARK:KHAKI,side*60);
                bar(x-2,x+18,-26,4,8,BLACK,side*63);
            }
            bar(-130,-95,-65,3,14,RUBBER,side*61);
        }
        bar(-171,-49,-depth+6,57,6,DARK);
        bar(-56,-36,61,52,24,DARK);
        for(double x=-147;x<-59;x+=13) {
            bar(x,x+8,55,46,8,KHAKI);
            for(double side:{-1.,1.})cheek(x+4,side*46,56,5.5,2,KHAKI);
        }
        // Низкая крышка с зубцами и прорезью целика.
        for(int i=0;i<15;i++)bar(-259+15*i,-250+15*i,124,16,3,BLACK);
        for(double side:{-1.,1.}){
            profile({{-324,117},{-303,117},{-275,139},{-276,146},{-310,146}},
                    3,DARK,side*14);
            cheek(-303,side*16,134,8,4,BLACK);
            bar(-194,-176,-1,3,9,METAL,side*44);
            bar(-166,-39,-depth+16,4,3,DARK,side*58);
        }
        ring(-306,-290,145,7,DARK,0,BLACK);
        double a=compact?183:265;
        double b=compact?a+30:a+67;
        double front=compact?a+47:end-112;
        ring(4,end-45,69,13,METAL);
        ring(5,b+25,20,12,DARK);
        // Различные кожухи. У М-249 тёмный верх, у М-240 длинный ряд отверстий.
        loft({{12,34,32,31},{a-14,32,32,29},{a,34,26,26}},tone,12);
        loft({{10,68,31,26},{24,69,36,29},{a-12,69,33,26},{a,69,28,21}},DARK,12);
        int vents=compact?8:11;
        for(double side:{-1.,1.}){
            for(int i=0;i<vents;i++){
                double x=34+(a-60)*i/(vents-1);
                cheek(x,side*(36-3*x/a),69,compact?6:7,2,BLACK);
            }
            bar(21,a-7,29,6,14,DARK,side*31);
            bar(28,a-12,31,3,8,BLACK,side*37);
            for(int x=32;x<a-18;x+=17)bar(x,x+8,31,4,11,METAL,side*38);
            for(double x:{26.,a-17})cheek(x,side*36,45,5,4,BLACK);
        }
        for(int x=30;x<a-18;x+=21)bar(x,x+10,96-3*x/a,10,3,BLACK);
        bar(a-10,a+3,51,29,39,BLACK);
        ring(a+3,a+15,69,18,DARK);
        ring(a+15,a+22,69,17,BLACK);
        ring(b+8,b+34,20,16,METAL);
        ring(b+29,b+38,20,18,DARK);
        bar(b-14,b+12,44,18,35,DARK);
        ring(front-11,front+12,69,18,DARK);
        profile({{front-6,77},{front+11,77},{front+10,133},{front+1,133}},7,BLACK);
        profile({{front-25,78},{front-15,78},{front+4,120},{front-2,122}},5,DARK);
        bar(front-9,front+12,133,10,6,METAL);
        for(double side:{-1.,1.})bar(front-7,front+11,142,2,8,DARK,side*9);
        bar(front,front+5,142,2,6,BLACK);
        // Овальные башмаки сошек и утолщения у сочленений.
        double pivot=compact?b:b-38;
        bar(pivot-16,pivot+14,21,30,15,DARK);
        for(double sign:{-1.,1.}){
            cheek(pivot,sign*28,20,16,10,BLACK,12);
            cheek(pivot,sign*38,20,8,3,METAL);
            double toe=pivot+(compact?18:-23);
            strip({{toe,sign*101,-174,10,10},{pivot,sign*27,22,compact?10.:14.,8}},METAL);
            strip({{toe,sign*101,-174,11,11},{(pivot+toe)/2,sign*64,-76,12,11}},DARK);
            for(int i=0;i<3;i++)
                bar(toe-11+(pivot-toe)*(.08+.15*i),toe+11+(pivot-toe)*(.08+.15*i),-158+i*29,12,3,BLACK,sign*(95-i*11));
            profile({{toe-21,-180},{toe+17,-180},{toe+25,-171},{toe+24,-167},
                     {toe-21,-173}},15,BLACK,sign*101);
        }
        // Рукоять вынесена в сторону, чтобы не перекрывать оптику.
        double pin=scope?84:34;
        bar(pin-39,pin+14,92,28,10,METAL);
        cheek(pin,-27,95,13,11,DARK);
        double x=pin+(compact?28:2);
        profile({{pin-10,94},{pin+7,94},{x+8,151},{x-6,151}},8,BLACK,-31);
        double rise=compact?29:0;
        loft({{x-112,151+rise,14,14},{x-104,151+rise,15,15},
              {x-93,151+rise*.86,12,12},{x-22,151+rise*.16,12,12},
              {x-10,151,15,15},{x+8,151,14,14}},RUBBER,12,-31);
        for(int i=0;i<5;i++){
            double u=28+14*i;
            ring(x-u-5,x-u,151+rise*(u-9)/100,13,DARK,-31);
        }
        if(scope){
            optics(165);
            for(double side:{-1.,1.}){
                cheek(-148,side*22,165,11,5,BLACK);
                cheek(-148,side*27,165,7,2,METAL);
                for(double m:{-166.,-77.})cheek(m,side*15,132,7,5,BLACK);
            }
            bar(-155,-138,194,10,3,BLACK);
        }
        tip(end,69);
        ring(end-1,end+1,69,10,DARK,0,BLACK);
    }
