-- Lua 5.0, repository root: host.exe tools/tests/panel.lua
-- Use the real shop panel with a single simulated unit and no native writes.
io, loadlib = nil, nil
local stock = "us_pmc_team_01"
local upgraded = stock .. "__v90__a110__c30"
local unit = { sysname = stock, callsign = "Alpha", type = 3 }
local points, writes, title = 100, 0, ""
local function noop() end
wto = {
    squadInfo = function(name) return { cost = name == upgraded and 210 or 180 } end,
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
    return kind == 3 and (name == stock or name == upgraded)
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
unit.type = 3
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
    WTO.infos[id] = {members = guys, specialty = 0, cost = 180}
end
local grenades = {{"M79","m79",100}, {"M320","m320",115}, {"ММ-1","mm1",130}}
for id, size in pairs({us_pmc_fs_01=3, us_rangers_01=6, us_pmc_team_01=4, us_pmc_escort_01=3}) do
    prepare(id, size)
    local b, s, o = WTO.parseName(id)
    assert(WTO.baseRifle(id) == "inf_m16")
    if WTO.DEFAULTS[id] then
        for role, choices in pairs(WTO.DEFAULTS[id].comp) do s.comp[role] = choices end
    end
    unit.sysname = WTO.buildName(b, s, o)
    openPanel()
    local st = WTO.panel.state
    if id == "us_rangers_01" then
        assert(st.comp.gr[1] == "mm1" and not st.comp.gl[1] and st.comp.mg[1] == "m60")
        assert(unit.sysname == id .. "__c170__m5__twto_us_rangers_mm1__m6__twto_us_rangers_m60")
        setCount("Гренадеры", "нет")
        setCount("Гранатомётчики", "1")
        assert(not st.comp.gr[1] and st.comp.gl[1] == "smaw")
        setCount("Гранатомётчики", "2")
        setCount("Пулемётчики", "2")
        setCount("Гренадеры", "1")
        assert(st.comp.gl[2] == "smaw" and st.comp.mg[2] == "m60")
    elseif id == "us_pmc_fs_01" then
        assert(st.spw == "m60")
        WTO.onClick("wto_Tab3")
        selectVisible(rowIndex("Автомат HK"))
        assert(st.spaux == "hk")
    else
        assert(not st.comp.gr[1])
        if id == "us_pmc_escort_01" then setCount("Снайперы", "нет") end
        setCount("Гренадеры", "1")
    end
    WTO.onClick("wto_Tab3")
    -- У специалиста при смене роли снимается также выбранный выше HK за 50 КО.
    local start = WTO.priceOf(id, st) - (st.spw and 90 or 100)
    for _, option in ipairs(grenades) do
        selectVisible(rowIndex(option[1]))
        assert((st.spw or st.comp.gr[1]) == option[2])
        if st.spw then
            assert(st.spaux == "m9" and not rowIndex("Автомат HK") and not rowIndex("Пистолет M9"))
        end
        assert(WTO.priceOf(id, st) == start + option[3])
        st.sight, st.rifle = "optic", "inf_m4"
        local name = WTO.buildName(id, st, WTO.panel.other)
        local base2, state2, other2 = WTO.parseName(name)
        assert(string.find(name, "__rinf_m16__twto_inf_m4_opt"))
        assert(string.len(name) < 256 and (state2.spw or state2.comp.gr[1]) == option[2])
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

-- Прежний специалист ЧВК сохраняет оружие. При переходе на M9 повторной покупки HK нет.
unit.sysname = "us_pmc_fs_01__c140__m3__twto_pmcfs_mm1_hk"
openPanel()
WTO.onClick("wto_Tab3")
assert(rowIndex("Автомат HK") and not rowIndex("Пистолет-пулемёт MP5K"))
selectVisible(rowIndex("Пистолет M9"))
assert(WTO.panel.state.spaux == "m9" and not rowIndex("Автомат HK"))
WTO.panelClose()

-- Обе расстановки прежней пары отряда рейнджеров сохраняют порядок мест.
for _, pair in ipairs({{"mm1","smaw"},{"smaw","mm1"}}) do
    local name = "us_rangers_01__c270__m4__twto_us_rangers_" .. pair[1] ..
        "__m5__twto_us_rangers_" .. pair[2] .. "__m6__twto_us_rangers_m240"
    local b, st, other = WTO.parseName(name)
    assert(WTO.buildName(b, st, other) == name)
end

-- Снятый с продажи гренадер сохраняется без возможности смены на другой вариант.
for _, id in ipairs({"us_infantry_01","uk_infantry","us_cia_team_01","wto_fire_support"}) do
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
        WTO.infos[id] = {members = {member,member,member,member}, specialty = 0, cost = 200}
        unit.sysname = id
        openPanel()
        WTO.onClick("wto_Tab2")
        for i, row in ipairs(WTO.panel.rows) do
            if row.header and string.find(row.header, "Пулемётчики") then
                selectVisible(i + 2)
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
            assert(WTO.priceOf(id, s) == item[2], id)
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
assert(replacements == 3 and reserve[4].sysname == preset and reserve[5].sysname == "tank_m113_m240")
for i = 1, 3 do
    local _, saved = WTO.parseName(reserve[i].sysname)
    assert(saved.comp.mg[1] == "m60")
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
assert(WTO.vehicleVariant("car_hummer_woodland") == nil)
unit.sysname, unit.passengers = "vertolet_oh6_base", {{sysname = stock, type = 3}}
WTO.vinfos.vertolet_oh6_mg.capacity = 0
WTO.vinfos.vertolet_oh6_nurs.capacity = 0
openPanel()
assert(not rowIndex("Два M134") and not rowIndex("Два M134 и НУРС"))
WTO.panelClose()

dofile("basis/scripts/lua/reserves.lua")
local shop
function addCar(id, n) shop[id] = (shop[id] or 0) + n end
addHeli, addTank, addSquad = addCar, addCar, addCar
for i, mission in ipairs({"intro","mission_camp","a3_region","mission3a","region1","mission11a"}) do
    shop = {}
    Reserves[mission]()
    if i <= 4 then
        assert(shop.car_landrover110 == i)
        for id in pairs(shop) do assert(not string.find(id, "^car_hummer")) end
    else
        assert(shop.car_hummer_woodland and shop.car_hummer_m240)
        if i > 5 then assert(not shop.car_landrover110) end
    end
    if i == 3 or i == 4 then assert(shop.tank_us_warrior and shop.tank_us_challenger2 and shop.tank_us_leclerc) end
    if i == 5 then
        -- W2 TEST. Вся партия доступна без переключения вариантов в панели.
        local count = 0
        for _, n in pairs(shop) do count = count + n end
        assert(count <= 62, count)
        for _, id in ipairs({"car_btr60","car_hummer_woodland","car_landrover110","car_scud",
            "tank_us_leclerc","tank_us_warrior","tank_us_challenger2"}) do
            assert(shop[id] == 1, id)
        end
        for _, family in ipairs(WTO.VEHICLE_FAMILIES) do
            for _, weapon in ipairs(family.weapons) do
                if weapon.id == "m134" or family.id == "oh6" or family.id == "apache_longbow"
                    or (family.id == "kiowa" and (weapon.id == "sdmr" or weapon.id == "m249"))
                    or (family.id == "huey" and weapon.id ~= "base") then
                    for _, id in ipairs(weapon.variants) do assert(shop[id] == 1, id) end
                end
            end
        end
        print("Pilgrim reserve " .. count)
    end
end
assert(shop.vertolet_oh6_base and shop.vertolet_uh1h and shop.vertolet_kiowa_base and shop.vertolet_apache_longbow_base)
print("WTO vehicle panel and reserves OK")
