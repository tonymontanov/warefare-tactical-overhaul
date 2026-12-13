"""Ближние скины союзников. Для проверки нужны Python, NumPy и установленная игра.
--write записывает модели только поверх исходников или в отсутствующие файлы.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import re
from struct import pack_into, unpack_from
import subprocess

import numpy as np

from delta_helmet import build as add_nvg
from pmc_skin import BASE, ROOT, Skin, number, unit

DIR = Path("basis/animations/new/skin")
GROUPS = {"uk_infantry": 3, "us_cia": 1, "us_cia_op": 1, "us_green_beret": 4,
          "us_infantry": 2, "us_sapper": 3, "us_seal": 1, "us_tank_crew": 4,
          "wt_delta": 6, "wt_rangers": 3}
ORIGINALS = {
    "uk_infantry_01": "f8a03f58e6dc5867de945092fd59489fcc9123f096e972dc91e688d65c7d17ad",
    "uk_infantry_02": "90accead13dee51500a253994ad6753ed833deade414a0fced7d08fa80a27013",
    "uk_infantry_03": "c54b63586d0373f246be8a34707d33c3a08cf17a8d77f97ca3cbd5fb7aa50151",
    "us_infantry_01": "e4b2dacb68d65b5fc1f0f90d42d2d8a6b33da2be8e7fda3e3136bc9573be9ed8",
    "us_infantry_02": "359cfd69d6e2d08e14d2d8859bb2e19e82807fc6b9fbc4a4d39413e66af8b947",
    "us_sapper_01": "174652e351ecff096b4a69af024ca8dfb5999f8b91b60224183ba68b0620502f",
    "us_sapper_02": "4a40bd2908903d8faba6eaa992cb8d03ad944cd17b1d31c9b67a49d79487558a",
    "us_sapper_03": "237f2014a877434062587cac05223c14e669635fe30677d30e07d45f11415318",
}

# Образцы ткани, окантовки и фурнитуры на исходных атласах, масштаб 256×256.
PALETTE = {
    "uk_infantry_01": [(237,141),(138,217),(63,149),(229,5),(248,32)],
    "us_cia_01_high": [(184,49),(71,242),(62,29),(221,151),(213,215)],
    "wto_cia": [(52,235),(20,2),(7,159),(82,177),(29,179)],
    "us_grnberet_01_high": [(12,51),(205,66),(222,248),(180,180),(162,214)],
    "us_infantry_01_high": [(2,2),(138,218),(210,64),(64,85),(131,197)],
    "us_sapper_01_m4": [(196,119),(148,93),(59,174),(137,128),(180,198)],
    "us_sapper_02_mp5": [(196,119),(69,165),(34,219),(171,94),(205,135)],
    "wto_seals_01": [(12,13),(253,174),(132,244),(11,126),(157,227)],
    "us_tank_crew": [(223,202),(217,191),(200,225),(217,191),(221,92)],
    "wt_delta_01_high": [(85,111),(99,68),(101,77),(96,67),(84,183)],
    "wt_delta_02_high": [(79,110),(97,67),(233,8),(97,67),(115,230)],
    "wt_rangers_01_high": [(224,247),(195,143),(199,228),(73,139),(168,59)],
}


def source(name, game):
    rel = DIR / (name + ".mld")
    if name not in ORIGINALS:
        return subprocess.check_output(["git", "show", f"{BASE}:{rel.as_posix()}"], cwd=ROOT)
    original = game / "_wto_vanilla" / rel
    data = (original if original.exists() else game / rel).read_bytes()
    if sha256(data).hexdigest() != ORIGINALS[name]:
        raise ValueError(f"Не совпадает исходник {name}")
    return data


class Uniform(Skin):
    def __init__(self, data, group):
        super().__init__(data, number(data,4)==1)
        textures = re.findall(rb"people\\(\w+)\.tga",data)
        self.colors = (np.array(PALETTE[textures[-1].decode()])+.5)/256
        # У агента в костюме начало координат смещено к тазу.
        self.offset = 800 if group=="us_cia" else 0
        self.original = np.array(self.p)*1000+[0,0,self.offset]
        self.head = self.bone(1700)
        self.chest = self.bone(1350)
        self.bone_id = self.head

    def bone(self,z):
        mask = (abs(self.original[:,0])<130)&(abs(self.original[:,2]-z)<70)
        b,w = (np.array(values)[mask].flatten() for values in (self.b,self.w))
        return int(np.bincount(b,weights=w).argmax())

    def front(self,x,z):
        # Луч в позе привязки даёт положение передней поверхности одежды.
        a,b,c = self.original[self.arrays[b"INDX"]].transpose(1,0,2)
        u,v = b-a,c-a
        det = u[:,0]*v[:,2]-u[:,2]*v[:,0]
        det[abs(det)<1e-6] = np.nan
        dx,dz = x-a[:,0],z-a[:,2]
        s,t = (dx*v[:,2]-dz*v[:,0])/det,(dz*u[:,0]-dx*u[:,2])/det
        return float((a[:,1]+u[:,1]*s+v[:,1]*t)[(s>=0)&(t>=0)&(s+t<=1)].min())

    def face(self,points,color,fabric=False):
        p = np.array(points,float)
        n = unit(np.cross(p[1]-p[0],p[2]-p[0]))
        start = len(self.p)
        for q in p:
            self.p.append((q-[0,0,self.offset])/1000)
            self.n.append(n)
            uv = self.colors[color]
            if fabric:
                # На ткани оставляем зерно исходного материала и швы.
                u,v = (q-p.mean(axis=0))[[0,2]]
                uv = uv+np.array([u,-v])*.072/256
            self.uv.append(uv)
            self.b.append([self.bone_id,255,255,255])
            self.w.append([1.,0.,0.,0.])
        for i in range(1,len(p)-1):
            self.f.append((start,start+i,start+i+1))

    def solid(self,center,size,color,turn=0,bevel=0,tilt=0,fabric=False):
        x,y,z = np.array(size)*.5
        a,b = np.cos(turn),np.sin(turn)
        c,d = np.cos(tilt),np.sin(tilt)
        r = min(bevel,x*.8,z*.8)
        ring = ([(-x+r,-z),(x-r,-z),(x,-z+r),(x,z-r),(x-r,z),(-x+r,z),
                 (-x,z-r),(-x,-z+r)] if r else [(-x,-z),(x,-z),(x,z),(-x,z)])
        def point(i,j,k):
            i,k = c*i-d*k,d*i+c*k
            return np.array([a*i-b*j,b*i+a*j,k])+center
        front = [point(i,-y,k) for i,k in ring]
        back = [point(i,y,k) for i,k in ring]
        self.face(front,color,fabric)
        self.face(back[::-1],color)
        for i in range(len(ring)):
            self.face([front[i-1],back[i-1],back[i],front[i]],color)

    def strap(self,a,b,width,height,color):
        axis = np.subtract(b,a)
        length = np.linalg.norm(axis)
        self.solid(np.add(a,b)*.5,(length+2,width,height),color,
                   turn=np.arctan2(axis[1],axis[0]),tilt=np.arcsin(axis[2]/length))

    def band(self,rx,ry,y,z,color,h,drop=0):
        prev = None
        for t in np.linspace(0,np.pi*2,25):
            x = np.cos(t)
            v = np.sin(t)
            top = z-abs(x)*drop
            section = np.array([((rx+s)*x,y+(ry+s)*v,top+k)
                                for s,k in [(0,0),(0,h),(-12,h),(-12,0)]])
            if prev is not None:
                for i in range(4):
                    self.face([prev[i-1],section[i-1],section[i],prev[i]],color)
            prev = section

    def headset(self,y,width,mic,color):
        for s in (-1,1):
            turn = np.pi*.5*s
            self.solid((s*(width-14),y,1621),(68,36,83),0,turn,16)
            self.solid((s*width,y,1624),(59,20,69),color,turn,15)
            self.solid((s*(width+11),y,1620),(27,6,37),1,turn,7)
            self.strap((s*(width+10),y+9,1631),(s*(width-9),y+7,1685),12,8,1)
        if mic:
            mouth = [24,y-133,1584]
            bend = [82,y-100,1577]
            self.strap([width+6,y-8,1614],bend,7,7,0)
            self.strap(bend,mouth,7,7,0)
            self.solid(mouth,(39,23,21),0,.29,8)

    def goggles(self,y,z,color):
        self.solid((0,y-16,z+8),(30,14,20),color,bevel=5)
        for s in (-1,1):
            self.solid((41*s,y,z),(78,20,56),color,s*.47,12)
            self.solid((44*s,y-9,z),(67,13,44),0,s*.47,9)
            self.solid((46*s,y-15,z+12),(46,3,5),1,s*.47,2)
            self.strap((s*75,y+17,z),(s*100,y+86,z-8),13,24,color)

    def pouch(self,x,z,w,h,color,depth=45):
        y = self.front(x,z)
        angle = x*.002
        for dz,offset,width,height,d,c in [
            (0,0,w,h,depth*2,color),(h*.28,depth,w+3,h*.39,11,3),
            (-h*.04,depth+6,w*.27,h*.50,6,1),(h*.06,depth+10,15,12,5,0)]:
            p = (x+np.sin(angle)*offset,y-np.cos(angle)*offset,z+dz)
            self.solid(p,(width,d,height),c,angle,6 if width>30 else 0,fabric=width>30)

    def harness(self,color,pocket_z):
        for s in (-1,1):
            points = []
            # Лямка входит в верх клапана и повторяет изгиб плеча.
            for x,z in [(105,1494),(102,1465),(99,1440),(90,1360),(84,1260),(81,pocket_z+36)]:
                points.append([s*x,self.front(s*x,z)-5,z])
            for a,b in zip(points,points[1:]):
                # Сохраняем ширину поперёк груди даже на отвесном участке.
                ends = []
                for x,y,z in (a,b):
                    ends.append(np.array([(x-16,y-8,z),(x-16,y+8,z),
                                          (x+16,y+8,z),(x+16,y-8,z)]))
                top,bottom = ends
                for j in range(4):
                    self.face([top[j-1],top[j],bottom[j],bottom[j-1]],color)
                if a==points[0]:
                    self.face(top[::-1],color)
                if b==points[-1]:
                    self.face(bottom,color)
            x,y,z = points[2]
            self.solid((x,y-8,z),(41,19,30),1,bevel=4)
            self.solid((x,y-17,z),(27,4,13),0)

    def customize(self,group,i):
        if group=="us_cia":
            self.solid((81,-10,1628),(19,29,39),0,bevel=7)
            self.strap((81,-7,1620),(70,33,1590),6,6,1)
            self.strap((70,33,1590),(51,31,1520),6,6,1)
            self.bone_id = self.chest
            y = self.front(85,1394)
            self.solid((85,y-3,1394),(47,20,61),0,.18,4)
            self.solid((86,y-13,1394),(40,4,51),4,.18)
            self.solid((85,y-16,1403),(19,4,21),2,.18)
            self.solid((85,y-16,1384),(28,4,4),2,.18)
            return
        if group=="us_green_beret":
            self.band(89,115,0,1701,0,11,12)
            self.solid((30,-112,1741),(45,17,45),2,.34,9)
            self.solid((33,-122,1742),(23,5,26),4,.34,8)
            self.headset(4,87,i in (1,3),2)
        elif group=="us_seal":
            self.band(103,120,-2,1712,2,24,3)
            self.headset(0,89,True,2)
        elif group=="us_cia_op":
            self.goggles(-69,1685,2)
            self.headset(41,99,True,2)
        elif group=="us_tank_crew":
            self.headset(0,119,True,2)
            self.band(121,132,-6,1694,2,17,15)
        elif group=="wt_delta":
            self.headset(0,107,True,2)
            self.band(111,138,-4,1704,1,16,16)
            for s in (-1,1):
                self.solid((s*104,-10,1701),(72,16,25),2,s*np.pi/2,6)
                for yy in (-28,8):
                    self.solid((s*114,yy,1701),(9,6,9),1,s*np.pi/2,3)
        else:
            y = -24 if (group,i) in (("uk_infantry",2),("us_sapper",2)) else 0
            self.band(109,135,y-13,1703,2,19,19)
            # У рейнджеров очки уже надеты на лицо в исходной модели.
            if (group,i) in (("uk_infantry",1),("us_infantry",2)):
                self.goggles(y-129,1727,2)
            if group!="us_infantry":
                self.headset(y,99,group in ("wt_rangers","us_sapper") or i==1,2)
        self.bone_id = self.chest
        if group in ("us_green_beret","us_infantry","us_seal"):
            pocket_z = 1150 if group=="us_green_beret" and i==4 else 1180
            self.harness(2,pocket_z)
            for x in (-81,0,81):
                self.pouch(x,pocket_z,73,125,2)
        elif group=="us_tank_crew":
            self.solid((0,self.front(0,1404),1404),(103,19,26),2,bevel=5)
            self.solid((0,self.front(0,1404)-12,1404),(38,9,31),1,bevel=4)
            self.pouch(80,1357,59,86,2,26)
        elif group=="us_sapper":
            self.pouch(89,1424,63,73,2,29)
            self.pouch(-89,1424,63,73,2,29)
        elif group=="wt_delta":
            for x in (-70,0,70):
                self.pouch(x,1170,64,96,2,39)
        elif group=="uk_infantry":
            self.pouch(81,1368,74,114,2)
            self.pouch(0,1170,53,102,2,34)
        elif group=="wt_rangers":
            self.pouch(0,1369,71,85,2,28)
            self.pouch(0,1166,57,89,2,29)
        elif group=="us_cia_op":
            for x in (-105,105):
                self.pouch(x,1421,57,83,2,31)

    def encode(self):
        out = super().encode()
        # У третьего сапёра свой материал рюкзака. Новые грани продолжают
        # вторую группу, чтобы не менять старые индексы и границы первой.
        if number(self.data,self.data.index(b"MPMR")+12)==2:
            for tag,total in [(b"MTRG",len(self.f)),(b"MTR2",len(self.p))]:
                pos = out.index(tag)
                start = unpack_from(
                    "<H",self.data,self.data.index(tag)+8)[0]
                pack_into("<H",out,pos+8,start)
                pack_into("<H",out,pos+18,total-start)
                if tag==b"MTRG":
                    mt = out.index(b"MTID")+16
                    out[mt+start*2:mt+total*2] = b"\1\0"*(total-start)
        return out


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write",action="store_true")
    parser.add_argument("--game",type=Path,default=Path("D:/Games/Warfare"))
    args = parser.parse_args()
    outputs = {}
    for group,count in GROUPS.items():
        for i in range(1,count+1):
            name = f"{group}_{i:02}"
            raw = source(name,args.game)
            path = ROOT/DIR/(name+".mld")
            if group=="wt_delta" and i>=5:
                parent = "wt_delta_04" if i==5 else "wt_delta_01"
                expected = add_nvg(outputs[parent],False)[0]
            else:
                mesh = Uniform(raw,group)
                mesh.customize(group,i)
                expected = mesh.encode()
            outputs[name] = expected
            if args.write and (not path.exists() or path.read_bytes()==raw):
                path.write_bytes(expected)
            if path.read_bytes()!=expected:
                raise ValueError(path)
            print(name,sha256(expected).hexdigest())
