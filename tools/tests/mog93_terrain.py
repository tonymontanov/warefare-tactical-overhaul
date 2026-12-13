"""Сверка рельефа с сеткой игры и физикой из собранных файлов."""
from pathlib import Path
import struct
import sys
import xml.etree.ElementTree as ET

import numpy as np
from scipy.spatial import cKDTree

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"editor"))
from mog93 import parse, xy
from mog93_terrain import SCALE, STEP, surface, tree


def load(ext):
    return Path('basis/mog93.land'+ext).read_bytes()


rows = ET.parse('basis/scripts/species/landscapes.xml').findall('.//{*}Row')
assert sum([d.text for d in r.iterfind('.//{*}Data')] == ['mog93','mog93.land'] for r in rows) == 1
data, opt, phys, land = map(load, ('.data','.opt','.physx',''))
raw = np.frombuffer(load('.vt'),'<f',offset=8).reshape(1024,1024)
layers = np.frombuffer(land,'u1',5*2048**2,349624).reshape(5,2048,2048)
assert np.all(layers.sum(0)==255)
totals = layers.reshape(5,64,32,64,32).sum((2,4))
grid = np.zeros((129,129),'H')
vertices = np.ndarray((3969,9,10),'<f',data,236,(560,40,4))
x,y = np.rint(vertices[:,:,3:5]/STEP).astype(int).transpose(2,0,1)
grid[y,x] = np.rint(vertices[:,:,5]/SCALE)
tree(land,grid,True)
z = grid*SCALE
assert np.max(abs(raw-surface(z))) < .001
assert np.max(abs(vertices[:,:,5]-z[y,x])) < .001
for i in range(3969):
    y,x = divmod(i,63)
    assert np.array_equal(struct.unpack_from('<5I',data,108+560*i),totals[:,y,x])
    assert struct.unpack_from('<5I',land,48+56*(y*64+x)) in (
        (4,11,18,40,42),(4,11,18,40,71))

offset = 8
for _ in range(struct.unpack_from('<I',opt,4)[0]):
    n,m = struct.unpack_from('<II',opt,offset+8)
    start = offset+44+4*m
    verts = np.frombuffer(opt,'<f',17*n,start).reshape(n,17)
    x,y = np.rint(verts[:,:2]/STEP).astype(int).T
    assert np.max(abs(verts[:,2]-z[y,x])) < .001
    assert np.allclose(np.linalg.norm(verts[:,3:6],axis=1),1)
    offset = start+68*n
assert offset == len(opt)
mesh = np.frombuffer(phys,'<f',14161*3,36).reshape(-1,3)
x,y = np.rint(mesh[:,:2]/STEP).astype(int).T
assert np.max(abs(mesh[:,2]-z[y,x])) < .001
faces = np.frombuffer(phys,'<u2',27848*3,169968).reshape(-1,3)
assert faces.max() < len(mesh)
center = mesh[faces].astype(float).mean(1)
# Проверяем высоту в центрах треугольников, включая чередование диагоналей.
x,y,h = center.T
i,j = x.astype(int),y.astype(int)
a,b = x-i,y-j
interp = (1-b)*((1-a)*raw[j,i]+a*raw[j,i+1])+b*((1-a)*raw[j+1,i]+a*raw[j+1,i+1])
assert np.max(abs(h-interp)) < .01
assert np.ptp(raw[60:280,585:695]) < .01
assert np.ptp(raw[876:934,175:265]) < .01
assert np.ptp(raw[618:726,773:840]) < .03

records = list(parse(Path('basis/spawns/mog93.spawn').read_bytes()))
homes = [r for r in records if r['_kind']=='buildings' and r['_sys'].startswith(
    ('ar_house_city_', 'ar_oldbuilding_', 'ar_chenini_house_', 'ar_shop_', 'ar_cafe_'))]
dist = cKDTree(list(map(xy,homes))).query(list(map(xy,homes)),k=2)[0][:,1]
assert len(homes)>1300 and np.median(dist)<15
spans = []
for r in homes:
    x,y = map(round,xy(r))
    assert abs(r['position']['z']-raw[y,x]) < .001
    spans.append(np.ptp(raw[y-8:y+9,x-8:x+9]))
print('Terrain OK, %d houses, median spacing %.2f m, median / max relief per lot %.2f / %.2f m'
      % (len(homes),np.median(dist),np.median(spans),max(spans)))
assert max(spans)<1.6
