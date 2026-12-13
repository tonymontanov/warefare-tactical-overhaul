"""Сборка рельефа «Могдадишо 93». Требуются numpy, scipy и Pillow."""
import struct
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import gaussian_filter
from scipy.interpolate import PchipInterpolator

STEP = 1024 / 126
SEA = 12.02
SCALE = 256 / 65535
# Юг по X, восток по Y. Сжатая береговая линия, от аэродрома до старого города.
SHORE = PchipInterpolator(
    [0, 65, 135, 178, 240, 310, 383, 475, 540, 580, 616, 645, 712, 742, 790, 840, 922, 978, 1030],
    [834, 829, 815, 834, 822, 816, 811, 843, 860, 867, 856, 856, 856, 864, 882, 870, 853, 831, 812])


def grid():
    # Профили поперёк горизонталей Y921. Игровые отметки над уровнем воды.
    y, x = np.indices((129, 129)) * STEP
    rows = [0, 130, 270, 390, 510, 610, 700, 810, 920, 1030]
    profiles = [
        [16, 16, 16, 16, 15, 15, 14, 14, 13, 14],
        [15, 15, 15, 14, 14, 13, 13, 12, 12, 13],
        [13, 13, 13, 13, 12, 12, 11, 11, 11, 11],
        [12, 12, 12, 12, 11, 10, 10, 10, 10, 10],
        [10, 10, 10, 10, 10, 9, 8, 8, 8, 8],
        [7, 7, 8, 8, 8, 8, 8, 8, 7, 6],
        [6, 6, 6, 6, 7, 8, 8, 7, 6, 5],
        [5, 5, 5, 5, 5, 6, 6, 5, 4, 4],
        [4, 4, 4, 4, 4, 4, 4, 4, 3, 3]]
    z = PchipInterpolator([0, 135, 250, 365, 470, 555, 635, 735, 900],
                          PchipInterpolator(rows, profiles, axis=1)(y[:, 0]))(x[0]).T
    # Вытянутые гряды, понижение у Via Afgooye, седловина к востоку от рынка.
    def hill(a, b, rx, ry, slope=0):
        return np.exp(-((x-a+slope*(y-b))/rx)**2 - ((y-b)/ry)**2)

    z += 1.25*hill(175, 442, 100, 220, .28) - .85*hill(480, 414, 75, 186, .26)
    z += 1.35*hill(632, 556, 85, 110, .4) - 1.2*hill(358, 703, 90, 110)
    z += .9*hill(420, 862, 66, 92) + .55*hill(290, 205, 96, 142)
    rng = np.random.default_rng(19931003)
    z += gaussian_filter(rng.normal(size=x.shape), 2) * .28

    def smooth(t):
        t = np.clip(t, 0, 1)
        return t*t*(3-2*t)

    # Горизонтальные площадки с плавными сопряжениями на краях.
    for a,b,dx,dy,h,blend in [(641,144,72,168,6.18,96), (220,882,62,81,11,82),
                              (345,339,33,38,12.32,54), (800,673,47,76,5.48,73)]:
        w = smooth((abs(x-a)-dx)/blend)
        t = smooth((abs(y-b)-dy)/blend)
        z += (h-z)*(1-w)*(1-t)
    d = SHORE(y)-x
    port = smooth((94-abs(y-670))/26)
    # Дюны у полосы, отмель с двумя песчаными валами, крутая кромка причала.
    surf = np.clip(d/11, -9, 6) + .4*np.sin(d/6)*smooth(-d/28)
    surf += (1-port)*(.64+.32*np.sin(y/17))*np.exp(-((d-34)/10)**2)
    quay = port*smooth((d+91)/78)
    surf += quay*(np.clip(d*.72, -8, 5.48)-surf)
    z += (surf-z)*(1-smooth((d-24+17*port)/(46-37*port)))
    # За пределами 63×63 тайлов редактор оставляет пустую рамку.
    return np.pad(np.rint((z[:127,:127]+SEA)/SCALE).astype("<u2"), ((0,2),(0,2)))


def tiles(records, cells):
    # Маски в порядке Y,X. Обочины, вытоптанные дворы, бетонные площадки.
    from mog93 import xy
    mask = Image.new("L", (2048, 2048))
    draw = ImageDraw.Draw(mask)
    pts = {r["entity_id"]: tuple(round(2*v/STEP*8) for v in xy(r))
           for r in records if r["_kind"] == "$spline_point"}
    for r in records:
        if r["_kind"] == "buildings" and r["_sys"].startswith("ar_"):
            a,b = (round(2*v/STEP*8) for v in xy(r))
            draw.ellipse((a-18,b-18,a+18,b+18), 118)
    for r in records:
        if r["_kind"] == "$spline_decal":
            draw.line([pts[int(i)] for i in r["points_id"].split()], 215,
                      6 if r.get("road_type") == "footway" else 26)
    for box in [(568,52,697,282), (766,607,850,738), (169,875,271,935)]:
        draw.rectangle(tuple(round(i*16/STEP) for i in box), 200)
    wear = gaussian_filter(np.asarray(mask, dtype='f'), 4)/255
    rng = np.random.default_rng(1993)
    def noise(n):
        return np.asarray(Image.fromarray(rng.normal(size=(n,n)).astype('f')).resize(
            mask.size, Image.Resampling.BICUBIC))
    y,x = np.ogrid[:2048,:2048]
    d = SHORE(y*STEP/16)-x*STEP/16
    sand = np.clip((65-d)/48, 0, 1).astype('f')*(1-wear)
    grain = noise(65)*.069 + noise(312)*.045 + noise(1024)*.025
    a = np.clip(.34 + grain + .22*wear, .1, .6)
    b = np.clip(.26 - grain*.7 - .19*wear, .04, .39)
    c = np.clip(.23 + noise(34)*.063, .1, .32)
    weights = np.array([a*(1-sand), b+sand, c*(1-sand),
                        (.13+.48*wear+grain*.36)*(1-sand)])
    # Четвёртый материал меняется только внутри двух прямоугольников.
    # На шве сводим его вклад к нулю по обе стороны границы тайлов.
    for left,top,right,bottom in [(35,3,43,18), (47,37,53,46)]:
        cells[top:bottom,left:right,6] = 71
        dist = np.minimum(np.minimum(x-left*32,right*32-1-x),
                          np.minimum(y-top*32,bottom*32-1-y))
        weights[3] = np.where(dist>=0, 3.2+grain, weights[3])*np.clip(abs(dist)/9,0,1)
    weights /= weights.sum(axis=0)
    layers = np.zeros((5,2048,2048), 'u1')
    layers[1:4] = np.floor(weights[1:]*255)
    layers[0] = 255-layers[1:4].sum(axis=0)
    return layers


def tree(land, height, check=False):
    # 5460 потомков. У каждого три новые вершины и индекс группы детей.
    def put(offset, x, y):
        if check:
            assert struct.unpack_from('<H', land, offset)[0] == height[y,x], (offset,x,y)
        else:
            struct.pack_into('<H', land, offset, height[y,x])

    def visit(first, x, y, step):
        for i in range(4):
            p = 229424 + (first-1+i)*22
            u, v = x + (i%2)*2*step, y + (i//2)*2*step
            put(p,u,v+step)
            put(p+6,u+step,v)
            put(p+12,u+step,v+step)
            child, = struct.unpack_from('<I',land,p+18)
            if step>1:
                assert 5 <= child <= 5457
                visit(child,u,v,step//2)
    visit(1,0,0,32)
    for i in range(4):
        put(349588+i*6, (i//2)*64, (i%2)*64)


def surface(z):
    # Каждый квадрат разбит диагональю от угла к центру тайла.
    v,u = np.indices((1024,1024))/STEP
    x,y = u.astype(int),v.astype(int)
    a,b = u-x,v-y
    dx = z[y,x+1]-z[y,x]
    dy = z[y+1,x]-z[y,x]
    cross = z[y+1,x+1]-z[y,x]-dx-dy
    t = np.where((x+y)%2==0,np.minimum(a,b),np.maximum(0,a+b-1))
    return (z[y,x]+a*dx+b*dy+t*cross).astype('<f')

def physics(blob, z):
    # Нумерация вершин, треугольники и разбиение PhysX 2 неизменны.
    assert blob[:8] == b'NXS\x01MESH' and blob[476312:476316] == b'OPC\x01'
    assert struct.unpack_from('<II',blob,28) == (14161,27848)
    mesh = np.frombuffer(blob,'<f',14161*3,36).reshape(-1,3)
    ix,iy = np.rint(mesh[:,:2]/STEP).astype(int).T
    mesh[:,2] = z[iy,ix]
    # Квантизованные боксы OPC. Пересчитываем диапазон Z по всем узлам
    # в горизонтальной проекции бокса с запасом на округление.
    cs, es = np.frombuffer(blob,'<f',6,558228).reshape(2,3).astype(float)
    nodes = np.ndarray((4095,6),'<u2',blob,476328,(20,2))
    center = nodes[:,:2]*cs[:2]
    half = nodes[:,3:5]*es[:2]
    left = np.rint((center-half)/STEP).astype(int)
    right = np.rint((center+half)/STEP).astype(int)
    assert left.min()>=0 and right.max()<=126
    for node,(x,y),(u,v) in zip(nodes,left,right):
        patch = z[y:v+1,x:u+1]
        lo, hi = patch.min(), patch.max()
        node[2] = round((lo+hi)*.5/cs[2])
        node[5] = int(((hi-lo)*.5+.01)/es[2])+1
    struct.pack_into('<ff',blob,574668, float(z.max()/2),681.)
    struct.pack_into('<f',blob,574696,float(z.max()))


def compile_land(base, records, heights):
    def original(ext):
        return bytearray((base / ('region1.land'+ext)).read_bytes())

    land = original('')
    assert land[:8] == b'TERR\x09\0\0\0'
    tree(land, heights)
    z = heights*SCALE
    vy,vx = np.gradient(np.pad(z[:127,:127],((0,2),(0,2)),mode="edge"),STEP)
    normals = np.stack([-vx,-vy,np.ones_like(z)],axis=-1)
    normals /= np.linalg.norm(normals,axis=-1,keepdims=True)
    # Берём справочник материалов из «Огненного дождя», геометрия своя.
    ref = (base/'mission11a.land').read_bytes()
    assert ref[21321148:].split(b'\0')[11] == b'tiles/ground_09hi'
    land[21321144:-60] = ref[21321144:-60]
    cells = np.ndarray((64,64,14),'<u4',land,40)
    cells[:63,:63,2:7] = [4,11,18,40,42]
    layers = tiles(records, cells)
    land[349624:21321144] = layers.tobytes()
    sums = layers.reshape(5,64,32,64,32).sum((2,4))

    def project(pos, norm, box):
        x,y = np.rint(pos[:,:2]/STEP).astype(int).T
        pos[:,2] = z[y,x]
        norm[:] = normals[y,x]
        struct.pack_into('<f',box[0],box[1]+8,float(pos[:,2].min()))
        struct.pack_into('<f',box[0],box[1]+20,float(pos[:,2].max()))

    data = original('.data')
    struct.pack_into('<f',data,28,float(z.max()))
    ao = np.frombuffer(original('.ao'),'<f').reshape(-1,9)
    for i in range(3969):
        j = 36+i*560
        row,col = divmod(i,63)
        struct.pack_into('<5I',data,j+72,*sums[:,row,col])
        verts = np.frombuffer(data,'<f',90,j+200).reshape(9,10)
        project(verts[:,3:6],verts[:,:3],(data,j+20))
        ao[i] = np.clip(verts[:,2]*.99, .87,1)
    opt = original('.opt')
    offset = 8
    for _ in range(struct.unpack_from('<I',opt,4)[0]):
        n,m = struct.unpack_from('<II',opt,offset+8)
        start = offset+44+4*m
        verts = np.frombuffer(opt,'<f',17*n,start).reshape(n,17)
        project(verts[:,:3],verts[:,3:6],(opt,offset+20))
        verts[:,8:14] = np.tile(verts[:,6:8],(1,3))
        offset = start+68*n
    assert offset == len(opt)
    phys = original('.physx')
    physics(phys,z)
    return {Path('basis/mog93.land'+ext): bytes(blob)
            for ext,blob in [('',land),('.data',data),('.opt',opt),('.ao',ao),('.physx',phys)]}


def vt(heights):
    return struct.pack('<II',1024,1024)+surface(heights*SCALE).tobytes()
