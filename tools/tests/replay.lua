-- W5. Run from the repository root with Lua 5.0: host.exe tools/tests/replay.lua
local noop = function() end
local visible = {}
local saves, videos, returns = 0, 0, 0
local function marker(name)
    return "marker_" .. name
end
console = { log = noop }
game = {
    showEffect = noop,
    setCameraPos = noop,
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
local count = table.getn(Missions)
assert(count == 12)

local function checkProgress(last)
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
mapOnLeaveTacticalMap(true, Missions[count])
assert(videos == 1)

-- Old progression hides completed swords. The next win restores them.
REPLAY_COMPLETED_MISSIONS = false
mapOnStart()
mapOnStartMissionSpecific("")
mapOnLeaveTacticalMap(true, Missions[1])
assert(visible[marker(Missions[1])] == false)
assert(visible[marker(Missions[1]) .. OBJECT_DONE_SUFFIX] == true)
assert(visible[marker(Missions[2])] == true)
REPLAY_COMPLETED_MISSIONS = true
mapOnLeaveTacticalMap(true, Missions[2])
checkProgress(3)
print("W5 replay OK")
