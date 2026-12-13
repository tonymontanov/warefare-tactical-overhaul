"""Карта брифинга и обзор для документации по объектам уровня и высотам берега."""
import argparse
import io
import math
from pathlib import Path
import struct
import sys

sys.dont_write_bytecode = True
from PIL import Image, ImageDraw, ImageFont
from mog93 import parse, xy
from mog93_city import SIZES


def render(records, terrain, overview=False):
    height = terrain.read_bytes()
    sea = next(r["position"]["z"] for r in records if r["_kind"] == "$water")
    im = Image.new("RGBA", (1024, 1024))
    pixels = im.load()
    for y in range(1024):
        for x in range(1024):
            z, = struct.unpack_from("<f", height, 8 + 4 * (y * 1024 + x))
            if z <= sea:
                depth = min(36, int(4 * (sea - z)))
                rgb = (90 - depth, 154 - depth, 163 - depth)
            elif z <= sea + 2:
                rgb = (239, 216, 163)
            else:
                h = min(42, max(-8, int(z - 25)))
                rgb = (216 - h, 189 - h, 140 - h)
            pixels[y, x] = (*rgb, 255)
    draw = ImageDraw.Draw(im, "RGBA")
    points = {r["entity_id"]: xy(r)[::-1] for r in records if r["_kind"] == "$spline_point"}
    locations = {r["name"]: xy(r)[::-1] for r in records
                 if r["_kind"] in ("trigger_zones", "buildings") and r.get("name")}
    for r in records:
        if r["_kind"] == "$fence":
            draw.line([points[r["fence_link_id"+i]] for i in ("1","2")], "#8f7353", 1)
        if r["_kind"] != "$spline_decal":
            continue
        path = [points[int(j)] for j in r["points_id"].split()]
        wide = "/2road" in r["texture"]
        if r.get("road_type") == "footway":
            draw.line(path, "#b19974", 1)
        elif "offroad" in r["texture"]:
            draw.line(path, "#c19d68", 5)
        else:
            draw.line(path, "#9d805c", 18 if wide else 10)
            draw.line(path, "#f5deaa", 14 if wide else 7)
    for r in records:
        if r["_kind"] != "buildings":
            continue
        u, v = xy(r)[::-1]
        m = r["_sys"]
        if m.startswith("tr_"):
            draw.ellipse((u-3, v-3, u+3, v+3), "#8f854f")
        elif m.startswith(("ar_house", "ar_cafe", "ar_shop", "ar_oldbuilding", "ar_chenini", "us_mil", "ar_market", "ar_mechet",
                           "airport_", "container_", "port_", "kran_port")):
            size = 7 if m.startswith(("ar_house", "ar_mechet", "ar_chenini")) else 4
            angle = 2*math.atan2(r["orientation"]["z"], r["orientation"]["w"])
            a, b = math.cos(angle), math.sin(angle)
            key = m[14:16] if m.startswith("ar_house_city_") else m
            w,h,dx,dy = SIZES.get(key, (size,size-1,0,0))
            corners = [(u+b*(dx+x)+a*(dy+y), v+a*(dx+x)-b*(dy+y))
                       for x,y in ((-w,-h),(w,-h),(w,h),(-w,h))]
            draw.polygon([(x+2, y+2) for x, y in corners], "#765539")
            color = "#c59d72" if m.startswith("ar_chenini") else "#e2c092"
            if m.startswith(("ar_market", "ar_cafe")):
                color = "#b57142"
            if m.startswith(("us_", "airport_")):
                color = "#85825f"
            draw.polygon(corners, color, outline="#876346")
    draw.rectangle((15, 669, 300, 691), "#544d40")
    for x in range(27, 290, 19):
        draw.line((x, 680, x+10, 680), "#f3db9c", 3)
    for x in (90, 130, 170, 210):
        draw.ellipse((x-13, 627, x+13, 653), "#7b7162", "#fff3c4", 2)
    draw.rounded_rectangle((876, 173, 934, 267), 21, "#a26b4c", "#faf3c6", 2)
    draw.rectangle((884, 181, 926, 259), "#788054", "#faf3c6", 2)
    draw.line((884, 220, 926, 220), "#faf3c6", 2)
    draw.ellipse((897, 212, 913, 228), outline="#faf3c6", width=2)
    draw.ellipse((249, 540, 275, 566), "#f3db9c", "#765b3c", 2)
    draw.ellipse((256, 547, 268, 559), "#8f854f")
    bold = ImageFont.truetype("arialbd.ttf", 24 if overview else 34)
    small = ImageFont.truetype("arialbd.ttf", 22 if overview else 28)
    ink, paper = "#183843", "#fff2cf"

    def mark(key, label, left, top, color):
        x, y = locations[key]
        length = bold.getlength(label) + 28
        height = 39 if overview else 52
        radius = 9 if overview else 12
        draw.line((x, y, max(left, min(left+length, x)), top+height//2), color, 3 if overview else 5)
        draw.ellipse((x-radius, y-radius, x+radius, y+radius), color, paper, 3)
        draw.rounded_rectangle((left, top, left+length, top+height), 5, color)
        draw.text((left+14, top+height//2-1), label, fill=paper, font=bold, anchor="lm")

    mark("mog108_market", "Рынок Бакара", 30, 190, "#79442b")
    mark("mog112_olympic", "«Олимпик»", 379, 374, "#86332a")
    mark("mog100_base", "Аэропорт", 25, 490, ink)
    mark("mog107_stadium", "Стадион ООН", 705, 70, ink)
    mark("mog120_k4", "К4", 295, 585, "#644e36")
    if overview:
        mark("mog104_super61", "Супер 6-1", 514, 174, "#942f22")
        mark("mog105_super64", "Супер 6-4", 538, 630, "#942f22")
        mark("mog102_lz", "Высадка", 46, 376, "#275861")
        mark("mog111_lz2", "Высадка", 450, 470, "#275861")
        draw.line((461, 268, 865, 244), ink, 2)
        draw.text((663, 253), "405 м", font=small, anchor="mm", fill=ink, stroke_width=4, stroke_fill=paper)
    draw.text((649, 845), "ПОРТ", font=small, anchor="lm", fill=paper, stroke_width=3, stroke_fill=ink)
    draw.rectangle((25, 27, 509, 106), ink)
    draw.text((48, 65), "МОГАДИШО", font=ImageFont.truetype("arialbd.ttf", 36), anchor="lm", fill=paper)
    draw.text((308, 65), "03.10.1993", font=ImageFont.truetype("arialbd.ttf", 28), anchor="lm", fill="#efcb86")
    draw.text((54, 920), "ИНДИЙСКИЙ ОКЕАН", font=bold, anchor="lm", fill="#edf4e5")
    draw.line((686, 969, 886, 969), paper, 5)
    for x in (686, 786, 886):
        draw.line((x, 958, x, 980), paper, 4)
    draw.text((901, 969), "200 м", font=small, anchor="lm", fill=paper)
    draw.rectangle((1, 1, 1022, 1022), outline="#614928", width=8)
    return im


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--terrain", type=Path, default=Path("basis/mog93.land.vt"))
    args = parser.parse_args()
    records = list(parse(Path("basis/spawns/mog93.spawn").read_bytes()))
    plan = render(records, args.terrain)
    for path in (Path("basis/textures/ui/pictures/BriefingMaps/mog93.tga"),
                 Path("docs/framework/research/mog93.png")):
        data = io.BytesIO()
        if path.suffix == ".tga":
            plan.resize((321, 321), Image.Resampling.LANCZOS).save(data, "TGA")
        else:
            render(records, args.terrain, True).save(data, "PNG")
        content = data.getvalue().removesuffix(bytes(8) + b"TRUEVISION-XFILE.\0")
        if args.write:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        assert path.read_bytes() == content, path
        print(path, len(content))
