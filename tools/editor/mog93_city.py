"""План кварталов и улиц, «Могдадишо 93».

Опорные магистрали и взаимное положение районов — карта 3 из The U.S.
Army in Somalia, 1992–1994. Границы сетки согласованы с игровым рельефом.
Участки и дворы — реконструкция по типам застройки, точного кадастра нет.
"""
import math
import random


def local(origin, angle):
    """X карты направлена к югу, Y — к востоку. Угол дан в градусах."""
    c, s = math.cos(math.radians(angle)), math.sin(math.radians(angle))

    def point(u, v):
        return (round(origin[0] + c*u - s*v, 2),
                round(origin[1] + s*u + c*v, 2))
    return point


# Кварталы западной и восточной частей города сходятся у National Street.
central = local((354, 346), 18)
east = local(central(0, 210), 8)
coast = local((681, 704), 26)
west = local((481, 191), -5)


def avenues(road):
    """Общие точки улиц и единственная сеть дорог для карты и миникарты."""
    avenue, street, lane = "2road_set_01", "road_set_01", "offroad_set_03"
    a, b = central, east
    # National Street, Armed Forces Street, Via Afgoe и Via Moscow.
    road(street, (416, 52), (413, 153), a(0,-140), a(0,-70), a(0,0), a(0,70),
         a(0,140), a(0,210), b(0,140), b(0,280))
    road(street, (249, 272), a(-140,0), a(-140,70), (185, 477), (174, 536),
         (176, 610), (157, 776), (142, 987))
    road(street, (553, 262), a(140,-70), a(140,0),
         a(140,140), a(140,210), b(140,140), b(140,280), b(140,440))
    road(street, (680, 321), (618, 355), a(210,0), a(210,70),
         a(210,210), b(210,140), b(210,280), b(210,440))
    # Кольцо K4, западная дуга Via Lenin и шоссе от аэродрома.
    road(avenue, (550, 12), (553, 90), (553, 140), (553, 262),
         (553, 305), (562, 368), a(210,0))
    road(street, (304, 179), (362, 191), a(0,-140), a(70,-140),
         (553, 262), (612, 280), (680, 321))
    road(lane, (451, 21), (462, 114), (468, 169), a(70,-140))
    road(lane, (521, 31), (525, 140), (553, 140), (605, 140), (640, 150))
    # Hawl Wadag, параллельные улицы и южные проезды в районе второй аварии.
    road(avenue, (184, 298), a(-140,0), a(-70,0), a(0,0), a(140,0),
         a(210,0), a(280,0), a(350,0), (773, 482))
    for v in (-70, 70, 140, 210):
        start = -70 if v < 0 else -140
        path = [a(u,v) for u in range(start, 281, 70)]
        if v in (70,140):
            path += [a(350,v), a(420,v)]
        road(street if v in (70,210) else lane, *path)
    road(lane, (282, 234), a(-70,-70), a(-70,0), a(-70,70), a(-70,140),
         a(-70,210), b(-70,140), b(-70,280))
    road(lane, a(70,-140), a(70,-70), a(70,0), a(70,70), a(70,140), a(70,210),
         b(70,140), b(70,280), b(70,450))
    road(lane, (620, 285), a(280,-70), a(280,0), a(280,70), a(280,140),
         a(280,210), b(280,140), b(280,280), b(280,420))
    # К стадиону две улицы. Восточные кварталы повернуты на восемь градусов.
    for v in (70, 140, 210, 280, 350, 420):
        start = 70 if v >= 350 else -70
        road(street if v in (140,280) else lane,
             *(b(u,v) for u in range(start, 351, 70)))
    road(street, b(0,280), (244, 865), (282, 894), (289, 943), (296, 1002))
    road(lane, (175, 828), (180, 846), (210, 857), (244, 865))
    # Приморская дорога, грузовой въезд порта и дороги к старому городу.
    road(street, (733, 352), (716, 406), a(350,0), a(350,70), a(350,140),
         a(350,210), b(350,140), b(350,280), b(350,410))
    road(street, (746, 357), (761, 438), a(420,70), a(420,140),
         (737, 699), (747, 825), (771, 983))
    road(street, a(280,210), a(350,210), (677, 683), (736, 697), (801, 698))
    for v in (70, 140, 210, 280):
        road(lane, *(coast(u, v) for u in (-70, 0, 70, 140)))
    road(lane, coast(0,0), coast(0,70), coast(0,140), coast(0,280))
    road(lane, coast(70,0), coast(70,70), coast(70,140), coast(70,280))


def market(place):
    """Два ряда лавок вдоль внутреннего проезда у Бакары."""
    for u in (-62,-55,-48,-41,-34,-27,-20):
        for v in (-59,-52,-28,-21):
            x, y = central(u,v)
            if math.hypot(x-340, y-322) < 16:
                continue
            place(f"ar_awning_0{1+(u+v)%5}", x, y, 108 if v < -40 else -72)
            place("ar_marketplace_03", x, y, 18)
            place("ar_marketplace_02", *central(u, v+2), 18)
            place(("ar_handcart_01", "ar_vase_01", "ar_basket_01")[u % 3],
                  *central(u+2, v), 18)
    for u in (-64,-14):
        for v in (-44,-34):
            place("tr_palm01_01", *central(u,v))
    for i,u in enumerate((-57,-43,-32)):
        place(("tr_leafstree_02","tr_leafstree_03")[i%2], *central(u,-14))


# Стены по cover/inside_box/shootingplace из lboxes/models/buildings.
# Полуширина, полуглубина и смещение центра корпуса от начала координат.
# Арки и подъезды в сериях 04/06/12 сдвинуты к краю модели. Расстановка
# по началу координат вместо центра оставляет пустоты и совмещает фасады.
SIZES = {
    "01": (7.5, 6.7, 0, .7), "02": (7, 4.3, -.4, .2),
    "04": (7.6, 5.2, -1.4, 4.3), "06": (7.7, 5.3, -1.4, 4.1),
    "07": (9, 5.4, -2.7, 4.1), "08": (6.7, 5.9, -.2, .4),
    "09": (6.7, 6.1, -.2, .3), "11": (7.7, 6.5, -1.4, 3),
    "12": (7.6, 5.1, -1.4, 4.2), "13": (6.6, 5.8, 0, .4),
    "14": (8.8, 7.1, .2, -.2), "15": (8.8, 6.7, .3, .3),
    "16": (9, 6.7, .3, .2), "17": (8.9, 7, .1, -.1),
    "ar_chenini_house_01": (7.8, 8.6, 0, .1),
    "ar_chenini_house_02": (6.4, 6.6, 0, -.3),
    "ar_chenini_house_03": (6.1, 6.1, -1, -2),
    "ar_chenini_house_04": (7, 7.1, .6, -.2),
    "ar_chenini_house_05": (8.5, 7.4, 0, 0),
    "ar_chenini_house_07": (9, 6.6, 0, 0),
    "ar_oldbuilding_01": (6.3, 4.5, .3, 0),
    "ar_oldbuilding_05": (6.4, 4.7, 0, -.3),
    "ar_cafe_01": (4.4, 4.7, 0, -2),
    "ar_shop_05": (4.4, 3.5, 0, .2),
}


def rectangle(x, y, w, h, angle=0):
    a = math.radians(angle)
    return x, y, w, h, math.cos(a), math.sin(a)


def overlap(a, b, gap):
    """Тест разделяющих осей для двух повёрнутых прямоугольников."""
    x, y, u, v, c, s = a
    x2, y2, m, n, p, q = b
    dx, dy = x2-x, y2-y
    dot, cross = abs(c*p+s*q), abs(c*q-s*p)
    return (abs(dx*c+dy*s) < u+gap+m*dot+n*cross and
            abs(dx*s-dy*c) < v+gap+n*dot+m*cross and
            abs(dx*p+dy*q) < m+gap+u*dot+v*cross and
            abs(dx*q-dy*p) < n+gap+v*dot+u*cross)


def houses(place, fence, position, streets, zones, models):
    """Дома рядами по обе стороны улиц, отдельные дворы за фасадами."""
    from mog93_details import facade
    rng = random.Random(19931003)
    # Основу плотного центра составляют многосекционные оштукатуренные
    # корпуса из mission11a. На окраинах чаще встречаются глинобитные дома.
    urban = {}
    low = []
    for model in sorted(models):
        if model.startswith("ar_house_city_"):
            series = model[14:16]
            if series in SIZES and model.count("_") <= 4 and model.split("_")[-1].isdigit():
                urban.setdefault(series, []).append(model)
        elif model in SIZES and model.startswith("ar_chenini_house_"):
            low.append(model)
    variants = [k for k in ("01","02","04","06","06","07","08","08","09","11","12","13","14","17") if k in urban]
    small = [k for k in ("ar_oldbuilding_01","ar_oldbuilding_05","ar_cafe_01","ar_shop_05") if k in models]

    # Пространственный индекс хранит габариты домов, стен, проездов и дворов.
    occupied = {}
    fronts = {}

    def cells(rect):
        x,y,w,h,c,s = rect
        dx,dy = abs(c)*w+abs(s)*h, abs(s)*w+abs(c)*h
        for i in range(math.floor((x-dx-2)/32), math.floor((x+dx+2)/32)+1):
            for j in range(math.floor((y-dy-2)/32), math.floor((y+dy+2)/32)+1):
                yield i,j

    def book(rect, *, access=False):
        for cell in cells(rect):
            occupied.setdefault(cell, []).append(rect)
            if not access:
                fronts.setdefault(cell, []).append(rect)

    def clear(rect, gap, index=occupied):
        for cell in cells(rect):
            for other in index.get(cell, ()):
                if overlap(rect, other, gap):
                    return False
        return True

    # База, стадион, лагерь, причалы, маяки, штаб, крыши и рыночные ряды.
    for a,b,c,d in ((539,731,0,295), (166,276,854,940), (180,228,811,852),
                    (745,878,591,759), (768,855,153,196), (813,866,553,598)):
        book(rectangle((a+b)/2, (c+d)/2, (b-a)/2, (d-c)/2))
    for pos,w,h,ang in [((340,322),11,10,18), ((333,523),20,19,18),
                        (central(52,-122),9,11,18), (central(52,18),9,9,18),
                        (central(-40,-39),28,29,18), ((547,482),5,5,0),
                        ((595,498),5,5,0), ((339,338),6,6,0)]:
        book(rectangle(*pos, w, h, ang))
    for x,y,_ in zones.values():
        book(rectangle(x,y,10,10), access=True)
    for (x,y),(a,b),width in streets:
        length = math.hypot(a-x,b-y)
        angle = math.degrees(math.atan2(b-y,a-x))
        book(rectangle((x+a)/2, (y+b)/2, length/2+1, width, angle), access=True)

    def level(x, y, radius):
        heights = [position(x+i, y+j)["z"] for i,j in
                   ((0,0),(-radius,-radius),(-radius,radius),(radius,-radius),(radius,radius))]
        return min(heights) > 14.5 and max(heights)-min(heights) < 1.05

    def build(x, y, angle, options):
        if x < 36 or y < 28 or x > 851 or y > 993 or (x > 786 and y < 390):
            return False
        if not clear(rectangle(x,y,3,3), .6) or not level(x,y,5):
            return False
        for model in options:
            series = model[14:16] if model.startswith("ar_house_city_") else model
            w,h,u,v = SIZES[series]
            rect = rectangle(x,y,w,h,angle)
            if not clear(rect, .5) or not level(x,y,8):
                continue
            c,s = rect[4:]
            # Вход может выходить на дорогу, но не внутрь соседнего дома.
            # Проверяем все двери первого этажа по реальным lbox.
            X,Y = round(x-c*u+s*v,2), round(y-s*u-c*v,2)
            entrances = [rectangle(X+c*i-s*j,Y+s*i+c*j,.8,.8,angle)
                         for i,j in facade(model)[1]]
            if any(not clear(door,.05,fronts) for door in entrances):
                continue
            place(model, X,Y, angle)
            book(rect)
            for door in entrances:
                book(door, access=True)
            return True
        return False

    # Каркас уличной сети не меняется. Строим кварталы в её локальных
    # координатах. Длинные корпуса 06 и 12 встают поперёк узких участков.
    blocks = ((central,18,range(-4,7),range(-3,3)),
              (east,8,range(-4,6),range(0,7)),
              (coast,26,range(-1,4),range(-2,4)),
              (west,-5,range(-7,2),range(-3,1)))
    count = 0
    for frame, angle, us, vs in blocks:
        for i in us:
            for j in vs:
                if frame is central and (i,j) == (-1,-1):
                    continue
                a,b = frame(70*i + 35, 70*j + 35)
                if not (0 < a < 888 and -3 < b < 1020):
                    continue
                dense = 175 < a < 663 and 164 < b < 909
                # Чередование рядов с переулком и П-образных дворов.
                rows = (14.75,28.25,41.75,55.25) if dense or rng.random() < .61 else (16,35,54)
                cols = (18.5,35,51.5)
                axis = rng.randrange(2)
                courtyard = rng.random() < (.21 if dense else .52)
                for k,u in enumerate(rows):
                    for m,v in enumerate(cols):
                        if courtyard and m == 1 and 0 < k < len(rows)-1:
                            continue
                        x,y = frame(70*i + (v if axis else u), 70*j + (u if axis else v))
                        face = (0 if axis else -90) + (180 if k%2 else 0)
                        group = rng.choice(variants)
                        if not dense and rng.random() < .46:
                            first = rng.choice(low)
                        else:
                            first = rng.choice(urban[group])
                        options = [first, rng.choice(urban[rng.choice(variants)]),
                                   rng.choice(urban["08"]), rng.choice(urban["02"]),
                                   rng.choice(small[:2])]
                        count += build(x,y,angle+face,options)

    # Дополнительные фасады вдоль косых проездов, где сетки сближаются.
    # Проходы между рядами, дворы и дорожное полотно остаются свободны.
    for (x,y),(a,b),width in streets:
        length = math.hypot(a-x,b-y)
        if length < 18:
            continue
        u,v = (a-x)/length,(b-y)/length
        direction = math.degrees(math.atan2(v,u))
        for side in (-1,1):
            for t in range(10, int(length)-4, 6):
                d = width+7.5
                X,Y = x+t*u-side*v*d, y+t*v+side*u*d
                options = [rng.choice(urban[rng.choice(variants)]), rng.choice(urban["02"]),
                           rng.choice(small)]
                count += build(X,Y,direction+(180 if side < 0 else 0),options)
    for _ in range(22000):
        x,y = rng.randrange(70,824),rng.randrange(45,979)
        if x < 146 and rng.random() < .7:
            continue
        orientation = 26 if x > 605 and y > 641 else 8 if y > 550 else 18
        options = [rng.choice(urban[rng.choice(variants)]), rng.choice(low),
                   rng.choice(small[:2])]
        count += build(x,y,orientation+rng.choice((0,90,180,270)),options)

    # Деревянные ограды встают только там, где не перекрывают
    # точки входа, полотно дороги, важные объекты и уже построенные дома.
    walls = 0
    for frame, angle, us, vs in blocks:
        for i in us:
            for j in vs:
                for side in range(4):
                    if rng.random() > .24:
                        continue
                    u,v = 70*i+35,70*j+35
                    site = local(frame(u,v),angle+90*side)
                    for start, stop in ((-26,-4),(4,26)):
                        segments = [[]]
                        for t in range(start,stop+1,2):
                            x,y = site(t,-28)
                            if (36 < x < 846 and 28 < y < 991 and
                                    clear(rectangle(x,y,.5,.5),.25)):
                                segments[-1].append((x,y))
                            elif segments[-1]:
                                segments.append([])
                        for seg in segments:
                            if len(seg) < 6:
                                continue
                            heights = [position(x,y)["z"] for x,y in seg]
                            if min(heights) < 14.5 or max(heights)-min(heights) > 1.3:
                                continue
                            fence(seg[0], seg[-1])
                            for x,y in seg:
                                book(rectangle(x,y,.6,.6))
                            walls += 1
    print(count, "houses,", walls, "courtyard walls")
