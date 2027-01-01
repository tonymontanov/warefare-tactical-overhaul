-- Lua 5.0, repository root: host.exe tools/tests/panel.lua
-- Use the real shop panel with a single simulated unit and no native writes.
io, loadlib = nil, nil
local stock = "us_pmc_team_01"
local upgraded = stock .. "__v90__a110__c30__ou1"
local smoke = stock .. "__c50__b0__ginf_sg__ou1"
local radio = stock .. "__v95__c80__b2__ou1"
local prices = {[stock] = 180, [upgraded] = 210, [smoke] = 230, [radio] = 260}
local unit = { sysname = stock, callsign = "Alpha", type = 3 }
local points, writes, title = 100, 0, ""
local function noop() end
wto = {
    squadInfo = function(name) return { cost = prices[name] or 180 } end,
    vehicleInfo = function() return { cost = 1000 } end,
    uiShow = noop, uiCheck = noop, uiDisable = noop, shopRefresh = noop,
    uiText = function(id, value)
        if id == "wto_Title" then title = value end
    end,
    shopPool = function() return { garrison = { unit } } end,
    shopPoints = function(delta)
        points = points + (delta or 0)
        return points
    end,
    shopSetPrototype = function(list, index, name)
        assert(list == "garrison" and index == 1)
        unit.sysname, writes = name, writes + 1
        return true
    end
}
dofile("basis/scripts/lua/wto.lua")
WTO.isPrototype = function(name, kind)
    return kind == 3 and prices[name] ~= nil
end
local member = { name = "us_pmc_01", mounts = { "inf_m16" } }
WTO.infos[stock] = { members = {member, member, member, member}, specialty = 0, cost = 180 }
local function openPanel()
    title = ""
    WTO.panelOpen("garrison", 1)
    assert(WTO.panel.open and string.find(title, "Alpha"))
end
local function marked()
    return string.find(title, "[+]", 1, true) ~= nil
end

openPanel()
assert(not marked() and WTO.panel.applied.vest == "std")
WTO.panelSelect(3) -- equipment tab: vest header, standard, heavy
assert(WTO.panel.state.vest == "heavy" and WTO.panel.applied.vest == "std")
assert(not marked() and points == 100 and writes == 0)
WTO.panelClose()
assert(not WTO.panel.open and unit.sysname == stock and points == 100 and writes == 0)
openPanel()
assert(WTO.panel.state.vest == "std" and not marked())
WTO.panelSelect(3)
WTO.panelApply()
assert(unit.sysname == upgraded and points == 70 and writes == 1)
assert(marked() and WTO.panel.applied.vest == "heavy")
WTO.panelClose()
openPanel()
assert(marked() and WTO.panel.state.vest == "heavy")
WTO.panelApply()
assert(points == 70 and writes == 1)
WTO.panelSelect(2) -- pending removal leaves the installed marker visible
assert(marked() and WTO.panel.state.vest == "std")
WTO.panelApply()
assert(not marked() and unit.sysname == stock and points == 100 and writes == 2)
WTO.panelClose()

-- B-18. Neither an unmodified squad nor the alternate mission11a spelling
-- should lose its actual equipment on the next visit to the panel.
local engineer = "us_delta_01_engineer"
WTO.infos[engineer] = {members = {member, member, member}, specialty = 1, cost = 500}
local base, state, other = WTO.parseName(engineer)
assert(state.special == "none" and WTO.buildName(base, state, other) == engineer)
state.special = "c4"
assert(WTO.buildName(base, state, other) == engineer .. "__v95__c60__b1__ginf_c4")
local legacy = engineer .. "__v95__c40__ginf_c4__rinf_m16__twto_inf_m16_opt"
base, state, other = WTO.parseName(legacy)
assert(state.special == "c4" and state.sight == "optic")
state.vest = "heavy"
local updated = WTO.buildName(base, state, other)
assert(string.find(updated, "__b1__ginf_c4", 1, true))
base, state, other = WTO.parseName(updated)
assert(WTO.buildName(base, state, other) == updated)

-- A vehicle can have a named variant even with zero explicit upgrade tags.
unit.type, unit.sysname = 0, "tank_m113_m240"
openPanel()
assert(not marked())
WTO.panelClose()
unit.sysname = "tank_m113_m240_arm"
openPanel()
assert(marked())
WTO.panelClose()

-- Панель показывает десять строк. Проверяем выбор ниже видимой области
-- через прокрутку и кнопки, затем восстанавливаем комплект по имени.
local function selectVisible(index)
    local p = WTO.panel
    assert(index > 0 and index <= table.getn(p.rows))
    for step = 1, table.getn(p.rows) do
        if index <= p.scroll then WTO.onWheel(true)
        elseif index > p.scroll + WTO.ROWS then WTO.onWheel(false)
        else
            WTO.onClick("wto_Buy" .. (index - p.scroll))
            return
        end
    end
    error("unreachable panel row " .. index)
end
unit.type, unit.exp = 3, 2000
local function rowIndex(label)
    for i, row in ipairs(WTO.panel.rows) do
        if row.text == label and not row.disabled then return i end
    end
end
local function setCount(group, count)
    WTO.onClick("wto_Tab2")
    local found = false
    for i, row in ipairs(WTO.panel.rows) do
        if row.header then found = string.find(row.header, group, 1, true) end
        if found and row.text == count and not row.disabled then selectVisible(i) return end
    end
    error(group .. " " .. count)
end
local function prepare(id, size)
    local guys = {}
    for i = 1, size do table.insert(guys, member) end
    if id == "us_rangers_01" then
        guys[5] = {name = "wto_us_rangers_m79", mounts = {"wto_inf_m79","inf_m16"}}
        guys[6] = {name = "wto_us_rangers_m60", mounts = {"inf_m60"}}
    elseif id == "us_infantry_01" then
        guys[size] = {name = "wto_us_infantry_m60", mounts = {"inf_m60"}}
    end
    WTO.infos[id] = {members = guys, specialty = 0, cost = 180}
end

-- W1. Покупка, повторное открытие и замена дыма другим спецсредством.
prepare(stock, 4)
unit.sysname = stock
openPanel()
selectVisible(rowIndex("Дымовые гранаты"))
assert(WTO.panel.state.special == "smoke")
WTO.panelApply()
assert(unit.sysname == smoke and points == 50, unit.sysname)
WTO.panelClose()
openPanel()
assert(WTO.panel.applied.special == "smoke")
selectVisible(rowIndex("Радиостанция"))
WTO.panelApply()
assert(unit.sysname == radio and points == 20, unit.sysname)
selectVisible(rowIndex("Нет"))
WTO.panelApply()
assert(unit.sysname == stock and points == 100)
WTO.panelClose()
for _, id in ipairs({"us_delta_01", "us_delta_sniper_01", "us_delta_01_engineer", "saudi_guard_01",
                     "saudi_guard_sniper", "us_cia_team_01", "us_green_berets", "us_green_berets_group"}) do
    prepare(id, 4)
    local text = table.concat(WTO.debugRows(id, 1), "\n")
    assert(string.find(text, "Радиостанция") and not string.find(text, "Дымовые гранаты"), id .. text)
end

-- Выбор через интерфейс должен сразу назначать M21, в том числе в ЧВК.
prepare(stock, 4)
WTO.infos[stock].thresholds = {0,33,133,400,800,1333}
for i, xp in ipairs(WTO.infos[stock].thresholds) do
    assert(WTO.upgradeLimit(stock, xp) == i)
    if i > 1 then assert(WTO.upgradeLimit(stock, xp-1) == i-1) end
end
unit.sysname, unit.exp = stock, 0
WTO.panel.tab = 1
openPanel()
selectVisible(rowIndex("Тяжёлая разгрузка"))
assert(not rowIndex("Средства наблюдения") and not rowIndex("Оптические прицелы"))
selectVisible(rowIndex("Тяжёлая броня"))
assert(WTO.panel.state.vest == "std" and WTO.panel.state.armor == "heavy")
unit.exp = 33
WTO.panelRender()
selectVisible(rowIndex("Средства наблюдения"))
selectVisible(rowIndex("Оптические прицелы"))
assert(WTO.panel.state.optics == "std" and WTO.panel.state.sight == "optic")
assert(WTO.upgradeUsed(stock, WTO.panel.state) == 2)
selectVisible(rowIndex("Вернуть штатную"))
assert(WTO.upgradeUsed(stock, WTO.panel.state) == 0)
WTO.panelClose()
unit.exp = 2000
for _, id in ipairs({"us_pmc_team_01","us_pmc_escort_01"}) do
    prepare(id, id == "us_pmc_team_01" and 4 or 3)
    unit.sysname = id
    openPanel()
    setCount("Снайперы","1")
    WTO.onClick("wto_Tab3")
    assert(WTO.panel.rows[rowIndex("M21")].chosen)
    assert(WTO.panel.state.comp.sn[1] == "m21" and WTO.priceOf(id, WTO.panel.state) == 80)
    selectVisible(rowIndex("Colt Model 723"))
    assert(WTO.panel.state.comp.sn[1] == "colt723" and WTO.priceOf(id, WTO.panel.state) == 160)
    local card = WTO.panel.rows[rowIndex("Colt Model 723")].desc
    for _, text in ipairs({"до 80 м", "Разброс 0,5", "Интервал 5 с", "Боезапас 240 (ЧВК 204)"}) do
        assert(string.find(card, text, 1, true), card)
    end
    WTO.panelClose()
end
for _, id in ipairs({"us_rangers_sniper_01","us_delta_sniper_01","us_seal_team_01"}) do
    local sniper = {name = WTO.SQUADS[id].snipers .. "m21", mounts = {"inf_m21","inf_hkmp5"}}
    WTO.infos[id] = {members = {sniper, sniper}, specialty = 0, cost = 180}
    if id == "us_rangers_sniper_01" then
        local lamp = id .. "__v95__c200__b2__m1__tus_rangers_sniper_qmf__m2__tus_rangers_sniper_qmf"
        local base, state = WTO.parseName(lamp)
        assert(base == id and state.special == "radio" and state.snw[1] == "qmf" and state.snw[2] == "qmf")
        assert(WTO.upgradeUsed(base, state) == 3 and WTO.priceOf(base, state) == 200)
        assert(WTO.buildName(base, state) == lamp)
    end
    unit.sysname = id
    openPanel()
    WTO.onClick("wto_Tab3")
    local selected = 0
    for _, row in ipairs(WTO.panel.rows) do
        if row.text == "M21" and row.chosen then selected = selected + 1 end
    end
    assert(selected == 2 and WTO.priceOf(id, WTO.panel.state) == 0, id)
    selectVisible(rowIndex("Colt Model 723"))
    assert(WTO.priceOf(id, WTO.panel.state) == 80)
    local colt = "__m1__t" .. WTO.SQUADS[id].snipers .. "colt723"
    assert(WTO.buildName(id, WTO.panel.state) == id .. "__c80" .. colt)
    assert(not rowIndex("Автомат HK"))
    selectVisible(rowIndex("Пистолет-пулемёт MP5A2"))
    assert(string.find(WTO.buildName(id, WTO.panel.state), "__rinf_hkmp5__tinf_mp5a2", 1, true))
    assert(string.find(WTO.buildName(id, WTO.panel.state), colt, 1, true))
    selectVisible(rowIndex("Пистолет-пулемёт MP5K"))
    selectVisible(rowIndex("M21"))
    assert(WTO.buildName(id, WTO.panel.state) == id)
    unit.exp = 0
    WTO.onClick("wto_Tab1")
    selectVisible(rowIndex("Тяжёлая броня"))
    WTO.onClick("wto_Tab3")
    assert(not rowIndex("M24"))
    WTO.onClick("wto_Tab1")
    selectVisible(rowIndex("Вернуть штатную"))
    WTO.onClick("wto_Tab3")
    assert(rowIndex("M24"))
    unit.exp = 2000
    WTO.panelClose()
end
assert(WTO.SQUADS.us_pmc_team_01 and WTO.SQUADS.us_pmc_escort_01)
local grenades = {{"M79","m79",100}, {"M320","m320",115}, {"ММ-1","mm1",130}}
for id, size in pairs({us_rangers_01=6, us_pmc_team_01=4, us_pmc_escort_01=3}) do
    prepare(id, size)
    local b, s, o = WTO.parseName(id)
    assert(WTO.baseRifle(id) == "inf_m16")
    assert(not WTO.DEFAULTS[id])
    unit.sysname = WTO.buildName(b, s, o)
    openPanel()
    local st = WTO.panel.state
    if id == "us_rangers_01" then
        assert(st.comp.gr[1] == "m79" and not st.comp.gl[1] and st.comp.mg[1] == "m60")
        assert(unit.sysname == id)
        setCount("Гранатомётчики", "1")
        assert(st.comp.gr[1] == "m79" and st.comp.gl[1] == "smaw")
        setCount("Гранатомётчики", "2")
        setCount("Пулемётчики", "2")
        setCount("Гренадеры", "1")
        assert(st.comp.gl[2] == "smaw" and st.comp.mg[2] == "m60")
    else
        assert(not st.comp.gr[1])
        if id == "us_pmc_escort_01" then setCount("Снайперы", "нет") end
        setCount("Гренадеры", "1")
    end
    WTO.onClick("wto_Tab3")
    local start = WTO.priceOf(id, st) - 100
    for _, option in ipairs(grenades) do
        selectVisible(rowIndex(option[1]))
        assert(st.comp.gr[1] == option[2])
        assert(WTO.priceOf(id, st) == start + option[3])
        st.sight, st.rifle = "optic", "inf_m4"
        local name = WTO.buildName(id, st, WTO.panel.other)
        local base2, state2, other2 = WTO.parseName(name)
        assert(string.find(name, "__rinf_m16__twto_inf_m4_opt"))
        assert(string.len(name) < 256 and state2.comp.gr[1] == option[2])
        assert(name == WTO.buildName(base2, state2, other2))
        st.sight, st.rifle = "mech", "inf_m16"
    end
    WTO.panelClose()
end

-- Полный доступный состав рейнджеров помещается в имя и список тегов движка.
local b, maxed, rest = WTO.parseName("us_rangers_01")
maxed.comp.mg, maxed.comp.gl, maxed.comp.gr = {"m249","m249"}, {"smaw","smaw"}, {"m320"}
maxed.armor, maxed.vest, maxed.optics, maxed.special = "heavy", "heavy", "better", "c4"
maxed.sight, maxed.rifle = "optic", "inf_hk41"
local full = WTO.buildName(b, maxed, rest)
local _, tags = string.gsub(full, "__", "")
assert(string.len(full) < 256 and tags <= 32, full)
local b2, fullState, tail = WTO.parseName(full)
assert(full == WTO.buildName(b2, fullState, tail), full)

-- Обе расстановки прежней пары отряда рейнджеров сохраняют порядок мест.
for _, pair in ipairs({{"mm1","smaw"},{"smaw","mm1"}}) do
    local name = "us_rangers_01__c270__m4__twto_us_rangers_" .. pair[1] ..
        "__m5__twto_us_rangers_" .. pair[2] .. "__m6__twto_us_rangers_m240"
    local b, st, other = WTO.parseName(name)
    assert(WTO.buildName(b, st, other) == string.gsub(name, "__c270", "__c130"))
end

-- Снятый с продажи гренадер сохраняется без возможности смены на другой вариант.
for _, id in ipairs({"us_infantry_01","uk_infantry","us_cia_team_01"}) do
    prepare(id, 5)
    local text = table.concat(WTO.debugRows(id, 3), "\n")
    for _, option in ipairs(grenades) do assert(not string.find(text, option[1], 1, true)) end
end
unit.sysname = "us_infantry_01__c100__m5__twto_us_infantry_m79"
openPanel()
WTO.onClick("wto_Tab3")
assert(rowIndex("M79") and not rowIndex("ММ-1") and not rowIndex("M320"))
setCount("Гренадеры", "нет")
assert(not WTO.panel.state.comp.gr[1])
setCount("Гренадеры", "1")
assert(WTO.panel.state.comp.gr[1] == "m79")
WTO.panelClose()

-- Добавление пулемётчика через вкладку комплектации, включая отряды
-- без пулемётчика в таблице и без стартовой выдачи через DEFAULTS.
for id, squad in pairs(WTO.SQUADS) do
    if squad.caps.mg and not squad.fixed then
        local included = id == "us_rangers_01" or id == "us_infantry_01"
        prepare(id, id == "us_rangers_01" and 6 or 7)
        unit.sysname = id
        openPanel()
        WTO.onClick("wto_Tab2")
        for i, row in ipairs(WTO.panel.rows) do
            if row.header and string.find(row.header, "Пулемётчики") then
                selectVisible(i + (included and 1 or 2))
                break
            end
        end
        assert(WTO.panel.state.comp.mg[1] == "m60", id)
        WTO.onClick("wto_Tab3")
        for _, item in ipairs({{"M240",60},{"M249",110},{"M60",40}}) do
            local index = 0
            for i, row in ipairs(WTO.panel.rows) do
                if row.text == item[1] and not row.disabled then index = i break end
            end
            selectVisible(index)
            local s = WTO.panel.state
            assert(WTO.priceOf(id, s) == item[2] - (included and 40 or 0), id)
            local _, saved = WTO.parseName(WTO.buildName(id, s, WTO.panel.other))
            assert(saved.comp.mg[1] == string.lower(item[1]), id)
        end
        WTO.panelClose()
    end
end

-- При создании резерва явное снаряжение и техника должны остаться как есть.
local preset = "us_infantry_01__c60__m7__twto_us_infantry_m240"
local reserve = {}
for _, id in ipairs({"us_infantry_01", "us_rangers_01", "us_pmc_escort_01", preset}) do
    table.insert(reserve, {type = 3, sysname = id})
end
table.insert(reserve, {type = 0, sysname = "tank_m113_m240"})
WTO.loadNative = function() return true end
wto.getPool = function() return {reserve = reserve} end
local replacements = 0
function WTO.setPrototype(list, index, name)
    assert(list == "reserve" and index <= 3)
    replacements = replacements + 1
    reserve[index].sysname = name
    return true
end
WTO.applyDefaults()
WTO.applyDefaults()
assert(replacements == 0 and reserve[4].sysname == preset and reserve[5].sysname == "tank_m113_m240")
for i = 1, 3 do
    local _, saved = WTO.parseName(reserve[i].sysname)
    assert(saved.comp.mg[1] == (i <= 2 and "m60" or nil) and not saved.comp.mg[2])
    assert(saved.comp.gr[1] == (i == 2 and "m79" or nil) and not saved.comp.sn[1] and not saved.comp.gl[1])
    assert(WTO.priceOf(reserve[i].sysname, saved) == 0)
end
prepare("us_pmc_team_01", 4)
for _, start in ipairs({"us_pmc_team_01__v95__c160__b1__ginf_c4__m4__twto_pmc_m79",
                        "us_pmc_team_01__v95__c130__b1__ginf_c4__rinf_m16__tinf_ak101__m4__twto_pmc_m60"}) do
    local base, state, tags = WTO.parseName(start)
    assert(state.special == "c4" and start == WTO.buildName(base, state, tags), start)
    assert(WTO.upgradeUsed(base, state) == (state.rifle == "inf_m16" and 2 or 3))
end
print("WTO panel OK")

-- Проверяем фактические строки панели и сохранение уровня брони при смене оружия.
local function chooseVehicle(kind, source, label, expected)
    unit.type, unit.sysname, unit.passengers = kind, source, nil
    openPanel()
    selectVisible(assert(rowIndex(label), source))
    assert(WTO.panel.state.variant == expected, source)
    local name = WTO.buildVehicleName(source, WTO.panel.state, {})
    assert(name == expected, name)
    WTO.panelClose()
end
for _, suffix in ipairs({"", "_arm", "_arm2"}) do
    chooseVehicle(2, "car_hummer_m240"..suffix, "Пулемёт M134", "car_hummer_m134"..suffix)
    chooseVehicle(0, "tank_m113_m240"..suffix, "Пулемёт M134", "tank_m113_m134"..suffix)
end
chooseVehicle(1, "vertolet_kiowa_base", "Снайперская винтовка", "vertolet_kiowa_sdmr")
chooseVehicle(1, "vertolet_kiowa_base", "Пулемёт M249", "vertolet_kiowa_m249")
chooseVehicle(1, "vertolet_uh1h", "M61 «Вулкан»", "vertolet_huey_m61")
chooseVehicle(1, "vertolet_uh1h", "Гранатомёт M40", "vertolet_huey_m40")
chooseVehicle(1, "vertolet_oh6_base", "Два M134", "vertolet_oh6_mg")
chooseVehicle(1, "vertolet_oh6_base", "Два M134 и НУРС", "vertolet_oh6_nurs")
chooseVehicle(1, "vertolet_apache_longbow_base", "Мульти", "vertolet_apache_longbow_nurs")
local warrior, tow = "tank_us_warrior", "tank_us_warrior_ptur"
WTO.vinfos[warrior], WTO.vinfos[tow] = {cost=1250,capacity=7}, {cost=1500,capacity=7}
chooseVehicle(0, warrior, "Пушка и ПТУР TOW", tow)
chooseVehicle(0, tow, "25-мм пушка", warrior)
chooseVehicle(0, "tank_warrior", "Пушка и ПТУР TOW", "tank_warrior_ptur")
local family = WTO.vehicleVariant(warrior)
assert(table.getn(family.weapons) == 2 and family ~= WTO.vehicleVariant("tank_warrior"))
local _, standard = WTO.parseVehicleName(warrior, 0)
local _, armed = WTO.parseVehicleName(tow, 0)
assert(WTO.vehiclePrice(warrior, armed) - WTO.vehiclePrice(warrior, standard) == 250)
assert(WTO.vehiclePrice(tow, standard) - WTO.vehiclePrice(tow, armed) == -250)
unit.type = 1
assert(WTO.vehicleVariant("car_hummer_woodland") == nil)
unit.sysname, unit.passengers = "vertolet_oh6_base", {{sysname = stock, type = 3}}
WTO.vinfos.vertolet_oh6_mg.capacity = 0
WTO.vinfos.vertolet_oh6_nurs.capacity = 0
openPanel()
assert(not rowIndex("Два M134") and not rowIndex("Два M134 и НУРС"))
WTO.panelClose()

-- W4. Вызываем настоящий путь добавления в резерв вплоть до game.add*Reserve.
-- В пуле уже есть ветераны. Новые карточки могут совпадать с ними по модели.
console = {log = noop}
dofile("basis/scripts/global_map.lua")
local army = {
    us_infantry_ptur_squad_01 = 1, us_infantry_pzrk_squad_01 = 1,
    us_mortar_team_01 = 1, us_engineer = 1, car_hummer_m240 = 1, car_m817_truck = 1,
    tank_m113_m240 = 1, tank_abrams_base = 1, tank_bradley_base = 1
}
local special = {us_rangers_01 = 2, us_rangers_sniper_01 = 1}
local helicopters = {mission11a = 4, mission_airport = 3, missionN3 = 5, mission3c2 = 4, mission_xxx = 5}
local artillery = {mission11a = 3, missionN3 = 1, mission_xxx = 1}
local pool
wto.getPool = function() return pool end
local function append(kind)
    return function(id)
        table.insert(pool.reserve, {sysname = id, type = kind})
    end
end
game = {addTankReserve = append(0), addHeliReserve = append(1),
        getObjectName = function(name) return name end, hideObject = noop, showObject = noop,
        addCarReserve = append(2), addSquadReserve = append(3)}
function WTO.setPrototype() error("Unexpected change to a reserve card") end
assert(table.getn(Missions) == 12)
for i, mission in ipairs(Missions) do
    local marine = {sysname = "us_infantry_01", type = 3, callsign = "Bravo", level = 4}
    local ranger = {sysname = "us_rangers_01", type = 3, callsign = "Charlie", level = 5}
    local veteran = {sysname = "tank_us_challenger2", type = 0}
    pool = {reserve = {marine, ranger}, garrison = {veteran}}
    addMissionReserve(mission)
    WTO.applyDefaults()
    assert(pool.reserve[1] == marine and marine.callsign == "Bravo" and marine.level == 4)
    assert(pool.reserve[2] == ranger and ranger.callsign == "Charlie" and ranger.level == 5)
    assert(pool.garrison[1] == veteran and table.getn(pool.garrison) == 1)
    local shop, air, guns = {}, 0, 0
    for j = 3, table.getn(pool.reserve) do
        local card = pool.reserve[j]
        local id = card.sysname
        assert(not string.find(id, "__", 1, true) and not WTO.DEFAULTS[id], id)
        local family, weapon, level = WTO.vehicleVariant(id)
        if family then
            local basic = family.weapons[1]
            if family.id == "hummer" or family.id == "m113" then
                assert(weapon.id == "m240" and level == 1, id)
            else
                assert(id == basic.variants[1], id)
            end
        end
        if id == "tank_us_leclerc" then assert(card.type == 0, mission) end
        if id == "car_condor" then assert(card.type == 2, mission) end
        if card.type == 1 then air = air + 1 end
        if id == "tank_paladin" or id == "tank_crusader" or id == "tank_mlrs" then guns = guns + 1 end
        shop[id] = (shop[id] or 0) + 1
    end
    assert(air == (helicopters[mission] or 0) and guns == (artillery[mission] or 0), mission)
    if air > 0 then
        assert(shop.vertolet_blackhawk_base == 1, mission)
        assert(shop.vertolet_apache_base == (i ~= 11 and 1 or nil), mission)
        assert(shop.vertolet_uh1h == ((i == 6 or i == 8) and 1 or nil), mission)
        assert(shop.vertolet_apache_longbow_base == (i ~= 8 and 1 or nil), mission)
        assert(shop.vertolet_oh6_base == (i >= 9 and 1 or nil), mission)
        assert(shop.vertolet_kiowa_base == (i >= 9 and 1 or nil), mission)
    end
    for id, n in pairs(special) do assert(shop[id] == (i >= 9 and n or nil), id) end
    assert(shop.car_arv_base == (i >= 5 and i ~= 7 and 1 or nil), mission)
    assert(shop.uk_infantry == (i >= 10 and 1 or nil), mission)
    assert(shop.car_condor == (i >= 10 and 1 or nil), mission)
    assert(shop.us_infantry_01 == (i >= 5 and (i >= 10 and 1 or 2) or nil), mission)
    local leclerc = mission == "mission3c" or mission == "mission_xxx"
    assert(shop.tank_us_leclerc == (leclerc and 1 or nil) and not shop.tank_leclerc, mission)
    if i <= 4 then
        assert(shop.car_landrover110 == (i == 3 and 2 or 1), mission)
        assert(shop.car_dpv == (i <= 3 and 1 or nil), mission)
        assert(shop.us_pmc_atgm_01 == 1, mission)
        if i == 2 or i == 3 then assert(shop.us_pmc_team_01 == 2, mission) end
        for id in pairs(shop) do
            assert(string.find(id, "^us_pmc_") or id == "car_landrover110" or id == "car_dpv"
                or (i >= 3 and (id == "tank_m113_m240" or id == "tank_us_warrior" or id == "tank_us_challenger2")), id)
        end
        if i >= 3 then assert(shop.tank_us_warrior and shop.tank_us_challenger2) end
    else
        for id, n in pairs(army) do assert(shop[id] == n, id) end
        for id in pairs(shop) do
            assert(not string.find(id, "^us_pmc_") and (id == "tank_us_leclerc" or not string.find(id, "^tank_us_"))
                and id ~= "car_landrover110" and id ~= "car_dpv", id)
        end
    end
end
print("WTO vehicle panel and 12 campaign reserves OK")
