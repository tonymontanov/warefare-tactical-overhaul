-------------------------------------------------------------------------
-- WTO air support (session "Air support", 2026-11-27). Loaded at the end of wto.lua.
-- Native part: tools\native\src\air.inc (wto.dll); research: docs\research\R8_air_support.md.
-- UTF-8 without BOM; Lua 5.0.2 (string.gfind, table.getn).
--
-- Mission triggers start an air strike with the action a_placeLogMessage and a text that begins with "wto ":
--
--   wto strike <airplane> <zone> [n=<number>] [every=<seconds>] [course=<degrees>] [side=<side>]
--     airplane  sysname of airplanes.xml, at most 15 characters. Made for enemy strikes:
--                 pl_wto_su25_s5   Su-25, 64 unguided S-5 rockets
--                 pl_wto_su25_fab  Su-25, 4 bombs of 500 lb
--               (any other airplane of the table flies too: pl_su25_bombs, pl_mig29_bombs, pl_a10_nurs ...)
--     zone      trigger zone of the map; every airplane aims at its own random point of the zone
--     n         airplanes one after another (default 1); every - seconds between them (default 5)
--     course    direction of the run in degrees (0 - to +y, 90 - to +x); the airplane comes from the edge of
--               the map behind it. Absent or "any" - random
--     side      side of forces.xml (default enemy); "player" - the side of the player
--
-- Example (map editor, action "a_placeLogMessage", parameter "message"):
--   wto strike pl_wto_su25_s5 spawnstart n=2 every=6
--
-- The gun run of the A-10 (fourth button of the strike menu of a spotter) is made by wto.dll; here is only its number
-- of sorties per mission, AIR.GUN_RUNS below (the three vanilla strikes are in spawns.xml). The engine has room for
-- three types of strike only, so the gun run borrows the slot of the rockets (R8 §2.3: a workaround until the
-- engine gets a real fourth slot).
-------------------------------------------------------------------------

WTO.air = WTO.air or {}
local AIR = WTO.air
AIR.clock = 0

local function log(text) WTO.log("air: " .. tostring(text)) end

-- gun runs of the A-10 per mission (sysname of spawns.xml); the number is given when the mission starts and is kept in
-- the saved game
AIR.GUN_RUNS = {
	region1 = 3,           -- Pilgrim
	mission_airport = 3,   -- Dead Man
	missionN3 = 2,         -- Magic Lamp
	mission_xxx = 4,       -- King's Revenge; W0: was 3 - four of each strike (decision of the user, 2026-12-06)
}
if (type(wto) == "table" and wto.airGunConfig ~= nil) then
	for mission, runs in pairs(AIR.GUN_RUNS) do wto.airGunConfig(mission, runs) end
end

local function words(text)
	local t = {}
	for w in string.gfind(text, "%S+") do table.insert(t, w) end
	return t
end

-- words from index `from` on: "key=value" pairs into a table
local function options(w, from)
	local o = {}
	for i = from, table.getn(w) do
		local _, _, k, v = string.find(w[i], "^(%a+)=(.+)$")
		if (k ~= nil) then o[k] = v else log("not an option: " .. w[i]) end
	end
	return o
end

-- random point of a trigger zone: x, y, z or nil
local function zonePoint(name)
	local zone = game.getZoneByName(name)
	if (zone == nil) then return nil end
	local x, y, z = game.getZoneRandomPoint(zone)
	if (type(x) ~= "number") then return nil end
	return x, y, z
end

local function courseVector(course)
	local a
	if (course == nil or course == "any") then a = math.random() * 2 * math.pi
	else a = (tonumber(course) or 0) * math.pi / 180 end
	return math.sin(a), math.cos(a)
end

-------------------------------------------------------------------------
-- strikes
-------------------------------------------------------------------------

-- airplane: sysname; zone: name; o: { n, every, course, side } (strings or numbers, all optional)
function AIR.strike(airplane, zone, o)
	o = o or {}
	local number = tonumber(o.n) or 1
	local interval = tonumber(o.every) or 5
	local side = o.side or "enemy"
	if (side == "player") then side = "" end
	local queued = 0
	for i = 1, number do
		local x, y, z = zonePoint(zone)
		if (x == nil) then
			log("strike: no zone " .. tostring(zone))
			return 0
		end
		local dx, dy = courseVector(o.course)
		if (wto.airStrike(airplane, x, y, z, dx, dy, (i - 1) * interval, side)) then queued = queued + 1 end
	end
	log("strike " .. tostring(airplane) .. " x" .. number .. " at " .. tostring(zone) .. ", side "
		.. (side ~= "" and side or "of the player") .. ": queued " .. queued)
	return queued
end

-- a_placeLogMessage with a text "wto ..." (called by wto.dll inside the trigger system of the engine: it must not
-- wait, create or remove units; the strike itself is queued in wto.dll and started by the engine)
function WTO.onTriggerCommand(text)
	local w = words(text)
	if (w[2] == "strike") then
		AIR.strike(w[3], w[4], options(w, 5))
	elseif (w[2] == "beng12") then -- W4
		WTO.log("beng12 " .. tostring(w[3]))
	else
		log("unknown trigger command: " .. tostring(text))
	end
end

-------------------------------------------------------------------------
-- agent self-test (tools: a temporary basis\userexec.lua sets WTO_AIR_SELFTEST = { { seconds, title, function } ... }).
-- Only then a loop runs: a script coroutine of the game started by onGameStarted.
-------------------------------------------------------------------------

local function selftestStep()
	local clock, map = wto.airClock()
	if (clock == nil or clock == AIR.clock) then return end
	if (map ~= AIR.map) then AIR.map = map; AIR.done = {} end
	AIR.clock = clock
	for i, step in ipairs(WTO_AIR_SELFTEST) do
		if (not AIR.done[i] and clock >= step[1]) then
			AIR.done[i] = true
			log("selftest step " .. i .. " at " .. string.format("%.1f", clock) .. ": " .. tostring(step[2]))
			local ok, err = pcall(step[3])
			if (not ok) then log("selftest step " .. i .. " failed: " .. tostring(err)) end
		end
	end
end

local previousStarted = WTO.after.onGameStarted
WTO.after.onGameStarted = function(spawnName)
	if (previousStarted ~= nil) then previousStarted(spawnName) end
	if (WTO_AIR_SELFTEST == nil or type(console) ~= "table" or type(console.waitFrames) ~= "function") then return end
	log("selftest loop started (" .. tostring(spawnName) .. ")")
	while (WTO_AIR_SELFTEST ~= nil) do
		local ok, err = pcall(selftestStep)
		if (not ok) then log("selftest loop: " .. tostring(err)) end
		console.waitFrames(5)
	end
end

log("wto_air.lua loaded")
