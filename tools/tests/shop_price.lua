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
function wto.squadInfo(n) return { cost = 180 + extra(n) } end
function wto.shopPool() return { garrison = {{sysname = name, type = kind}} } end
function wto.shopPoints(delta) points = points + (delta or 0) return points end
function wto.shopSetPrototype(list, index, n) name = n return true end
function wto.shopRefresh() end
function wto.uiShow() end
function wto.uiText() end
function WTO.panelRender() end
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
-- Искусственное расхождение цены с расчётом панели отменяет операцию.
function wto.squadInfo(n) return { cost = 180 } end
WTO.panel.state.special = "none"
WTO.panelApply()
assert(points == 480 and extra(name) == 60)

name, kind = "tank_m113_m240", 0
WTO.vinfos[name] = { cost = 1000 }
function wto.vehicleInfo(n, t) return { cost = 1000 + extra(n) } end
WTO.panelOpen("garrison", 1)
WTO.panel.state.fire = "sight"
WTO.panelApply()
assert(points == 380 and extra(name) == 100)
print("WTO shop_price OK")
