"""Уличные детали Могадишо. Привязка к фасадам, оградам и сплайнам дорог."""
from collections import defaultdict
from functools import lru_cache
import math
from pathlib import Path
import random


@lru_cache(maxsize=None)
def facade(model):
    """Места у стен и входы из модели. Входы и проезд оставляем открытыми."""
    path = Path("D:/Games/Warfare/basis/scripts/lboxes/models/buildings") / (model + ".lbox")
    if not path.exists():
        return [], []
    wall, door = [], []
    for line in path.read_text("latin1").splitlines():
        fields = line.split("\t")
        if len(fields) >= 4 and fields[1] in ("cover", "entry", "window_entry"):
            x, y, z = map(float, fields[3].split())
            if z < 2:
                (wall if fields[1] == "cover" else door).append((x, y))
    return wall, door


def samples(a, b, step, margin):
    dx, dy = b[0]-a[0], b[1]-a[1]
    length = math.hypot(dx, dy)
    if length <= 2 * margin:
        return
    n = max(1, int((length-2*margin)/step)+1)
    for i in range(n):
        k = (.5 + (i-(n-1)/2) * step / length)
        yield a[0]+k*dx, a[1]+k*dy, dx/length, dy/length


def decorate(records, position, next_id, place, decal, road, out, models):
    from mog93 import parse, serialize, xy
    rng = random.Random(931003)
    coast = list(parse(Path("basis/spawns/region1.spawn").read_bytes()))
    templates = {k: next(d for d in coast if d["_kind"] == k)
                 for k in ("$power_line", "$spline_point")}
    border = next(d for d in coast if d.get("road_type") == "footway")
    points = {d["entity_id"]: xy(d) for d in records if d["_kind"] == "$spline_point"}
    streets, fronts = [], []
    occupied = defaultdict(list)

    def reserve(x, y, radius):
        occupied[int(x/16), int(y/16)].append((x, y, radius))

    def open_space(x, y, radius):
        if not (20 < x < 989 and 18 < y < 1006):
            return False
        if (514 < x < 729 and y < 291 or 158 < x < 289 and 777 < y < 952
                or 736 < x < 862 and 592 < y < 760):
            return False
        for i in range(int(x/16)-1, int(x/16)+2):
            for j in range(int(y/16)-1, int(y/16)+2):
                for a, b, r in occupied.get((i, j), ()):
                    if (x-a)**2 + (y-b)**2 < (r+radius)**2:
                        return False
        return position(x, y)["z"] > 14.5

    def put(model, x, y, radius, angle=0):
        if not open_space(x, y, radius):
            return None
        assert model in models, model
        reserve(x, y, radius)
        return place(model, x, y, angle)

    for d in records:
        kind = d["_kind"]
        if kind == "$spline_decal" and d.get("road_type") != "footway":
            path = [points[int(i)] for i in d["points_id"].split()]
            width = 3.2 if "offroad" in d["texture"] else 9.5 if "/2road" in d["texture"] else 5.3
            for a, b in zip(path, path[1:]):
                if math.dist(a, b) < 1:
                    continue
                streets.append((a, b, width))
                for x, y, _, _ in samples(a, b, 2, 0):
                    reserve(x, y, width)
        elif kind == "$fence":
            a, b = [points[d["fence_link_id"+i]] for i in ("1", "2")]
            for x, y, _, _ in samples(a, b, 1, 0):
                reserve(x, y, .65)
        elif kind in ("trigger_zones", "squads", "humans"):
            reserve(*xy(d), 10 if kind == "trigger_zones" else 4)
        elif kind == "buildings":
            x, y = xy(d)
            name = d["_sys"]
            if name.startswith(("ar_house_", "ar_chenini_", "ar_oldbuilding_", "ar_shop_", "ar_cafe_")):
                wall, doors = facade(name)
                orientation = d["orientation"]
                angle = 2*math.atan2(orientation["z"], orientation["w"])
                c, s = math.cos(angle), math.sin(angle)
                reach = max((math.hypot(u, v) for u, v in wall), default=8.)
                reserve(x, y, min(12, reach+.3))
                for u, v in doors:
                    reserve(x+c*u-s*v, y+s*u+c*v, 2.8)
                fronts.append((x, y, angle, reach))
            elif name.startswith(("ar_mechet_", "ar_hotel", "ar_administration", "ar_hospital")):
                reserve(x, y, 13)
            else:
                reserve(x, y, 2.5)

    # У обочин разрываем бордюры перед перекрёстками. Провода связываются
    # с реальными опорами, каждую опору создаём один раз.
    for a, b, width in streets:
        if math.dist(a, b) < 14 or max(a[0], b[0]) > 825:
            continue
        heading = math.degrees(math.atan2(b[1]-a[1], b[0]-a[0]))
        if width > 4 and min(a[0], b[0]) < 624:
            for side in (-1, 1):
                runs = [[]]
                for x, y, u, v in samples(a, b, 3, 5):
                    X, Y = x-v*side*(width+.65), y+u*side*(width+.65)
                    if open_space(X, Y, .25):
                        runs[-1].append((X, Y))
                    elif runs[-1]:
                        runs.append([])
                for seg in runs:
                    if len(seg) < 5:
                        continue
                    anchors = []
                    for x, y in (seg[0], seg[-1]):
                        eid = next_id()
                        out.append(serialize(dict(templates["$spline_point"], entity_id=eid,
                                                  position=position(x, y))))
                        points[eid] = x, y
                        anchors.append(str(eid))
                    out.append(serialize(dict(border, points_id=" ".join(anchors),
                                              texture="roads/footways/border_0" + ("4" if width > 6 else "3"))))
        previous = None
        for x, y, u, v in samples(a, b, 18, 7):
            X, Y = x-v*(width+1.6), y+u*(width+1.6)
            if width > 4:
                eid = put("com_pole_02", X, Y, .85, heading-90)
                if eid is not None:
                    if previous is not None:
                        px, py, old = previous
                        if math.hypot(X-px, Y-py) < 42:
                            center = position((px+X)/2, (py+Y)/2)
                            center["z"] = (position(px, py)["z"] + position(X, Y)["z"])/2 + 4
                            out.append(serialize(dict(templates["$power_line"], position=center,
                                                      power_line_link_id1=old, power_line_link_id2=eid)))
                    previous = X, Y, eid
                put("com_street_lamp01" if width > 6 else "com_street_lamp03",
                    x+v*(width+1.2), y-u*(width+1.2), .75, heading+90)
        # Следы пыли и износа из набора декалей городских уровней.
        for x, y, u, v in samples(a, b, 17, 7):
            if x > 505 and y < 290 or not 26 < y < 995:
                continue
            offset = rng.choice((-1, 1))*width*.85
            strength = rng.uniform(.47, .94)
            texture = rng.choice(("sand12", "sand14", "sand15", "sand17", "black13", "black15"))
            decal(texture, x+v*offset, y-u*offset, strength, strength*.82, heading+rng.randint(-23, 23))

    # Пыльные торговые проезды, лавки, выгоревшие машины у тротуаров.
    cars = ("car_fiat_old", "car_mazda_old", "car_plymouth_old_01",
            "car_plymouth_old_02", "car_minivan_old")
    carts = ("ar_handcart_01", "ar_handcart_02", "paperstall_01", "paperstall_02")
    shade = ("tr_leafstree_02", "tr_leafstree_03", "tr_palm01_01", "tr_palm03_01")
    rubble = ("stroyka_trash_01", "stroyka_trash_02", "stroyka_trash_wood_01",
              "stroyka_trash_armatura_02", "com_barrel_old_01", "com_refuse_bin01")
    for a, b, width in streets:
        for x, y, u, v in samples(a, b, 8, 4):
            side = rng.choice((-1, 1))
            angle = math.degrees(math.atan2(v, u)) + rng.choice((0, 180))
            distance = width + rng.uniform(3.4, 5.4)
            X, Y = x+side*v*distance, y-side*u*distance
            r = rng.random()
            if r < .13:
                put(rng.choice(cars), X, Y, 3.3, angle+rng.randint(-13, 13))
            elif r < .35:
                put(rng.choice(shade), X, Y, 1.8, rng.randrange(360))
            elif r < .52:
                put(rng.choice(carts), X, Y, 1.65, angle)
            elif r < .73:
                put(rng.choice(rubble), X, Y, 1.35, rng.randrange(360))
            else:
                for i in (-1, 0, 1):
                    put(rng.choice(("tr_bush04a", "tr_bush04c", "tr_bush02b")),
                        X+i*u*2.9, Y+i*v*2.9, 1.25, rng.randrange(360))

    # Индивидуальные дворики. У рынка преобладает утварь, в южном районе
    # больше хозяйственных принадлежностей и старых построек.
    market = ("ar_basket_01", "ar_vase_01", "ar_pot_01", "ar_cart_wheel", "sack_dark_01")
    # Поленницы дают по восемь точек cover на каждый предмет.
    yard = ("ar_cart_wheel", "sack_dark_01", "com_oilcan_01", "sack_pale_01",
            "ar_vase_01", "ar_handcart_02", "ar_vase_02", "com_chair_01")
    for x, y, angle, reach in fronts:
        goods = market if math.hypot(x-309, y-293) < 125 else yard
        for j in range(5):
            phi = angle + rng.choice((0, math.pi/2, math.pi, -math.pi/2))
            u, v = math.cos(phi), math.sin(phi)
            span = reach + rng.uniform(1.7, 3.4)
            offset = rng.uniform(-4, 4)
            X, Y = x+span*u-offset*v, y+span*v+offset*u
            if j == 0:
                put(rng.choice(shade), X, Y, 1.9, rng.randrange(360))
            elif put(rng.choice(goods), X, Y, .95, math.degrees(phi)) is not None:
                put(rng.choice(goods), X-2.1*v, Y+2.1*u, .8, rng.randrange(360))
                break

    # Переход от города к дюнам. Деревья собираются небольшими группами.
    for _ in range(205):
        x, y = rng.randrange(90, 820), rng.randrange(24, 1000)
        if 200 < x < 615 and 150 < y < 780:
            continue
        for _ in range(rng.randint(2, 5)):
            X, Y = x+rng.uniform(-9, 9), y+rng.uniform(-9, 9)
            put(rng.choice(("tr_drytree_01", "tr_bush02a", "tr_palm05_01",
                            "tr_palm02_02", "tr_bush04a")), X, Y, 2.1, rng.randrange(360))

    # Позиционные звуки привязаны к источникам. Берём интервалы и затухание
    # штатных записей игры, без новых реплик и без сценарных событий.
    sounds = {r["name"]: r for r in coast if r["_kind"] == "$pointsound" and r.get("name")}
    for sound, x, y in (
            (r"muezzin\001", 333, 523), (r"human\flag\001", 205, 830),
            (r"human\flag\002", 598, 91), (r"technical\generator\004", 611, 228),
            (r"technical\machine\005", 805, 681), (r"human\metal\009", 780, 632),
            (r"human\netting\001", 312, 298), (r"human\metal\013", 301, 278),
            (r"technical\electro\002", 637, 260), (r"human\metal\003", 545, 258)):
        pos = position(x, y)
        pos["z"] += 4
        out.append(serialize(dict(sounds[sound], position=pos, entity_id=next_id())))

    # На перекрёстке только рисунок кольца. Машины не застрянут в его центре.
    decal("mog93_k4", 553, 262, 1.65, 1.65)


def circle_asset():
    """Пыльная проезжая часть, следы шин, прерывистая кромка островка К4."""
    from PIL import Image
    import io
    pixels = bytearray()
    rng = random.Random(1993)
    for row in range(512):
        for col in range(512):
            x, y = col-255.5, row-255.5
            r = math.hypot(x, y)
            phi = math.atan2(y, x)
            noise = rng.randrange(-18, 19)
            edge = r + 2.2*math.cos(9*phi) + math.sin(15*phi)
            tone = noise + int(5*math.sin(r*.22 + 3*math.sin(phi)))
            if edge < 77:
                rgb, alpha = (173, 145, 105), 210
            elif edge < 89:
                rgb = (94, 85, 66) if int((phi+math.pi)*24/math.pi) % 2 else (205, 192, 154)
                alpha = 234
            elif edge < 97:
                rgb, alpha = (63, 54, 46), 160
            else:
                rgb = (110, 102, 87)
                alpha = min(171, max(0, round((244-edge)*3)))
                if 106 < edge < 111 or 161 < edge < 165 and math.cos(20*phi) > .3:
                    rgb = (214, 202, 167)
                if 129 < r < 135 or 154 < r < 158:
                    tone -= 12
            pixels.extend([*(v+tone for v in rgb), alpha])
    raw = io.BytesIO()
    Image.frombytes("RGBA", (512, 512), bytes(pixels)).save(raw, "TGA")
    return raw.getvalue().removesuffix(bytes(8) + b"TRUEVISION-XFILE.\0")
