-- W5. Запуск из корня проекта через luahost с игровой Lua 5.0.
local visible = {}
local saves, returns, launches = 0, 0, 0
local cameraMoves = 0
local function noop() end
local function marker(name) return "ifc__" .. name end
console = { log = noop }
game = {
    showEffect = noop,
    setCameraPos = function() cameraMoves = cameraMoves + 1 end,
    getObjectPos = function() return { x = 0, y = 0 } end,
    getObjectName = marker,
    showObject = function(name, mission)
        visible[mission and marker(name) or name] = true
    end,
    hideObject = function(name) visible[name] = false end,
    autoSaveGlobalMap = function() saves = saves + 1 end,
    enterEndVideo = function() error("unexpected campaign ending") end,
    returnToGlobalMap = function() returns = returns + 1 end,
    enterTacticalMap = function(side, path)
        assert(side == "usa" and path == "spawns/mog93.spawn")
        launches = launches + 1
    end
}

local loadScript = dofile
function dofile(path)
    if path ~= "basis/scripts/lua/wto.lua" then return loadScript(path) end
end
dofile("basis/scripts/global_map.lua")
assert(table.getn(Missions) == 12 and MOG93_MISSION == "mog93")
local id = marker("mog93")
local function checkProgress(last)
    assert(visible[id] == MOG93_ENABLED and visible[id .. OBJECT_DONE_SUFFIX] == false)
    for i = 1, 12 do
        assert(visible[marker(Missions[i])] == (i <= last), Missions[i])
    end
    for _, name in pairs(HiddenMissions) do
        assert(visible[marker(name)] == false, name)
    end
end

-- На время разработки даже сохранённая метка не должна запускать операцию.
assert(MOG93_ENABLED == false)
mapOnStart()
mapOnStartMissionSpecific("")
checkProgress(1)
visible[id] = true
local before = cameraMoves
mapOnMouseLeftUp("mog93")
mapOnOkButton("mog93")
assert(cameraMoves == before and launches == 0)
mapOnLeaveTacticalMap(true, "intro")
checkProgress(2)
assert(saves == 2 and returns == 1)

MOG93_ENABLED = true
saves, returns = 0, 0
mapOnStart()
mapOnStartMissionSpecific("")
checkProgress(1)
before = cameraMoves
mapOnMouseLeftUp("mog93")
mapOnOkButton("mog93")
assert(cameraMoves == before + 1 and launches == 1)
mapOnLeaveTacticalMap(false, "mog93")
checkProgress(1)
assert(saves == 1 and returns == 1)
mapOnLeaveTacticalMap(true, "mog93")
checkProgress(1)
assert(saves == 2 and returns == 2)

-- В старом сохранении слот скрыт до победы в основной кампании.
visible[id] = false
mapOnLeaveTacticalMap(true, "intro")
checkProgress(2)
mapOnLeaveTacticalMap(true, "mog93")
checkProgress(2)
assert(saves == 4 and returns == 4)
REPLAY_COMPLETED_MISSIONS = false
mapOnLeaveTacticalMap(true, "mog93")
checkProgress(2)
assert(saves == 5 and returns == 5)
print("W5 mog93 map OK")
