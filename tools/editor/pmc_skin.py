"""Объёмные детали и сглаживание ближних моделей ЧВК. Python 3, NumPy.
Без ключей сверяет результат, с --write собирает из исходных моделей Git.
"""
import argparse
from pathlib import Path
from struct import pack_into, unpack_from
import subprocess

import numpy as np


ROOT = Path(__file__).resolve().parents[2]
BASE = "83ec1e5ad558f1527f71c3b20e37bf762f171b8d"
TYPES = {b"POST": ("<f4", 3), b"INDX": ("<u2", 3), b"MTID": ("<u2", 1),
         b"VNRM": ("<f4", 3), b"UV00": ("<f4", 2), b"IDNT": ("<u4", 1),
         b"BONS": ("u1", 4), b"BNWT": ("<f4", 4)}


def unit(v):
    return v / np.linalg.norm(v)


def number(d, p):
    return unpack_from("<I", d, p)[0]


class Skin:
    def __init__(self, data, cap):
        self.data = data
        self.cap = cap
        self.arrays = {}
        for tag, (kind, width) in TYPES.items():
            if tag == b"IDNT" and cap:
                continue
            start = data.index(tag) + 16
            n = number(data, start-4)
            if tag not in (b"INDX", b"BONS", b"BNWT"):
                n *= width
            self.arrays[tag] = np.frombuffer(data, kind, n, start).reshape(-1, width)
        self.p, self.n, self.uv, self.b, self.w, self.f = (
            list(self.arrays[t]) for t in (b"POST", b"VNRM", b"UV00", b"BONS", b"BNWT", b"INDX"))

    def refine(self):
        for i,(x,y,z) in enumerate(self.p):
            if y < -.18 and z > 1.65:
                self.p[i] = np.array([x,-.168,1.688])
        # Кепки 04 и 05 сделаны из дальних мешей. Делим треугольники и
        # выгибаем рёбра по нормалям. На швах UV положение должно совпасть.
        cache, offsets = {}, {}
        edges = sorted({tuple(sorted((int(a), int(b)))) for a, b, c in self.f
                        for a, b in ((a, b), (b, c), (c, a))})
        for i, j in edges:
            a, b = self.p[i], self.p[j]
            u, v = self.n[i], self.n[j]
            delta = b-a
            shift = (v*(v@delta) - u*(u@delta)) / 9
            shift *= min(1., .012 / max(1e-8, np.linalg.norm(shift)))
            if min(a[2], b[2]) < .02 or abs(a[0]) > .68 or abs(b[0]) > .68:
                shift *= 0
            key = tuple(sorted((tuple(a), tuple(b))))
            offsets.setdefault(key, []).append(shift)
        for i, j in edges:
            a, b = self.p[i], self.p[j]
            key = tuple(sorted((tuple(a), tuple(b))))
            cache[i, j] = cache[j, i] = len(self.p)
            self.p.append((a+b)*.5 + np.mean(offsets[key], axis=0))
            self.n.append(unit(self.n[i]+self.n[j]))
            self.uv.append((self.uv[i]+self.uv[j])*.5)
            weights = {}
            for k in (i, j):
                for bone, weight in zip(self.b[k], self.w[k]):
                    if weight:
                        weights[bone] = weights.get(bone, 0.) + float(weight)
            pairs = sorted(weights.items(), key=lambda p: -p[1])[:4]
            total = sum(w for _, w in pairs)
            self.b.append([b for b, _ in pairs] + [255]*(4-len(pairs)))
            self.w.append([w/total for _, w in pairs] + [0.]*(4-len(pairs)))
        old, self.f = self.f, []
        for a, b, c in old:
            i, j, k = cache[a,b], cache[b,c], cache[c,a]
            self.f.extend([(a,i,k), (i,b,j), (k,j,c), (i,j,k)])
        # У кистей старые нормали сглажены почти на 180 градусов.
        normals = np.zeros((len(self.p),3))
        for tri in self.f:
            a,b,c = (self.p[i] for i in tri)
            for i in tri:
                normals[i] += unit(np.cross(b-a,c-a))
        for i,p in enumerate(self.p):
            if abs(p[0]) > .68:
                self.n[i] = unit(normals[i])

    def equipment(self, variant):
        cap = self.cap
        # Координаты цветов и участков ткани в атласах, приведённых к 320×320.
        swatches = ([(205,242), (26,211), (49,54), (49,62), (68,36), (8,5)] if cap else
                    [(199,162), (202,157), (228,143), (215,141), (193,131), (224,148)])
        head, chest = (13, 7) if cap else (5, 0)

        def face(points, color, bone, texture=False):
            start = len(self.p)
            normal = unit(np.cross(points[1]-points[0], points[2]-points[0]))
            for point in points:
                self.p.append(point/1000)
                self.n.append(normal)
                uv = np.array(swatches[color], float)+.5
                if texture:
                    uv += [.082*point[0], -.10*(point[2]-1190)]
                self.uv.append(uv/320)
                self.b.append([bone,255,255,255])
                self.w.append([1.,0.,0.,0.])
            for i in range(1,len(points)-1):
                self.f.append((start, start+i, start+i+1))

        def box(center, size, color, bone=head, bevel=3, turn=0, tilt=0, fabric=False):
            # Восьмиугольное поперечное сечение со скошенными углами.
            x,y,z = np.array(size)*.5
            r = min(bevel,x*.8,z*.8)
            ring = [(-x+r,-z),(x-r,-z),(x,-z+r),(x,z-r),
                    (x-r,z),(-x+r,z),(-x,z-r),(-x,-z+r)]
            a,b = np.cos(turn),np.sin(turn)
            u,v = np.cos(tilt),np.sin(tilt)
            def point(i,j,k):
                i,k = u*i-v*k,v*i+u*k
                return np.array([a*i-b*j,b*i+a*j,k])+center
            front = [point(i,-y,k) for i,k in ring]
            back = [point(i,y,k) for i,k in ring]
            face(front,color,bone,fabric)
            face(back[::-1],color,bone)
            for i in range(8):
                face([front[i-1],back[i-1],back[i],front[i]],color,bone)

        if cap:
            # Изогнутая тулья, околыш и козырёк, включая нижнюю сторону.
            cloth = 1 if variant == 4 else 5
            prev = None
            for t in np.linspace(-1,1,17):
                x = t*78
                y = -124+58*t*t
                z = 1685-10*t*t
                section = np.array([(x,-195+55*t*t,z-4),(x,-195+55*t*t,z+5),
                                    (x,y,z+12),(x,-42,z+14),(x,-42,z-4)],float)
                if prev is None:
                    face(section,cloth,head)
                else:
                    for j in range(len(section)):
                        face([prev[j-1],section[j-1],section[j],prev[j]],cloth,head)
                prev = section
            face(prev[::-1],cloth,head)
        for s in (-1,1):
            # Амбушюры, корпус гарнитуры и наружные накладки.
            y = -7 if cap else 39
            z = 1633 if cap else 1615
            box((s*73,y,z),(70,23,81),1,turn=s*1.57,bevel=15)
            box((s*90,y,z),(56,21,68),4,turn=s*1.57,bevel=12)
            box((s*102,y,z),(30,5,39),0,turn=s*1.57,bevel=8)
            box((s*86,y+4,z+43),(15,12,56),1,turn=s*1.57)
            if cap or variant in (2,3):
                # Солнцезащитные очки с изогнутой оправой.
                yy, zz = (-116,1651) if cap else (-66,1653)
                box((s*38,yy,zz),(69,11,37),0,turn=s*.42,bevel=9)
                box((s*40,yy-5,zz-1),(59,9,29),1,turn=s*.42,bevel=7)
                box((s*71,yy+60,zz+9),(105,8,11),0,turn=s*1.48)
        if cap or variant in (2,3):
            box((0,yy-12,zz+8),(25,11,12),0)
        # На части моделей — выносной микрофон.
        if variant in (2,4,6):
            start = np.array((95,y-18,z-8))
            end = np.array((31,-141 if cap else -85,z-56))
            axis = end-start
            box((start+end)/2,(np.linalg.norm(axis),7,7),1,
                turn=np.arctan2(axis[1],axis[0]),tilt=np.arcsin(axis[2]/np.linalg.norm(axis)))
            box(end,(37,20,19),0,bevel=7)
        # Три кармана с отдельными клапанами и петлями на жилете.
        for s in (-1,0,1):
            x = 70*s
            y = (-140 if cap else -130)+abs(s)*8
            angle = s*.19
            for depth,z,w,h,d,color in [(0,1182,67,139,70,3),(37,1224,68,59,12,2),
                                        (39,1170,18,76,7,4),(46,1197,21,18,5,1)]:
                box((x+np.sin(angle)*depth,y-np.cos(angle)*depth,z),
                    (w,d,h),color,chest,7,angle,fabric=color in (2,3))

    def encode(self):
        data = self.data
        arrays = {b"POST":self.p,b"VNRM":self.n,b"UV00":self.uv,b"BONS":self.b,
                  b"BNWT":self.w,b"INDX":self.f,b"MTID":np.zeros(len(self.f))}
        if not self.cap:
            ids = list(self.arrays[b"IDNT"].ravel())
            mapping = {}
            for i in range(len(ids),len(self.p)):
                ids.append(mapping.setdefault(tuple(self.p[i]),i))
            arrays[b"IDNT"] = ids
        out = bytearray(data)
        edits = {}
        for tag, values in arrays.items():
            arr = np.asarray(values,dtype=TYPES[tag][0])
            if not np.isfinite(arr).all():
                raise ValueError(tag)
            pos = data.index(tag)+16
            n = arr.size if tag in (b"BONS",b"BNWT",b"INDX") else len(arr)
            pack_into("<I",out,pos-4,n)
            edits[pos] = self.arrays[tag].nbytes, arr.tobytes()

        pack_into("<I",out,data.index(b"TRLT")+4,len(self.p))
        pack_into("<H",out,data.index(b"MTRG")+8,len(self.f))
        if not self.cap:
            pack_into("<H",out,data.index(b"MTR2")+8,len(self.p))
        def moved(pos):
            return pos + sum(len(blob)-old for addr,(old,blob) in edits.items() if addr<pos)
        directory = number(data,data.index(b"TRLT")+16)
        pointers = [60, number(data,60)+24]
        for j in range(number(data,directory+4)):
            slot = directory+12+4*j
            pointers.extend([slot,number(data,slot)+4])
        tracks = number(data,pointers[1])
        for i in range(number(data,tracks+4)):
            p = tracks+8+36*i
            if data[p:p+4]!=b"FRAT":
                raise ValueError(p)
            pointers.extend(q for q in range(p+12,p+36,4) if number(data,q)!=0xffffffff)
        for p in pointers:
            pack_into("<I",out,p,moved(number(data,p)))
        for pos,(size,blob) in sorted(edits.items(),reverse=True):
            out[pos:pos+size]=blob
        for p in pointers:
            a, b = number(data,p),number(out,moved(p))
            if data[a:a+4]!=out[b:b+4]:
                raise ValueError(p)
        return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write",action="store_true")
    args = parser.parse_args()
    for k in range(1,7):
        rel = f"basis/animations/new/skin/us_pmc_0{k}.mld"
        src = subprocess.check_output(["git","show",f"{BASE}:{rel}"],cwd=ROOT)
        model = Skin(src,k in (4,5))
        if model.cap:
            model.refine()
        model.equipment(k)
        mesh = model.encode()
        path = ROOT/rel
        if args.write and path.read_bytes()==src:
            path.write_bytes(mesh)
        if path.read_bytes()!=mesh:
            raise ValueError(path)
        print(path.name,len(model.p),len(model.f))
