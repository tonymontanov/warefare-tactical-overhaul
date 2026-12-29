// Развёртка Condor в положении покоя. Геометрия и ключи анимации не меняются.
struct CondorFinish {
    static constexpr int size=2048, pad=6, depthSize=640, hull=8;
    Vehicle& vehicle;
    bool wreck;
    map<string,Mat> frames;
    Image atlas;
    struct Chart {
        Part* part;
        size_t first,count;
        int material;
        Point origin,u,v,n;
        double width,height,scale;
        int x=0,y=0,w=0,h=0;
    };
    vector<Chart> charts;
    CondorFinish(Vehicle& model,bool burned):vehicle(model),wreck(burned),frames(locations(model)),
        atlas(size*size,RGB{114,110,102}){}
    static double scalar(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
    static double sat(double x){return clamp(x,0.,1.);}
    static double hash(int x,int y){
        U a=U(x)*73856093u ^ U(y)*19349663u;
        a=(a^(a>>13))*1274126177u;
        return double((a^(a>>16))&65535)/65535.-.5;
    }
    static double noise(double x,double y){
        int i=int(floor(x)),j=int(floor(y));
        x-=i;y-=j;
        x=x*x*(3-2*x);y=y*y*(3-2*y);
        return (hash(i,j)*(1-x)+hash(i+1,j)*x)*(1-y)+(hash(i,j+1)*(1-x)+hash(i+1,j+1)*x)*y;
    }
    static RGB color(double gray,double sand=0,double blue=0){
        return {clamp(int(gray+14*sand-blue*8),4,244),clamp(int(gray),4,244),clamp(int(gray-21*sand+blue*10),4,244)};
    }
    // Карты глубины с разных направлений дают мягкое затенение под выступами,
    // на стыках и вокруг погона. Учитываем только ближние поверхности.
    struct View {
        Point u,v,n;
        vector<float> z;
        Point project(Point q)const{
            q[2]-=1.36;
            return {depthSize*.5+scalar(q,u)*82,depthSize*.5+scalar(q,v)*82,scalar(q,n)};
        }
    };
    vector<View> views;
    void visibility(){
        for(int i=0;i<24;i++){
            double a=2.39996323*i,t=(i+.5)/12-1,r=sqrt(1-t*t);
            Point n{r*cos(a),r*sin(a),t},u{-sin(a),cos(a),0};
            View cam{u,Weapon::cross(n,u),n,vector<float>(depthSize*depthSize,-10)};
            for(auto& part:vehicle.parts){
                auto m=frames.at(part.name);
                vector<Point> screen;
                for(auto q:part.p)screen.push_back(cam.project(worldPoint(m,q)));
                for(auto f:part.faces){
                    auto p=screen[f[0]],b=screen[f[1]]-p,c=screen[f[2]]-p;
                    double det=b[0]*c[1]-b[1]*c[0];
                    if(abs(det)<1e-8)continue;
                    int x0=int(p[0]+min({0.,b[0],c[0]})),x1=int(p[0]+max({0.,b[0],c[0]}));
                    int y0=int(p[1]+min({0.,b[1],c[1]})),y1=int(p[1]+max({0.,b[1],c[1]}));
                    require(x0>=0&&y0>=0&&x1<depthSize&&y1<depthSize,"Condor shadow bounds");
                    for(int y=y0;y<=y1;y++)for(int x=x0;x<=x1;x++){
                        double dx=x-p[0],dy=y-p[1],s=(dx*c[1]-dy*c[0])/det,t=(dy*b[0]-dx*b[1])/det;
                        if(s<0||t<0||s+t>1)continue;
                        auto& z=cam.z[y*depthSize+x];
                        z=max(z,float(p[2]+s*b[2]+t*c[2]));
                    }
                }
            }
            views.push_back(std::move(cam));
        }
    }
    double shade(Point p,Point normal)const{
        double sum=0,shadow=0;
        for(auto& cam:views){
            double weight=scalar(normal,cam.n);
            if(weight<.13)continue;
            auto [x,y,z]=cam.project(p);
            int i=int(x+.5),j=int(y+.5);
            if(i<0||j<0||i>=depthSize||j>=depthSize)continue;
            double dz=cam.z[j*depthSize+i]-z;
            sum+=weight;
            shadow+=weight*sat(1.13-1.6*dz)*sat((dz*weight-.009)*65);
        }
        return shadow/max(.1,sum);
    }
    // Полосы мелких деталей, окрашенных поверхностей и резины с разной
    // зернистостью. Не сводим грани протектора и трубок к одной точке.
    void swatches(){
        for(int material=0;material<8;material++)for(int j=0;j<128;j++)for(int i=0;i<128;i++){
            double grain=hash(i,j),patch=noise(i*.11,j*.13),line=noise(i*.02,j*.85);
            double l=0;
            switch(material){
            case BLACK:l=19+9*grain+12*patch;break;
            case RUBBER:l=43+19*grain+20*patch;break;
            case DARK:l=58+24*grain+17*patch;break;
            case EDGE:l=151+16*grain+20*patch+10*line;break;
            case METAL:l=80+13*grain+16*line+12*patch;break;
            case GREEN:l=179+12*grain+14*patch;break;
            case GLASS:l=57+18*line+38*patch;break;
            case KHAKI:l=97+28*patch;break;
            }
            auto rgb=color(wreck?l*.46:l,.18,material==GLASS?1:0);
            if(!wreck&&material==KHAKI)rgb={185,int(l),51};
            atlas[j*size+material*128+i]=rgb;
        }
        // Лицевая сторона шин и колпака в радиальной проекции.
        for(int j=0;j<384;j++)for(int i=0;i<384;i++){
            double x=(i-192)/320.,z=(j-192)/320.,r=hypot(x,z),a=atan2(z,x);
            double grain=hash(i,j),g=noise(16*x,16*z),dust=noise(5*x,5*z);
            double value=42+19*grain+10*g+11*dust+31*sat((r-.395)*9);
            if(r<.288){
                value=167+15*grain+25*dust+14*g;
                value-=53*sat(1-abs(r-.15)*95)+58*sat(1-abs(r-.258)*115);
                if(r<.097)value-=65;
                if(r>.268&&grain+.5*g>.29)value-=75;
            }else{
                if(r<.315)value-=14;
                if(r>.36&&r<.37)value+=14;
                if(r>.455&&r<.49)value+=9*sin(78*a);
            }
            atlas[j*size+i+1024]=color(wreck?value*.46:value,.43+g*.3);
        }
    }
    void unwrap(){
        for(auto& part:vehicle.parts){
            auto m=frames.at(part.name);
            bool wheel=part.name.find("wheel")!=string::npos;
            // Каждая грань Weapon построена веером со своим первым индексом.
            for(size_t t=0;t<part.faces.size();){
                size_t start=part.faces[t][0],count=2;
                do{count++;t++;}while(t<part.faces.size()&&part.faces[t][0]==start);
                require(start+count<=part.p.size(),"Condor chart");
                int mat=int(part.uv[start][1]*8);
                auto at=[&](size_t k){return worldPoint(m,part.p[start+k]);};
                Point p=at(0),n=worldPoint(m,part.n[start],true),axis=unit(at(1)-p),other=Weapon::cross(n,axis);
                double lo=0,hi=0,bottom=0,top=0;
                for(size_t i=1;i<count;i++){
                    auto q=at(i)-p;
                    double x=scalar(q,axis),y=scalar(q,other);
                    lo=min(lo,x);hi=max(hi,x);bottom=min(bottom,y);top=max(top,y);
                }
                double w=hi-lo,h=top-bottom;
                require(w>0&&h>0,"Condor flat chart");
                Point origin=p+axis*lo+other*bottom;
                if(h>w){swap(w,h);swap(axis,other);}
                if(!wheel&&((h>.027&&w>.075)||mat==hull||w>.48)){
                    double scale=part.name=="bashnya"?1.8:part.name.find("turret")==0?1.55:1.;
                    if(n[2]<-.62||p[2]<.58)scale*=.46;
                    if(mat==EDGE||mat==RUBBER||mat==DARK)scale*=.74;
                    charts.push_back({&part,start,count,mat,origin,axis,other,n,w,h,scale});
                    continue;
                }
                for(size_t i=0;i<count;i++){
                    auto q=at(i)-origin;
                    double x=mat*128+12+104*scalar(q,axis)/w,y=12+104*scalar(q,other)/h;
                    if(wheel&&abs(n[1])>.28){
                        auto local=part.p[start+i];
                        x=1216+local[0]*320;y=192+local[2]*320;
                    }
                    part.uv[start+i]={float(x/size),float(y/size)};
                }
            }
        }
        stable_sort(charts.begin(),charts.end(),[](auto& a,auto& b){return a.height*a.scale>b.height*b.scale;});
        for(int density=182;density>=94;density-=4){
            int x=0,y=384,row=0;
            for(auto& a:charts){
                a.w=int(ceil(a.width*density*a.scale))+2*pad;
                a.h=int(ceil(a.height*density*a.scale))+2*pad;
                if(x+a.w>size){y+=row;row=x=0;}
                a.x=x;a.y=y;row=max(row,a.h);x+=a.w;
            }
            if(y+row<=size){
                cout<<"Condor UV "<<charts.size()<<" charts, "<<density<<" px/m"<<endl;
                return;
            }
        }
        require(false,"Condor atlas overflow");
    }
    RGB surface(const Chart& c,Point p,double edge)const{
        auto [x,y,z]=p;
        auto [nx,ny,nz]=c.n;
        double s=x+.61*y,t=z+.81*y-.33*x;
        double grain=hash(int((s+10)*573),int((t+10)*519));
        double grit=noise(s*63,t*63),fleck=noise(27*s,26*t);
        double patch=noise(5*s,5*t),broad=noise(2.2*s,2.2*t);
        double streak=noise(40*(x+.47*y),z*2.7);
        double ao=shade(p,c.n);
        double soil=sat((1.68-z)*.88+patch*.33+fleck*.21+broad*.34);
        double dust=.13+soil*.94+.21*patch;
        double detail=10*grain+10*grit+9*fleck+13*patch+12*broad;
        double l=187+detail-37*soil-16*sat(nz)-79*ao;
        if(c.material==hull||c.material==GREEN){
            // Дождевые потёки, на горизонтальных поверхностях осевшая пыль.
            l-=max(0.,streak+.26*fleck-.09)*37*(1-abs(nz));
            l-=sat(.48-nz)*9;
            if(c.material==hull){
                if(nz<-.73)l*=.54;
                // Сварной пояс соединяет верхний и нижний листы. Вертикальные
                // стыки идут по листам, независимо от треугольников модели.
                double d=abs(z-1.51);
                if(abs(ny)>.61&&x<2.21){
                    for(double seam:{-2.78,-1.92,-.38,.46,1.30,1.87})d=min(d,abs(x-seam));
                    double line=d+.0025*grit;
                    l-=sat((.023-line)*44)*52;
                    if(line<.007)l+=25+12*sin(370*(x+z));
                    if(abs(z-1.51)<.009&&fleck+grit>.36)l-=66;
                    // Скопление пыли и выбоины по краям колёсных арок.
                    double arch=hypot(abs(x)-1.6375,z-.565);
                    l-=sat((.86-arch)*4)*37;
                    dust+=.29*sat((.96-arch)*3);
                    // Дорожки ржавчины под крепежом поручней и петель.
                    for(double pin:{-2.54,-2.14,-1.77,-.49,-.345,.41,.62}){
                        double drop=1.84-z;
                        double rust=sat(1-abs(x-pin-.009*patch)*54)*sat(drop*45)*sat(1-drop*2+fleck);
                        l-=rust*52;
                        dust+=rust*1.4;
                    }
                }
                if(nz>.67){
                    double seam=min(abs(abs(y)-.722),min(abs(x+.75),abs(x-.88)));
                    l-=sat(1-seam*54)*50;
                    l-=sat(1-abs(hypot(x,y)-.60)*8)*39;
                }
            }else{
                l-=sat(1-edge*35)*23;
                if(edge<.014&&grain*.35+fleck+patch*.47>.36)l-=68;
                if(edge<.005)l+=14;
                if(c.width>.39&&c.height>.26&&c.count==4){
                    double u=scalar(p-c.origin,c.u),v=scalar(p-c.origin,c.v);
                    double a=min(u,c.width-u),b=min(v,c.height-v);
                    double d=hypot(a-.044,b-.044);
                    l-=69*sat((.024-d)*83);
                    if(d<.011)l+=53;
                    if(c.part->name=="bashnya"){
                        l-=sat(1-abs(b-.018)*90)*53;
                        l-=sat(1-abs(a-.014)*90)*39;
                    }
                }
            }
        }else if(c.material==EDGE||c.material==METAL){
            l=(c.material==EDGE?145:78)+detail+15*noise(s*5,t*162)-62*ao;
            if(edge<.01)l+=19*sat(.79+fleck);
            if(c.part->name.find("turret")==0&&x>.83)
                l=58+detail*.44+17*nz+12*sin(185*x)*sat((x-1.22)*8);
            dust*=.57;
        }else if(c.material==RUBBER){
            l=47+detail*.62+soil*21-29*ao;
        }else if(c.material==KHAKI&&!wreck){
            return {int(173+detail),int(87+detail),40};
        }else{
            l=(c.material==BLACK?22:47)+detail*.46-18*ao;
            if(c.material==DARK&&z>1.68&&c.width>.15&&!wreck)
                return color(l+24*noise(s*2,t*6)+13*nz,0,1.1);
        }
        if(wreck){
            l=l*(.36+.2*patch+.32*broad)+grain*14+12*fleck;
            dust=.24+.36*broad;
        }
        return color(l,dust);
    }
    void draw(const Chart& a){
        int w=a.w-2*pad,h=a.h-2*pad;
        auto m=frames.at(a.part->name);
        for(size_t k=a.first;k<a.first+a.count;k++){
            auto p=worldPoint(m,a.part->p[k])-a.origin;
            a.part->uv[k]={float((a.x+pad+w*scalar(p,a.u)/a.width)/size),
                           float((a.y+pad+h*scalar(p,a.v)/a.height)/size)};
        }
        // Лобовой лист состоит из слегка изогнутых четырёхугольников.
        // Затенение считаем на треугольниках движка, без плоской проекции
        // четвёртой вершины внутрь корпуса.
        Point start{},diagonal{},last{};
        double correction=0,area=1;
        if(a.count==4){
            start=worldPoint(m,a.part->p[a.first]);
            diagonal=worldPoint(m,a.part->p[a.first+2])-start;
            last=worldPoint(m,a.part->p[a.first+3])-start;
            correction=scalar(last,a.n);
            area=scalar(Weapon::cross(diagonal,last),a.n);
        }
        for(int j=0;j<a.h;j++)for(int i=0;i<a.w;i++){
            double x=sat((i+.5-pad)/w)*a.width,y=sat((j+.5-pad)/h)*a.height;
            auto p=a.origin+a.u*x+a.v*y;
            if(abs(correction)>.0001&&abs(area)>.000001)
                p=p+a.n*(correction*sat(scalar(Weapon::cross(diagonal,p-start),a.n)/area));
            atlas[(a.y+j)*size+a.x+i]=surface(a,p,min({x,a.width-x,y,a.height-y}));
        }
    }
    Bytes bake(){
        swatches();
        unwrap();
        visibility();
        for(auto& a:charts)draw(a);
        for(auto& part:vehicle.parts)for(auto uv:part.uv)
            require(uv[0]>0&&uv[0]<1&&uv[1]>0&&uv[1]<1,"Condor UV bounds");
        Bytes out(128,0);
        out.replace(0,4,"DDS ");
        put(out,4,124);put(out,8,0xa1007);put(out,12,size);put(out,16,size);
        put(out,20,size*size);put(out,28,12);put(out,76,32);put(out,80,4);
        out.replace(84,4,"DXT5");put(out,108,0x401008);
        // common_shader.fx использует альфу как маску цвета стороны.
        // Как у OH-6, нулевой индекс выбирает альфу 0 на всех уровнях DDS.
        const Bytes mask("\0\1\0\0\0\0\0\0",8);
        for(int w=size;w>0;w/=2){
            Bytes blocks;
            dxt1(blocks,atlas,w,w);
            for(size_t p=0;p<blocks.size();p+=8){
                out+=mask;
                out.append(blocks,p,8);
            }
            if(w==1)break;
            Image half;
            half.reserve(w*w/4);
            for(int y=0;y<w;y+=2)for(int x=0;x<w;x+=2){
                RGB pixel{};
                for(int i:{0,1})for(int j:{0,1})for(int k=0;k<3;k++)pixel[k]+=atlas[(y+i)*w+x+j][k];
                for(int& v:pixel)v=(v+2)/4;
                half.push_back(pixel);
            }
            atlas=std::move(half);
        }
        require(out.size()==5592560,"Condor DXT5 mip chain");
        for(size_t p=128;p<out.size();p+=16)
            require(out.compare(p,8,mask)==0,"Condor color mask");
        return out;
    }
};
