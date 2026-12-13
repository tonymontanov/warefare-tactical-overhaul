"""Восемь игровых моделей W1. Из корня репозитория: --write для сборки, без ключа для сверки."""
import argparse
from pathlib import Path
import numpy as np
from m21 import mlms, dds

TEXTURE = rb"people\wto_infantry_metal1.tga"
MODELS = ("m4", "m4lcu", "m16", "m16lcu", "minimi", "wto_m240_opt", "wto_m249", "wto_m249_opt")
ROOT = Path("basis")
BLACK, RUBBER, METAL, EDGE, GREEN, KHAKI, GLASS, DARK = range(8)


def atlas():
    colors = np.array([[23,26,28], [41,43,43], [59,65,68], [88,93,94],
                       [79,79,56], [118,107,79], [31,54,55], [39,45,49]])
    y, x = np.indices((256,512))
    noise = np.random.default_rng(16).normal(0, 4, x.shape)
    band = y//32
    weave = ((x+y)%4-2)*3 + (y%2)*5
    grain = np.where((band==GREEN)|(band==KHAKI), weave, np.sin(.23*y)*2)
    rim = np.where(y%32<5, 14, np.where(y%32>26, -14, 0))
    variation = grain + rim + noise + 3*np.sin(.048*x+.23*y)
    variation[band==GLASS] = (6*np.sin(x*.027+y*.09)+32*np.exp(-((x-234)**2/90+(y-202)**2/9)))[band==GLASS]
    return dds(colors[band]+variation[:,:,None])


class Mesh:
    def __init__(self):
        self.vertices, self.faces, self.uv, self.normals = [], [], [], []

    def face(self, points, shade):
        p = np.array(points, float)
        n = np.cross(p[1]-p[0], p[2]-p[0])
        n /= np.linalg.norm(n)
        first = len(self.vertices)
        self.vertices.extend(points)
        self.normals.extend([n]*len(p))
        x,y,z = p.T
        u = .5+x*.66+y*.28
        # Каждой грани выделена внутренняя часть полосы с запасом на фильтрацию.
        b = -z+y*.45
        v = (shade+.5+.77*(b-b.min()-.5*np.ptp(b))/max(.05,np.ptp(b)))/8
        if shade==GLASS:
            u = .5+y*2
            v = (shade+.5-(z-z.mean())*10)/8
        self.uv.extend(zip(u,v))
        for i in range(1,len(points)-1):
            self.faces.append((first,first+i,first+i+1))

    def loft(self, rows, shade, sides=8, y=0, cap=None, rear=None):
        a = (np.arange(sides)+.5)*2*np.pi/sides
        c,s = np.cos(a)/np.cos(np.pi/sides),np.sin(a)/np.cos(np.pi/sides)
        # Авторские координаты в тысячных долях единицы меша.
        rings = [[(x*.001,(y+w*i)*.001,(z+h*j)*.001) for i,j in zip(c,s)] for x,z,w,h in rows]
        self.face(rings[0][::-1], shade if rear is None else rear)
        for left,right in zip(rings,rings[1:]):
            for i in range(sides):
                self.face([left[i-1],left[i],right[i],right[i-1]],shade)
        self.face(rings[-1], shade if cap is None else cap)

    def bar(self, x, end, z, w, h, shade, y=0, rise=0):
        self.loft([(x,z,w,h),(end,z+rise,w,h)],shade,4,y)

    def ring(self,x,end,z,r,shade,y=0,cap=None):
        self.loft([(x,z,r,r),(end,z,r,r)],shade,8,y,cap)

    def strip(self, rows, shade):
        rings = [[((x+a)*.001,(y+b)*.001,z*.001) for a,b in
                  ((-w,-h),(w,-h),(w,h),(-w,h))] for x,y,z,w,h in rows]
        self.face(rings[0][::-1],shade)
        for bottom,top in zip(rings,rings[1:]):
            for i in range(4):
                self.face([bottom[i-1],bottom[i],top[i],top[i-1]],shade)
        self.face(rings[-1],shade)

    def finish(self, dz):
        v = np.array(self.vertices,'<f')
        v[:,2] += dz
        f = np.array(self.faces,'<H')
        uv,n = np.array(self.uv,'<f'),np.array(self.normals,'<f')
        assert len(v)<65536 and len(f)<65536 and f.max()<len(v)
        assert np.isfinite(v).all() and (uv>0).all() and (uv<1).all()
        assert np.allclose(np.linalg.norm(n,axis=1),1)
        p,q,r = v[f].transpose(1,0,2)
        assert (np.sum(np.cross(q-p,r-p)*n[f[:,0]],axis=1)>0).all()
        return v,f,uv,n


def optics(m,z):
    m.bar(-190,-50,z-37,17,8,DARK)
    for x in (-178,-91):
        m.bar(x,x+24,z-25,13,10,METAL)
    m.loft([(-230,z,20,20),(-216,z,22,22),(-181,z,22,22),(-168,z,17,17),
            (-106,z,18,18),(-64,z,27,27),(-39,z,27,27)],DARK,12,cap=GLASS,rear=GLASS)
    for x,r in ((-228,23),(-216,24),(-184,23),(-108,20),(-51,29)):
        m.ring(x,x+8,z,r,BLACK)
    m.bar(-162,-132,z+20,12,8,METAL)
    m.bar(-159,-135,z,24,10,METAL)
    m.bar(-174,-91,z+16,3,3,GREEN)
    m.bar(-75,-40,z+26,8,2,RUBBER)


def detail(m,x,end,z):
    # Рельефные тёмные вставки и цветные кромки на обеих сторонах.
    m.bar(x,end,z,27,10,DARK)
    m.bar(x+6,end-5,z+2,28,5,BLACK)
    m.bar(x+8,end-6,z-8,28,2,EDGE)


def rifle(m,short,scope):
    start,end = (-452,372) if short else (-512,512)
    if short:
        m.ring(-404,-208,69,18,DARK)
        m.loft([(-443,30,20,60),(-412,37,22,55),(-313,72,21,20),(-293,72,18,17)],RUBBER)
        m.bar(-426,-307,13,10,9,DARK,rise=39)
        m.bar(-381,-336,35,13,5,METAL,rise=14)
        m.bar(-452,-438,26,22,67,BLACK)
        for x in (-429,-416,-403):
            m.bar(x,x+5,43,23,29,DARK)
    else:
        m.loft([(-501,23,21,69),(-470,25,24,68),(-319,53,21,40),
                (-254,64,19,29),(-225,67,18,23)],RUBBER)
        m.bar(-512,-497,23,22,72,BLACK)
        m.bar(-485,-310,78,20,4,DARK)
        m.bar(-498,-475,-40,8,12,DARK)
    m.ring(-235,-213,67,24,BLACK)
    m.loft([(-225,63,20,32),(-204,64,25,36),(-20,64,24,36),(-6,65,20,31)],METAL)
    m.bar(-215,-37,37,21,22,DARK)
    m.bar(-224,-9,98,17,5,BLACK)
    detail(m,-148,-51,72)
    m.bar(-209,-191,74,26,11,RUBBER)
    m.bar(-188,-172,42,24,6,EDGE,rise=6)
    m.loft([(-224,-76,14,13),(-208,-46,17,44),(-186,1,16,49),(-158,19,13,18)],RUBBER)
    m.bar(-227,-194,-78,16,10,BLACK,rise=7)
    m.bar(-182,-100,-15,8,4,DARK)
    m.bar(-169,-158,2,8,18,DARK)
    m.bar(-147,-136,4,5,14,METAL,rise=-5)
    m.bar(-113,-42,16,23,26,METAL)
    m.strip([(-45,0,-146,30,16),(-65,0,-81,30,16),(-76,0,-32,30,16),
             (-76,0,10,30,16)],METAL)
    for x in (-19,0,19):
        m.strip([(-50+x,0,-131,3,17),(-65+x,0,-81,3,17),
                 (-76+x,0,-32,3,17),(-76+x,0,-18,3,17)],DARK)
    m.bar(-78,-10,-150,18,7,BLACK,rise=10)
    a = end-204
    m.ring(-15,8,67,35,BLACK)
    m.loft([(5,67,31,32),(a-12,67,26,27),(a,67,24,25)],RUBBER)
    for x in range(14,a-5,19 if short else 22):
        w = 34-x*5/a
        m.loft([(x,67,w,w),(x+8,67,w,w)],DARK)
    if short:
        for y in (-31,31):
            m.bar(11,a-9,67,4,9,METAL,y)
            for x in range(14,a-18,15):
                m.bar(x,x+7,67,5,8,BLACK,y)
    m.ring(a-6,a+10,67,30,BLACK)
    m.ring(a+9,end-42,67,11,METAL)
    m.ring(a+37,a+54,67,15,DARK)
    m.bar(a+34,a+46,109,7,40,BLACK)
    m.bar(a+2,a+40,79,7,10,DARK,rise=51)
    m.bar(a+29,a+48,145,9,7,DARK)
    if scope:
        optics(m,145)
    else:
        m.bar(-207,-184,124,13,22,DARK)
        m.bar(-191,-45,136,11,7,DARK)
        m.bar(-66,-35,131,10,8,DARK,rise=-29)
        m.bar(-211,-181,149,14,6,BLACK)
    tip(m,end,67)


def tip(m,end,z):
    m.ring(end-52,end-36,z,14,DARK)
    m.ring(end-37,end,z,16,BLACK,cap=BLACK)
    for x in (end-34,end-10):
        m.ring(x,x+6,z,17,METAL)
    for y in (-15,15):
        m.bar(end-28,end-11,z,2,3,DARK,y)


def support(m,short,scope):
    start,end = (-622,452) if short else (-672,672)
    tone = GREEN if short else RUBBER
    m.loft([(start+10,17,27,83),(start+47,22,28,78),(-492,52,24,45),
            (-391,54,22,38),(-336,54,26,48)],tone)
    m.bar(start,start+17,17,28,89,BLACK)
    m.bar(start+17,-509,91,21,12,DARK)
    m.bar(-368,-336,55,28,52,BLACK)
    m.bar(-345,25,54,36,51,DARK)
    m.bar(-337,16,89,38,14,METAL)
    m.bar(-299,14,110,30,8,RUBBER)
    m.bar(-310,3,118,20,4,DARK)
    m.bar(-311,-275,126,14,12,BLACK)
    m.bar(-337,-223,14,38,6,METAL)
    for x in (-321,-290,-257,-214,-178,-33):
        m.bar(x,x+9,60,39,7,EDGE)
    m.bar(-192,-52,91,39,8,BLACK)
    m.bar(-182,-66,93,40,3,DARK)
    m.loft([(-346,-108,16,15),(-334,-75,18,50),(-301,-36,18,59),(-271,-4,14,20)],RUBBER)
    m.bar(-346,-306,-121,17,9,BLACK,rise=10)
    m.bar(-302,-213,-43,10,5,METAL)
    m.bar(-225,-214,-20,9,24,DARK)
    m.bar(-267,-257,-9,6,18,DARK)
    # Объёмный подсумок со швами.
    m.loft([(-180,-34,61,65),(-165,-36,73,71),(-46,-36,73,71),(-32,-32,64,63)],GREEN,4)
    m.bar(-183,-30,18,76,15,RUBBER)
    m.bar(-175,-42,-95,74,7,DARK)
    for x in (-159,-80):
        m.bar(x,x+17,-32,75,60,KHAKI)
        m.bar(x-2,x+19,-22,77,11,DARK)
    m.bar(-131,-94,-48,75,12,RUBBER)
    m.bar(-56,-36,61,52,24,DARK)
    for x in range(-147,-59,13):
        m.bar(x,x+8,55,46,8,KHAKI)
    a = 119 if short else 240
    b = end-161
    m.ring(4,end-45,69,15,METAL)
    m.ring(5,b+7,18,14,DARK)
    m.loft([(13,45,37,44),(a-15,44,35,39),(a,46,31,36)],tone)
    for x in range(25,a-11,19):
        m.loft([(x,43,39,45),(x+8,43,39,45)],DARK)
    m.bar(20,a-11,83,21,8,METAL)
    for x in range(31,a-23,24):
        m.bar(x,x+12,82,23,6,BLACK)
    m.bar(a-13,a+2,51,34,43,BLACK)
    m.bar(b-15,b+14,47,19,43,DARK)
    m.bar(b+1,b+14,113,8,35,BLACK)
    m.bar(b-10,b+17,148,10,7,METAL)
    m.bar(b-26,b+9,79,10,9,DARK,rise=53)
    for sign in (-1,1):
        m.bar(b-24,b+10,22,12,17,DARK,sign*27)
        m.strip([(b-6,sign*63,-79,8,8),(b-6,sign*27,22,8,8)],METAL)
        m.strip([(b-6,sign*91,-166,9,10),(b-6,sign*60,-67,9,10)],DARK)
        m.bar(b-28,b+8,-166,12,6,BLACK,sign*91)
    m.bar(-15,3,132,12,33,DARK)
    m.bar(0,109,158,12,9,RUBBER)
    m.bar(97,112,118,9,42,DARK)
    if scope:
        optics(m,165)
    tip(m,end,69)


def generate(name):
    m = Mesh()
    if name.startswith("m4") or name.startswith("m16"):
        scope = name.endswith("lcu")
        offset = (.210408,-.000798,.037809) if scope else (.222548,.001396,.040808)
        rifle(m,name.startswith("m4"),scope)
        dz = -.014 if scope else 0
    else:
        offset = (.295073,-.00745,.067455)
        support(m,"249" in name,name.endswith("_opt"))
        dz = 0
    mesh = m.finish(dz)
    print(name,end="  ")
    return mlms(mesh, ("wto_"+name).ljust(21,"_").encode(), TEXTURE, offset)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write",action="store_true")
    args = parser.parse_args()
    files = {ROOT/"models/other"/(name+".mld"):generate(name) for name in MODELS}
    files[ROOT/"textures/people/wto_infantry_metal1.dds"] = atlas()
    for path,data in files.items():
        if args.write:
            path.write_bytes(data)
        assert path.read_bytes()==data,path
