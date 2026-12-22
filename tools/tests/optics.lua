-- Lua 5.0, repository root: host.exe tools/tests/optics.lua
io, loadlib = nil, nil
wto = {}
dofile("basis/scripts/lua/wto.lua")
local function member(name, mount)
    return { name = name, mounts = { mount } }
end
local rifle = member("us_pmc_01", "inf_m16")
local support = member("wto_pmcfs_m60_m9", "inf_m60")
local function squad(members)
    return { members = members, specialty = 0, cost = 180 }
end
WTO.infos.us_pmc_team_01 = squad({rifle, rifle, rifle, rifle})
WTO.infos.us_pmc_fs_01 = squad({rifle, rifle, support})
WTO.infos.us_delta_01 = squad({rifle, support})
WTO.infos.us_rangers_sniper_01 = squad({
    member("us_rangers_sniper_m24", "inf_m24"), member("us_rangers_sniper_m99", "inf_barret")
})

local function rebuild(name, edit)
    local base, state, other = WTO.parseName(name)
    if edit then edit(state) end
    local result = WTO.buildName(base, state, other)
    for _, item in ipairs(WTO.OPTIC_MG) do
        assert(not string.find(result, "wto_" .. item.mount .. "_opt"), result)
        assert(not string.find(result, "_" .. item.id .. "o"), result)
    end
    return result
end
local function optic(state) state.sight = "optic" end
local tag = "__rinf_m16__twto_inf_m16_opt"
for _, id in ipairs({"inf_m16", "inf_m4", "inf_hk41", "inf_ak101"}) do
    local name = rebuild("us_pmc_team_01", function(state) optic(state) state.rifle = id end)
    assert(string.find(name, "__rinf_m16__twto_" .. id .. "_opt"), name)
    assert(rebuild(name) == name, name)
end
for _, item in ipairs(WTO.OPTIC_MG) do
    local selected = rebuild("us_pmc_team_01", function(state)
        optic(state)
        state.comp.mg = {item.id}
        state.comp.sn = {"magnum"}
    end)
    assert(string.find(selected, tag), selected)
    assert(string.find(selected, "__m4__twto_pmc_" .. item.id), selected)
    assert(string.find(selected, "__m3__twto_pmc_magnum"), selected)
    local legacy = selected .. "o"
    assert(rebuild(legacy) == selected, legacy)
    assert(rebuild(selected) == selected, selected)
end
local fixed = rebuild("us_delta_01", optic)
assert(string.find(fixed, tag), fixed)
assert(rebuild(fixed .. "__rinf_minimi__twto_inf_minimi_opt") == fixed)
local specialist = rebuild("us_pmc_fs_01", optic)
local m240 = rebuild("us_pmc_fs_01", function(state) optic(state) state.spw = "m240" end)
assert(string.find(m240, "__twto_pmcfs_m240_m9"), m240)
assert(rebuild(specialist .. "__m3__twto_pmcfs_m240o_m9") == m240)
local other = rebuild("us_pmc_fs_01", function(state) optic(state) state.spw = "m249" end)
assert(string.find(other, "__twto_pmcfs_m249_m9"), other)
local sniper = rebuild("us_rangers_sniper_01", function(state) state.snw[2] = "magnum" end)
assert(string.find(sniper, "__m2__tus_rangers_sniper_magnum"), sniper)
assert(not string.find(sniper, "_opt"), sniper)
print("WTO optics OK")
