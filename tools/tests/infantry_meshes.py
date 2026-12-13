"""Проверка игровых ссылок и двоичных моделей союзной пехоты и оружия."""
import re
from pathlib import Path
from struct import unpack_from
from xml.etree import ElementTree

import numpy as np


def models(path, column):
    for row in ElementTree.parse(path).findall(".//{*}Row"):
        index = 0
        name = None
        for cell in row.findall("{*}Cell"):
            index = int(cell.get("{urn:schemas-microsoft-com:office:spreadsheet}Index", index + 1))
            if index == 1:
                name = cell.findtext("{*}Data")
            if index == column and name:
                yield name, cell.findtext("{*}Data", "")
                break


def check_mesh(root, path, skin):
    data = path.read_bytes()

    def u(pos):
        return unpack_from("<I", data, pos)[0]

    def expect(pos, tag):
        assert data.startswith(tag, pos), (path, pos, tag)

    expect(0, b"MLMS")
    textures = re.findall(rb"people\\(\w+)\.tga\x00", data)
    assert len(textures) == (2 if path.stem == "us_sapper_03" else 1), path
    for texture in textures:
        rel = Path("textures/people") / (texture.decode("ascii") + ".dds")
        dds = root / rel
        if not dds.exists() and texture in (b"us_cia_01_high", b"us_infantry_01_high"):
            dds = Path("D:/Games/Warfare/basis") / rel
        with dds.open("rb") as stream:
            assert stream.read(4) == b"DDS ", dds
    assert u(4) in (1, 2)
    trlt = data.index(b"TRLT")
    vertices = u(trlt + 4)
    directory = u(trlt + 16)
    expect(directory, b"RFAR")
    expect(directory + 8, b"MPEB")
    tags = b"POST INDX MTID MPMR MPM2 UV00 IDNT VNRM".split()
    if u(4) == 1:
        tags.remove(b"MPM2")
        tags.remove(b"IDNT")
    if skin:
        tags.extend(b"LCBN LBOM BONS BNWT".split())
    assert u(directory + 4) == len(tags), path
    offsets = {}
    for i, tag in enumerate(tags):
        pos = u(directory + 12 + 4*i)
        expect(pos, tag)
        assert u(pos + 4) == pos + 8, (path, tag)
        expect(pos + 8, b"RFAR" if tag == b"LCBN" else b"VLAR")
        offsets[tag] = pos + 16

    def array(tag, dtype, width, count):
        start = offsets[tag]
        assert u(start - 4) == count, (path, tag)
        values = np.frombuffer(data, dtype, count * width, start)
        assert np.isfinite(values).all(), (path, tag)
        return values.reshape(count, width)

    array(b"POST", "<f", 3, vertices)
    array(b"UV00", "<f", 2, vertices)
    normals = array(b"VNRM", "<f", 3, vertices)
    assert np.allclose(np.linalg.norm(normals, axis=1), 1, atol=1e-4), path
    faces = u(offsets[b"MTID"] - 4)
    assert array(b"INDX", "<H", 1, 3 * faces).max() < vertices, path
    materials = array(b"MTID", "<H", 1, faces)

    def ranges(tag, label, total):
        assert u(offsets[tag] - 4) == len(textures), path
        cursor = 0
        for i in range(len(textures)):
            mark, material, start, count = unpack_from("<4s3H", data, offsets[tag] + i*10)
            assert (mark, material, start) == (label, i, cursor) and count, path
            cursor += count
            if tag == b"MPMR":
                assert (materials[start:cursor] == material).all(), path
        assert cursor == total, path

    ranges(b"MPMR", b"MTRG", faces)
    if u(4) == 2:
        ranges(b"MPM2", b"MTR2", vertices)
        assert array(b"IDNT", "<I", 1, vertices).max() < vertices, path
    if skin:
        bones = u(offsets[b"LCBN"] - 4)
        expect(offsets[b"LCBN"], b"FRAM")
        for i in range(bones):
            expect(u(offsets[b"LCBN"] + 4 + 4*i), b"FRAM")
        array(b"LBOM", "<f", 16, bones)
        indices = array(b"BONS", "B", 1, 4 * vertices)
        weights = array(b"BNWT", "<f", 1, 4 * vertices)
        assert (indices[weights > 0] < bones).all(), path
        assert np.allclose(weights.reshape(-1, 4).sum(axis=1), 1), path
    anim = u(60)
    expect(anim, b"VLAR")
    expect(anim + 8, b"ANTR")
    tracks = u(anim + 24)
    expect(tracks, b"VLAR")
    if skin:
        static = {"us_cia_op_01", "wt_delta_01", "wt_delta_04", "wt_delta_05", "wt_delta_06",
                  "us_pmc_01", "us_pmc_02", "us_pmc_03", "us_pmc_06"}
        expected_tracks = 21 if path.stem.startswith(("uk_infantry_", "us_sapper_")) else 29
        if path.stem in static:
            expected_tracks = 0
    else:
        expected_tracks = 1
    assert u(tracks + 4) == expected_tracks, path
    for i in range(u(tracks + 4)):
        pos = tracks + 8 + 36 * i
        expect(pos, b"FRATSTRF")
        for field in range(pos + 12, pos + 36, 4):
            if u(field) != 0xffffffff:
                expect(u(field), b"VLAR")
        if not skin:
            for field in (pos + 12, pos + 20):
                times = u(field)
                assert u(times + 4) == 2 and u(times + 8) == 0, path
                assert u(times + 12) == u(anim + 20), path
    print(path.name, vertices, faces, u(tracks + 4))


def check(root):
    species = root / "scripts/species"
    guns = dict(models(species / "guns.xml", 22))
    expected = dict(inf_m4="m4", wto_inf_m4_opt="m4lcu", inf_m4lcu="m4lcu",
                    inf_m16="m16", wto_inf_m16_opt="m16lcu", inf_m16lcu="m16lcu",
                    inf_minimi="minimi", wto_inf_minimi_opt="wto_m240_opt",
                    inf_minimi_optics="wto_m249", wto_inf_minimi_optics_opt="wto_m249_opt",
                    inf_m60="minimi", inf_m21="wto_m21")
    for name, mesh in expected.items():
        assert guns[name] == f"models/other/{mesh}.mld", name
    print("MLD / vertices / triangles / tracks")
    for mesh in sorted(set(expected.values())):
        check_mesh(root, root / f"models/other/{mesh}.mld", False)
    skins = {mesh for name, mesh in models(species / "humans.xml", 13)
             if name.startswith(("us_", "wto_", "sw_"))}
    groups = dict(us_pmc=6, us_cia=1, us_cia_op=1, us_green_beret=4, us_seal=1, us_tank_crew=4,
                  us_infantry=2, uk_infantry=3, us_sapper=3, wt_delta=6, wt_rangers=3)
    wanted = {f"{group}_{i:02}" for group, n in groups.items() for i in range(1, n+1)}
    assert skins == wanted, skins ^ wanted
    for mesh in sorted(skins):
        directory = root / "animations/new/skin"
        check_mesh(root, directory / f"{mesh}.mld", True)
        if mesh in ("us_pmc_04", "us_pmc_05"):
            check_mesh(root, directory / f"{mesh}_lod1.mld", True)


if __name__ == "__main__":
    import sys
    check(Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2] / "basis")
