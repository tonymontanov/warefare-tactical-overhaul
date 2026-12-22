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
    if squad.snipers then first = member(squad.snipers .. "m16lcu") end
    WTO.infos[base] = { members = {first, first, first, first}, specialty = 0, cost = 200 }
    local _, state, other = WTO.parseName(base)
    local list = state.snw or state.comp[role]
    if not squad.specialist and not squad.snipers then
        list[1] = role == "sn" and "m16lcu" or "m240"
    end
    local old = WTO.priceOf(base, state)
    if squad.specialist then state.spw = id else list[1] = id end
    local name = WTO.buildName(base, state, other)
    assert(string.find(name, "__t" .. expected), name)
    assert(WTO.priceOf(base, state) == old + difference, name)
    local parsed, saved, extra = WTO.parseName(name)
    assert(WTO.buildName(parsed, saved, extra) == name, name)
    local rows = table.concat(WTO.debugRows(name, 3), "\n")
    assert(string.find(rows, label .. " %[chosen%]"), name .. rows)
end
for base, squad in pairs(WTO.SQUADS) do
    if squad.snipers then
        check(base, "sn", "m21", "M21", squad.snipers .. "m21", 0)
    end
    if squad.caps.sn and not squad.fixed then
        check(base, "sn", "m21", "M21", "wto_" .. squad.family .. "_m21", 0)
    end
    if squad.caps.mg and not squad.fixed then
        check(base, "mg", "m60", "M60", "wto_" .. squad.family .. "_m60", -20)
    end
end
check("us_pmc_fs_01", "sn", "m21", "M21", "wto_pmcfs_m21_m9", 40)
check("us_pmc_fs_01", "mg", "m240", "M240", "wto_pmcfs_m240_m9", 20)
check("us_pmc_fs_01", "mg", "m249", "M249", "wto_pmcfs_m249_m9", 70)
check("wto_fire_support", "mg", "m60", "M60", "wto_fs_m60_m9", 0)
local pmc, initial, rest = WTO.parseName("us_pmc_fs_01")
assert(initial.spw == "m60" and WTO.buildName(pmc, initial, rest) == pmc)
for _, old in ipairs({"m60", "m240", "m249"}) do
    local id = pmc .. "__m3__twto_pmcfs_" .. old .. "_m9"
    local b, current, extra = WTO.parseName(id)
    assert(current.spw == old)
    local _, saved = WTO.parseName(WTO.buildName(b, current, extra))
    assert(saved.spw == old)
end
-- Пара на картах mission11a и missionN2 без надбавки к базовой цене.
local mixed = "us_delta_sniper_01__m2__tus_delta_sniper_m21"
local base, state, rest = WTO.parseName(mixed)
assert(state.snw[1] == "m16lcu" and state.snw[2] == "m21")
assert(WTO.buildName(base, state, rest) == mixed)
print("W1 mog93 panel OK")
