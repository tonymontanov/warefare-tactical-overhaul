-- Панель вооружения в Lua 5.0. Проверяем и выбор, и сохранение нового прототипа.
io, loadlib = nil, nil
wto = {}
dofile("basis/scripts/lua/wto.lua")

local function member(name)
    return { name = name, mounts = {} }
end
local function check(base, role, id, label, expected, difference)
    local squad = WTO.SQUADS[base]
    local first = member("rifle")
    if squad.snipers then first = member(squad.stockSniper or squad.snipers .. "m21") end
    local otherMan = squad.stockSniper and member("rifle") or first
    WTO.infos[base] = { members = {first, otherMan, otherMan, otherMan}, specialty = 0, cost = 200 }
    local _, state, other = WTO.parseName(base)
    local list = state.snw or state.comp[role]
    if not squad.snipers then
        list[1] = role == "sn" and "m16lcu" or "m240"
    end
    local old = WTO.priceOf(base, state)
    list[1] = id
    local name = WTO.buildName(base, state, other)
    assert(string.find(name, "__t" .. expected), name)
    assert(WTO.priceOf(base, state) == old + difference, name)
    local parsed, saved, extra = WTO.parseName(name)
    assert(WTO.buildName(parsed, saved, extra) == name, name)
    local rows = table.concat(WTO.debugRows(name, 3), "\n")
    assert(string.find(rows, label .. " [chosen]", 1, true), name .. rows)
end
for base, squad in pairs(WTO.SQUADS) do
    if squad.snipers then
        check(base, "sn", "colt723", "Colt Model 723", squad.snipers .. "colt723", 80)
    end
    if squad.snipers and not squad.stockSniper then
        check(base, "sn", "m16lcu", "SDM-R", squad.snipers .. "m16lcu", 20)
    end
    if squad.family and not squad.fixed then
        -- Включает снайперов из старых сохранений морпехов и рейнджеров.
        check(base, "sn", "colt723", "Colt Model 723", "wto_" .. squad.family .. "_colt723", 60)
    end
    if squad.caps.sn and not squad.fixed then
        check(base, "sn", "m21", "M21", "wto_" .. squad.family .. "_m21", -20)
    end
    if squad.caps.mg and not squad.fixed then
        check(base, "mg", "m60", "M60", "wto_" .. squad.family .. "_m60", -20)
    end
end
-- Прежняя запись с явно заданной M21 теперь совпадает со штатным комплектом.
local mixed = "us_delta_sniper_01__m2__tus_delta_sniper_m21"
local base, state, rest = WTO.parseName(mixed)
assert(state.snw[1] == "m21" and state.snw[2] == "m21")
assert(WTO.buildName(base, state, rest) == base)
print("W1 mog93 panel OK")
