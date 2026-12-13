"""Маска и цвет травы region1 для застройки «Могдадишо 93»."""
import io
import random
import struct
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter


def grass(source: Path, records, plan: Image.Image) -> bytes:
    """Вернуть .grass с исходными пучками травы только на свободных окраинах."""
    return _clear(source, records, plan)[0]


def _clear(source, records, plan):
    data = source.read_bytes()
    side, = struct.unpack_from("<I", data)
    if side != 1030 or len(data) != 4 + side * side * 8 or plan.size != (1024, 1024):
        raise ValueError("Ожидаются сетка region1.grass 1030×1030 и план 1024×1024")

    # На плане горизонтальная координата Y, вертикальная X. Карта травы
    # хранит по 8 байт на метр, индекс ячейки Y * side + X. Сохраняем
    # содержимое целиком: пустой ячейке ванильных карт соответствуют 8 нулей.
    records = list(records)
    mask = Image.new("L", plan.size)
    draw = ImageDraw.Draw(mask)

    def point(obj):
        pos = obj["position"]
        return round(pos["y"]), round(pos["x"])

    def clear(center, radius):
        y, x = center
        draw.ellipse((y - radius, x - radius, y + radius, x + radius), fill=255)

    anchors = {d["entity_id"]: point(d) for d in records if d["_kind"] == "$spline_point"}
    for d in records:
        if d["_kind"] == "$spline_decal":
            # Запас 30 м по обе стороны улицы плюс 10 м на полотно и повороты.
            path = [anchors[int(k)] for k in d["points_id"].split()]
            draw.line(path, fill=255, width=81)
            for center in path:
                clear(center, 40)
        elif d["_kind"] == "buildings" and not d["_sys"].startswith("tr_"):
            clear(point(d), 32)

    # Закрываем также пустые пространства между объектами на аэродроме,
    # стадионе и в порту, в том числе полосу, газон поля и причалы.
    for area in ((0, 514, 300, 729), (800, 164, 959, 283), (592, 744, 759, 875)):
        draw.rectangle(area, fill=255)

    occupied = Image.new("L", (256, 256))
    coverage = occupied.load()
    result = bytearray(len(data))
    result[:4] = data[:4]
    original = memoryview(data)[4:].cast("Q")
    output = memoryview(result)[4:].cast("Q")
    excluded = mask.load()
    pixels = plan.load()
    for index, value in enumerate(original):
        if not value:
            continue
        y, x = divmod(index, side)
        if y >= plan.width or x >= plan.height or excluded[y, x]:
            continue
        red, _, blue, _ = pixels[y, x]
        if red > blue:  # На плане море окрашено в голубой.
            output[index] = value
            coverage[y // 4, x // 4] = 255
    return bytes(result), occupied


def grass_colors(source: Path, records, plan: Image.Image, heights: bytes) -> bytes:
    """Карта тона грунта. grass.fx умножает цвет травы на RGBA в точке (Y, X)."""
    records = list(records)
    _, occupied = _clear(source, records, plan)
    basis = source.parent.parent
    with Image.open(basis / "textures/grassmaps/region1.tga") as original:
        if original.mode != "RGBA" or original.size != occupied.size:
            raise ValueError("Ожидается исходная карта цвета region1.tga 256×256 RGBA")
        ground = original.copy()

    # В северной полосе region1 только сухая земля. Её образцы с мягкими
    # краями заменяют старую застройку, без условных обозначений миникарты.
    rng = random.Random(19931003)
    soil = Image.new("RGBA", ground.size)
    blend = Image.new("L", (24, 24))
    for row in range(24):
        for col in range(24):
            blend.putpixel((col, row), min(255, 51 * min(col, row)))
    for row in range(-6, 256, 18):
        for col in range(-6, 256, 18):
            start = rng.randrange(233)
            sample = ground.crop((start, 0, start + 24, 24))
            soil.paste(sample.rotate(rng.randrange(4) * 90), (col, row), blend)

    # Сохраняем новую береговую линию и оттенки самих пучков. Вокруг
    # каждого нужен запас для линейной фильтрации соседних текселей.
    sea = next(d["position"]["z"] for d in records if d["_kind"] == "$water")
    if struct.unpack_from("<II", heights) != plan.size:
        raise ValueError("Размеры рельефа и плана не совпадают")
    mask = occupied.filter(ImageFilter.MaxFilter(3))
    for y in range(256):
        for x in range(256):
            index = (4 * y + 2) * 1024 + (4 * x + 2)
            if struct.unpack_from("<f", heights, 8 + 4 * index)[0] < sea:
                mask.putpixel((y, x), 255)
    result = Image.composite(ground, soil, mask)
    raw = io.BytesIO()
    result.save(raw, "TGA", orientation=1, id_section=b"WTO Mog93 RGB")
    return raw.getvalue().removesuffix(bytes(8) + b"TRUEVISION-XFILE.\0")
