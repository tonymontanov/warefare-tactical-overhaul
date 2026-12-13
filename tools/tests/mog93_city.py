"""Проверка уличной сети mog93 по записанным файлам, без запуска игры."""
import math
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True
from PIL import Image, ImageDraw
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "editor"))
from mog93 import parse, xy

records = list(parse(Path("basis/spawns/mog93.spawn").read_bytes()))
zones = {d["name"]: xy(d) for d in records if d["_kind"] == "trigger_zones"}
points = {d["entity_id"]: xy(d) for d in records if d["_kind"] == "$spline_point"}
roads = [d for d in records if d["_kind"] == "$spline_decal" and d["road_type"] != "footway"]
buildings = [d for d in records if d["_kind"] == "buildings"]
houses = [d for d in buildings if d["_sys"].startswith(
    ("ar_house_city_", "ar_chenini_house_", "ar_oldbuilding_", "ar_cafe_"))]
dist = math.dist(zones["mog104_super61"], zones["mog107_stadium"])
assert dist > 400
assert len(houses) > 600 and len({d["_sys"] for d in houses}) > 20

# Реальная сетка травы имеет поля. Проверяем расстояние от каждой непустой
# ячейки до всех отрезков дорог, независимо от маски генератора.
raw = Path("basis/grassMaps/mog93.grass").read_bytes()
side, = struct.unpack_from("<I", raw)
assert side == 1030 and len(raw) == 4 + 8*side**2
tufts = [(i % side, i // side) for i, value in enumerate(memoryview(raw)[4:].cast("Q")) if value]
assert all(x < 1024 and y < 1024 for x, y in tufts)
assert tufts
surface = Image.new("L", (1024, 1024))
draw = ImageDraw.Draw(surface)
min_distance = math.inf
for road in roads:
    path = [points[int(i)] for i in road["points_id"].split()]
    texture = road["texture"]
    width = 17 if "/2road" in texture else 5 if "offroad" in texture else 9
    draw.line(path, 1, width)
    for (x, y), (a, b) in zip(path, path[1:]):
        u, v = a-x, b-y
        for tx, ty in tufts:
            t = max(0, min(1, ((tx-x)*u + (ty-y)*v)/(u*u + v*v)))
            min_distance = min(min_distance, math.hypot(tx-x-t*u, ty-y-t*v))
assert min_distance >= 30, min_distance
print(len(houses), "urban buildings,", len(roads), "roads,", len(tufts),
      "grass cells, nearest to road axis %.1f m, stadium approach %.1f m" % (min_distance, dist))

# Упрощённая проверка связности. Разрываем полотно в местах, где стены,
# дома и столбы заняли бы всю улицу. Без симуляции ИИ или повреждений.
for r in records:
    if r["_kind"] in ("$fence", "$passblock"):
        prefix = r["_kind"][1:] + "_link_id"
        draw.line([points[r[prefix + i]] for i in ("1", "2")], 0, 4)
    elif r["_kind"] == "buildings":
        m = r["_sys"]
        x, y = xy(r)
        if m.startswith(("ar_house", "ar_chenini", "ar_mechet", "ar_oldbuilding", "ar_cafe")):
            radius = 5 if m.startswith(("ar_oldbuilding", "ar_mechet_03_tower")) else 8
        elif m.startswith(("car_", "container_", "us_mil_")):
            radius = 4
        else:
            radius = 1.5
        draw.ellipse((x-radius, y-radius, x+radius, y+radius), fill=0)

def gap(name, value):
    x, y = zones[name]
    return min((math.hypot(a-x, b-y)
                for a in range(round(x)-24, round(x)+25)
                for b in range(round(y)-24, round(y)+25)
                if surface.getpixel((a,b)) == value), default=math.inf)

start = tuple(map(round, zones["mog106_convoy"]))
assert surface.getpixel(start) == 1
ImageDraw.floodfill(surface, start, 2)
for goal in ("mog120_k4", "mog103_hotel", "mog119_cross", "mog104_super61",
             "mog105_super64", "mog107_stadium", "mog102_lz", "mog111_lz2"):
    assert gap(goal, 2) <= 18, (goal, gap(goal, 2))
print("mog93 street connectivity OK")
