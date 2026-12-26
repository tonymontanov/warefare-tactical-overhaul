-- W5. Run from the repository root with Lua 5.0: host.exe tools/tests/replay.lua
local noop = function() end
local visible = {}
local saves, videos, returns, cameraMoves = 0, 0, 0, 0
local function marker(name)
    return "marker_" .. name
end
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
    enterEndVideo = function() videos = videos + 1 end,
    returnToGlobalMap = function() returns = returns + 1 end
}

-- Keep the actual mission list, flags and getNextMission. Skip native code.
local loadScript = dofile
function dofile(path)
    if path ~= "basis/scripts/lua/wto.lua" then return loadScript(path) end
end
dofile("basis/scripts/global_map.lua")
assert(REPLAY_COMPLETED_MISSIONS == true and ALL_MISSIONS_AVAILABLE == false)
assert(BENG12_MISSION == "beng12" and BENG12_ENABLED == false)
local launches = 0
game.enterTacticalMap = function(side, path)
    assert(side == "usa" and path == "spawns/beng12.spawn")
    launches = launches + 1
end
local count = table.getn(Missions)
assert(count == 12)

local function checkProgress(last)
    assert(visible[marker(BENG12_MISSION)] == BENG12_ENABLED)
    assert(visible[marker(BENG12_MISSION) .. OBJECT_DONE_SUFFIX] == false)
    for i = 1, count do
        local id = marker(Missions[i])
        assert(visible[id] == (i <= last), "wrong visibility for " .. Missions[i])
        assert(visible[id .. OBJECT_DONE_SUFFIX] == false, "unexpected shadow " .. id)
    end
    for _, name in pairs(HiddenMissions) do
        assert(visible[marker(name)] == false, "hidden mission exposed " .. name)
    end
end

mapOnStart()
mapOnStartMissionSpecific("")
checkProgress(1)
mapOnLeaveTacticalMap(false, Missions[1])
checkProgress(1)
assert(saves == 1 and returns == 1)
for i = 1, count - 1 do
    mapOnLeaveTacticalMap(true, Missions[i])
    checkProgress(i + 1)
end
assert(saves == count and videos == 0)
mapOnLeaveTacticalMap(true, Missions[1])
checkProgress(count)
-- Старая карта перед финалом. Открытие брифинга не перезаписывает сейв.
local function staleMarker()
    visible[marker(BENG12_MISSION)] = true
    visible[marker(BENG12_MISSION) .. OBJECT_DONE_SUFFIX] = true
end
local function oldMap(index)
    mapOnStart()
    staleMarker()
    for i = 1, index - 1 do
        visible[marker(Missions[i]) .. OBJECT_DONE_SUFFIX] = true
    end
    visible[marker(Missions[index])] = true
end
local before = saves
for i = 1, count do
    oldMap(i)
    mapOnMouseLeftUp(Missions[i])
    checkProgress(i)
end
oldMap(count)
local reserved = false
Reserves[Missions[count]] = function() reserved = true end
addMissionReserve(Missions[count])
checkProgress(count)
assert(reserved and saves == before)

-- Победа в финале должна вернуть карту и записать прогресс до ролика.
oldMap(count)
local events = ""
local save, video, back = game.autoSaveGlobalMap, game.enterEndVideo, game.returnToGlobalMap
game.returnToGlobalMap = function() events = events .. "R" end
WTO = { beforeCampaignSave = function(victory, name)
    assert(victory and name == Missions[count])
    events = events .. "B"
end }
game.autoSaveGlobalMap = function() checkProgress(count) events = events .. "S" end
game.enterEndVideo = function() events = events .. "V" end
mapOnLeaveTacticalMap(false, Missions[count])
assert(events == "R")
mapOnLeaveTacticalMap(true, Missions[count])
assert(events == "RRBSV")
WTO = nil
game.autoSaveGlobalMap, game.enterEndVideo, game.returnToGlobalMap = save, video, back

-- Old progression hides completed swords. The next win restores them.
REPLAY_COMPLETED_MISSIONS = false
mapOnStart()
mapOnStartMissionSpecific("")
mapOnLeaveTacticalMap(true, Missions[1])
assert(visible[marker(Missions[1])] == false)
assert(visible[marker(Missions[1]) .. OBJECT_DONE_SUFFIX] == true)
assert(visible[marker(Missions[2])] == true)
mapOnMouseLeftUp(Missions[2])
assert(visible[marker(Missions[1])] == false)
before = saves
mapOnLeaveTacticalMap(true, Missions[count])
assert(videos == 1 and saves == before)
REPLAY_COMPLETED_MISSIONS = true
mapOnLeaveTacticalMap(true, Missions[2])
checkProgress(3)
-- Проверяем реальный перенос КО в момент записи карты.
io, loadlib = nil, nil
loadScript("basis/scripts/lua/wto.lua")
local points, saved
wto = {
    getCommandPoints = function() return points end,
    addCommandPoints = function(delta) points = points + delta return points end
}
game.autoSaveGlobalMap = function() saved = points end
for _, mission in ipairs(Missions) do
    for _, initial in ipairs({0, 250, 1000, 1001, 114175}) do
        points, saved = initial, nil
        mapOnLeaveTacticalMap(false, mission)
        assert(points == initial and not saved)
        mapOnLeaveTacticalMap(true, mission)
        assert(saved == math.min(initial, 1000) and saved == points)
    end
end
points = 2000
WTO.beforeCampaignSave(true, MOG93_MISSION)
assert(points == 2000)
mapOnStart()
mapOnStartMissionSpecific("")
-- Сохранённая метка и уже открытый брифинг не дают запустить карту.
local defaults, kits = 0, 0
WTO.runCommandFile = noop
WTO.applyDefaults = function() defaults = defaults + 1 end
WTO.applyKits = function() kits = kits + 1 end
WTO.USE_KITS = false
WTO.loadNative = function() return false end
WTO.panel.open = true
WTO.installHooks()
assert(WTO.hooksInstalled and addMissionReserve == WTO.wrappers.addMissionReserve)
assert(mapOnOkButton == WTO.wrappers.mapOnOkButton)
assert(not isDisabledSideMission(nil) and not isDisabledSideMission(Missions[1]))
assert(isDisabledSideMission(MOG93_MISSION))
local originalReserve = Reserves[BENG12_MISSION]
assert(type(originalReserve) == "function")
Reserves[BENG12_MISSION] = function() error("hidden reserve") end
local moves = cameraMoves
for _, callback in ipairs({mapOnMouseLeftUp, addMissionReserve, mapOnOkButton}) do
    for _, name in ipairs({BENG12_MISSION, "BENG12"}) do
        staleMarker()
        assert(isDisabledSideMission(name) and visible[marker(BENG12_MISSION)])
        callback(name)
        checkProgress(1)
    end
end
assert(launches == 0 and cameraMoves == moves)
assert(defaults == 0 and kits == 0 and WTO.panel.open)
Reserves[BENG12_MISSION] = originalReserve
staleMarker()
mapOnLeaveTacticalMap(false, BENG12_MISSION)
checkProgress(1)
staleMarker()
mapOnLeaveTacticalMap(true, BENG12_MISSION)
checkProgress(1)
assert(saved == 2000 and points == saved)

-- Временное включение возвращает прежний запуск, не продвигая сюжет.
BENG12_ENABLED = true
mapOnStart()
mapOnStartMissionSpecific("")
checkProgress(1)
addMissionReserve(BENG12_MISSION)
mapOnOkButton(BENG12_MISSION)
assert(launches == 1)
assert(defaults == 1 and kits == 1 and not WTO.panel.open)
mapOnLeaveTacticalMap(false, BENG12_MISSION)
checkProgress(1)
mapOnLeaveTacticalMap(true, BENG12_MISSION)
checkProgress(1)
assert(saved == 2000 and points == saved)
print("W5 replay OK")
