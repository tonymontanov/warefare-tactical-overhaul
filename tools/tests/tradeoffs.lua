-- Lua 5.0. Проверяем итоговые имена, которые получает движок.
io, loadlib = nil, nil
wto = {}
dofile("basis/scripts/lua/wto.lua")
local vehicle = "tank_m113_m240"
WTO.vinfos[vehicle] = { cost = 1000 }
local single = {
    sight = "__p91__f105", rammer = "__p105__f91", optics = "__s110__d105",
    camo = "__v95__d90", vent = "__d105__p95__f95",
    turbo = "__h95__v110", liner = "__h110__v95"
}
local slots = WTO.VEHICLE_SLOTS
for _, slot in ipairs(slots) do
    for _, option in ipairs(slot.options) do
        if option.id ~= "none" then
            local _, state = WTO.parseVehicleName(vehicle, 0)
            state[slot.id] = option.id
            local name = WTO.buildVehicleName(vehicle, state)
            assert(name == vehicle .. single[option.id] .. "__c" .. (option.pct * 10), name)
        end
    end
end

-- Прежние имена. Вентиляция влияла на все шесть параметров.
local function oldTags(a, b, c)
    if c == "vent" then
        local vision = b == "optics" and 116 or 105
        local detect = b == "camo" and 86 or 95
        local scatter = a == "sight" and 87 or 95
        local period = a == "rammer" and 87 or 95
        return "__h105__v105__s"..vision.."__d"..detect.."__p"..scatter.."__f"..period
    end
    local old = {none="", sight="__p91", rammer="__f91", optics="__s110",
                 camo="__d90", turbo="__v110", liner="__h110"}
    return old[c] .. old[b] .. old[a]
end

for _, a in ipairs(slots[1].options) do
    for _, b in ipairs(slots[2].options) do
        for _, c in ipairs(slots[3].options) do
            local cost = 10 * (a.pct + b.pct + c.pct)
            local old = vehicle .. oldTags(a.id, b.id, c.id)
            if cost > 0 then old = old .. "__c" .. cost end
            for i = 1, 2 do
                local base, state, other = WTO.parseVehicleName(old, 0)
                assert(state.fire == a.id and state.recon == b.id and state.surv == c.id, old)
                assert(table.getn(other) == 0 and WTO.vehiclePrice(base, state) == 1000 + cost, old)
                local new = WTO.buildVehicleName(base, state, other)
                if i == 2 then assert(new == old, old) end
                old = new
            end
        end
    end
end
local man = { name = "us_pmc_01", mounts = { "inf_m16" } }
WTO.infos.us_pmc_team_01 = { members = {man,man,man,man}, specialty = 0, cost = 180 }
local base, state, other = WTO.parseName("us_pmc_team_01__h110__c60__b0__x200")
assert(state.special == "medkit" and state.armor == "std")
local name = WTO.buildName(base, state, other)
assert(name == base .. "__h110__v95__c60__b0__x200", name)
state.special = "none"
assert(WTO.buildName(base, state, other) == base)
print("WTO tradeoffs OK")
