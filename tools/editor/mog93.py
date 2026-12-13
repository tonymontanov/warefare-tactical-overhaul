"""Сборка «Могдадишо 93» из карт мода и высот установленной игры.

Из корня репозитория: python tools/editor/mog93.py [--write]
По умолчанию сверяет файлы, без записи. Требуются Pillow, numpy, scipy.
"""
import argparse
import io
import itertools
import math
from pathlib import Path
import random
import struct
import sys
import xml.etree.ElementTree as ET

from PIL import Image, ImageDraw

SPAWNS = Path("basis/spawns")
ZONES = {
    "mog100_base": (640, 90, 24),
    "mog101_pad": (640, 130, 16),
    "mog102_lz": (464, 234, 40),
    "mog103_hotel": (354, 346, 40),
    "mog104_super61": (268, 461, 40),
    "mog105_super64": (571, 490, 35),
    "mog106_convoy": (553, 140, 30),
    "mog107_stadium": (244, 865, 48),
    "mog108_market": (309, 293, 20),
    "mog109_alley": (378, 501, 18),
    "mog110_road": (257, 741, 18),
    "mog111_lz2": (421, 368, 40),
    "mog113_south": (665, 521, 20),
    "mog116_pad": (640, 170, 16),
    "mog117_pad": (640, 210, 16),
    "mog118_mg": (397, 213, 32),
    "mog119_cross": (332, 413, 26),
    "mog120_k4": (553, 262, 30),
    "startpoint": (640, 90, 2),
}
HEADER = b"\0\0\0\0DTA\0"


def parse(data):
    """Храним исходные байты, чтобы не менять незатронутые записи редактора."""
    stream = io.BytesIO(data)

    def number():
        return struct.unpack("<I", stream.read(4))[0]

    def string():
        start = stream.tell()
        end = data.index(b"\0", start)
        stream.seek(end + 1)
        return data[start:end].decode("latin1")

    def fields():
        obj = {}
        for _ in range(number()):
            name = string()
            kind = number()
            if kind == 0:
                value = number()
            elif kind == 1:
                value = struct.unpack("<f", stream.read(4))[0]
            elif kind == 2:
                value = string()
            elif kind == 4:
                value = fields()
            else:
                raise ValueError(kind)
            obj[name] = value
        return obj

    assert number() == 1
    for _ in range(number()):
        offset = stream.tell()
        assert stream.read(8) == HEADER
        obj = fields()
        obj["_raw"] = data[offset:stream.tell()]
        category, obj["_sys"] = obj["script_id"].split("#", 1)
        obj["_kind"] = category.split("/")[-1].removesuffix(".txt")
        yield obj
    assert not stream.read()


def serialize(obj):
    out = bytearray()

    def fields(values):
        items = [(k, v) for k, v in values.items() if not k.startswith("_")]
        out.extend(struct.pack("<I", len(items)))
        for key, value in items:
            out.extend(key.encode("latin1") + b"\0")
            if isinstance(value, int):
                out.extend(struct.pack("<II", 0, value))
            elif isinstance(value, float):
                out.extend(struct.pack("<If", 1, value))
            elif isinstance(value, str):
                out.extend(struct.pack("<I", 2) + value.encode("latin1") + b"\0")
            else:
                out.extend(struct.pack("<I", 4))
                fields(value)

    fields(obj)
    return HEADER + out


def xy(d):
    p = d["position"]
    return p["x"], p["y"]


def build(terrain):
    """Устанавливаем объекты на новом рельефе."""
    from mog93_squads import squads
    from mog93_city import avenues, central, houses, local, market
    from mog93_details import decorate
    data = terrain if isinstance(terrain, bytes) else terrain.read_bytes()
    assert struct.unpack_from("<II", data) == (1024, 1024)

    def position(x, y):
        z, = struct.unpack_from("<f", data, 8 + 4 * (round(y) * 1024 + round(x)))
        return dict(x=float(x), y=float(y), z=z)

    def read(name):
        return list(parse((SPAWNS / (name + ".spawn")).read_bytes()))

    coast, city, airport = map(read, ("region1", "missionN2", "mission_airport"))
    out = []
    seed = random.Random(19931003)
    entity = itertools.count(100)
    next_id = entity.__next__
    for d in coast:
        if d["_kind"] == "landscapes":
            out.append(serialize(dict(d, script_id="scripts/species/landscapes.txt#mog93")))
        if d["_kind"] in { "$water", "$bloom", "$setpool"}:
            out.append(d["_raw"])
        if d["_kind"] == "$grass":
            out.append(serialize(dict(d, spawn_name=r"spawns\mog93.spawn")))

    # Без старых запретов проезда на месте холмов. Линия по урезу новой воды.
    point = next(d for d in coast if d["_kind"] == "$spline_point")
    link = next(d for d in coast if d["_kind"] == "$passblock")
    prev = None
    for y in [*range(0,1024,8),1023]:
        x = next(i for i in range(720,1000) if position(i,y)["z"] <= 12.02)
        ref = next_id()
        out.append(serialize(dict(point, entity_id=ref, position=position(x-2,y))))
        if prev is not None:
            out.append(serialize(dict(link, passblock_link_id1=prev, passblock_link_id2=ref)))
        prev = ref

    circle = next(d for d in coast if d.get("name") == "startpoint")
    for name, (x, y, radius) in ZONES.items():
        out.append(serialize(dict(circle, name=name, position=position(x, y), team="usa",
                                  radius=float(radius))))

    models = {d["_sys"]: d for d in airport + city + coast + [
              r for r in read("mission11a") if "main_building" in r] if d["_kind"] == "buildings"
              and "group_id" not in d and "has_crew" not in d and "health" not in d}
    point = next(d for d in coast if d["_kind"] == "$spline_point")
    pad = next(d for d in airport if d.get("texture") == "decals/vertal0")
    streets = []

    def road(style, *path):
        template = next(d for d in coast if d.get("texture", "").startswith("roads/roads/" + style + "/"))
        anchors = []
        for x, y in path:
            anchor = next_id()
            out.append(serialize(dict(point, entity_id=anchor, position=position(x, y))))
            anchors.append(str(anchor))
        out.append(serialize(dict(template, points_id=" ".join(anchors))))
        for a, b in zip(path, path[1:]):
            streets.append((a, b, 10 if style.startswith("2") else 4 if "offroad" in style else 6))

    def place(model, x, y, angle=0, name=""):
        half = math.radians(angle) / 2
        rotation = dict(x=0., y=0., z=math.sin(half), w=math.cos(half))
        obj = dict(models[model], entity_id=next_id(), orientation=rotation,
                   position=position(x, y), tractor_link_id=0, trailer_link_id=0)
        obj.pop("name", None)
        if name:
            obj["name"] = name
        if not model.startswith(("us_", "airport_")):
            obj["team"] = "civilian"
        out.append(serialize(obj))
        return obj["entity_id"]

    def decal(name, x, y, sx, sy, angle=0):
        half = math.radians(angle) / 2
        rotation = dict(x=0., y=0., z=math.sin(half), w=math.cos(half))
        out.append(serialize(dict(pad, texture="decals/" + name, position=position(x, y),
                                  orientation=rotation, scale=dict(x=sx, y=sy, z=0.))))

    # У деревянных секций нет точек cover. Оставляем бетон у стадиона.
    wood = next(d for d in coast if d.get("fence_name", "").startswith("zab_der_set_01_"))
    cement = next(d for d in coast if d.get("fence_name", "").startswith("zab_beton_set_03_"))

    def fence(start, end, concrete=False):
        first, last = next_id(), next_id()
        for ref, pos in ((first, start), (last, end)):
            out.append(serialize(dict(point, entity_id=ref, position=position(*pos))))
        out.append(serialize(dict(cement if concrete else wood, team="civilian",
                                  fence_link_id1=first, fence_link_id2=last)))

    avenues(road)
    # Площадки, ангар и лагерь аэродрома на юго-западе, параллельно берегу.
    road("2road_set_01", (680, 15), (680, 35), (680, 275), (680, 300))
    for y in range(50, 270, 15):
        decal("parking_line_decal_01", 680, y, 1.2, 1.8, 90)
    for y in (30, 284):
        for offset in (-6, -4, -2, 2, 4, 6):
            decal("parking_line_decal_01", 680 + offset, y, 1.6, 3.2, 90)
    for y in (90, 130, 170, 210):
        out.append(serialize(dict(pad, position=position(640, y))))
    place("airport_visor", 637, 260)
    place("airport_radar_03", 618, 231)
    place("airport_radar_02", 638, 52)
    place("us_mil_hangar_02", 595, 56, 90)
    place("us_mil_hangar_02", 595, 258, 90)
    for y in (85, 100, 115, 130, 164, 179, 194, 209):
        place("us_mil_tent_01", 594, y, 90)
        place("us_crate_01", 601, y + 3)
        place("us_crate_02", 601, y + 5)
        place("us_pm_barrier", 581, y)
    for y in range(75, 235, 13):
        if not 135 < y < 160:
            place("us_mil_container_02", 613, y, 90)
    for y in (70, 111, 150, 191, 230):
        for x in (622, 658):
            place("com_street_lamp03", x, y)

    # Четыре этажа на углу Hawl Wadag. Высадки — на двух жилых крышах.
    place("ar_house_city_15", 340, 322, 198, name="mog112_olympic")
    place("ar_house_city_01", *central(52, -122), 18, name="mog114_roof")
    place("ar_house_city_02", *central(52, 18), 18, name="mog115_roof")
    out.extend(squads(position, next_id, [
        ("mog93_delta", "assault", 339, 338, "royal_family"),
        ("mog93_gordon", "gordon", 547, 482, "abandoned"),
        ("mog93_shughart", "shughart", 595, 498, "abandoned"),
    ]))
    market(place)
    # Мечеть и четыре угловых минарета в квартале у National Street.
    sanctuary = local((333, 523), 18)
    place("ar_mechet_03", 333, 523, 18)
    for u in (-13, 13):
        for v in (-10.5, 10.5):
            place("ar_mechet_03_tower", *sanctuary(u, v), 108 if u > 0 else -72)

    # Привязка пирсов и причальных кранов к реальным отметкам уреза воды.
    for d in coast:
        if d["_kind"] == "buildings" and d["_sys"].startswith(("port_", "kran_port", "ar_mayak")):
            obj = dict(d, entity_id=next_id(), tractor_link_id=0, trailer_link_id=0)
            if d["_sys"].startswith(("kran_port", "ar_mayak")):
                obj["position"] = position(*xy(d))
            obj.pop("name", None)
            out.append(serialize(obj))
    for x in (766, 787, 810, 823):
        for y in range(632, 732, 4):
            if abs(y - 698) > 10 and seed.random() > .15:
                place(seed.choice(("container_red", "container_yellow")), x, y, 180)

    # Стадион и лагерь на северо-востоке. Западные ворота выходят на дорогу.
    decal("mog93_pitch", 220, 905, 3.8, 3.8)
    for x in (176, 264):
        for y in (878, 932):
            place("com_street_lamp04", x, y)
    for x in range(185, 258, 4):
        for y, angle in ((880, 0), (883, 0), (926, 180), (929, 180)):
            if abs(x - 221) > 5:
                place("com_bench03", x, y, angle)
    for x in (180, 260):
        for y in range(886, 926, 8):
            place("us_pm_barrier", x, y, 90)
    for x in (189, 204, 219):
        place("us_mil_tent_02", x, 841, -90)
        place("us_crate_02", x, 848)
        place("us_mil_tent_01", x, 820)
    decal("mog93_un", 205, 830, 2.4, 2.4)
    for x in (181, 198, 213, 230, 255):
        place("tr_palm03_01", x, 872)
    for y in (875, 935):
        for x in (175, 228):
            fence((x, y), (x+37, y), True)
    for x in (173, 267):
        fence((x, 876), (x, 934), True)

    houses(place, fence, position, streets, ZONES, models)
    records = list(parse(struct.pack("<II", 1, len(out)) + b"".join(out)))
    decorate(records, position, next_id, place, decal, road, out, models)
    for d in coast:
        if d["_kind"] == "$pointsound" and d.get("name", "").split("\\")[0] in {
                "wind", "birds", "insects", "natural", "water"}:
            pos = position(*xy(d))
            pos["z"] = max(pos["z"], 12.02) + 4
            out.append(serialize(dict(d, entity_id=next_id(), position=pos)))
    return struct.pack("<II", 1, len(out)) + b"".join(out)


def check_cover(records, base):
    """Пространственный индекс logic.dll вмещает 32768 точек cover."""
    from functools import lru_cache

    @lru_cache(None)
    def model(name):
        path = base / "scripts/lboxes/models/buildings" / (name + ".lbox")
        if not path.exists():
            # У части декора нет файла с таким именем. Закладываем запас.
            return 8, None
        rows = [line.split(b"\t") for line in path.read_bytes().splitlines()]
        covers = sum(row[1:2] == [b"cover"] for row in rows)
        width = next((float(row[5].split()[0]) for row in rows
                      if row[1:2] == [b"fence"]), None)
        return covers, width

    points = {d["entity_id"]: xy(d) for d in records if d["_kind"] == "$spline_point"}
    objects = sum(model(d["_sys"])[0] for d in records if d["_kind"] == "buildings")
    fences = 0
    for d in records:
        if d["_kind"] != "$fence":
            continue
        length = math.dist(*(points[d["fence_link_id"+i]] for i in ("1", "2")))
        variants = [model(name) for name in d["fence_name"].split(";")]
        if not all(width and width > 0 for _, width in variants):
            raise ValueError(d["fence_name"])
        segments = math.ceil(length/min(width for _, width in variants))
        fences += segments*max(n for n, _ in variants)
    print("cover estimate:", objects, "+", fences, "=", objects+fences, "/ 32768")
    # Оставляем запас на объекты, создаваемые после старта уровня.
    if objects+fences > 28000:
        raise ValueError("Слишком много точек укрытия на карте mog93")


def check(records):
    assert [d["spawn_name"] for d in records if d["_kind"] == "$grass"] == [r"spawns\mog93.spawn"]
    assert math.dist(ZONES["mog104_super61"][:2], ZONES["mog107_stadium"][:2]) > 400
    ids = [d["entity_id"] for d in records if "entity_id" in d]
    assert len(ids) == len(set(ids))
    points = {d["entity_id"]: xy(d) for d in records if d["_kind"] == "$spline_point"}
    poles = {d["entity_id"] for d in records if d["_kind"] == "buildings"}
    for d in records:
        for i in d.get("points_id", "").split():
            assert int(i) in points
        if d["_kind"] == "$power_line":
            assert all(d[k] in poles for k in ("power_line_link_id1", "power_line_link_id2"))
        for key in ("passblock_link_id1", "passblock_link_id2", "fence_link_id1", "fence_link_id2"):
            if key in d:
                assert d[key] in points
        if d["_kind"] == "$passblock":
            # Все пути между игровыми целями лежат внутри этого прямоугольника,
            # кроме аэропорта, для которого оставлена отдельная полоса.
            a, b = [points[d["passblock_link_id" + i]] for i in ("1", "2")]
            for i in range(1 + math.ceil(math.dist(a, b))):
                t = i / max(1, math.ceil(math.dist(a, b)))
                x, y = [u + (v-u)*t for u, v in zip(a, b)]
                assert not (243 < x < 684 and 255 < y < 902), (x, y)
                assert not (345 < x < 669 and 154 < y <= 255), (x, y)
    names = {d["name"] for d in records if d["_kind"] == "trigger_zones"}
    assert names == set(ZONES)
    buildings = {d["name"]: d for d in records if d["_kind"] == "buildings" and d.get("name")}
    for zone, name in (("mog102_lz", "mog114_roof"), ("mog111_lz2", "mog115_roof"),
                       ("mog103_hotel", "mog112_olympic")):
        x, y, radius = ZONES[zone]
        assert math.dist((x, y), xy(buildings[name])) < radius
    params = ET.parse(SPAWNS / "mog93.triggers").iter("Param")
    references = {v.strip() for p in params for v in (p.text or "").split(",")
                  if v.strip().startswith("mog1")}
    expected = names - {"startpoint"} | set(buildings)
    assert references == expected, references ^ expected
    print(len(records), "records,", len(ids), "unique IDs,", len(names), "zones")


def minimap(records, terrain):
    """План по высотам и координатам карты, справа восток."""
    data = terrain if isinstance(terrain, bytes) else terrain.read_bytes()
    sea = next(d["position"]["z"] for d in records if d["_kind"] == "$water")
    plan = Image.new("RGBA", (1024, 1024))
    pixels = plan.load()
    for x in range(1024):
        for y in range(1024):
            h, = struct.unpack_from("<f", data, 8 + 4*(y*1024+x))
            if h < sea:
                color = (54 + int(h*3), 91 + int(h*3), 99 + int(h*3))
            elif h < sea + 3:
                color = (206, 181, 133)
            else:
                value = min(40, max(-5, int(h)-25))
                color = (184-value, 152-value, 101-value//2)
            pixels[y, x] = (*color, 255)
    draw = ImageDraw.Draw(plan)
    points = {d["entity_id"]: xy(d)[::-1] for d in records if d["_kind"] == "$spline_point"}
    for d in records:
        if d["_kind"] == "$spline_decal":
            path = [points[int(i)] for i in d["points_id"].split()]
            if d.get("road_type") == "footway":
                draw.line(path, "#a58b6d", 2)
            elif "offroad" in d["texture"]:
                draw.line(path, "#c8aa79", 7)
            else:
                draw.line(path, "#786e60", 17 if "/2road" in d["texture"] else 10)

        elif d["_kind"] == "$fence":
            draw.line((points[d["fence_link_id1"]], points[d["fence_link_id2"]]), "#786449", 1)
    draw.rectangle((66, 572, 236, 664), "#948572")
    draw.rectangle((15, 670, 300, 690), "#5b5750")
    for y in range(24, 288, 16):
        draw.line((y, 680, y+8, 680), "#eee8d7", 3)
    draw.rectangle((884, 181, 925, 259), "#787953", "#e7d4a0", 2)
    draw.line((884, 220, 925, 220), "#e7d4a0", 2)
    draw.ellipse((897, 213, 911, 227), outline="#e7d4a0", width=2)
    draw.rectangle((813, 181, 849, 226), "#728d9b")
    draw.rectangle((614, 753, 737, 844), "#998a72")
    draw.rectangle((627, 842, 723, 865), "#6f665b")
    for d in records:
        if d["_kind"] != "buildings":
            continue
        x, y = xy(d)
        model = d["_sys"]
        if model.startswith("tr_"):
            draw.ellipse((y-3, x-3, y+3, x+3), "#676438")
        elif model.startswith("container_"):
            draw.rectangle((y-1, x-5, y+1, x+5), "#855747" if "red" in model else "#bc914d")
        elif "main_building" in d or model.startswith(("ar_house_city", "us_mil_", "ar_awning", "ar_chenini")):
            r = 8 if "main_building" in d else 4
            color = "#cbaa7d" if not model.startswith("us_") else "#868058"
            if d.get("name") == "mog112_olympic":
                color, r = "#e5be82", 11
            if model.startswith("ar_chenini"):
                color, r = "#b8946b", 7
            if model.startswith("ar_oldbuilding"):
                color, r = "#ad8963", 4 if model.endswith("08") else 6
            if model.startswith("ar_mechet_03"):
                color, r = "#e2d4b8", 3 if "tower" in model else 11
            q = d["orientation"]
            a = 2*math.atan2(q["z"], q["w"])
            c, s = math.cos(a), math.sin(a)
            corners = [(y+i*s+j*c, x+i*c-j*s) for i,j in
                       ((-r,-r), (-r,r), (r,r), (r,-r))]
            draw.polygon([(u+2,v+2) for u,v in corners], "#514334")
            draw.polygon(corners, color, outline="#70563c")
    for y in (90, 130, 170, 210):
        draw.ellipse((y-12, 628, y+12, 652), "#655f52", "#ede0ac", 2)
        draw.line((y-4, 634, y-4, 646), "#fff6c4", 3)
        draw.line((y+4, 634, y+4, 646), "#fff6c4", 3)
        draw.line((y-4, 640, y+4, 640), "#fff6c4", 3)
    return plan


def tga(plan, size):
    buf = io.BytesIO()
    plan.resize((size, size), Image.Resampling.LANCZOS).save(
        buf, "TGA", orientation=1, id_section=b"WTO Mog93 map")
    return buf.getvalue().removesuffix(bytes(8) + b"TRUEVISION-XFILE.\0")


def markings():
    # Формат аэропортовой разметки vertal0.tga: BGRA32 снизу вверх, без сжатия.
    pitch = Image.new("RGBA", (1024, 512), (0, 0, 0, 0))
    lines = ImageDraw.Draw(pitch)
    white = (246, 235, 208, 236)
    for x in range(8, 1016, 72):
        lines.rectangle((x, 6, min(x+71, 1016), 506),
                        (106 + x//72 % 2 * 7, 119, 68, 182))
    lines.rectangle((28, 22, 996, 490), outline=white, width=4)
    lines.line((512, 22, 512, 490), white, 4)
    lines.ellipse((433, 177, 591, 335), outline=white, width=4)
    lines.ellipse((507, 251, 517, 261), fill=white)
    for x, sign in ((28, 1), (996, -1)):
        for depth, edge in ((135, 95), (51, 178)):
            end = x + sign * depth
            lines.rectangle((min(x, end), edge, max(x, end), 512-edge),
                            outline=white, width=4)
        spot = x + sign * 93
        lines.ellipse((spot-4, 252, spot+4, 260), fill=white)
    un = Image.new("RGBA", (512, 256), (0, 0, 0, 0))
    brush = ImageDraw.Draw(un)
    brush.rectangle((6, 6, 506, 250), fill=(54, 112, 149, 210), outline=white, width=6)
    brush.line((74, 49, 74, 185, 98, 207, 176, 207, 200, 185, 200, 49),
               white, 28, joint="curve")
    brush.line((295, 211, 295, 49, 435, 211, 435, 49), white, 28, joint="curve")
    for name, sheet in (("pitch", pitch), ("un", un)):
        raw = io.BytesIO()
        sheet.save(raw, "TGA")
        yield Path(f"basis/textures/decals/mog93_{name}.tga"), raw.getvalue().removesuffix(
            bytes(8) + b"TRUEVISION-XFILE.\0")


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--base", type=Path, default=Path(r"D:\Games\Warfare\basis"))
    args = parser.parse_args()
    from mog93_terrain import compile_land, grid, vt
    heights = grid()
    terrain = vt(heights)
    binary = build(terrain)
    records = list(parse(binary))
    check(records)
    check_cover(records, args.base)
    files = {SPAWNS / "mog93.spawn": binary, Path("basis/mog93.land.vt"): terrain}
    files.update(compile_land(args.base, records, heights))
    from mog93_details import circle_asset
    files[Path("basis/textures/decals/mog93_k4.tga")] = circle_asset()
    files.update(markings())
    from mog93_grass import grass, grass_colors
    source = args.base / "grassMaps/region1.grass"
    plan = minimap(records, terrain)
    files[Path("basis/grassMaps/mog93.grass")] = grass(source, records, plan)
    files[Path("basis/textures/grassmaps/mog93.tga")] = grass_colors(source, records, plan, terrain)
    for size, name in ((161, "mog93.tga"), (321, "mog93_s.tga")):
        files[Path("basis/textures/minimaps") / name] = tga(plan, size)
    for path, content in files.items():
        if args.write:
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(content)
        if path.read_bytes() != content:
            raise ValueError(f"Файл отличается от сборки: {path}")
        print(path, len(content))
