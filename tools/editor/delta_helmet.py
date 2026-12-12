"""Build or verify the raised helmet accessory for the two reviewed Delta meshes."""
import argparse
from hashlib import sha256
from math import cos, sin, tau
from pathlib import Path
from struct import pack, pack_into, unpack_from

SKINS = Path(__file__).resolve().parents[2] / "basis/animations/new/skin"
SOURCES = {
    ("04", "05", ""): "853ee8517d4f7339960d7f72f0301cb3e3f9907c2c3bed986e6582e556a02021",
    ("04", "05", "_lod1"): "115f3429fea8dd856b6aa018a4522ad8d3e7e13700b6a17577bda6a48ca0613c",
    ("01", "06", ""): "f23f9c4816dd6c4adcc7f9a666acf0787ed1bcd2ac5c980164130b288f740175",
    ("01", "06", "_lod1"): "ff576e345fe7dece1f9a09e55231646286207872736dad7df460bf083bf69d31",
}


def accessory(low):
    vertices, triangles = [], []
    # Sample dark cloth, grey trim and a blue-grey glint from the existing atlas.
    palette = [(84, 268), (130, 205), (118, 386), (386, 257), (493, 205)]

    def face(points, normal, color):
        start = len(vertices)
        uv = tuple((v + .5) / 512 for v in palette[color])
        vertices.extend((point, normal, uv) for point in points)
        for i in range(1, len(points) - 1):
            triangles.append((start, start + i, start + i + 1))

    def solid(x, y, z, top, radius, sides, shade, lid):
        if sides == 4:
            w, h = radius
            ring = [(-w, -h), (w, -h), (w, h), (-w, h)]
        else:
            ring = [(radius*cos(tau*i/sides), radius*sin(tau*i/sides)) for i in range(sides)]
        a = [(x+u, y+v, z) for u, v in ring]
        b = [(u, v, top) for u, v, _ in a]
        for i in range(sides):
            dx, dy = (a[i][k] - a[i-1][k] for k in (0, 1))
            length = (dx*dx + dy*dy)**.5
            face([a[i-1], a[i], b[i], b[i-1]], (dy/length, -dx/length, 0), shade)
        face(b, (0, 0, 1), lid)
        face(a[::-1], (0, 0, -1), 0)

    solid(0, -.110, 1.711, 1.766, (.026, .043), 4, 1, 2)
    solid(0, -.149, 1.741, 1.772, (.049, .019), 4, 0, 1)
    for x in (-.033, .033):
        solid(x, -.162, 1.73, 1.821, .024, 6 if low else 8, 1, 3)
        if not low:
            solid(x, -.162, 1.795, 1.814, .027, 8, 0, 2)
            solid(x, -.162, 1.821, 1.823, .017, 8, 3, 4)
    # Tilt both barrels back towards the helmet, rotating the normals too.
    def tilt(x, y, z, cy=0, cz=0):
        y, z = y-cy, z-cz
        return (x, cy+y*cos(.30)+z*sin(.30), cz+z*cos(.30)-y*sin(.30))
    for i in range(48, len(vertices)):
        p, normal, uv = vertices[i]
        vertices[i] = (tilt(*p, -.162, 1.742), tilt(*normal), uv)
    return vertices, triangles


def build(data, low):
    def u32(i):
        return unpack_from("<I", data, i)[0]

    tags = (b"POST", b"INDX", b"MTID", b"MPMR", b"MPM2", b"UV00",
            b"IDNT", b"VNRM", b"LBOM", b"BONS", b"BNWT")
    offsets = {tag: data.index(tag) for tag in tags}
    n = u32(offsets[b"POST"]+12)
    t = u32(offsets[b"MTID"]+12)
    head = max(range(n), key=lambda i: unpack_from("<f", data, offsets[b"POST"]+24+12*i)[0])
    bone = data[offsets[b"BONS"]+16+4*head:][:4]
    weights = data[offsets[b"BNWT"]+16+16*head:][:16]
    if weights != pack("<4f", 1, 0, 0, 0):
        raise ValueError("Unexpected head weights")
    verts, tris = accessory(low)
    v, f = len(verts), len(tris)
    ids = {}
    # IDNT joins vertices split for hard edges. The first occurrence is the representative.
    additions = {
        b"POST": (n, 12, b"".join(pack("<3f", *p) for p, _, _ in verts)),
        b"INDX": (3*t, 2, b"".join(pack("<H", n+i) for tri in tris for i in tri)),
        b"MTID": (t, 2, bytes(2*f)),
        b"UV00": (n, 8, b"".join(pack("<2f", *uv) for _, _, uv in verts)),
        b"IDNT": (n, 4, b"".join(pack("<I", ids.setdefault(p, n+i))
                                for i, (p, _, _) in enumerate(verts))),
        b"VNRM": (n, 12, b"".join(pack("<3f", *normal) for _, normal, _ in verts)),
        b"BONS": (4*n, 1, bone*v),
        b"BNWT": (4*n, 4, weights*v),
    }
    out = bytearray(data)
    inserts = {}
    for tag, (count, stride, extra) in additions.items():
        pos = offsets[tag]
        if u32(pos+12) != count:
            raise ValueError(tag)
        pack_into("<I", out, pos+12, count + len(extra)//stride)
        inserts[pos+16+count*stride] = extra
    pack_into("<I", out, data.index(b"TRLT")+4, n+v)
    for tag, before, extra in [(b"MTRG", t, f), (b"MTR2", n, v)]:
        pos = data.index(tag)+8
        if unpack_from("<H", data, pos)[0] != before:
            raise ValueError(tag)
        pack_into("<H", out, pos, before+extra)

    # All array and animation references are absolute byte offsets, including
    # the 29 FRAT tracks at the end of the lower-detail mesh.
    def moved(pos):
        return pos + sum(len(blob) for end, blob in inserts.items() if end <= pos)

    anim = u32(60)
    # TRLT points to an RFAR directory. Its MPEB entries address the chunk
    # headers, independently of the payload pointers inside those headers.
    directory = u32(data.index(b"TRLT")+16)
    entries = tags[:8] + (b"LCBN",) + tags[8:]
    if data[directory:directory+12] != b"RFAR" + pack("<I", len(entries)) + b"MPEB":
        raise ValueError("Unexpected mesh directory")
    for k, tag in enumerate(entries):
        slot = directory + 12 + k*4
        if u32(slot) != data.index(tag):
            raise ValueError(f"Bad source directory entry {tag}")
        pack_into("<I", out, slot, moved(u32(slot)))
    pointers = [60, anim+24, data.index(b"LCBN")+4] + [i+4 for i in offsets.values()]
    for i in range(u32(anim+24)+8, len(data), 36):
        if data[i:i+4] != b"FRAT":
            raise ValueError("Unexpected animation track")
        pointers.extend(j for j in range(i+12, i+36, 4) if u32(j) != 0xffffffff)
    for i in pointers:
        pack_into("<I", out, i, moved(u32(i)))
    for pos in sorted(inserts, reverse=True):
        out[pos:pos] = inserts[pos]
    for k, tag in enumerate(entries):
        pos = unpack_from("<I", out, directory+12+k*4)[0]
        if out[pos:pos+4] != tag:
            raise ValueError(f"Bad output directory entry {tag}")
    for i in pointers:
        dst = unpack_from("<I", out, moved(i))[0]
        if out[dst:dst+4] != data[u32(i):u32(i)+4] or out[dst:dst+4] not in (b"VLAR", b"RFAR"):
            raise ValueError(f"Bad reference at {i}")
    for tag, (count, stride, _) in additions.items():
        i = offsets[tag]+16
        if out[moved(i):moved(i)+count*stride] != data[i:i+count*stride]:
            raise ValueError(f"Changed original {tag}")
    return out, v, f


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    for (base, variant, suffix), digest in SOURCES.items():
        src = (SKINS / f"wt_delta_{base}{suffix}.mld").read_bytes()
        if sha256(src).hexdigest() != digest:
            raise ValueError("Review updated source mesh before regenerating")
        dst = SKINS / f"wt_delta_{variant}{suffix}.mld"
        result, vertices, faces = build(src, bool(suffix))
        if args.write:
            dst.write_bytes(result)
        if dst.read_bytes() != result:
            raise ValueError(dst)
        print(f"{dst.name} OK (+{vertices} vertices, +{faces} triangles)")
