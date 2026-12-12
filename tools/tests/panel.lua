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
print("WTO panel OK")
