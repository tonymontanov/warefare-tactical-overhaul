"""Проверка самостоятельной операции из корня проекта. Python 3.10+."""
from pathlib import Path
import re
import wave
import xml.etree.ElementTree as ET

ROOT = Path("basis")
SS = "{urn:schemas-microsoft-com:office:spreadsheet}"


def rows(name):
    table = ET.parse(ROOT / (name + ".xml")).find(".//{*}Table")
    index = 0
    for row in table.findall("{*}Row"):
        number = int(row.get(SS + "Index", index + 1))
        assert number > index, name
        index = number
        fields = {}
        col = 0
        for c in row.findall("{*}Cell"):
            col = int(c.get(SS + "Index", col + 1))
            fields[col] = c.findtext("{*}Data", "")
            col += int(c.get(SS + "MergeAcross", 0))
        yield fields
    assert index <= int(table.get(SS + "ExpandedRowCount")), name


def by_id(name):
    return {r[1]: r for r in rows(name) if r.get(1)}


levels = by_id("scripts/species/spawns")
campaign = re.findall(r'\[\d+\] = "(\w+)"', (ROOT / "scripts/lua/spawns.lua").read_text(
    encoding="cp1251").split("HiddenMissions")[0])
assert campaign == ["intro", "mission_camp", "a3_region", "mission3a", "region1", "mission11a",
                    "missionN2", "mission_airport", "missionN3", "mission3c", "mission3c2", "mission_xxx"]
briefings = by_id("locale/global_map_missions")
for name in campaign + ["mog93"]:
    assert name in briefings
    for ext in (".spawn", ".triggers"):
        assert (ROOT / "spawns" / (name + ext)).is_file()
assert len({levels[n][9] for n in campaign + ["mog93"]}) == 13
assert [k for k, v in levels.items() if v.get(9) == "sword16"] == ["mog93"]
for field in (3, 4):
    limits = levels["mog93"][field].split(",")
    assert len(limits) == 7 and all(l.endswith(":0") for l in limits)
assert any(r.get(3) == "mog93" for r in rows("locale/global_map_news"))

dialog = by_id("locale/dialogs")
messages = by_id("locale/messages")
strings = by_id("locale/strres")
prototypes = {k: by_id("scripts/species/" + k + "s") for k in ("squad", "car", "tank", "helicopter")}
root = ET.parse(ROOT / "spawns/mog93.triggers")
ids = [e.get("guid") for e in root.findall(".//*[@guid]")]
assert len(ids) == len(set(ids)) and min(map(int, ids)) >= 100
triggers = {t.get("guid"): t for t in root.findall("Trigger")}
shown, resumed, rewards, files = set(), set(), [], set()
units = set()
for elem in root.findall(".//Action") + root.findall(".//Condition"):
    name = elem.findtext("Name")
    args = [p.text for p in elem.findall("Param")]
    assert name != "a_callReinforcement"
    if name == "a_switchTriggerState":
        assert args[1] in triggers
    if name in ("a_spawnGroupToZone", "a_spawnUnitToZone"):
        uid, kind, proto, zone, team, pool, _ = args
        assert proto in prototypes[kind], proto
        if name == "a_spawnUnitToZone":
            assert uid not in units
            units.add(uid)
        if pool == "reserve":
            assert team == "usa"
            rewards.append(proto)
    if name == "a_showDialog":
        key = args[0]
        shown.add(key)
        parts = [k for k in dialog if k.startswith(key + "$")]
        assert parts and (parts == [key + "$"] or
                          parts == [key + "$" + str(i+1) for i in range(len(parts))])
        for k in parts:
            path = ROOT / "sounds" / dialog[k][4]
            assert path not in files
            files.add(path)
            with wave.open(str(path)) as w:
                assert w.getparams()[:3] == (1, 2, 22050)
                assert w.getnframes() > 11025
                assert len(w.readframes(w.getnframes())) == 2*w.getnframes()
    if name == "c_showDialogEnd":
        resumed.add(args[0])
    if name == "a_showMessage":
        assert args[0] + "$" in messages
    if name in ("a_showUnitIcon", "a_showZoneIcon"):
        assert all(args[-1] + s in strings for s in ("", "_desc", "_add"))
assert shown == resumed and len(shown) == 7
assert dialog["mog93_irene$"][2] == "Айрин."
assert rewards == ["us_delta_01", "us_delta_sniper_01"]
assert files == set((ROOT / "sounds/dialogs/Mission_Mog93").glob("*.wav"))
print("mog93 OK:", len(triggers), "triggers,", len(files), "voices,", len(campaign), "campaign missions")

# Сверяем состав в DTA с разреженными таблицами и идентификаторами сценария.
import sys
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "editor"))
from mog93 import parse

records = list(parse((ROOT / "spawns/mog93.spawn").read_bytes()))
assert any(r["_kind"] == "$water" for r in records)
assert any(r["_kind"] == "landscapes" and r["_sys"].lower() == "mog93" for r in records)
humans = by_id("scripts/species/humans")
squads = prototypes["squad"]
named = {r["name"]: r for r in records if r["_kind"] == "squads"}
for name, proto in (("assault", "mog93_delta"), ("gordon", "mog93_gordon"),
                    ("shughart", "mog93_shughart")):
    squad = named[name]
    assert squad["_sys"] == proto and squad["level"] == 6
    members = [r["_sys"] for r in records if r["_kind"] == "humans"
               and r["squad_id"] == squad["squad_id"]]
    assert members == [squads[proto][i] for i in range(2, 14) if squads[proto].get(i)]
    assert all(humans[m][4] == "mog93_vest" for m in members)
    if name == "assault":
        assert len(members) == 6 and all("wto_inf_m4_opt" in humans[m][14] for m in members)
    else:
        assert len(members) == 1
assert not humans[squads["mog93_blackburn"][2]].get(14)
assert squads["mog93_rangers"][7] == "wto_us_rangers_m240"
assert [squads["mog93_mg"][k] for k in (2, 3)] == ["wto_us_rangers_m240", "wto_us_rangers_m60"]
for stem in ("us_delta_sniper_", "us_rangers_sniper_", "us_seal_", "wto_us_delta_",
             "wto_pmc_", "wto_cia_", "wto_pmc_escort_", "wto_uk_", "wto_us_rangers_",
             "wto_us_infantry_"):
    assert "inf_m21" in humans[stem + "m21"][14].split()
    if stem.startswith("wto_"):
        assert "inf_m60" in humans[stem + "m60"][14].split()
for key in ("m21", "m60"):
    for aux in ("m9", "mp5", "hk"):
        assert "inf_" + key in humans["wto_pmcfs_" + key + "_" + aux][14].split()

actions = [(a.findtext("Name"), *(p.text for p in a.findall("Param")))
           for a in root.findall(".//Action")]
hawks = {a[1] for a in actions if a[0] == "a_spawnUnitToZone" and a[2] == "helicopter"}
assert len(hawks) == 4
for uid in hawks:
    assert ("a_changeUnitAiType", "patrol", uid) in actions
    assert ("a_changeUnitTeam", "usa", uid) not in actions
    assert any(t.findtext("ExecNumber") == "0" and t.find(
        "./Action[Name='a_setUnitFuelQuantity']/Param") is not None and
        t.findtext("./Action[Name='a_setUnitFuelQuantity']/Param") == uid
        for t in triggers.values())
assert ("a_moveUnitToBuilding", "eversmann", "mog114_roof") in actions
assert ("a_moveUnitToBuilding", "chalk2", "mog115_roof") in actions
print("mog93: map, roster, customisation and helicopters OK")
