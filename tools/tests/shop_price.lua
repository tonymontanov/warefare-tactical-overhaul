-- B-12. Цена прежнего комплекта может отличаться от сегодняшней цены каталога.
io, loadlib = nil, nil
wto = {}
dofile("basis/scripts/lua/wto.lua")
local man = { name = "us_pmc_01", mounts = { "inf_m16" } }
local base = "us_pmc_team_01"
WTO.infos[base] = { members = {man,man,man,man}, specialty = 0, cost = 180 }
local name, kind, points = base .. "__h110__c40__b0__x200", 3, 500
local function extra(n)
    local _, _, c = string.find(n, "__c(%d+)")
    return tonumber(c) or 0
end
local fault, crew, passengers, callsign
function wto.squadInfo(n) return { cost = 180 + (fault == "price" and 0 or extra(n)) } end
function wto.shopPool()
    return { garrison = {{sysname = name, type = kind, callsign = callsign, crew = crew, passengers = passengers}} }
end
function wto.shopPoints(delta)
    if fault == "closed" or (delta and fault == "payment") then return nil end
    points = points + (delta or 0)
    return points
end
function wto.shopSetPrototype(list, index, n) name = n return true end
function wto.shopRefresh() end
function wto.uiShow() end
local status
function wto.uiText(id, text) if id == "wto_Info" then status = text end end
function wto.uiCheck() end
function wto.uiDisable() end
function WTO.log() end
function WTO.isPrototype() return true end

WTO.panelOpen("garrison", 1)
WTO.panelApply()
assert(points == 500 and extra(name) == 40)
WTO.panel.state.special = "none"
WTO.panelApply()
assert(points == 540 and name == base)
WTO.panel.state.special = "medkit"
WTO.panelApply()
assert(points == 480 and extra(name) == 60)
assert(WTO.panel.cardPrice == 240 and points + WTO.panel.cardPrice == 720)
assert(string.find(status, "240 КО"))
-- Искусственное расхождение цены с расчётом панели отменяет операцию.
fault = "price"
WTO.panel.state.special = "none"
WTO.panelApply()
assert(points == 480 and extra(name) == 60)
-- Отказ возврата и отказ оплаты не меняют комплект.
fault = "payment"
WTO.panelApply()
assert(not WTO.panel.open and points == 480 and extra(name) == 60)
name = base
WTO.panelOpen("garrison", 1)
WTO.panel.state.special = "medkit"
WTO.panelApply()
assert(not WTO.panel.open and points == 480 and name == base)
WTO.panelOpen("garrison", 1)
WTO.panel.state.special = "medkit"
fault = "closed"
WTO.panelApply()
assert(not WTO.panel.open and points == 480 and name == base)
fault = nil
callsign = "Alpha"
WTO.panelOpen("garrison", 1)
WTO.panel.state.special = "medkit"
callsign = "Bravo"
WTO.panelApply()
assert(not WTO.panel.open and points == 480 and name == base)

name, kind = "tank_m113_m240", 0
crew = {sysname = base, type = 3}
passengers = {{sysname = base .. "__h110__c60__b0__x200", type = 3}, {sysname = base, type = 3}}
WTO.vinfos[name] = { cost = 1000 }
function wto.vehicleInfo(n, t) return { cost = 1000 + extra(n) } end
WTO.panelOpen("garrison", 1)
assert(WTO.panel.cardPrice == 1600)
WTO.panel.state.fire = "sight"
WTO.panelApply()
assert(points == 380 and extra(name) == 100)
WTO.panelApply()
assert(WTO.panel.cardPrice == 1700 and points + WTO.panel.cardPrice == 2080)
assert(string.find(status, "1700 КО"))

-- Старые сохранения из журнала 26 ноября и 3 декабря. У новой цены
-- вычитается уплаченная сумма, даже если изменился каталог.
kind, crew, passengers = 3, nil, nil
local sniper = {name = "us_rangers_sniper_m21", mounts = {"inf_hkmp5"}}
local squad = "us_rangers_sniper_01"
WTO.infos[squad] = {members = {sniper, sniper}, specialty = 0, cost = 180}
local function legacy(tags, first, second, aux, target)
    name = squad .. "__h90__v89__a110__s110__c" .. tags ..
        "__rinf_hkmp5__tinf_hk41__k120_ammo_556__m1__tus_rangers_sniper_magnum__m2__tus_rangers_sniper_magnum"
    points = 500
    local old = extra(name)
    WTO.panelOpen("garrison", 1)
    local state = WTO.panel.state
    state.snw[1], state.snw[2] = first, second
    if aux then state.aux = aux end
    WTO.panelApply()
    assert(extra(name) == target, name)
    assert(points == 500 + old - target and points + WTO.panel.cardPrice == 680 + old)
end
legacy("260__b2", "qmf", "qmf", nil, 340)
legacy("230__b1__e40__u0", "magnum", "m16lcu", nil, 280)
legacy("230__b1__e40__u0", "m21", "m21", "mp5", 170)

-- B-18. Одинаковая специальность, но разные базовые комплекты.
local function engineers(id, members, initial)
    WTO.infos[id] = {members = members, specialty = 1, cost = 180}
    name, points = id, 100
    WTO.panelOpen("garrison", 1)
    assert(WTO.panel.state.special == initial, id)
    WTO.panel.state.special = "c4"
    WTO.panelApply()
    if initial == "none" then
        assert(points == 40 and name == id .. "__v95__c60__b1__ginf_c4", name)
        WTO.panelOpen("garrison", 1)
        assert(WTO.panel.state.special == "c4")
        WTO.panel.state.special = "none"
        WTO.panelApply()
    end
    assert(points == 100 and name == id, id)
end
local function member(n, mount) return {name = n, mounts = {mount}} end
local delta = member("us_delta_01_m16", "inf_m16")
local group = member("us_green_beret_val", "inf_c4")
engineers("us_delta_01_engineer", {delta,delta,delta}, "none")
engineers("us_green_berets", {member("us_green_beret_ptur", "inf_atr"),
    member("us_green_beret_gl", "inf_hand_gl"), member("us_green_beret_sniper", "inf_barret"),
    member("us_green_beret_m60", "inf_m60")}, "none")
engineers("us_green_berets_group", {group,group,group,group}, "c4")

-- Раньше в теге цены была полная цена обоих штатных бойцов.
-- Первый обмен учитывает уплаченную сумму, повторный — только доплату.
local rangers = "us_rangers_01"
WTO.infos[rangers] = {members = {man,man,man,man,member("wto_us_rangers_m79","wto_inf_m79"),
    member("wto_us_rangers_m60","inf_m60")}, specialty = 0, cost = 300}
function wto.squadInfo(n) return {cost = 300 + extra(n)} end
local ready = rangers .. "__c170__m5__twto_us_rangers_mm1__m6__twto_us_rangers_m60"
name, points = ready, 500
for _, choice in ipairs({{"m79",nil,300},{"m79","smaw",380},{"m320","smaw",395},{"mm1",nil,330}}) do
    WTO.panelOpen("garrison", 1)
    local comp = WTO.panel.state.comp
    comp.gr[1], comp.gl[1] = choice[1], choice[2]
    WTO.panelApply()
    assert(WTO.panel.cardPrice == choice[3] and points + choice[3] == 970, name)
    local _, saved = WTO.parseName(name)
    assert(saved.comp.mg[1] == "m60" and saved.comp.gr[1] == choice[1] and saved.comp.gl[1] == choice[2])
end
assert(name == rangers .. "__c30__m5__twto_us_rangers_mm1" and points == 640)
print("WTO shop_price OK")
