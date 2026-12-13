"""Воспроизведение событий mog93 без движка. Движение и время задаёт тест."""
from itertools import permutations
import xml.etree.ElementTree as ET


def command(element):
    return (element.findtext("Name"), *(p.text for p in element.findall("Param")))


class Mission:
    def __init__(self):
        root = ET.parse("basis/spawns/mog93.triggers")
        self.triggers = {t.get("guid"): t for t in root.findall("Trigger")}
        self.enabled = {i for i, t in self.triggers.items() if t.get("active") == "1"}
        self.variables = {v.get("name"): int(v.get("default")) for v in root.findall("Variable")}
        self.effects = []
        self.dead = set()

    def fire(self, key, *events, blocked=False):
        trigger = self.triggers[key]
        active = key in self.enabled

        def test(condition):
            op, *args = command(condition)
            if op == "c_variableOperations":
                assert args[1] == "equal"
                return self.variables[args[0]] == int(args[2])
            if op == "c_killedUnit":
                return (args[0] in self.dead) == (args[1] == "normal")
            if op in ("c_teamInZone", "c_unitInZone"):
                return ((args[0], args[1]) in events) == (args[2] == "normal")
            if op == "c_unitLoadToTransport":
                return tuple(args) in events
            if op == "c_showDialogEnd":
                return ("a_showDialog", args[0]) in self.effects
            if op == "c_triggerTimeOut":
                return int(args[0]) == 0 or int(args[0]) in events
            raise ValueError(op)

        combine = any if trigger.get("any") == "1" else all
        ready = active and combine(test(c) for c in trigger.findall("Condition"))
        assert ready != blocked, (trigger.findtext("Name"), self.enabled, events)
        if blocked:
            return
        self.enabled.remove(key)
        for action in trigger.findall("Action"):
            op, *args = command(action)
            self.effects.append(command(action))
            if op == "a_switchTriggerState":
                (self.enabled.add if args[0] == "activate" else self.enabled.discard)(args[1])
            if op == "a_setVariable":
                assert args[1] in ("set", "increase")
                self.variables[args[0]] = int(args[2]) + (
                    self.variables[args[0]] if args[1] == "increase" else 0)
            if op == "a_killUnit":
                self.dead.add(args[0])


def play(loss=None):
    m = Mission()
    run = m.fire
    run("100")
    run("101")
    run("103", ("mog102_lz", "hawk61"))
    run("105", blocked=True)
    run("104", ("mog111_lz2", "hawk64"))
    run("105")
    run("205")
    run("107", ("mog103_hotel", "eversmann"), blocked=True)
    hotel = (("mog103_hotel", "eversmann"), ("mog103_hotel", "blackburn"))
    run("107", *hotel)
    run("207")
    run("120", ("mog120_k4", "mcknight"))
    run("121", ("mog103_hotel", "medevac"))
    run("124", *hotel, blocked=True)
    run("122", ("mog103_hotel", "prisonbus"))
    run("124", *hotel)
    run("108", ("mog104_super61", "hawk61"))
    run("208")
    run("139")
    if loss == "boarding":
        return m
    if loss in ("medevac", "eversmann", "detained1"):
        m.dead.add(loss)
        run({"medevac": "126", "eversmann": "125", "detained1": "130"}[loss])
        assert ("a_endMission", "failed") in m.effects
        return
    run("131", 16)
    if loss == "optional":
        m.dead.add("forgotten")
        run("135")
    else:
        run("134", ("mog118_mg", "usa"))
    run("129", ("mog119_cross", "usa"), ("mog119_cross", "terrorists"), blocked=True)
    run("129", ("mog119_cross", "usa"))
    run("146", blocked=True)
    run("140", ("detained1", "prisonbus"))
    run("143", 45, blocked=True)
    if loss == "optional":
        run("144", 45)
        run("141", ("detained2", "prisonbus"), blocked=True)
    else:
        run("141", ("detained2", "prisonbus"))
    run("146", blocked=True)
    run("142", ("assault", "prisonbus"))
    run("146")
    run("133", ("mog119_cross", "prisonbus"))
    run("138", ("mog106_convoy", "prisonbus"))
    run("109", ("mog104_super61", "eversmann"))
    run("111", ("mog105_super64", "hawk64"))
    run("211")
    if loss == "optional":
        m.dead.add("shughart")
        run("137")
    else:
        run("136", ("mog105_super64", "usa"))
    run("112")
    run("113", ("mog104_super61", "usa"))
    run("213")
    run("114", ("mog107_stadium", "rescue"), blocked=True)
    run("127", ("blackburn", "mcknight"), blocked=True)
    run("127", ("blackburn", "medevac"))
    run("132", ("mog100_base", "medevac"))
    run("128", ("mog100_base", "medevac"), ("mog100_base", "blackburn"))
    run("114", ("mog107_stadium", "rescue"))
    run("214")
    assert [a for a in m.effects if a[0] == "a_endMission"] == [("a_endMission", "victory")]
    assert not any(a[0] == "a_changeUnitTeam" and a[1] == "usa" and
                   a[2] in {"mcknight", "rear", "transport", "prisonbus", "hawk61", "hawk64",
                            "hawk62", "hawk68"} for a in m.effects)


for case in (None, "optional", "eversmann", "medevac", "detained1"):
    play(case)
print("mog93: 5 event sequences OK")

# Четыре события в произвольном порядке. У каждого пассажира есть запасной
# вариант посадки, взаимно исключающий обычное подтверждение.
for order in permutations(range(4)):
    for mask in range(8):
        mission = play("boarding")
        for passenger in order:
            mission.fire("146", blocked=True)
            if passenger == 3:
                mission.fire("129", ("mog119_cross", "usa"))
                continue
            who = ("detained1", "detained2", "assault")[passenger]
            normal = (str(140 + passenger), (who, "prisonbus"))
            timeout = (str(143 + passenger), 45)
            first, second = (timeout, normal) if mask & (1 << passenger) else (normal, timeout)
            mission.fire(*first)
            mission.fire(*second, blocked=True)
        mission.fire("146")
        mission.fire("146", blocked=True)
        assert mission.variables["departed"] == 1
print("mog93: 192 boarding sequences OK")
