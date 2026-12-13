"""Размещение ветеранов операции в формате DTA. Работает из корня проекта."""
from pathlib import Path
import xml.etree.ElementTree as ET


def roster(filename):
    for row in ET.parse(Path("basis/scripts/species") / filename).findall(".//{*}Row"):
        cells = {}
        col = 0
        for c in row.findall("{*}Cell"):
            col = int(c.get("{urn:schemas-microsoft-com:office:spreadsheet}Index", col + 1))
            if col > 13:
                break
            cells[col] = c.findtext("{*}Data", "")
        if cells.get(1):
            yield cells[1], [cells[k].split(":")[0] for k in range(2, 14) if cells.get(k)]


def squads(position, next_id, placements):
    """Бойцы в порядке squads.xml перед записью отряда, как в missionN2."""
    from mog93 import parse, serialize

    prototypes = dict(roster("squads.xml"))
    humans = dict(roster("humans.xml"))
    original = parse(Path("basis/spawns/missionN2.spawn").read_bytes())
    template = next(r for r in original if r["_kind"] == "squads"
                    and r.get("level") == 6 and r["_sys"].startswith("us_delta_01"))
    result = []
    for proto, name, x, y, team in placements:
        members = prototypes[proto]
        assert members and all(m in humans for m in members), (proto, members)
        sid = next_id()
        assert sid >= 100
        for i, member in enumerate(members):
            dx = (i % 3 - 1) * 2 if len(members) > 1 else 0
            dy = (i // 3) * 2
            result.append(serialize(dict(
                script_id="scripts/species/humans.txt#" + member,
                position=position(x + dx, y + dy), is_passable="true",
                orientation=template["orientation"], squad_id=sid, team=team)))
        result.append(serialize(dict(
            template, script_id="scripts/species/squads.txt#" + proto,
            position=position(x, y), trailer_link_id=0, squad_id=sid, team=team,
            name=name, group_name="", level=6, reserve="none")))
    return result
