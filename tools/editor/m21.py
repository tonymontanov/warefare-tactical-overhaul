"""Игровой меш М-21. Сборка из корня проекта с --write, без ключа сверка."""
from io import BytesIO
from pathlib import Path
from struct import pack, pack_into
import argparse
import numpy as np
from PIL import Image

BASIS = Path("basis")
NAME = b"wto_m21_marksman_skin"
TEXTURE = rb"people\wto_m21_woodgrain01.tga"
OFFSET = (.210408, -.000798, .037809)


def atlas():
    y,x = np.indices((256,512))
    rng = np.random.default_rng(21)
    grain = rng.normal(0, 7, x.shape)
    wave = y + 3*np.sin(x*.021+y*.08) + 1.8*np.cos(x*.033-y*.04)
    wood = 8*np.cos(wave*.65)+6*np.sin(wave*1.6)+4*np.cos(wave*2.7)+grain
    colors = np.array([[139,81,44],[83,48,31],[49,55,59],[29,34,41],
                       [90,95,96],[19,22,25],[30,40,36],[30,40,36]])
    pixels = colors[y//32] + np.where(y<64,wood,grain*.62)[:,:,None]
    pixels += np.where(y%32<3,17,np.where(y%32>28,-15,0))[:,:,None]
    # При уменьшении текстуры стекло не должно подхватывать соседний яркий цвет.
    glass = y >= 192
    sheen = 13*np.exp(-((x-251)**2+(y-205)**2)/24)
    pixels[glass] = colors[6]+(sheen[glass]+grain[glass]*.12).astype(int)[:,None]
    return dds(pixels)


def dds(pixels):
    assert pixels.shape == (256,512,3)
    img = Image.fromarray(pixels.clip(0,255).astype("uint8"))
    data = bytearray()
    for level in range(10):
        stream = BytesIO()
        img.resize((max(1,512>>level), max(1,256>>level)),Image.Resampling.LANCZOS).save(
            stream, "DDS", pixel_format="DXT1")
        chunk = stream.getvalue()
        assert chunk[84:88] == b"DXT1"
        data.extend(chunk[128:] if level else chunk)
    pack_into("<I",data,8,0xa1007)
    pack_into("<I",data,20,65536)
    pack_into("<I",data,28,10)
    pack_into("<I",data,108,0x401008)
    return bytes(data)


def geometry():
    vertices, triangles, uv, normals = [], [], [], []

    def face(points, shade):
        p = np.array(points)
        normal = np.cross(p[1]-p[0],p[2]-p[0])
        normal /= np.linalg.norm(normal)
        first = len(vertices)
        for x,y,z in points:
            vertices.append((x,y,z))
            normals.append(normal)
            if shade == 6:
                uv.append((.5+.60*y, .8125-.60*(z-.110)))
            else:
                uv.append((.5+.86*x, (shade+.5+.37*np.sin(z*12+y*21))/8))
        for i in range(1,len(points)-1):
            triangles.append((first,first+i,first+i+1))

    def loft(rows, shade, sides=8, cap=None):
        angle = (np.arange(sides)+.5)*np.pi*2/sides
        c,s = np.cos(angle)/np.cos(np.pi/sides),np.sin(angle)/np.cos(np.pi/sides)
        rings = [[(x,w*a,z+h*b) for a,b in zip(c,s)] for x,z,w,h in rows]
        face(rings[0][::-1], shade)
        for left,right in zip(rings,rings[1:]):
            for i in range(sides):
                face([left[i-1],left[i],right[i],right[i-1]],shade)
        face(rings[-1], shade if cap is None else cap)

    def bar(x, end, z, width, height, color):
        loft([(x,z,width,height),(end,z,width,height)],color,4)

    # Контуры в локальном пространстве игрового узла. Палитра полосами в одном атласе.
    loft([(-.51,-.059,.022,.061),(-.49,-.059,.024,.062)],5)
    loft([(-.49,-.059,.024,.061),(-.30,-.037,.023,.052),
          (-.253,-.048,.021,.036),(-.216,-.060,.019,.028),
          (-.172,-.031,.020,.034),(-.132,-.016,.025,.039),
          (.048,-.010,.026,.031),(.224,.001,.019,.021)],0)
    loft([(-.46,.001,.019,.010),(-.417,.007,.022,.017),(-.302,.010,.022,.018),
          (-.279,.004,.021,.015)],1)
    bar(-.153,.038,.030,.023,.022,2)
    bar(-.153,-.119,.056,.025,.009,3)
    bar(-.088,.053,.048,.019,.008,4)
    loft([(.034,.026,.024,.016),(.199,.026,.021,.015),(.223,.024,.018,.012)],1)
    bar(.206,.229,.012,.022,.030,3)
    loft([(.225,.028,.011,.011),(.468,.028,.010,.010)],2)
    loft([(.223,.003,.009,.009),(.376,.006,.009,.009)],3)
    bar(.365,.383,.020,.014,.026,2)
    bar(.374,.385,.055,.006,.016,3)
    loft([(.458,.028,.014,.014),(.516,.028,.014,.014)],3,8,5)
    for x in (.46,.475,.49):
        loft([(x,.028,.015,.015),(x+.004,.028,.015,.015)],4)
    loft([(-.061,-.070,.019,.048),(.002,-.079,.019,.054)],2,4)
    bar(-.063,.004,-.124,.021,.007,3)
    for x in (-.049,-.032,-.015):
        bar(x,x+.005,-.078,.020,.034,3)
    bar(-.145,-.064,-.075,.008,.005,3)
    bar(-.153,-.142,-.061,.009,.017,3)
    bar(-.078,-.069,-.055,.009,.022,3)
    for x in (-.100,.010):
        bar(x,x+.020,.079,.016,.028,3)
    loft([(-.195,.110,.024,.024),(-.130,.110,.024,.024),(-.115,.110,.016,.016),
          (.037,.110,.016,.016),(.088,.110,.032,.032),(.128,.110,.032,.032)],3,12,6)
    for x,r in [(-.190,.026),(-.106,.020),(.004,.020),(.117,.034)]:
        loft([(x,.110,r,r),(x+.010,.110,r,r)],2,12)
    bar(-.056,-.030,.133,.019,.012,2)
    return (np.asarray(vertices,'<f'),np.asarray(triangles,'<H'),
            np.asarray(uv,'<f'),np.asarray(normals,'<f'))


def mlms(mesh=None, name=NAME, texture=TEXTURE, offset=OFFSET):
    # Смещения в этом шаблоне рассчитаны на строки заданной длины.
    assert len(name)==len(NAME) and len(texture)==len(TEXTURE)
    v,t,uv,normals = geometry() if mesh is None else mesh
    ids = {}
    identity = [ids.setdefault(tuple(point),i) for i,point in enumerate(v)]
    arrays = [(b'POST',len(v),v.tobytes()),(b'INDX',t.size,t.tobytes()),
              (b'MTID',len(t),bytes(2*len(t))),
              (b'MPMR',1,b'MTRG'+pack('<3H',0,0,len(t))),
              (b'MPM2',1,b'MTR2'+pack('<3H',0,0,len(v))),
              (b'UV00',len(v),uv.tobytes()),(b'IDNT',len(v),np.array(identity,'<I').tobytes()),
              (b'VNRM',len(v),normals.tobytes())]
    # MLMS v2, один материал, неподвижная дорожка и смещения от начала файла.
    out = bytearray()
    def emit(*values):
        for val in values:
            out.extend(val if isinstance(val,bytes) else pack('<I',val))
    null = 0xffffffff
    emit(b'MLMS',2,20,b'STRT',68,b'RFAR',2,b'MSEX',40,56,b'MGEO',161,269,333,
         b'ANIM',0,null,b'VLAR',85,b'Anim-1\0BaseTexture\0Default Name\0',name,b'\0',texture,b'\0')
    assert len(out)==161
    emit(b'VLAR',1,b'FRAMSTRF',108,null,pack('<16f',1,0,0,0,0,1,0,0,0,0,1,0,*offset,1),
         317,b'OPTS',261,b'VLAR',0,b'VLAR',1,b'MSPCSTRF',108,b'TRLT',len(v),4,null,
         365,b'OPTS',null,b'RFAR',1,b'MSPC',277,b'VLAR',1,b'MSMTSTRF',95,445,
         b'OPTS',null,b'RFAR',8,b'MPEB',bytes(32),b'STROSTRF',130,b'VLAR',1,
         b'OPTNSTRF',83,409,b'VLAR',1,b'MSASSMPLOPTS',421)
    assert len(out)==469
    for i,(tag,count,data) in enumerate(arrays):
        pack_into('<I',out,377+4*i,len(out))
        emit(tag,len(out)+8,b'VLAR',count,data)
    tail = len(out)
    pack_into('<I',out,60,tail)
    duration = pack('<f',47.84)
    emit(b'VLAR',1,b'ANTRSTRF',76,duration,tail+132,b'VLAR',2,0,duration,
         b'VLAR',2,pack('<3f',*offset)*2,b'VLAR',2,0,duration,b'VLAR',2,
         pack('<4f',0,0,0,1)*2,b'VLAR',1,b'FRATSTRF',108,tail+28,tail+44,tail+28,tail+92,null,null)
    assert len(out)==tail+176 and t.max()<len(v)
    print(len(v),"vertices,",len(t),"triangles")
    return bytes(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write",action="store_true")
    args = parser.parse_args()
    # Сохраняем игровой интерфейс анимации и имена точек существующей роли.
    files = {"models/other/wto_m21.mld":mlms(),
             "textures/people/wto_m21_woodgrain01.dds":atlas(),
             "scripts/lboxes/models/other/wto_m21.lbox":
             Path("D:/Games/Warfare/basis/scripts/lboxes/models/other/m16lcu.lbox").read_bytes()}
    for name,content in files.items():
        path = BASIS/name
        if args.write:
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(content)
        assert path.read_bytes()==content,path
