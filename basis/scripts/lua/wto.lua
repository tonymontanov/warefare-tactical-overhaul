-------------------------------------------------------------------------
-- WTO native bridge (workstream W6). Loaded from tools.lua by:  pcall(dofile, SCRIPTS_PATH.."wto.lua")
--
-- Needs the patched lua.dll and bin\outrelease\wto.dll (tools\native\install.ps1).
-- Without them this file does nothing and the game works as usual.
-- UTF-8 without BOM (texts shown to the player are Russian); Lua 5.0.2.
-------------------------------------------------------------------------

WTO = WTO or {}
WTO.LOG_FILE = "wto_log.txt"
WTO.DLL_PATH = "bin/outrelease/wto.dll"
WTO.DUMP_POOL = false     -- set true for shop, mission start and exit dumps, or use "dumppool" in wto_cmd.txt once

-------------------------------------------------------------------------
-- log
-------------------------------------------------------------------------

function WTO.log(text)
	if (type(io) ~= "table") then return end
	local f = io.open(WTO.LOG_FILE, "a")
	if (f == nil) then return end
	local stamp = ""
	if (type(os) == "table") then stamp = os.date("%Y-%m-%d %H:%M:%S") .. " " end
	f:write(stamp .. "[lua] " .. tostring(text) .. "\n")
	f:close()
end

-------------------------------------------------------------------------
-- wto.dll
-------------------------------------------------------------------------

function WTO.loadNative()
	if (type(wto) == "table") then return true end
	if (type(loadlib) ~= "function") then return false end
	local open, err = loadlib(WTO.DLL_PATH, "wto_open")
	if (open == nil) then
		WTO.log("loadlib failed: " .. tostring(err))
		return false
	end
	open()
	return (type(wto) == "table")
end

-------------------------------------------------------------------------
-- pool dump
-------------------------------------------------------------------------

local TYPE_NAMES = { [0] = "tank", [1] = "heli", [2] = "car", [3] = "squad" }

local function unitLine(unit)
	local s = tostring(unit.sysname) .. " [" .. tostring(TYPE_NAMES[unit.type] or unit.type) .. "]"
	s = s .. " exp=" .. tostring(unit.exp)
	s = s .. " '" .. tostring(unit.callsign) .. "' " .. tostring(unit.firstname) .. " " .. tostring(unit.surname)
	if (unit.ints ~= nil) then s = s .. " ints=" .. table.concat(unit.ints, ",") end
	return s
end

function WTO.dumpPool(reason)
	if not(WTO.loadNative()) then return end
	local ok, why, version = wto.status()
	WTO.log("---- pool dump (" .. tostring(reason) .. "), wto.dll " .. tostring(version) .. ", engine=" .. tostring(ok) .. " " .. tostring(why))
	if (wto.debugPool ~= nil) then WTO.log(wto.debugPool()) end
	if (wto.debugRepo ~= nil and not(WTO.repoLogged)) then WTO.repoLogged = true WTO.log(wto.debugRepo()) end
	local pool = wto.getPool()
	if (pool == nil) then
		WTO.log("pool is not available")
		return
	end
	WTO.log("command points (field +0x54): " .. tostring(wto.getCommandPoints()))
	local order = { "garrison", "vanguard", "reserve" }
	for _, listName in ipairs(order) do
		local list = pool[listName]
		WTO.log(listName .. ": " .. table.getn(list) .. " units")
		for i, unit in ipairs(list) do
			WTO.log("  " .. i .. ". " .. unitLine(unit))
			if (unit.crew ~= nil) then WTO.log("       crew: " .. unitLine(unit.crew)) end
			if (unit.passengers ~= nil) then
				for _, p in ipairs(unit.passengers) do WTO.log("       passenger: " .. unitLine(p)) end
			end
		end
	end
end

-------------------------------------------------------------------------
-- prototype replacement (stage C)
-------------------------------------------------------------------------

local ADD_RESERVE = { [0] = "addTankReserve", [1] = "addHeliReserve", [2] = "addCarReserve", [3] = "addSquadReserve" }

-- true if the engine knows prototype `sysname` of unit type `utype`.
-- The engine itself is asked: a reserve card is created and removed at once.
function WTO.isPrototype(sysname, utype)
	local add = game[ADD_RESERVE[utype]]
	if (add == nil) then return false end
	local before = table.getn(wto.getPool().reserve)
	add(sysname)
	local after = table.getn(wto.getPool().reserve)
	if (after ~= before + 1) then return false end
	wto.removeUnit("reserve", after)
	return true
end

-- finds a unit of the player's forces by callsign; returns list name, index, unit
function WTO.findByCallsign(callsign)
	local pool = wto.getPool()
	if (pool == nil) then return nil end
	for _, listName in ipairs({ "garrison", "vanguard" }) do
		for i, unit in ipairs(pool[listName]) do
			if (unit.callsign == callsign) then return listName, i, unit end
		end
	end
	return nil
end

-- replaces the prototype of an existing unit, keeping its experience, name and callsign
function WTO.setPrototype(listName, index, sysname)
	local pool = wto.getPool()
	if (pool == nil) then return false, "pool is not available" end
	local unit = pool[listName] and pool[listName][index]
	if (unit == nil) then return false, "no such unit" end
	if (unit.sysname == sysname) then return false, "already " .. sysname end
	if not(WTO.isPrototype(sysname, unit.type)) then
		return false, "'" .. tostring(sysname) .. "' is not a prototype of the same unit type"
	end
	local ok, err = wto.setPrototype(listName, index, sysname)
	if not(ok) then return false, err end
	WTO.log("prototype changed: " .. listName .. "[" .. index .. "] '" .. tostring(unit.callsign) .. "' " .. unit.sysname .. " -> " .. sysname .. ", exp " .. tostring(unit.exp))
	return true
end

-- Research helper: duplicates the row of squad `base` in the species table on disk under the name
-- `new`, to find out whether the engine reads table rows lazily. Used only from wto_cmd.txt.
function WTO.debugAppendSquad(new, base)
	local path = "basis/scripts/species/squads.xml"
	local f = io.open(path, "rb")
	if (f == nil) then return false, "cannot open " .. path end
	local text = f:read("*a")
	f:close()
	local at = string.find(text, ">" .. base .. "<", 1, true)
	if (at == nil) then return false, "base row not found" end
	local rowStart, pos = nil, 1
	while (true) do
		local s = string.find(text, "<Row", pos, true)
		if (s == nil or s > at) then break end
		rowStart = s
		pos = s + 1
	end
	local _, rowEnd = string.find(text, "</Row>", at, true)
	if (rowStart == nil or rowEnd == nil) then return false, "row bounds not found" end
	local row = string.sub(text, rowStart, rowEnd)
	local a, b = string.find(row, ">" .. base .. "<", 1, true)
	local copy = string.sub(row, 1, a) .. new .. string.sub(row, b)
	f = io.open(path, "wb")
	if (f == nil) then return false, "cannot write " .. path end
	f:write(string.sub(text, 1, rowEnd) .. "\n   " .. copy .. string.sub(text, rowEnd + 1))
	f:close()
	return true
end

-- Test channel: wto_cmd.txt in the game folder, one command per line, executed when a mission shop opens:
--     setproto <callsign> <new_sysname>
-- The file is renamed to wto_cmd.done.txt after execution.
WTO.CMD_FILE = "wto_cmd.txt"

function WTO.runCommandFile()
	local f = io.open(WTO.CMD_FILE, "r")
	if (f == nil) then return end
	local lines = {}
	for line in f:lines() do table.insert(lines, line) end
	f:close()
	os.remove("wto_cmd.done.txt")
	os.rename(WTO.CMD_FILE, "wto_cmd.done.txt")
	if not(WTO.loadNative()) then return end
	for _, line in ipairs(lines) do
		-- test commands: "add <list> <sysname> <type>", "applykits", "points <delta>"
		local _, _, aList, aName, aType = string.find(line, "^add%s+(%a+)%s+(%S+)%s+(%d)")
		if (aList ~= nil) then WTO.log("add " .. aList .. " " .. aName .. ": " .. tostring(wto.debugAddUnit(aList, aName, tonumber(aType)))) end
		if (string.find(line, "^applykits") ~= nil) then WTO.applyKits() end
		-- research: "appendsquad <new> <base>" and "isproto <sysname> <type>"
		local _, _, nNew, nBase = string.find(line, "^appendsquad%s+(%S+)%s+(%S+)")
		if (nNew ~= nil) then
			local ok, err = WTO.debugAppendSquad(nNew, nBase)
			WTO.log("appendsquad " .. nNew .. ": " .. tostring(ok) .. " " .. tostring(err))
		end
		local _, _, pName, pType = string.find(line, "^isproto%s+(%S+)%s+(%d)")
		if (pName ~= nil) then WTO.log("isproto " .. pName .. ": " .. tostring(WTO.isPrototype(pName, tonumber(pType)))) end
		-- research: "probe <squad sysname>" - check this prototype again after the next mission
		local _, _, probe = string.find(line, "^probe%s+(%S+)")
		if (probe ~= nil) then WTO.probeName = probe end
		-- research: "tables" and "info <id> <size>" - dump engine script info objects to the log
		if (string.find(line, "^tables") ~= nil) then WTO.log(wto.debugTables()) end
		local _, _, infoId, infoSize = string.find(line, "^info%s+(%S+)%s+(%d+)")
		if (infoId ~= nil) then wto.debugInfo(infoId, tonumber(infoSize)) end
		local _, _, vecId, vecOff = string.find(line, "^vec%s+(%S+)%s+(%d+)")
		if (vecId ~= nil) then wto.debugVec(vecId, tonumber(vecOff)) end
		local _, _, tList, tIndex, tTab, tScroll = string.find(line, "^panel%s+(%a+)%s+(%d+)%s+(%d+)%s+(%d+)")
		if (tList ~= nil) then WTO.testPanel = { list = tList, index = tonumber(tIndex), tab = tonumber(tTab), scroll = tonumber(tScroll) } end
		if (string.find(line, "^dumppool") ~= nil) then WTO.dumpPool("command") end
		-- research: "entities" - list the units of the next battle with their prototypes
		if (string.find(line, "^entities") ~= nil) then WTO.listEntities = true end
		-- "roundtrip <sysname>": what the panel reads from a name and what name it builds back
		local _, _, rt = string.find(line, "^roundtrip%s+(%S+)")
		if (rt ~= nil) then
			local base, state, other = WTO.parseName(rt)
			WTO.log("roundtrip " .. rt .. " => " .. WTO.buildName(base, state, other) .. " price " .. WTO.priceOf(base, state)
				.. " aux=" .. tostring(state.aux) .. " sight=" .. tostring(state.sight))
		end
		-- "rows <sysname> <tab>": the rows the panel shows for such a squad (tab: 1 equipment, 2 composition, 3 weapons)
		local _, _, rName, rTab = string.find(line, "^rows%s+(%S+)%s+(%d)")
		if (rName ~= nil) then
			WTO.log("rows " .. rName .. " tab " .. rTab .. ":")
			for _, text in ipairs(WTO.debugRows(rName, tonumber(rTab))) do WTO.log(text) end
		end
		-- self-test of the conversion between prototype names and slot states
		if (string.find(line, "^namecheck") ~= nil) then
			for _, n in ipairs({ "us_infantry_01", "us_infantry_01__h110__v81__a110__c80", "us_infantry_01__v121__a90__s110__rinf_m16__tinf_m4", "us_rangers_01__rinf_m4__tinf_hk41", "us_rangers_sniper_01__a110", "us_infantry_01__c80__b2", "us_delta_01__c60__b1__ginf_c4", "us_rangers_01", "us_rangers_01__c330__m4__twto_us_rangers_m24__m5__twto_us_rangers_rpo__m6__twto_us_rangers_m249", "us_infantry_01__m7__twto_us_infantry_m240" }) do
				local base, state, other = WTO.parseName(n)
				WTO.log("namecheck " .. n .. " => " .. base .. " vest=" .. state.vest .. " armor=" .. state.armor .. " optics=" .. state.optics .. " special=" .. tostring(state.special) .. " mg=" .. table.concat(state.comp.mg, "+") .. " gr=" .. table.concat(state.comp.gr, "+") .. " gl=" .. table.concat(state.comp.gl, "+") .. " sn=" .. table.concat(state.comp.sn, "+") .. " rifle=" .. tostring(state.rifle) .. " (base " .. tostring(WTO.baseRifle(base)) .. ") => " .. WTO.buildName(base, state, other))
			end
			local base, state, other = WTO.parseName("us_rangers_01")
			state.vest = "heavy" state.armor = "heavy" state.optics = "better"
			local full = WTO.buildName(base, state, other)
			WTO.log("namecheck all heavy: " .. full .. " accepted=" .. tostring(WTO.isPrototype(full, 3)))
		end
		-- research: "squadinfo <sysname>" - members and their gun mounts as the engine sees them
		local _, _, sqName = string.find(line, "^squadinfo%s+(%S+)")
		if (sqName ~= nil) then
			local info = wto.squadInfo(sqName)
			if (info == nil) then
				WTO.log("squadinfo " .. sqName .. ": nil")
			else
				WTO.log("squadinfo " .. sqName .. ": cost " .. tostring(info.cost) .. ", " .. table.getn(info.members) .. " members")
				for k, member in ipairs(info.members) do
					WTO.log("  " .. k .. ". " .. member.name .. ": " .. table.concat(member.mounts, " ")
						.. " | mines " .. tostring(member.mine_radius) .. " m, unit type " .. tostring(member.unit_type))
				end
			end
		end
		-- research: "vehicleinfo <sysname> <type>" - a vehicle as the engine sees it (type: 0 tank, 1 heli, 2 car)
		local _, _, vName, vType = string.find(line, "^vehicleinfo%s+(%S+)%s+(%d)")
		if (vName ~= nil) then WTO.logVehicle(vName, tonumber(vType)) end
		-- "vnamecheck": vehicle names read and built back by the panel, and accepted by the engine
		if (string.find(line, "^vnamecheck") ~= nil) then WTO.vehicleNameCheck() end
		-- "unitsets": the class every unit of the player counts as in the limits of the battle group
		-- (1 infantry, 2 light_vehicle, 3 armored_transport, 4 combat_vehicle, 5 tank, 7 helicopter)
		if (string.find(line, "^unitsets") ~= nil and wto.debugUnitSet ~= nil) then
			local pool = wto.getPool()
			for _, listName in ipairs({ "vanguard", "garrison", "reserve" }) do
				for i, unit in ipairs(pool[listName]) do
					local shown, plain = wto.debugUnitSet(listName, i)
					WTO.log("unitset " .. listName .. "[" .. i .. "] " .. unit.sysname .. ": " .. tostring(shown) .. " (without the hook " .. tostring(plain) .. ")")
				end
			end
		end
		-- "sniperscheck": names of the sniper squad read and built back
		if (string.find(line, "^sniperscheck") ~= nil) then
			for _, n in ipairs({ "us_rangers_sniper_01", "us_rangers_sniper_01__m1__tus_rangers_sniper_m99",
			                     "us_rangers_sniper_01__c100__m1__tus_rangers_sniper_m99",
			                     "us_rangers_sniper_01__c120__rinf_hkmp5__tinf_hk41__k120_ammo_556__m1__tus_rangers_sniper_m99__m2__tus_rangers_sniper_m24" }) do
				local base, state, other = WTO.parseName(n)
				WTO.log("sniperscheck " .. n .. " => " .. tostring(state.snw and state.snw[1]) .. "+" .. tostring(state.snw and state.snw[2])
					.. " price " .. WTO.priceOf(base, state) .. " => " .. WTO.buildName(base, state, other))
			end
		end
		-- "autowin <seconds>": the next mission is won automatically that many seconds after it starts
		local _, _, sec = string.find(line, "^autowin%s+(%d+)")
		if (sec ~= nil) then
			WTO.autowinSeconds = tonumber(sec)
			WTO.log("autowin armed: " .. sec .. " s after the next mission starts")
		end
		local _, _, delta = string.find(line, "^points%s+(%-?%d+)")
		if (delta ~= nil) then wto.addCommandPoints(tonumber(delta)) end
		local _, _, callsign, sysname = string.find(line, "^setproto%s+(%S+)%s+(%S+)")
		if (callsign ~= nil) then
			local listName, index = WTO.findByCallsign(callsign)
			-- "@reserve:2" style target addresses a list element directly (for tests)
			local _, _, l, n = string.find(callsign, "^@(%a+):(%d+)$")
			if (l ~= nil) then listName, index = l, tonumber(n) end
			if (listName == nil) then
				WTO.log("command '" .. line .. "': no unit with this callsign")
			else
				local ok, err = WTO.setPrototype(listName, index, sysname)
				if not(ok) then WTO.log("command '" .. line .. "' failed: " .. tostring(err)) end
			end
		end
	end
end

-------------------------------------------------------------------------
-- upgrade kits (stage C)
--
-- A kit is a cheap dummy squad sold in the mission shop. The player drags it into the battle
-- group (or own forces); when "to battle" is pressed, the kit is taken out of the pool and one
-- matching unit of the player gets a new prototype. The engine has already charged the kit's
-- cost by then; if no unit matches, the cost is given back.
--
--   kit   - sysname of the kit card (squads.xml), cost must repeat its cost column
--   from  - prototype that can be upgraded
--   to    - prototype it becomes (same unit type)
-------------------------------------------------------------------------

WTO.KITS =
{
	{ kit = "wto_kit_rangers", from = "us_infantry_01", to = "us_rangers_01", cost = 100 },
}

local PLAYER_LISTS = { "vanguard", "garrison" }

local function kitByName(sysname)
	for _, k in ipairs(WTO.KITS) do
		if (k.kit == sysname) then return k end
	end
	return nil
end

-- shop opening: offer every kit that has something to upgrade
function WTO.offerKits()
	if not(WTO.loadNative()) then return end
	local pool = wto.getPool()
	if (pool == nil) then return end
	for _, k in ipairs(WTO.KITS) do
		local found = false
		for _, listName in ipairs(PLAYER_LISTS) do
			for _, unit in ipairs(pool[listName]) do
				if (unit.sysname == k.from) then found = true end
			end
		end
		if (found) then
			game.addSquadReserve(k.kit)
			WTO.log("kit offered: " .. k.kit)
		end
	end
end

-- "to battle": apply and remove every kit the player has taken
function WTO.applyKits()
	if not(WTO.loadNative()) then return end
	local guard = 0
	while (guard < 50) do
		guard = guard + 1
		local pool = wto.getPool()
		if (pool == nil) then return end

		-- first kit still sitting in the player's lists
		local kitList, kitIndex, k
		for _, listName in ipairs(PLAYER_LISTS) do
			for i, unit in ipairs(pool[listName]) do
				if (k == nil and kitByName(unit.sysname) ~= nil) then
					kitList, kitIndex, k = listName, i, kitByName(unit.sysname)
				end
			end
		end
		if (k == nil) then return end

		-- target: battle group first, then the rest of own forces
		local tList, tIndex
		for _, listName in ipairs(PLAYER_LISTS) do
			for i, unit in ipairs(pool[listName]) do
				if (tList == nil and unit.sysname == k.from) then tList, tIndex = listName, i end
			end
		end

		local applied = false
		if (tList ~= nil) then
			local ok, err = WTO.setPrototype(tList, tIndex, k.to)
			applied = ok
			if not(ok) then WTO.log("kit " .. k.kit .. " failed: " .. tostring(err)) end
		else
			WTO.log("kit " .. k.kit .. ": no unit to upgrade")
		end

		wto.removeUnit(kitList, kitIndex)
		if not(applied) then
			wto.addCommandPoints(k.cost)
			WTO.log("kit " .. k.kit .. ": " .. k.cost .. " command points refunded")
		end
	end
end

-------------------------------------------------------------------------
-- upgrade panel (stage D): button "wto_Upgrade" on the mission shop screen and on the reinforcement
-- screen of a battle (decision of the user, 2026-11-25)
--
-- The panel lives inside the shop dialog (widgets wto_* in scripts\ui\GlobalShop.txt and the same in
-- scripts\ui\ReinforcementShop.txt, tools\native\gen_panel.pl). While it is open, the three unit lists are
-- hidden. wto.dll calls:
--     WTO.onShopShown()   every time the shop screen is shown
--     WTO.onShopHidden()  when it is being closed
--     WTO.onClick(name)   when a subscribed button is pressed
--     WTO.onConfirm(yes)  when the player answers the yes/no box
-- Everything is done on the working copy of the screen (wto.shopKind(): "global" or "battle"), so an
-- upgrade and its price are rolled back by the game itself if the mission is cancelled or the
-- reinforcement screen is closed with "Cancel".
--
-- Upgrades are stored in the prototype name of the unit: <base>__<tag>__<tag>... (see dyn.inc).
-- The concept and the specification: docs\design\upgrade_concept.md, upgrade_panel_spec.md.
--
-- The row buttons only choose; "wto_Apply" changes the unit and charges the difference of prices
-- (selling an upgrade gives everything back); "wto_Close" drops a choice that was not applied.
-------------------------------------------------------------------------

WTO.TABS = { "equipment", "composition", "weapons" }                -- tabs wto_Tab1..3, in this order
WTO.TITLE_LINES = 2
WTO.DESC_LINES = 17                                                   -- lines of the description, as in gen_panel.pl
WTO.DESC_WIDTH = 240                                                  -- their width in pixels
WTO.ROWS = 10                                                         -- rows of the panel, as in tools\native\gen_panel.pl

-- W1. Интервал в guns.xml дан между выстрелами, включая выстрелы внутри
-- очереди. При зависимости от опыта приводим оба края шкалы exp_levels.xml.
local function weaponCard(text, ammo, range, spread, period, burst, optic, stock, elite)
	local stats = "\n\nБоеприпас " .. ammo .. "\nДальность " .. range .. " м"
		.. "\nРазброс " .. spread .. (optic and (" (с оптикой " .. optic .. ")") or "")
		.. "\nИнтервал " .. period .. " с" .. (elite and " у новичка" or (burst and " в очереди" or ""))
	if elite then stats = stats .. "\nУ элиты " .. elite .. " с" end
	if burst then stats = stats .. "\nОчередь " .. burst end
	if stock then
		stats = stats .. "\nБоезапас " .. stock
		local rounds = tonumber(stock)
		if rounds and rounds >= 20 and ammo ~= "9 мм" then
			stats = stats .. " (ЧВК " .. math.floor(rounds * 0.85 + 0.5) .. ")"
		end
	end
	return text .. stats
end

-- Slots with a fixed list of options. A slot holds exactly one option; the option a squad has without
-- upgrades is its default and is free, the others cost the difference to it (never below zero).
-- Fields of an option: health, speed, ammo, vision - percent of the base value (100 if absent);
-- title - short, shown in the row; desc - shown in the right part of the panel.
-- `legacy = true` (as in WTO.ROLES): no longer offered; a unit that has the option keeps it and sees it in the panel
-- until it takes another one. W3, 2026-12-04 (user): the light vest and the light armor are no longer offered -
-- only the standard and the heavy ones; the names with them (a<100, h<100, v>100) are still read for the saves.
WTO.SLOTS =
{
	{ id = "vest", tab = "equipment", title = "Разгрузка", options = {
		{ id = "std",   title = "Стандартная", cost = 0, desc = "Обычный боекомплект основного оружия, обычная скорость отряда." },
		{ id = "heavy", title = "Тяжёлая", cost = 30, ammo = 110, speed = 90, desc = "+10% к боекомплекту основного оружия. -10% к скорости перемещения отряда." },
		{ id = "light", title = "Лёгкая", cost = 30, ammo = 90, speed = 110, legacy = true, desc = "-10% к боекомплекту основного оружия. +10% к скорости перемещения отряда. Больше не выдаётся." },
	} },
	{ id = "armor", tab = "equipment", title = "Броня", options = {
		{ id = "std",   title = "Стандартная", cost = 0, desc = "Обычная живучесть отряда." },
		{ id = "heavy", title = "Тяжёлая", cost = 50, health = 110, speed = 90, desc = "+10% к живучести бойцов. -10% к скорости перемещения отряда." },
		{ id = "light", title = "Лёгкая", cost = 50, health = 90, speed = 110, legacy = true, desc = "-10% к живучести бойцов. +10% к скорости перемещения отряда. Больше не выдаётся." },
	} },
	{ id = "optics", tab = "equipment", title = "Средства наблюдения", options = {
		{ id = "std",    title = "Обычные", cost = 0, desc = "Обычный радиус обзора." },
		{ id = "better", title = "Улучшенные", cost = 40, vision = 110, speed = 95, desc = "+10% к радиусу обзора бойцов. -5% к скорости перемещения отряда." },
	} },
	-- Sights of the assault rifles: "optic" replaces the rifle mount of the riflemen by wto_<rifle>_opt
	-- (tools\native\gen_guns.pl: the same rifle with 20% less scattering of bullets).
	{ id = "sight", tab = "equipment", title = "Прицельные приспособления", sight = true, options = {
		{ id = "mech",  title = "Механические", cost = 0, desc = "Штатный механический прицел винтовок." },
		{ id = "optic", title = "Оптика", cost = 40, speed = 95, desc = "Разброс штурмовых винтовок уменьшается на 3 единицы. Скорость отряда снижается на 5%." },
	} },
	-- Special equipment: one slot, the options exclude each other (`spec` is the specialty of the squad:
	-- 0 none, 1 engineer, 2 may call air support). A C-4 charge works through the gun mount inf_c4 of
	-- the men, so buying C-4 also gives every man that mount (tag g).
	-- The demining kit (decision of the user, 2026-11-14; the name is provisional): every man sees mines from
	-- `mines` decimetres (tag e; sappers us_support_* see them from 10 m, others from 2 m) and gets the unit
	-- type "engineer" (tag u0), which, with the specialty 1, is expected to allow the demining order (R6 §4.31).
	-- It is not offered to squads that are engineers by the tables (sappers, green berets).
	{ id = "special", tab = "equipment", title = "Спецснаряжение (одно на выбор)", special = true, options = {
		{ id = "none",  title = "Нет", cost = 0, spec = 0, desc = "Отряд не несёт спецснаряжения." },
		{ id = "radio", title = "Радиостанция", cost = 80, spec = 2, speed = 95, desc = "Отряд может вызывать авиаподдержку. -5% к скорости перемещения отряда. Не совмещается с зарядами C-4, комплектом разминирования и аптечкой." },
		{ id = "c4",    title = "Заряды C-4", cost = 60, spec = 1, give = "inf_c4", speed = 95, desc = "Каждый боец несёт заряд C-4 для подрыва. -5% к скорости перемещения отряда. Не совмещаются с радиостанцией, комплектом разминирования и аптечкой." },
		{ id = "mines", title = "Комплект разминирования", cost = 50, spec = 1, mines = 40, speed = 95, desc = "Бойцы замечают мины с 4 м (сапёры — с 10 м, остальная пехота — с 2 м) и могут снимать их: выделите отряд и щёлкните правой кнопкой по замеченной мине. -5% к скорости перемещения отряда. Не совмещается с радиостанцией, зарядами C-4 и аптечкой." },
		-- the medkit (decision of the user, 2026-11-29): `heal` - the tag x<N> of every fighter, wto.dll runs his
		-- healing N/100 times faster (heal.inc: the wait before it and the healing itself); `health` as the armor
		{ id = "medkit", title = "Аптечка", cost = 60, spec = 0, heal = 200, health = 110, speed = 95, desc = "Раненые бойцы перевязываются вдвое быстрее и начинают перевязку вдвое раньше: через 5 с после остановки вместо 10. +10% к живучести бойцов. -5% к скорости отряда. Не совмещается с радиостанцией, зарядами C-4 и комплектом разминирования." },
	} },
	-- W1. Все штурмовые винтовки с оптикой и без неё используют общий запас ammo_556.
	-- Варианты с оптикой wto_<mount>_opt создаёт tools\native\gen_guns.pl.
	-- `import = true`: a trophy or imported weapon, offered only to the PMC (see offered() below).
	{ id = "rifle", tab = "weapons", title = "Основное оружие: штурмовая винтовка", rifle = true, options = {
		{ id = "inf_m16",  title = "M16", cost = 0, desc = weaponCard("Оборону держать до рассвета, а патроны подвезут только утром. M16 бьёт кучнее M4 и бережёт запас за счёт коротких очередей.",
			"5,56 мм", "до 80", "14", "0,075", "1–3", "11") .. "\nПауза у новичка 2–4 с" },
		{ id = "inf_m4",   title = "M4", cost = 40, desc = weaponCard("Пока напарник пересекает двор, держите окна под огнём. M4 даёт более длинные очереди с короткими паузами. Разброс и расход патронов выше, чем у M16.",
			"5,56 мм", "до 80", "16", "0,06", "2–5", "13") .. "\nПауза у новичка 1,5–3 с" },
		{ id = "inf_hk41", title = "HK", cost = 60, desc = weaponCard("Стрелок с HK первым просит патронов. Причину легко услышать, когда весь отряд открывает огонь.",
			"5,56 мм", "до 80", "14", "0,05", "3–6", "11") },
		{ id = "inf_ak101", title = "АК-101", cost = 30, import = true, desc = weaponCard("Калашников, которому подходит патрон от M16. Из четырёх штурмовых винтовок эта кладёт пули кучнее всех.",
			"5,56 мм", "до 80", "13", "0,07", "2–4", "10") },
		{ id = "inf_mp5a2", title = "MP5A2", cost = 0, squad = "us_pmc_team_01", desc = weaponCard("В тесных переулках MP5A2 успевает выпустить очередь, пока противник перебегает от двери к двери. На открытом месте сказывается разброс. Оптический прицел не ставится.",
			"9 мм", "до 80", "19", "0,04", "3–6", nil, "191") },
	} },
}

-- Support roles. A fighter of a role replaces one rifleman; his weapon is chosen separately.
-- The fighter is the prototype wto_<family>_<weapon id> of humans.xml (tools\native\gen_humans.pl):
-- keep the weapon ids here and there in step. `cost` of a role is paid for every fighter,
-- `cost` of a weapon on top of it. The first weapon is what a new fighter gets.
-- A weapon with `legacy = true` is no longer offered (decision of the user, 2026-11-14: ATGM and MANPADS only
-- in their own teams); a unit that already has it keeps it, and the panel shows it while the unit has it.
-- The prototypes of humans.xml stay for the saves.
-- W3: a weapon with `import = true` is a trophy or imported one: the panel offers it only to the squads with
-- `imports` in WTO.SQUADS (the PMC, decision of the user, 2026-11-15); other squads keep it while they have it.
WTO.ROLES =
{
	-- W1. Первый вариант выдаётся при добавлении бойца. В стоимость бойца входит базовое оружие.
	{ id = "mg", title = "Пулемётчик", plural = "Пулемётчики", cost = 40, weapons = {
		{ id = "m60", title = "M60", cost = 0, desc = weaponCard("Этому пулемёту самое место у ворот. Весь проезд под огнём, а попасть в одну бойницу с таким разбросом труднее.",
			"7,62×51 мм", "до 100", "22", "0,1", "4–7", nil, "500") },
		{ id = "m240", title = "M240", cost = 20, desc = weaponCard("Пулемётчик видит, как в дальнем окне мелькнула каска. У M240 хватит и дальности, и кучности, чтобы заставить её исчезнуть.",
			"7,62×51 мм", "до 100", "16", "0,07", "5–10", nil, "500") },
		-- W3, 2026-11-26 (user): no longer "with optics"; its own model, a little weaker than M240, longer bursts, more ammunition
		{ id = "m249", title = "M249", cost = 70, desc = weaponCard("Пока отделение перебегает улицу, M249 держит окна под огнём. На такие очереди и уходит вся тысяча патронов.",
			"5,56 мм", "до 80", "18", "0,07", "10–20", nil, "1000") },
		{ id = "pkm",  title = "ПКМ", cost = 40, import = true, desc = weaponCard("С дальнего конца площади ПКМ бьёт кучнее других пулемётов. После длинной очереди у противника есть несколько секунд на перебежку.",
			"7,62×54R", "до 100", "14", "0,078", "7–12", nil, "500") },
		-- W3, 2026-11-15: RPK-74M, OSV-96, RPG-29 from Syrian Warfare; M72 LAW and "Magnum" - vanilla models
		{ id = "rpk74m", title = "РПК-74М", cost = 10, import = true, desc = weaponCard("С АК-101 они родня, но патронов у соседа не одолжишь. А при таком темпе огня магазин пустеет быстро.",
			"5,45 мм", "до 100", "16", "0,065", "6–10", nil, "360") },
	} },
	-- W1. Отдельное место гренадера. Цены комплектов прежние, винтовка остаётся у бойца.
	{ id = "gr", title = "Гренадер", plural = "Гренадеры", cost = 100, weapons = {
		{ id = "m79", title = "M79", cost = 0, desc = weaponCard("Один хлопок, одна граната. Если за пять секунд перезарядки кто-то успеет подойти вплотную, у гренадера есть винтовка.",
			"граната 40 мм", "20–80", "16", "5", nil, nil, "24") },
		{ id = "mm1", title = "ММ-1", cost = 30, desc = weaponCard("Сразу несколько разрывов вдоль одной баррикады. После очереди наступает затишье на 4–6 секунд. У гренадера есть и винтовка.",
			"граната 40 мм", "20–80", "16", "0,8", "3–5", nil, "120") },
		{ id = "m320", title = "M320", cost = 15, desc = weaponCard("Узкое крыльцо у входа во двор — работа для M320. Разброс вдвое меньше, чем у M79. Винтовка остаётся у бойца.",
			"граната 40 мм", "20–80", "8", "4", nil, nil, "30") },
	} },
	{ id = "gl", title = "Гранатомётчик", plural = "Гранатомётчики", cost = 80, weapons = {
		{ id = "smaw",  title = "SMAW", cost = 0, desc = weaponCard("Вчера из-за угла показался бронетранспортёр, сегодня там засела пехота. Для обоих случаев у стрелка есть подходящий заряд.",
			"83 мм, КГ и ОФГ", "10–70", "8", "7–10", nil, nil, "6 + 6", "4–6") },
		{ id = "rpo",   title = "РПО-А «Шмель»", cost = 60, import = true, desc = weaponCard("Когда противник занял дом, «Шмель» избавит от спора о том, с какой двери начинать штурм. Всего четыре выстрела.",
			"термобарический", "10–100", "8", "7", nil, nil, "4") },
		{ id = "rpg29", title = "РПГ-29", cost = 100, import = true, desc = weaponCard("«Вампир» особенно опасен для тяжёлой брони. Тандемная граната пробивает почти вдвое больше, чем заряд SMAW.",
			"105 мм, КГ и ТБГ", "10–70", "8", "7–10", nil, nil, "6 + 6", "4–6") },
		{ id = "m72",   title = "M72 LAW", cost = 20, desc = weaponCard("После выстрела трубу можно бросить. Останутся ещё четыре, а когда кончатся и они, боец продолжит бой с винтовкой.",
			"66 мм, кумулятивный", "10–60", "8", "7–10", nil, nil, "5", "4–6") },
		{ id = "jav",   title = "«Джавелин»", cost = 150, legacy = true, desc = weaponCard("Танкисты ещё ищут расчёт у дальних домов, а ракета уже нашла танк. Новые комплексы выдают отдельным расчётам.",
			"ПТУР", "20–170", "1", "15", nil, nil, nil, "10") },
		{ id = "sting", title = "«Стингер»", cost = 120, legacy = true, desc = weaponCard("Если над крышами раздался шум винтов, стрелок уже смотрит вверх. Для новых отрядов нужен отдельный расчёт ПЗРК.",
			"зенитная ракета", "10–200", "1", "15", nil, nil, nil, "10") },
	} },
	{ id = "sn", title = "Снайпер", plural = "Снайперы", cost = 80, weapons = {
		{ id = "m21", title = "M21", cost = 0, desc = weaponCard("С крыши хорошо видна вся улица. За дверью на лестницу лучше приглядит напарник. Вблизи M21 огня не ведёт.",
			"7,62×51 мм", "40–120", "0,3", "7,5", nil, nil, "240", "5,8") },
		{ id = "m16lcu", title = "SDM-R", cost = 20, desc = weaponCard("С этой винтовкой снайпер идёт рядом со стрелками. SDM-R достаёт до тех же целей, что M16, и годится даже в тесном переулке.",
			"5,56 мм", "до 80", "0,15", "6,8", nil, nil, "240", "5,1") },
		{ id = "colt723", title = "Colt Model 723", cost = 80, desc = weaponCard("Коллиматор на рукоятке помогает быстро перевести огонь с окна на соседнюю крышу. Карабин стреляет одиночными с любой дистанции до 80 м.",
			"5,56 мм", "до 80", "0,5", "5", nil, nil, "240") },
		{ id = "m24", title = "M24", cost = 40, desc = weaponCard("В узкой щели между мешками с песком мелькнула голова. На такой случай у M24 втрое меньший разброс, чем у M21.",
			"7,62×51 мм", "40–120", "0,1", "8", nil, nil, "120", "6") },
		{ id = "m99", title = "M99", cost = 100, desc = weaponCard("Один патрон в стволе, второй в подсумке. Когда на счету каждый выстрел, мощная пуля M99 стоит долгой перезарядки.",
			"12,7 мм", "40–120", "0,1", "8", nil, nil, "100", "6") },
		{ id = "svdm", title = "СВДМ", cost = 50, import = true, desc = weaponCard("Первый противник уже пересёк площадь, за ним бежит второй. С самозарядной СВДМ снайпер раньше успеет выстрелить снова.",
			"7,62×54R", "40–120", "0,3", "6,5", nil, nil, "120", "4,9") },
		{ id = "osv96", title = "ОСВ-96", cost = 120, import = true, desc = weaponCard("После первого выстрела цель спешит в укрытие. ОСВ-96 даёт меньше времени на бегство, чем столь же мощная M99.",
			"12,7 мм", "40–120", "0,18", "6,9", nil, nil, "100", "5,2") },
		{ id = "magnum", title = "«Магнум»", cost = 70, desc = weaponCard("Разница с M24 чувствуется по ту сторону прицела. При той же кучности пуля «Магнума» бьёт сильнее.",
			".338 Lapua Magnum", "40–120", "0,1", "8", nil, nil, "120", "6") },
		-- W3, 2026-11-25 (user): Q Mini Fix - fighters wto_<family>_qmf, us_rangers_sniper_qmf
		{ id = "qmf", title = "Q Mini Fix", cost = 60, desc = weaponCard("Из какого окна стреляли? У бойца с Q Mini Fix есть шанс оставить этот вопрос без ответа. Глушитель снижает заметность выстрела, но дальность невелика.",
			"5,56 мм", "40–80", "0,1", "8", nil, nil, "120", "6") },
	} },
}

-- Legacy save tags only. Never generate these mounts or the corresponding <id>o fighters.
WTO.OPTIC_MG =
{
	{ id = "m240", mount = "inf_minimi" },
	{ id = "m249", mount = "inf_minimi_optics" },
	{ id = "pkm", mount = "inf_pkm" },
	{ id = "rpk74m", mount = "inf_rpkm74" },
}

-- Squads that can take support fighters: the family of their men and the limit of every role.
WTO.SQUADS =
{
	-- У снайпера из старого сохранения можно сменить оружие. Новые места закрыты.
	us_infantry_01 = { family = "us_infantry", caps = { mg = 2, gl = 1 } },
	us_rangers_01  = { family = "us_rangers",  caps = { mg = 2, gr = 1, gl = 2 } },
	-- W3: the PMC (decisions of the user, 2026-11-15). `imports = true`: the panel offers them the trophy and
	-- imported weapons too (`import` in WTO.SLOTS, WTO.ROLES); the army gets only its own.
	-- All PMC carry the M16 by default (decision of the user, 2026-11-15); other rifles are chosen in the panel.
	-- «Отряд ЧВК» начинает с четырёх стрелков. На каждого специалиста уходит место стрелка.
	us_pmc_team_01 = { family = "pmc",         caps = { mg = 1, gr = 1, sn = 1 }, imports = true },
	us_pmc_escort_01 = { family = "pmc_escort", caps = { mg = 1, gr = 1, sn = 1 }, imports = true },
	-- «Расчёт ПТРК ЧВК»: two riflemen and a man with the ATGM "Metis"; only equipment and rifles
	us_pmc_atgm_01 = { caps = {}, fixed = true, imports = true },
	-- W1. В фиксированном составе у снайпера остаётся его второе оружие.
	us_delta_01    = { family = "us_delta", caps = { mg = 1, gl = 1, sn = 2 }, fixed = true,
		snipers = "wto_assault_", stockSniper = "us_delta_01_barret" },
	-- B-18. У этих двух отрядов есть специальность сапёра без штатных зарядов.
	-- У отдельного us_green_berets_group они есть по таблице.
	us_delta_01_engineer = { caps = {}, fixed = true, special = "none" },
	us_green_berets = { caps = {}, fixed = true, special = "none", snipers = "wto_beret_", stockSniper = "us_green_beret_sniper" },
	saudi_guard_01 = { caps = {}, fixed = true, snipers = "wto_guard_", stockSniper = "saudi_guard_04" },
	saudi_guard_sniper = { caps = {}, fixed = true, snipers = "wto_guard_", stockSniper = "saudi_guard_04" },
	mog93_shughart = { caps = {}, fixed = true, snipers = "mog93_ss_", stockSniper = "mog93_ss_m21", stockGun = "m21" },
	-- W3: «Оперативники ЦРУ» - three riflemen (us_cia_op_01); a sniper, a machine gunner and a grenadier, up to one
	-- of each, replace riflemen; only the army weapons of the USA, no `imports` (decisions of the user, 2026-11-25)
	-- W0, 2026-12-05 (user, "Hot reception"): no grenadier - a sniper and a machine gunner, up to one of each, the third
	-- man always a rifleman (the panel keeps one rifleman anyway); a grenadier bought earlier can only be removed
	us_cia_team_01 = { family = "cia",         caps = { mg = 1, sn = 1 } },
	uk_infantry    = { family = "uk",          caps = { mg = 1, gl = 1 } },
	-- snipers: every man carries the auxiliary weapon `aux`; it is replaced for the whole squad.
	-- The rifle of every sniper is chosen separately (decision of the user, 2026-11-12): the man becomes the
	-- prototype <snipers><weapon id of the role "sn"> of humans.xml (us_rangers_sniper_m24, us_rangers_sniper_m99).
	us_rangers_sniper_01 = { caps = {}, fixed = true, aux = "mp5", snipers = "us_rangers_sniper_" },
	us_delta_sniper_01 = { caps = {}, fixed = true, aux = "mp5", snipers = "us_delta_sniper_" },
	-- `special` (W3, user 2026-11-26): the option of the slot "special" the squad has by the tables - the SEAL clear
	-- mines by default (specialty engineer, unit type engineer, mines seen from 4 m in squads.xml/humans.xml), so the
	-- panel shows the demining kit as theirs: no price, no -5% speed; another option is paid against it
	us_seal_team_01      = { caps = {}, fixed = true, aux = "mp5", snipers = "us_seal_", special = "mines" },
}

-- W1. Новобранцы приходят в базовом составе из squads.xml. Отряды из сохранений
-- и стартовые бойцы «Нити судьбы» сохраняют собственную комплектацию.
WTO.DEFAULTS = {}

-- Auxiliary weapons: gun mount, its ammunition and how much of it a man gets.
WTO.AUX =
{
	{ id = "m9",  title = "Пистолет M9", cost = 0, mount = "inf_beretta9mm", ammo = "ammo_9mm", count = 75, desc = weaponCard("Короткий разговор на лестнице. Если первого выстрела не хватило, до второго пройдёт целых пять секунд.",
			"9 мм", "до 80", "15", "5", nil, nil, "75") },
	{ id = "mp5", title = "Пистолет-пулемёт MP5K", cost = 30, mount = "inf_hkmp5", ammo = "ammo_9mm", count = 225, desc = weaponCard("На крыше работает винтовка, на лестнице выручает MP5K. Короткая очередь быстро заполняет дверной проём свинцом.",
			"9 мм", "до 80", "24", "0,03", "3–6", nil, "225") },
	{ id = "mp5a2", title = "Пистолет-пулемёт MP5A2", cost = 50, mount = "inf_mp5a2", ammo = "ammo_9mm", count = 225, desc = weaponCard("На тесной лестнице длинная винтовка остаётся за спиной. У MP5A2 очередь длиннее, чем у MP5K, а разброс меньше.",
			"9 мм", "до 80", "19", "0,04", "3–6", nil, "225") },
}

-------------------------------------------------------------------------
-- vehicles: composition and equipment (decisions of the user, 2026-11-12)
--
-- Composition: a family is the set of variants of one vehicle the player may switch between; all of
-- them must have the same crew and driving class (the crew record stays when the variant changes, and a
-- crew of a carrier cannot drive a vehicle of the class "tank"). A weapon of a family lists its variants by
-- level: 1 base, 2 Mk.1, 3 Mk.2 (the variants _arm, _arm2, _muss of the tables). The variant is the
-- base of the prototype name; switching costs the difference of the prices of the variants.
-- Equipment: one option per slot; it is stored in the tags of the name (dyn.inc: v s d h p f c).
-------------------------------------------------------------------------

WTO.VEHICLE_LEVELS = { "базовая", "Мк.1", "Мк.2" }

WTO.VEHICLE_FAMILIES =
{
	{ id = "hummer", levels = {
		"Обычный корпус.",
		"Бронированный корпус: борта и корма корпуса и моторного отсека толще, стрелок прикрыт щитком спереди.",
		"Броня Мк.1, стрелок прикрыт щитками со всех сторон." },
	  weapons = {
		{ id = "truck",   title = "Транспорт", desc = "Без вооружения. Берёт до 7 человек (боевые варианты — до 3).", variants = { "car_hummer_truck" } },
		{ id = "m240",    title = "Пулемёт M240", desc = "Единый пулемёт 7,62 мм на турели и дымовые гранатомёты.", variants = { "car_hummer_m240", "car_hummer_m240_arm", "car_hummer_m240_arm2" } },
		{ id = "m134", title = "Пулемёт M134", desc = "Шестиствольный пулемёт 7,62 мм и дымовые гранатомёты. Вдвое выше темп огня, точность на 15% ниже, чем у M240.", variants = { "car_hummer_m134", "car_hummer_m134_arm", "car_hummer_m134_arm2" } },
		{ id = "m2",      title = "Пулемёт M2", desc = "Крупнокалиберный пулемёт «Браунинг» 12,7 мм на турели и дымовые гранатомёты.", variants = { "car_hummer_pulemet", "car_hummer_pulemet_arm", "car_hummer_pulemet_arm2" } },
		{ id = "mk19",    title = "Гранатомёт Mk.19", desc = "Автоматический 40-мм гранатомёт на турели и дымовые гранатомёты.", variants = { "car_hummer_40mm", "car_hummer_40mm_arm", "car_hummer_40mm_arm2" } },
		{ id = "tow",     title = "ПТУР TOW", desc = "Противотанковый ракетный комплекс TOW, 6 ракет, и дымовые гранатомёты.", variants = { "car_hummer_ptur" } },
		{ id = "avenger", title = "ЗРК «Эвенджер»", desc = "Зенитный ракетный комплекс: 8 ракет «Стингер» и пулемёт M2.", variants = { "car_hummer_stinger" } },
		{ id = "medical", title = "Медицинский", desc = "«Хамви» M1035 медицинский, без вооружения. Берёт до 3 человек.", variants = { "car_hummer_medical" } },
	} },
	-- M163 «Вулкан» is built on the M113 and has the same crew (decision of the user, 2026-11-12)
	{ id = "m113", levels = {
		"Обычная броня.",
		"Борта и лоб корпуса толще.",
		"Решётчатые экраны на корпусе." },
	  weapons = {
		{ id = "m240", title = "Пулемёт M240", desc = "Единый пулемёт 7,62 мм. Берёт до 11 человек десанта.", variants = { "tank_m113_m240", "tank_m113_m240_arm", "tank_m113_m240_arm2" } },
		{ id = "m134", title = "Пулемёт M134", desc = "Шестиствольный пулемёт 7,62 мм. Вдвое выше темп огня, точность на 15% ниже, чем у M240. До 11 человек десанта.", variants = { "tank_m113_m134", "tank_m113_m134_arm", "tank_m113_m134_arm2" } },
		{ id = "m2",   title = "Пулемёт M2", desc = "Крупнокалиберный пулемёт «Браунинг» 12,7 мм. Берёт до 11 человек десанта.", variants = { "tank_m113_base", "tank_m113_arm", "tank_m113_arm2" } },
		{ id = "mk19", title = "Гранатомёт Mk.19", desc = "Автоматический 40-мм гранатомёт. Берёт до 11 человек десанта.", variants = { "tank_m113_40mm_base", "tank_m113_40mm_arm", "tank_m113_40mm_arm2" } },
		{ id = "tow",  title = "Пулемёт M2 и ПТУР TOW", desc = "Крупнокалиберный пулемёт и пусковая установка TOW, 2 ракеты. Берёт до 11 человек десанта.", variants = { "tank_m113_missile" } },
		{ id = "vulcan",  title = "M163 «Вулкан»", desc = "Зенитная установка на шасси M113: шестиствольная 20-мм пушка. Десанта не берёт.", variants = { "tank_m163_base", "tank_m163_arm", "tank_m163_arm2" } },
		{ id = "stinger", title = "M163 «Вулкан» и ЗРК", desc = "Шестиствольная 20-мм пушка и 4 ракеты «Стингер». Десанта не берёт. Только в модификации Мк.1.", variants = { nil, "tank_m163_stinger" } },
	} },
	-- the Stryker MGS has the crew of the other Strykers since 2026-11-12 (cars.xml, decision of the user)
	{ id = "stryker", levels = {
		"Обычная броня.",
		"Решётчатые экраны на корпусе.",
		"Броня Мк.1 и комплекс активной защиты MUSS." },
	  weapons = {
		{ id = "m2",   title = "Пулемёт M2", desc = "Крупнокалиберный пулемёт «Браунинг» 12,7 мм и дымовые гранатомёты. Берёт до 10 человек десанта.", variants = { "car_arv_base", "car_arv_arm", "car_arv_muss" } },
		{ id = "mk19", title = "Гранатомёт Mk.19", desc = "Автоматический 40-мм гранатомёт и дымовые гранатомёты. Берёт до 10 человек десанта.", variants = { "car_arv_40mm_base", "car_arv_40mm_arm", "car_arv_40mm_muss" } },
		{ id = "mgs",  title = "MGS: 105-мм пушка", desc = "Артиллерийская система MGS: 105-мм пушка и дымовые гранатомёты. Десанта не берёт.", variants = { "car_arv_gun", "car_arv_gun_arm", "car_arv_gun_muss" } },
	} },
	{ id = "bradley", levels = {
		"Обычная броня.",
		"Динамическая защита бортов, крыши и лба.",
		"Броня Мк.1 и комплекс активной защиты MUSS." },
	  weapons = {
		{ id = "gun", title = "25-мм пушка и ПТУР TOW", desc = "Автоматическая пушка, пусковая установка TOW и спаренный пулемёт.", variants = { "tank_bradley_base", "tank_bradley_arm", "tank_bradley_muss" } },
	} },
	{ id = "abrams", levels = {
		"Обычная броня.",
		"Динамическая защита бортов, лоб и корма толще.",
		"Броня Мк.1 и комплекс активной защиты MUSS." },
	  weapons = {
		{ id = "gun", title = "120-мм пушка", desc = "Танковая пушка и пулемёты.", variants = { "tank_abrams_base", "tank_abrams_arm", "tank_abrams_muss" } },
	} },
	{ id = "apache", levels = {}, weapons = {
		{ id = "base",    title = "Пушка", desc = "Только 30-мм автоматическая пушка.", variants = { "vertolet_apache_base" } },
		{ id = "multi",   title = "Мульти", desc = "Пушка, 38 НУРС, 8 ПТУР «Хеллфайр» и 2 ракеты «воздух — воздух».", variants = { "vertolet_apache_nurs" } },
		{ id = "ptur",    title = "ПТУР", desc = "Пушка и 16 ПТУР «Хеллфайр».", variants = { "vertolet_apache_ptur" } },
		{ id = "ptur_aa", title = "ПТУР и РВВ", desc = "Пушка, 8 ПТУР «Хеллфайр» и 4 ракеты «воздух — воздух».", variants = { "vertolet_apache_stinger" } },
	} },
	{ id = "blackhawk", levels = {}, weapons = {
		{ id = "base", title = "Пулемёт", desc = "Только бортовой пулемёт. Транспортный вертолёт: до 14 человек.", variants = { "vertolet_blackhawk_base" } },
		{ id = "nurs", title = "НУРС и ПТУР", desc = "Пулемёт, 38 НУРС и 8 ПТУР «Хеллфайр». До 14 человек.", variants = { "vertolet_blackhawk_nurs" } },
		{ id = "ptur", title = "ПТУР", desc = "Пулемёт и 16 ПТУР «Хеллфайр». До 14 человек.", variants = { "vertolet_blackhawk_ptur" } },
	} },
	{ id = "kiowa", levels = {}, weapons = {
		{ id = "base", title = "Без вооружения", desc = "Разведывательный вертолёт без вооружения.", variants = { "vertolet_kiowa_base" } },
		{ id = "nurs", title = "НУРС", desc = "14 неуправляемых ракет.", variants = { "vertolet_kiowa_nurs" } },
		{ id = "sdmr", title = "Снайперская винтовка", desc = "Стрелок сидит лицом к открытой правой двери. Единственное оружие — винтовка SDM-R. Дымов и тепловых ловушек нет.", variants = { "vertolet_kiowa_sdmr" } },
		{ id = "m249", title = "Пулемёт M249", desc = "Стрелок с ручным пулемётом M249 у открытой правой двери.", variants = { "vertolet_kiowa_m249" } },
	} },
	{ id = "huey", levels = {}, weapons = {
		{ id = "base", title = "Транспорт", desc = "UH-1H без бортового вооружения. До 14 человек десанта.", variants = { "vertolet_uh1h" } },
		{ id = "m61", title = "M61 «Вулкан»", desc = "20-мм автоматическая пушка у открытой правой двери.", variants = { "vertolet_huey_m61" } },
		{ id = "m40", title = "Гранатомёт M40", desc = "Автоматический 40-мм гранатомёт у открытой правой двери.", variants = { "vertolet_huey_m40" } },
	} },
	{ id = "oh6", levels = {}, weapons = {
		{ id = "base", title = "Десантный", desc = "До четырёх бойцов на наружных скамьях, по два с каждого борта.", variants = { "vertolet_oh6_base" } },
		{ id = "mg", title = "Два M134", desc = "Два шестиствольных пулемёта по бортам. Без десанта.", variants = { "vertolet_oh6_mg" } },
		{ id = "nurs", title = "Два M134 и НУРС", desc = "Два шестиствольных пулемёта и блоки неуправляемых ракет. Без десанта.", variants = { "vertolet_oh6_nurs" } },
	} },
	{ id = "apache_longbow", levels = {}, weapons = {
		{ id = "base",    title = "Пушка", desc = "30-мм пушка. У всех вариантов Longbow дальность стрельбы и обзора на 15% выше, чем у обычного «Апача».", variants = { "vertolet_apache_longbow_base" } },
		{ id = "multi",   title = "Мульти", desc = "Пушка, 38 НУРС, 8 ПТУР «Хеллфайр» и 2 ракеты «воздух — воздух».", variants = { "vertolet_apache_longbow_nurs" } },
		{ id = "ptur",    title = "ПТУР", desc = "Пушка и 16 ПТУР «Хеллфайр».", variants = { "vertolet_apache_longbow_ptur" } },
		{ id = "ptur_aa", title = "ПТУР и РВВ", desc = "Пушка, 8 ПТУР «Хеллфайр» и 4 ракеты «воздух — воздух».", variants = { "vertolet_apache_longbow_stinger" } },
	} },

	-- supply vehicles of the US army (decision of the user, 2026-11-12): the 5-ton M813 and the heavy HEMTT
	{ id = "m813", levels = {}, weapons = {
		{ id = "supply",    title = "Машина снабжения", desc = "M813 с грузом боеприпасов для пополнения. Десанта не берёт.", variants = { "car_m817_truck" } },
		{ id = "tanker",    title = "Топливозаправщик", desc = "M49A2: цистерна топлива для заправки техники. Десанта не берёт.", variants = { "car_m817_tanker" } },
		{ id = "transport", title = "Транспорт", desc = "M813 с кузовом для людей: до 14 человек и небольшой запас боеприпасов.", variants = { "car_m817_passenger" } },
		{ id = "gun",       title = "Транспорт с пулемётом", desc = "То же с пулемётом M2 на кабине.", variants = { "car_m817_gun" } },
	} },
	{ id = "hemtt", levels = {}, weapons = {
		{ id = "supply",    title = "Машина снабжения", desc = "M1075 с большим грузом боеприпасов для пополнения. Десанта не берёт.", variants = { "car_m978_truck" } },
		{ id = "tanker",    title = "Топливозаправщик", desc = "M978: цистерна топлива для заправки техники. Десанта не берёт.", variants = { "car_m978_tanker" } },
		{ id = "transport", title = "Транспорт", desc = "M977 с кузовом для людей: до 21 человека и запас боеприпасов.", variants = { "car_m978_passenger" } },
	} },

	-- vehicles of the enemy and of the allies (decision of the user, 2026-11-12: as many military vehicles as possible)
	{ id = "ural", levels = {}, weapons = {
		{ id = "supply",    title = "Машина снабжения", desc = "«Урал» с грузом боеприпасов для пополнения. Десанта не берёт.", variants = { "car_ural_truck" } },
		{ id = "tanker",    title = "Топливозаправщик", desc = "«Урал» с цистерной топлива для заправки техники. Десанта не берёт.", variants = { "car_ural_tanker" } },
		{ id = "transport", title = "Транспорт", desc = "«Урал» с кузовом для людей: до 14 человек и небольшой запас боеприпасов.", variants = { "car_ural" } },
	} },
	{ id = "toyota", levels = {}, weapons = {
		{ id = "transport", title = "Транспорт", desc = "Пикап без вооружения: до 8 человек.", variants = { "car_toyota_track" } },
		{ id = "mg",        title = "Пулемёт", desc = "Крупнокалиберный пулемёт 12,7 мм в кузове.", variants = { "car_toyota_gun" } },
		{ id = "gl",        title = "Гранатомёт", desc = "Автоматический 40-мм гранатомёт в кузове.", variants = { "car_toyota_40mm" } },
		{ id = "aa_mg",     title = "ЗРК и пулемёт", desc = "8 ракет «Стингер» и крупнокалиберный пулемёт.", variants = { "car_toyota_stinger" } },
		{ id = "aa",        title = "ЗРК «Игла»", desc = "Пусковая установка: 2 ракеты «Игла».", variants = { "car_toyota_dzhigit" } },
		{ id = "mrl",       title = "РСЗО", desc = "Реактивная система залпового огня Type 63: 24 107-мм ракеты.", variants = { "car_toyota_guntruck" } },
	} },
	-- W3: «Хайлакс» of the player: the vanilla pickup models with M2, numbers of Warfare, US drivers; «Такома» above has
	-- the Syrian Warfare models (swap, decision of the user, 2026-11-15). A family of its own, it does not mix with «Такома»
	{ id = "hilux", levels = {}, weapons = {
		{ id = "transport", title = "Транспорт", desc = "Пикап без вооружения: до 8 человек.", variants = { "sw_car_toyota_track" } },
		{ id = "mg",        title = "Пулемёт", desc = "Крупнокалиберный пулемёт 12,7 мм в кузове.", variants = { "sw_car_toyota_gun" } },
		{ id = "gl",        title = "Гранатомёт", desc = "Автоматический 40-мм гранатомёт в кузове.", variants = { "sw_car_toyota_40mm" } },
		{ id = "mrl",       title = "РСЗО", desc = "Реактивная система залпового огня Type 63: 24 107-мм ракеты.", variants = { "sw_car_toyota_guntruck" } },
	} },
	{ id = "t72", levelTitles = { "T-72M", "T-72МП" }, levels = {
		"Обычная броня.",
		"Динамическая защита корпуса и башни, корпус прочнее." },
	  weapons = {
		{ id = "gun", title = "125-мм пушка", desc = "Танковая пушка и пулемёты.", variants = { "tank_t72_base", "tank_t72_arm" } },
	} },
	-- W3: T-55 of the player (the base is a copy of tank_t55 with the US crew; T-55А and T-55МВ are models of
	-- Syrian Warfare), decision of the user, 2026-11-14
	{ id = "t55", levelTitles = { "T-55", "T-55А", "T-55МВ" }, levels = {
		"Обычная броня, пулемёт 7,62 мм на башне; осколочно-фугасными пушка не стреляет.",
		"Борта и крыша прочнее; ДШКМ 12,7 мм на башне; пушка стреляет и осколочно-фугасными.",
		"Динамическая защита лба и крыши, борта башни прочнее, танк быстрее; вооружение как у T-55А." },
	  weapons = {
		{ id = "gun", title = "100-мм пушка", desc = "Танковая пушка Д-10Т2С и пулемёты.", variants = { "sw_tank_t55_base", "sw_tank_t55a", "sw_tank_t55mv" } },
	} },
	-- W2. Союзная машина сохраняет саудовский экипаж при смене вооружения.
	{ id = "us_warrior", levels = {}, weapons = {
		{ id = "gun",  title = "25-мм пушка", desc = "Автоматическая пушка и спаренный пулемёт. Семь мест для десанта.", variants = { "tank_us_warrior" } },
		{ id = "ptur", title = "Пушка и ПТУР TOW", desc = "К пушке и пулемёту добавляется пусковая установка с шестью ракетами TOW. Все семь мест для десанта сохранены.", variants = { "tank_us_warrior_ptur" } },
	} },
	{ id = "warrior", levels = {}, weapons = {
		{ id = "gun",  title = "25-мм пушка", desc = "Автоматическая пушка и спаренный пулемёт. Берёт до 7 человек.", variants = { "tank_warrior" } },
		{ id = "ptur", title = "Пушка и ПТУР TOW", desc = "Автоматическая пушка, пулемёт и пусковая установка TOW, 6 ракет. Берёт до 7 человек.", variants = { "tank_warrior_ptur" } },
	} },
	{ id = "bmp1", levels = {}, weapons = {
		{ id = "gun",  title = "73-мм пушка", desc = "Пушка «Гром» и спаренный пулемёт. Берёт до 8 человек.", variants = { "tank_bmp1_base" } },
		{ id = "ptur", title = "Пушка и ПТУР", desc = "Пушка, пулемёт и ПТУР «Малютка», 4 ракеты. Берёт до 8 человек.", variants = { "tank_bmp1_ptur" } },
	} },
	{ id = "btr80", levels = {
		"Обычная броня.",
		"Решётчатые экраны на бортах." },
	  weapons = {
		{ id = "kpvt", title = "Пулемёт КПВТ", desc = "Крупнокалиберный пулемёт 14,5 мм и спаренный пулемёт. Берёт до 8 человек.", variants = { "car_btr80_base", "car_btr80_arm" } },
		{ id = "gun",  title = "БТР-80А: 30-мм пушка", desc = "Автоматическая пушка 2А72 и спаренный пулемёт. Берёт до 8 человек. Только в модификации Мк.1.", variants = { nil, "car_btr80_gun" } },
	} },
	{ id = "brdm", levels = {}, weapons = {
		{ id = "kpvt", title = "Пулемёт КПВТ", desc = "Крупнокалиберный пулемёт 14,5 мм и спаренный пулемёт. Берёт до 4 человек.", variants = { "car_brdm" } },
		{ id = "ptur", title = "ПТУР «Малютка»", desc = "Пусковая установка: 12 ракет. Десанта не берёт.", variants = { "car_brdm_missile" } },
	} },
	{ id = "mi24", levels = {}, weapons = {
		{ id = "gun",   title = "Пушка", desc = "Только 30-мм пушка ГШ-30. Берёт до 8 человек.", variants = { "vertolet_mi24_base" } },
		{ id = "nurs",  title = "НУРС", desc = "Пушка и 64 НУРС. Берёт до 8 человек.", variants = { "vertolet_mi24_nurs" } },
		{ id = "bombs", title = "НУРС и бомбы", desc = "Пушка, 64 НУРС и 2 бомбы. Берёт до 8 человек.", variants = { "vertolet_mi24_bombs" } },
		{ id = "multi", title = "Мульти", desc = "Пушка, 64 НУРС, 2 бомбы и 4 ПТУР «Штурм». Берёт до 8 человек.", variants = { "vertolet_mi24_ptur" } },
	} },
	{ id = "mi8", levels = {}, weapons = {
		{ id = "base", title = "Без вооружения", desc = "Транспортный вертолёт: до 32 человек.", variants = { "vertolet_mi8_base" } },
		{ id = "nurs", title = "НУРС и ПТУР", desc = "64 НУРС и 8 ПТУР «Фаланга». До 32 человек.", variants = { "vertolet_mi8_nurs" } },
		{ id = "gun",  title = "НУРС, ПТУР и пулемёт", desc = "64 НУРС, 8 ПТУР «Фаланга» и пулемёт 12,7 мм. До 32 человек.", variants = { "vertolet_mi8_gun" } },
	} },
}

-- Equipment: three slots, one option in each. The effects are percent of the base value (100 = none):
-- accuracy and rof work through the guns (scattering and periods are divided by them), detect is the
-- distance at which the enemy notices the vehicle. `pct` is the price in percent of the price of the variant.
local previousVehicleSlots =
{
	{ id = "fire", title = "Огневая мощь", options = {
		{ id = "none",   title = "Штатное", pct = 0, desc = "Штатные прицелы и механизм заряжания." },
		{ id = "sight",  title = "Улучшенный прицел", pct = 10, accuracy = 110, rof = 95, desc = "+10% к точности, -5% к скорострельности всего оружия машины." },
		{ id = "rammer", title = "Досылатель", pct = 10, rof = 110, accuracy = 95, desc = "+10% к скорострельности, -5% к точности всего оружия машины." },
	} },
	{ id = "recon", title = "Разведка", options = {
		{ id = "none",   title = "Штатное", pct = 0, desc = "Штатные приборы наблюдения и окраска." },
		{ id = "optics", title = "Просветлённая оптика", pct = 10, vision = 110, detect = 105, desc = "+10% к радиусу обзора, +5% к заметности машины." },
		{ id = "camo",   title = "Улучшенная маскировка", pct = 10, detect = 90, speed = 95, desc = "-10% к заметности, -5% к скорости машины." },
	} },
	{ id = "surv", title = "Живучесть", options = {
		{ id = "none",  title = "Штатное", pct = 0, desc = "Штатное оборудование." },
		{ id = "vent",  title = "Улучшенная вентиляция", pct = 15, accuracy = 105, rof = 105, detect = 105, desc = "+5% к точности и скорострельности, +5% к заметности машины." },
		{ id = "turbo", title = "Турбонагнетатель", pct = 10, speed = 110, health = 95, desc = "+10% к скорости, -5% к прочности всех модулей машины." },
		{ id = "liner", title = "Противокумулятивный подбой", pct = 10, health = 110, speed = 95, desc = "+10% к прочности всех модулей машины, -5% к скорости." },
	} },
}

-- W2. Оставляем старые группы для чтения сохранений. У каждого предмета
-- одна запись с ценой и эффектами, независимо от версии группировки.
local oldFire, oldRecon, oldSurv = previousVehicleSlots[1].options, previousVehicleSlots[2].options, previousVehicleSlots[3].options
WTO.VEHICLE_SLOTS = {
	{ id = "fire", title = "Оптика", options = {
		{ id = "none", title = "Штатное", pct = 0, desc = "Штатный прицел и приборы наблюдения." },
		oldFire[2], oldRecon[2],
	} },
	{ id = "recon", title = "Оборудование", options = {
		{ id = "none", title = "Штатное", pct = 0, desc = "Штатные механизмы заряжания и вентиляции." },
		oldFire[3], oldSurv[2],
	} },
	{ id = "surv", title = "Живучесть", options = {
		oldSurv[1], oldRecon[3], oldSurv[3], oldSurv[4],
	} },
}

WTO.USE_KITS = false      -- kit cards in the reserve (the older way to buy an upgrade)

WTO.panel = WTO.panel or { open = false, tab = 1, scroll = 0 }

local SHOP_LISTS = { "Reserve", "Garrison", "Vanguard", "ReserveText", "GarrisonText", "VanguardText" }

-------------------------------------------------------------------------
-- catalog helpers
-------------------------------------------------------------------------

local function optionById(slot, id)
	for _, option in ipairs(slot.options) do
		if (option.id == id) then return option end
	end
	return slot.options[1]
end

local function slotByFlag(flag)
	for _, slot in ipairs(WTO.SLOTS) do
		if (slot[flag]) then return slot end
	end
	return nil
end

local function isRifle(mount)
	for _, option in ipairs(slotByFlag("rifle").options) do
		if (option.id == mount) then return true end
	end
	return false
end

-- the rifle of a mount with an optical sight (wto_<rifle>_opt), or the mount itself
local function rifleOfMount(mount)
	local _, _, inner = string.find(mount, "^wto_(.+)_opt$")
	return inner or mount
end

local function listById(list, id)
	for _, item in ipairs(list) do
		if (item.id == id) then return item end
	end
	return nil
end

local function auxByMount(mount)
	if mount == "inf_hk41" then mount = "inf_mp5a2" end
	for _, item in ipairs(WTO.AUX) do
		if (item.mount == mount) then return item end
	end
	return nil
end

local function roleById(id)
	for _, role in ipairs(WTO.ROLES) do
		if (role.id == id) then return role end
	end
	return nil
end

-- role and weapon of a weapon id
local function weaponById(id)
	for _, role in ipairs(WTO.ROLES) do
		for _, weapon in ipairs(role.weapons) do
			if (weapon.id == id) then return role, weapon end
		end
	end
	return nil
end

-- W3: the gun mount of machine gun `id` that has a copy with optics (WTO.OPTIC_MG), or nil
local function opticMount(id)
	for _, item in ipairs(WTO.OPTIC_MG) do
		if (item.id == id) then return item.mount end
	end
	return nil
end

-- W3: is `mount` a machine gun mount with a copy with optics?
local function opticMountKnown(mount)
	for _, item in ipairs(WTO.OPTIC_MG) do
		if (item.mount == mount) then return true end
	end
	return false
end

-- W3: the weapon id of a fighter without the letter of the optics: "m240o" -> "m240"; other ids as they are
local function plainWeapon(id)
	if (string.len(id) > 1 and string.sub(id, -1) == "o" and opticMount(string.sub(id, 1, -2)) ~= nil) then
		return string.sub(id, 1, -2)
	end
	return id
end

-- W3: may the panel offer `item` (an option of a slot, a weapon of a role) to squad `base`?
-- `legacy` - to nobody any more; `import` - only to the squads with `imports` in WTO.SQUADS (the PMC, decision of
-- the user, 2026-11-15). What a unit already has stays visible anyway: the callers check that themselves.
local function offered(item, base)
	if (item.legacy) then return false end
	if (item.squad) then return item.squad == base end
	if (item.import) then
		local squad = WTO.SQUADS[base]
		return (squad ~= nil and squad.imports == true)
	end
	return true
end

-- What the engine knows about squad `base`, remembered: its men, their gun mounts, its specialty.
WTO.infos = WTO.infos or {}
local function baseInfo(base)
	if (WTO.infos[base] == nil) then
		WTO.infos[base] = (wto.squadInfo and wto.squadInfo(base)) or false
	end
	return WTO.infos[base] or nil
end

-- The assault rifle the riflemen of squad `base` carry by the tables, or nil if the squad has none.
function WTO.baseRifle(base)
	local info = baseInfo(base)
	if (info == nil) then return nil end
	for _, member in ipairs(info.members) do
		for _, mount in ipairs(member.mounts) do
			if (isRifle(mount)) then return mount end
		end
	end
	return nil
end

-- Specialty of squad `base` by the tables: 0 none, 1 engineer, 2 bomber, 3 crew.
function WTO.baseSpecialty(base)
	local info = baseInfo(base)
	return (info and info.specialty) or 0
end

-- number of men in squad `base`
local function baseSize(base)
	local info = baseInfo(base)
	return (info and table.getn(info.members)) or 0
end

-- Штатные специалисты уже оплачены в составе отряда. Берём их места
-- из squads.xml, чтобы тег старого комплекта заменял бойца на том же месте.
local function stockFighters(base)
	local info, squad = baseInfo(base), WTO.SQUADS[base]
	if not info or not squad or squad.fixed or not squad.family then return {}, {} end
	if not info.stock then
		local prefix = "wto_" .. squad.family .. "_"
		info.stock, info.included = {}, {}
		for place, man in ipairs(info.members) do
			if man.name and string.sub(man.name, 1, string.len(prefix)) == prefix then
				local role, weapon = weaponById(string.sub(man.name, string.len(prefix) + 1))
				if role then
					info.stock[place] = { place = place, role = role.id, weapon = weapon.id }
					info.included[role.id] = (info.included[role.id] or 0) + 1
				end
			end
		end
	end
	return info.stock, info.included
end

-- Snipers of a squad with the field `snipers`: { [place] = weapon id } as in the tables, e.g. { "m24", "m99" }.
local function sniperDefaults(base)
	local defaults = {}
	local squad = WTO.SQUADS[base]
	local info = baseInfo(base)
	if (squad == nil or squad.snipers == nil or info == nil) then return defaults end
	local prefix = squad.snipers
	for place, member in ipairs(info.members) do
		if squad.stockSniper then
			if member.name == squad.stockSniper then defaults[place] = squad.stockGun or "m99" end
		elseif (string.sub(member.name, 1, string.len(prefix)) == prefix) then
			local id = string.sub(member.name, string.len(prefix) + 1)
			if (listById(roleById("sn").weapons, id) ~= nil) then defaults[place] = id end
		end
	end
	return defaults
end

-- id of the special equipment a squad has by the tables
local function baseSpecial(base)
	local squad = WTO.SQUADS[base]                                          -- W3: `special` of WTO.SQUADS (SEAL)
	if (squad ~= nil and squad.special ~= nil) then return squad.special end
	local spec = WTO.baseSpecialty(base)
	for _, option in ipairs(slotByFlag("special").options) do
		if (option.spec == spec and option.mines == nil and option.heal == nil) then return option.id end
	end
	return "none"
end

-- is the slot applicable to squad `base`?
local function slotApplies(slot, base, state)
	if (slot.sight and state and state.rifle == "inf_mp5a2") then return false end
	if (slot.rifle or slot.sight) then return WTO.baseRifle(base) ~= nil end
	if (slot.special) then return WTO.baseSpecialty(base) ~= 3 end        -- not for crews
	return true
end

-- the option a squad has without upgrades
local function defaultOption(slot, base)
	if (slot.rifle) then return optionById(slot, WTO.baseRifle(base)) end
	if (slot.special) then return optionById(slot, baseSpecial(base)) end
	return slot.options[1]
end

-- price of an option for squad `base`: counted from the price of the default, never below zero
local function optionCost(slot, option, base)
	return math.max(0, (option.cost or 0) - (defaultOption(slot, base).cost or 0))
end

-------------------------------------------------------------------------
-- prototype name <-> state
--
-- state.vest, .armor, .optics, .special, .rifle - ids of the options of the slots;
-- state.comp[role id] - list of weapon ids, one per fighter of that role.
-------------------------------------------------------------------------

-- splits "base__tag__tag" into the base name and the list of tags
local function splitName(sysname)
	local tags = {}
	local base = sysname
	local at = string.find(sysname, "__", 1, true)
	if (at ~= nil) then
		base = string.sub(sysname, 1, at - 1)
		local rest = string.sub(sysname, at + 2)
		while (true) do
			local s = string.find(rest, "__", 1, true)
			if (s == nil) then table.insert(tags, rest) break end
			table.insert(tags, string.sub(rest, 1, s - 1))
			rest = string.sub(rest, s + 2)
		end
	end
	return base, tags
end

local function emptyComp()
	local comp = {}
	for _, role in ipairs(WTO.ROLES) do comp[role.id] = {} end
	return comp
end

local function copyState(state)
	local copy = {}
	for key, value in pairs(state) do copy[key] = value end
	copy.comp = emptyComp()
	for _, role in ipairs(WTO.ROLES) do
		for i, weapon in ipairs(state.comp[role.id]) do copy.comp[role.id][i] = weapon end
	end
	if (state.snw ~= nil) then
		copy.snw = {}
		for place, weapon in pairs(state.snw) do copy.snw[place] = weapon end
	end
	return copy
end

-- number of support fighters in a state
local function compCount(state)
	local n = 0
	for _, role in ipairs(WTO.ROLES) do n = n + table.getn(state.comp[role.id]) end
	return n
end

-- The state is read back from the tags: ammunition tells the vest, health the armor, vision the optics,
-- b the special equipment, a pair r/t the rifle and its sight, pairs m/t the support fighters. Speed, price and the
-- C-4 mount are derived and rebuilt by buildName. Other tags are kept as they are.
function WTO.parseName(sysname)
	local base, tags = splitName(sysname)
	local state = { vest = "std", armor = "std", optics = "std", sight = "mech", rifle = WTO.baseRifle(base), special = baseSpecial(base), comp = emptyComp() }
	local other = {}
	local fighters = {}             -- { place, role id, weapon id }
	local stock = stockFighters(base)
	local replaced = {}
	local squad = WTO.SQUADS[base]
	if (squad ~= nil and squad.aux ~= nil) then state.aux = squad.aux end
	if (squad ~= nil and squad.snipers ~= nil) then state.snw = sniperDefaults(base) end
	local skip = false
	local health = nil                  -- value of the tag h
	for index, tag in ipairs(tags) do
		local kind = string.sub(tag, 1, 1)
		local rest = string.sub(tag, 2)
		local value = tonumber(rest)
		local nextTag = tags[index + 1]
		local nextIsTarget = (nextTag ~= nil and string.sub(nextTag, 1, 1) == "t")
		if (skip) then
			skip = false           -- the second tag of a pair, already used
		elseif (tag == "ou1") then
			-- Версия правил покупки, при сбросе до штатного состава не нужна.
		elseif (kind == "r" and nextIsTarget and squad ~= nil and squad.aux ~= nil and rest == listById(WTO.AUX, squad.aux).mount
		        and auxByMount(string.sub(nextTag, 2)) ~= nil) then
			state.aux = auxByMount(string.sub(nextTag, 2)).id
			skip = true
		elseif (kind == "k" and state.rifle == "inf_mp5a2" and string.find(rest, "^%d+_ammo_9mm$")) then
			-- Запас MP5A2 зависит от разгрузки и пересчитывается при смене оружия.
		elseif (kind == "k" and squad ~= nil and squad.aux ~= nil) then
			-- ammunition of the auxiliary weapon, derived
		elseif (kind == "r" and nextIsTarget and string.sub(nextTag, 2) == "wto_" .. rest .. "_opt" and opticMountKnown(rest)) then
			skip = true            -- W3: optics of a machine gunner of the tables, derived from the sight
		elseif (kind == "r" and nextIsTarget and isRifle(rest) and isRifle(rifleOfMount(string.sub(nextTag, 2)))) then
			local target = string.sub(nextTag, 2)
			state.rifle = rifleOfMount(target)
			if (state.rifle ~= target) then state.sight = "optic" end
			skip = true
		elseif (kind == "m" and value ~= nil and nextIsTarget and squad ~= nil and squad.snipers ~= nil and state.snw[value] ~= nil
		        and string.sub(nextTag, 2, string.len(squad.snipers) + 1) == squad.snipers
		        and (not squad.stockSniper or nextTag == "t" .. squad.snipers .. "colt723")
		        and listById(roleById("sn").weapons, string.sub(nextTag, string.len(squad.snipers) + 2)) ~= nil) then
			-- the rifle of a sniper
			state.snw[value] = string.sub(nextTag, string.len(squad.snipers) + 2)
			skip = true
		elseif (kind == "m" and value ~= nil and nextIsTarget) then
			replaced[value] = true
			local human = string.sub(nextTag, 2)
			local role, weapon
			if (squad ~= nil and squad.family ~= nil) then
				local prefix = "wto_" .. squad.family .. "_"
				if (string.sub(human, 1, string.len(prefix)) == prefix) then
					role, weapon = weaponById(plainWeapon(string.sub(human, string.len(prefix) + 1)))   -- W3: "<id>o"
				end
			end
			if (role ~= nil) then
				table.insert(fighters, { place = value, role = role.id, weapon = weapon.id })
			else
				table.insert(other, tag)
				table.insert(other, nextTag)
			end
			skip = true
		elseif (kind == "g" and rest == "inf_c4") then
			-- W6 B-18: legacy mission11a squads have the item tag without b1.
			if (squad and squad.special == "none") then state.special = "c4" end
		elseif (kind == "b" and value ~= nil) then
			-- the first option with this specialty; the demining kit is told by its tag e
			local found = false
			for _, option in ipairs(slotByFlag("special").options) do
				if (not(found) and option.spec == value and option.mines == nil and option.heal == nil) then state.special = option.id found = true end
			end
		elseif (kind == "e" and value ~= nil) then
			state.special = "mines"
		elseif (kind == "x" and value ~= nil) then
			-- the medkit: the option with this speed of healing (comes after b0)
			for _, option in ipairs(slotByFlag("special").options) do
				if (option.heal == value) then state.special = option.id end
			end
		elseif (kind == "u" and value ~= nil) then
			-- unit type, comes with the demining kit
		elseif (kind == "a" and value ~= nil) then
			if (value > 100) then state.vest = "heavy" elseif (value < 100) then state.vest = "light" end
		elseif (kind == "h" and value ~= nil) then
			health = value                  -- the armor is told after the loop: the medkit adds to it
		elseif (kind == "s" and value ~= nil) then
			if (value > 100) then state.optics = "better" end
		elseif ((kind == "v" or kind == "c") and value ~= nil) then
			-- derived
		else
			table.insert(other, tag)
		end
	end
	-- the armor from h: the health of the special equipment (the medkit, +10%) taken out first, as buildName counts
	-- it (not for the option the squad has by the tables)
	if (health ~= nil) then
		local option = optionById(slotByFlag("special"), state.special)
		if (option ~= nil and option.health ~= nil and state.special ~= baseSpecial(base)) then health = health * 100 / option.health end
		if (health > 102) then state.armor = "heavy" elseif (health < 98) then state.armor = "light" end
	end
	-- fighters stand on the last places of the squad, the first of them on the very last one
	for place, fighter in pairs(stock) do
		if not replaced[place] then table.insert(fighters, fighter) end
	end
	table.sort(fighters, function(a, b) return a.place > b.place end)
	for _, fighter in ipairs(fighters) do
		-- Раньше в двух местах gl могли стоять ММ-1 и SMAW в любом порядке.
		if fighter.role == "gr" and state.comp.gl[1] then state.glFirst = true end
		table.insert(state.comp[fighter.role], fighter.weapon)
	end
	return base, state, other
end

-- ОУ считаются по отличиям от штатного состава, независимо от цены в КО.
function WTO.upgradeLimit(base, experience)
	local info = baseInfo(base)
	local thresholds = (info and info.thresholds) or {0, 50, 200, 600, 1200, 2000}
	for i = 6, 2, -1 do
		if (experience or 0) >= thresholds[i] then return i end
	end
	return 1
end

function WTO.upgradeUsed(base, state)
	local used = 0
	for _, slot in ipairs(WTO.SLOTS) do
		if slotApplies(slot, base, state) and state[slot.id] ~= defaultOption(slot, base).id then
			used = used + 1
		end
	end
	local _, stock = WTO.parseName(base)
	for _, role in ipairs(WTO.ROLES) do
		for i, id in ipairs(state.comp[role.id]) do
			local original = stock.comp[role.id][i]
			if not original then used = used + 1 end
			if id ~= (original or role.weapons[1].id) then used = used + 1 end
		end
	end
	if state.aux ~= stock.aux then used = used + 1 end
	for place, id in pairs(state.snw or {}) do
		if id ~= stock.snw[place] then used = used + 1 end
	end
	return used
end

local function fitsSquad(base, state, limit)
	return (state.vest == "std" or state.armor == "std")
		and (state.optics == "std" or state.sight == "mech")
		and WTO.upgradeUsed(base, state) <= limit
end

-- price of everything chosen in a state
function WTO.priceOf(base, state)
	local price = 0
	for _, slot in ipairs(WTO.SLOTS) do
		if (slotApplies(slot, base, state)) then
			price = price + optionCost(slot, optionById(slot, state[slot.id]), base)
		end
	end
	local _, included = stockFighters(base)
	for _, role in ipairs(WTO.ROLES) do
		for k, id in ipairs(state.comp[role.id]) do
			local _, weapon = weaponById(id)
			if k > (included[role.id] or 0) then price = price + role.cost end
			price = price + ((weapon and weapon.cost) or 0)
		end
	end
	local squad = WTO.SQUADS[base]
	if (squad ~= nil and squad.aux ~= nil and state.aux ~= nil) then
		price = price + math.max(0, listById(WTO.AUX, state.aux).cost - listById(WTO.AUX, squad.aux).cost)
	end
	-- rifles of the snipers: the rifles chosen against the rifles of the tables, together and never below
	-- zero (two snipers swapping their rifles pay nothing)
	if (squad ~= nil and squad.snipers ~= nil and state.snw ~= nil) then
		local weapons = roleById("sn").weapons
		local chosen, default = 0, 0
		for place, id in pairs(sniperDefaults(base)) do
			if squad.stockSniper then
				if state.snw[place] == "colt723" then chosen = chosen + listById(weapons, "colt723").cost end
			else
				default = default + listById(weapons, id).cost
				chosen = chosen + listById(weapons, state.snw[place] or id).cost
			end
		end
		price = price + math.max(0, chosen - default)
	end
	return price
end

-- Builds the canonical name. Order of the tags: h, v, a, s, c, b (with g), the rifle pair, the pairs
-- of the support fighters by place, then the tags not owned by the panel.
-- c<N> raises the price of the squad by the total price of its upgrades.
function WTO.buildName(base, state, other)
	local health, speed, ammo, vision = 100, 100, 100, 100
	local own = baseSpecial(base)
	for _, slot in ipairs(WTO.SLOTS) do
		if (slotApplies(slot, base, state)) then
			local option = optionById(slot, state[slot.id])
			-- the special equipment the squad has by the tables is in its numbers already: C-4 of the engineers
			-- (green berets, sappers), the demining kit of the SEAL (`special` of WTO.SQUADS, W3). Without this
			-- every upgrade of such a squad added __v95 (found by W3, 2026-11-26).
			if (slot.special and option.id == own) then option = {} end
			health = health * (option.health or 100) / 100
			speed = speed * (option.speed or 100) / 100
			ammo = ammo * (option.ammo or 100) / 100
			vision = vision * (option.vision or 100) / 100
		end
	end
	local name = base
	local function add(letter, value)
		value = math.floor(value + 0.5)
		if (value ~= 100) then name = name .. "__" .. letter .. value end
	end
	add("h", health)
	add("v", speed)
	add("a", ammo)
	add("s", vision)
	local price = WTO.priceOf(base, state)
	if (price > 0) then name = name .. "__c" .. price end

	local special = slotByFlag("special")
	if (slotApplies(special, base) and state.special ~= nil and state.special ~= baseSpecial(base)) then
		local option = optionById(special, state.special)
		name = name .. "__b" .. option.spec
		if (option.give ~= nil) then name = name .. "__g" .. option.give end
		if (option.mines ~= nil) then name = name .. "__e" .. option.mines .. "__u0" end
		if (option.heal ~= nil) then name = name .. "__x" .. option.heal end
	end

	local default = WTO.baseRifle(base)
	if (default ~= nil and state.rifle ~= nil) then
		local target = state.rifle
		if (state.sight == "optic" and target ~= "inf_mp5a2" and isRifle(target)) then target = "wto_" .. target .. "_opt" end
		if (target ~= default) then name = name .. "__r" .. default .. "__t" .. target end
		if (target == "inf_mp5a2") then
			-- Тег a меняет штатный патрон до замены, поэтому учитываем разгрузку и в k.
			name = name .. "__k" .. math.floor(191 * ammo / 100) .. "_ammo_9mm"
		end
	end
	-- support fighters: machine gunners first, on the last places of the squad
	local squad = WTO.SQUADS[base]
	-- the auxiliary weapon of every man: the mount is replaced, other ammunition is added
	if (squad ~= nil and squad.aux ~= nil and state.aux ~= nil and state.aux ~= squad.aux) then
		local from, to = listById(WTO.AUX, squad.aux), listById(WTO.AUX, state.aux)
		name = name .. "__r" .. from.mount .. "__t" .. to.mount
		if (to.ammo ~= from.ammo) then name = name .. "__k" .. to.count .. "_" .. to.ammo end
	end
	-- the rifles of the snipers, by place
	if (squad ~= nil and squad.snipers ~= nil and state.snw ~= nil) then
		local defaults = sniperDefaults(base)
		for place = 1, baseSize(base) do
			if (defaults[place] ~= nil and state.snw[place] ~= nil and state.snw[place] ~= defaults[place]) then
				name = name .. "__m" .. place .. "__t" .. squad.snipers .. state.snw[place]
			end
		end
	end
	if (squad ~= nil and squad.family ~= nil) then
		local list = {}
		for _, role in ipairs(WTO.ROLES) do
			local id = role.id
			if state.glFirst then
				if id == "gr" then id = "gl" elseif id == "gl" then id = "gr" end
			end
			for _, weapon in ipairs(state.comp[id]) do table.insert(list, weapon) end
		end
		local size = baseSize(base)
		local stock = stockFighters(base)
		local count = table.getn(list)
		for j = count, 1, -1 do                       -- ascending places
			local place = size - j + 1
			if (place >= 1 and (not stock[place] or stock[place].weapon ~= list[j])) then
				name = name .. "__m" .. place .. "__twto_" .. squad.family .. "_" .. list[j]
			end
		end
	end
	for _, tag in ipairs(other or {}) do name = name .. "__" .. tag end
	return name
end

-------------------------------------------------------------------------
-- vehicles: prototype name <-> state
--
-- state.variant - sysname of the variant (the base of the name); state.fire, .recon, .surv - ids of the
-- options of the equipment slots; state.utype - unit type of the pool (0 tank, 1 helicopter, 2 car).
-------------------------------------------------------------------------

local function round(x) return math.floor(x + 0.5) end

-- What the engine knows about vehicle variant `sysname` (wto.vehicleInfo): price, capacity... remembered.
WTO.vinfos = WTO.vinfos or {}
local function vehicleInfo(sysname, utype)
	if (sysname == nil) then return nil end
	if (WTO.vinfos[sysname] == nil) then
		WTO.vinfos[sysname] = (wto.vehicleInfo and wto.vehicleInfo(sysname, utype)) or false
	end
	return WTO.vinfos[sysname] or nil
end

local function variantCost(sysname, utype)
	local info = vehicleInfo(sysname, utype)
	return (info and info.cost) or 0
end

-- family, weapon and level (1..3) of a variant, or nil
function WTO.vehicleVariant(sysname)
	for _, family in ipairs(WTO.VEHICLE_FAMILIES) do
		for _, weapon in ipairs(family.weapons) do
			for level = 1, 3 do
				if (weapon.variants[level] == sysname) then return family, weapon, level end
			end
		end
	end
	return nil
end

-- the variant of `weapon` at `level`, or at the nearest level it has (lower levels first); and that level
local function variantAt(weapon, level)
	if (weapon.variants[level] ~= nil) then return weapon.variants[level], level end
	for k = level - 1, 1, -1 do if (weapon.variants[k] ~= nil) then return weapon.variants[k], k end end
	for k = level + 1, 3 do if (weapon.variants[k] ~= nil) then return weapon.variants[k], k end end
	return nil
end

-- title of level k of a family: its own (field levelTitles, e.g. "T-72M", "T-72МП") or base / Мк.1 / Мк.2
local function levelTitle(family, k)
	return (family.levelTitles and family.levelTitles[k]) or WTO.VEHICLE_LEVELS[k]
end

-- the highest level any weapon of the family has
local function familyMaxLevel(family)
	local max = 1
	for _, weapon in ipairs(family.weapons) do
		for k = 1, 3 do if (weapon.variants[k] ~= nil and k > max) then max = k end end
	end
	return max
end

-- does any weapon of the family have more than one level?
local function familyHasLevels(family)
	for _, weapon in ipairs(family.weapons) do
		local n = 0
		for k = 1, 3 do if (weapon.variants[k] ~= nil) then n = n + 1 end end
		if (n > 1) then return true end
	end
	return false
end

-- percent tags of an equipment state (100 = unchanged): h modules, v speed, s vision, d detection,
-- p scattering of the guns, f periods of the guns
local VEHICLE_TAGS = { "h", "v", "s", "d", "p", "f" }
-- Старые сохранения кодируют оборудование только значениями характеристик.
-- Применяем прежние множители исключительно для распознавания названия.
local legacyVehicleOptions = {
	none = {}, sight = { accuracy = 110 }, rammer = { rof = 110 },
	optics = { vision = 110 }, camo = { detect = 90 },
	vent = { accuracy = 105, rof = 105, vision = 105, detect = 95, speed = 105, health = 105 },
	turbo = { speed = 110 }, liner = { health = 110 }
}
local function vehicleTagValues(state, legacy, slots)
	local accuracy, rof, vision, detect, speed, health = 100, 100, 100, 100, 100, 100
	for _, slot in ipairs(slots or WTO.VEHICLE_SLOTS) do
		local o = optionById(slot, state[slot.id])
		if (legacy) then o = legacyVehicleOptions[o.id] or o end
		accuracy = accuracy * (o.accuracy or 100) / 100
		rof = rof * (o.rof or 100) / 100
		vision = vision * (o.vision or 100) / 100
		detect = detect * (o.detect or 100) / 100
		speed = speed * (o.speed or 100) / 100
		health = health * (o.health or 100) / 100
	end
	return { h = round(health), v = round(speed), s = round(vision), d = round(detect),
	         p = round(10000 / accuracy), f = round(10000 / rof) }
end

-- price of an equipment option: `pct` percent of the price of the variant, rounded to 10 command points,
-- at least 10
local function equipmentOptionPrice(option, variant, utype)
	if ((option.pct or 0) <= 0) then return 0 end
	return math.max(10, round(variantCost(variant, utype) * option.pct / 1000) * 10)
end

local function equipmentPrice(state)
	local price = 0
	for _, slot in ipairs(WTO.VEHICLE_SLOTS) do
		price = price + equipmentOptionPrice(optionById(slot, state[slot.id]), state.variant, state.utype)
	end
	return price
end

-- Price of a state: the price of the variant by the tables plus its equipment. The difference between
-- two states is what the player pays or gets back (selling is without a penalty).
function WTO.vehiclePrice(base, state)
	return variantCost(state.variant, state.utype) + equipmentPrice(state)
end

-- The equipment is read back by trying every combination of options and taking the one whose tags
-- h v s d p f are those of the name. The price tag c is derived; other tags are kept as they are.
function WTO.parseVehicleName(sysname, utype)
	local base, tags = splitName(sysname)
	local state = { variant = base, utype = utype, fire = "none", recon = "none", surv = "none" }
	local other, found, paid, conflict = {}, {}, 0, false
	for _, tag in ipairs(tags) do
		local kind = string.sub(tag, 1, 1)
		local value = tonumber(string.sub(tag, 2))
		local known = false
		for _, letter in ipairs(VEHICLE_TAGS) do
			if (letter == kind) then known = true end
		end
		if (value ~= nil and kind == "c") then
			paid = value
		elseif (value ~= nil and known) then
			found[kind] = value
		else
			table.insert(other, tag)
		end
	end
	local function matchEquipment(slots, legacy)
		for _, a in ipairs(slots[1].options) do
			for _, b in ipairs(slots[2].options) do
				for _, c in ipairs(slots[3].options) do
					local try = { fire = a.id, recon = b.id, surv = c.id }
					local values = vehicleTagValues(try, legacy, slots)
					local same = true
					for _, letter in ipairs(VEHICLE_TAGS) do
						if ((found[letter] or 100) ~= values[letter]) then same = false break end
					end
					if (same) then
						if slots == WTO.VEHICLE_SLOTS then
							state.fire, state.recon, state.surv = a.id, b.id, c.id
						else
							conflict = (a.id == "sight" and b.id == "optics")
								or (a.id == "rammer" and c.id == "vent")
								or (b.id == "camo" and (c.id == "turbo" or c.id == "liner"))
							state.fire = a.id == "sight" and a.id or b.id == "optics" and b.id or "none"
							state.recon = c.id == "vent" and c.id or a.id == "rammer" and a.id or "none"
							state.surv = (c.id == "turbo" or c.id == "liner") and c.id or b.id == "camo" and b.id or "none"
						end
						return true
					end
				end
			end
		end
		return false
	end
	local matched = matchEquipment(WTO.VEHICLE_SLOTS, false)
		or matchEquipment(previousVehicleSlots, false) or matchEquipment(previousVehicleSlots, true)
	if not(matched) then
		-- tags written by something else: kept, the panel shows the standard equipment
		for _, letter in ipairs(VEHICLE_TAGS) do
			if (found[letter] ~= nil) then table.insert(other, letter .. found[letter]) end
		end
	end
	return base, state, other, conflict, paid
end

function WTO.migrateVehicle(name, utype)
	if utype ~= 0 and utype ~= 1 and utype ~= 2 then return nil, 0 end
	local base, state, other, conflict, paid = WTO.parseVehicleName(name, utype)
	if not conflict or not vehicleInfo(base, utype) then return nil, 0 end
	return WTO.buildVehicleName(base, state, other), math.max(0, paid - equipmentPrice(state))
end

-- canonical name: <variant>__h__v__s__d__p__f__c, then the tags not owned by the panel
function WTO.buildVehicleName(base, state, other)
	local name = state.variant or base
	local values = vehicleTagValues(state)
	for _, letter in ipairs(VEHICLE_TAGS) do
		if (values[letter] ~= 100) then name = name .. "__" .. letter .. values[letter] end
	end
	local price = equipmentPrice(state)
	if (price > 0) then name = name .. "__c" .. price end
	for _, tag in ipairs(other or {}) do name = name .. "__" .. tag end
	return name
end

-- test helper (wto_cmd.txt "vehicleinfo"): a vehicle as the engine sees it
function WTO.logVehicle(sysname, utype)
	local info = wto.vehicleInfo and wto.vehicleInfo(sysname, utype)
	if (info == nil) then WTO.log("vehicleinfo " .. sysname .. ": nil") return end
	WTO.log("vehicleinfo " .. sysname .. ": cost " .. info.cost .. ", capacity " .. info.capacity .. ", speed " .. info.speed
		.. ", accel " .. info.accel .. ", speed2 " .. info.speed2 .. ", vision " .. info.vision .. ", detect " .. table.concat(info.detect, " "))
	for _, m in ipairs(info.modules) do WTO.log("  module " .. tostring(m.name) .. ": health " .. tostring(m.health)) end
	for _, g in ipairs(info.guns) do
		WTO.log("  mount " .. tostring(g.mount) .. ": gun " .. tostring(g.gun) .. ", scatter " .. tostring(g.scatter) .. " / " .. tostring(g.penalty)
			.. ", shot [" .. tostring(g.shot) .. "], burst [" .. tostring(g.burst) .. "]")
	end
end

-- test helper (wto_cmd.txt "vnamecheck"): every combination of the equipment on a variant of every unit
-- type is built, read back and the full upgrade is offered to the engine
function WTO.vehicleNameCheck()
	for _, item in ipairs({ { "car_hummer_pulemet_arm2", 2 }, { "tank_abrams_muss", 0 }, { "vertolet_apache_nurs", 1 } }) do
		local variant, utype = item[1], item[2]
		local count, bad = 0, 0
		for _, a in ipairs(WTO.VEHICLE_SLOTS[1].options) do
			for _, b in ipairs(WTO.VEHICLE_SLOTS[2].options) do
				for _, c in ipairs(WTO.VEHICLE_SLOTS[3].options) do
					local state = { variant = variant, utype = utype, fire = a.id, recon = b.id, surv = c.id }
					local name = WTO.buildVehicleName(variant, state, {})
					local _, back, other = WTO.parseVehicleName(name, utype)
					count = count + 1
					if (back.fire ~= a.id or back.recon ~= b.id or back.surv ~= c.id or table.getn(other) > 0
					    or WTO.buildVehicleName(variant, back, other) ~= name) then
						bad = bad + 1
						WTO.log("vnamecheck round trip failed: " .. name)
					end
				end
			end
		end
		local full = WTO.buildVehicleName(variant, { variant = variant, utype = utype, fire = "sight", recon = "vent", surv = "liner" }, {})
		WTO.log("vnamecheck " .. variant .. ": " .. count .. " combinations, " .. bad .. " failed; " .. full
			.. " price " .. WTO.vehiclePrice(variant, { variant = variant, utype = utype, fire = "sight", recon = "vent", surv = "liner" })
			.. ", accepted by the engine: " .. tostring(WTO.isPrototype(full, utype)))
		WTO.logVehicle(variant, utype)
		WTO.logVehicle(full, utype)
	end
end

-------------------------------------------------------------------------
-- panel
--
-- Widgets (tools\native\gen_panel.pl): background, title, total (red or green), tabs, apply, close,
-- WTO.ROWS rows on the left, description on the right, status line.
-- A row of the panel is a group header or an option. A text that changes colour is several widgets
-- on one place: wto_Opt / wto_OptG (white, gray), wto_Cost / wto_CostR / wto_CostG (gold, red, green).
-------------------------------------------------------------------------

local function unitTitle(unit)
	if (unit.callsign ~= nil and unit.callsign ~= "") then return "«" .. unit.callsign .. "»" end
	if (unit.crew ~= nil and unit.crew.callsign ~= nil) then return "«" .. unit.crew.callsign .. "»" end
	return unit.sysname
end

local function panelUnit()
	local p = WTO.panel
	local pool = wto.shopPool()
	return pool and pool[p.list] and pool[p.list][p.index]
end

local ROW_WIDGETS = { "wto_Sel", "wto_Buy", "wto_Hdr", "wto_Opt", "wto_OptG", "wto_Cost", "wto_CostR", "wto_CostG" }
local COMMON_WIDGETS = { "wto_Back", "wto_DescBack", "wto_Title", "wto_TotalR", "wto_TotalG",
                         "wto_Apply", "wto_Close", "wto_Info" }

-- the font of the panel: width of a character by its code (generated file)
pcall(dofile, (SCRIPTS_PATH or "") .. "wto_font.lua")

-- splits UTF-8 text into lines not wider than `width` pixels, at spaces
local function wrapText(text, width)
	local widths = WTO.FONT_WIDTH or {}
	local lines, line, lineW, word, wordW = {}, "", 0, "", 0
	local spaceW = widths[32] or 4
	local function flush()
		if (word == "") then return end
		if (line ~= "" and lineW + spaceW + wordW > width) then
			table.insert(lines, line)
			line, lineW = "", 0
		end
		if (line == "") then line, lineW = word, wordW else line, lineW = line .. " " .. word, lineW + spaceW + wordW end
		word, wordW = "", 0
	end
	local i, n = 1, string.len(text)
	while (i <= n) do
		local b = string.byte(text, i)
		local len, code = 1, b
		if (b >= 240) then len, code = 4, math.mod(b, 8)
		elseif (b >= 224) then len, code = 3, math.mod(b, 16)
		elseif (b >= 192) then len, code = 2, math.mod(b, 32) end
		for k = 1, len - 1 do code = code * 64 + math.mod(string.byte(text, i + k) or 128, 64) end
		if (code == 10) then
			flush()
			table.insert(lines, line)
			line, lineW = "", 0
		elseif (code == 32) then
			flush()
		else
			word = word .. string.sub(text, i, i + len - 1)
			wordW = wordW + (widths[code] or 9)
		end
		i = i + len
	end
	flush()
	if (line ~= "") then table.insert(lines, line) end
	return lines
end

-- puts a text into the line widgets <name>1..<count>; unused lines are hidden (never set to "")
local function showLines(name, count, text, width)
	local lines = wrapText(text or "", width)
	for k = 1, count do
		local has = (lines[k] ~= nil and lines[k] ~= "")
		wto.uiShow(name .. k, has)
		if (has) then wto.uiText(name .. k, lines[k]) end
	end
end

local function showDescription(title, text)
	showLines("wto_DescTitle", WTO.TITLE_LINES, title, WTO.DESC_WIDTH)
	showLines("wto_Desc", WTO.DESC_LINES, text, WTO.DESC_WIDTH)
end

local function showPanelWidgets(visible)
	for k = 1, WTO.TITLE_LINES do wto.uiShow("wto_DescTitle" .. k, visible) end
	for k = 1, WTO.DESC_LINES do wto.uiShow("wto_Desc" .. k, visible) end
	for _, name in ipairs(COMMON_WIDGETS) do wto.uiShow(name, visible) end
	for k = 1, table.getn(WTO.TABS) do wto.uiShow("wto_Tab" .. k, visible) end
	for i = 1, WTO.ROWS do
		for _, name in ipairs(ROW_WIDGETS) do wto.uiShow(name .. i, visible) end
	end
end

-- Buttons of the reinforcement screen in a battle that change the working copy under the panel (switching
-- the zone returns the battle group to the garrison). The game shows them only when there is more than one
-- zone, so the panel hides them and puts back only those that were shown.
local ZONE_BUTTONS = { "ZoneSwitchLeft", "ZoneSwitchRight" }

local function hideZoneButtons()
	local p = WTO.panel
	p.hiddenZone = p.hiddenZone or {}             -- emptied only by WTO.panelClose
	if (wto.uiVisible == nil) then return end
	for _, name in ipairs(ZONE_BUTTONS) do
		if (wto.uiVisible(name)) then
			wto.uiShow(name, false)
			table.insert(p.hiddenZone, name)
		end
	end
end

function WTO.panelClose()
	local p = WTO.panel
	p.open = false
	if (wto.uiWheel ~= nil) then wto.uiWheel(false) end
	showPanelWidgets(false)
	for _, name in ipairs(SHOP_LISTS) do wto.uiShow(name, true) end
	for _, name in ipairs(p.hiddenZone or {}) do wto.uiShow(name, true) end
	p.hiddenZone = {}
end

-- " Цена варианта: N КО." for the description of a composition row
local function variantNote(variant, utype)
	return " Цена варианта по таблицам игры: " .. variantCost(variant, utype) .. " КО."
end

-- Rows of a vehicle: one section, no tabs (decision of the user, 2026-11-12). Composition: the weapon
-- and the level of the variant; equipment: three slots. Variants that cannot take the passengers the
-- vehicle carries now are inactive.
local function vehicleRows(unit)
	local p = WTO.panel
	local state = p.state
	local utype = unit.type
	local rows = {}
	local passengers = (unit.passengers ~= nil and table.getn(unit.passengers)) or 0
	local family, weapon, level = WTO.vehicleVariant(state.variant)

	-- too many passengers for `variant`? returns the capacity when so
	local function noRoom(variant)
		local info = vehicleInfo(variant, utype)
		if (info ~= nil and info.capacity ~= nil and passengers > info.capacity) then return info.capacity end
		return nil
	end

	if (family ~= nil and table.getn(family.weapons) > 1) then
		table.insert(rows, { header = "Комплектация: вооружение" })
		for _, w in ipairs(family.weapons) do
			local target, at = variantAt(w, level)
			local room = noRoom(target)
			local desc = w.desc .. variantNote(target, utype)
			if (at ~= level) then desc = desc .. " Есть только в модификации «" .. levelTitle(family, at) .. "»." end
			if (room ~= nil) then desc = desc .. " В машине " .. passengers .. " чел. десанта, а этот вариант берёт " .. room .. "." end
			table.insert(rows, {
				text = w.title,
				title = "Вооружение: " .. w.title,
				desc = desc,
				chosen = (w == weapon),
				disabled = (room ~= nil),
				note = (room ~= nil) and "десант не войдёт" or nil,
				select = function(st) st.variant = target end,
			})
		end
	end

	if (family ~= nil and familyHasLevels(family)) then
		table.insert(rows, { header = "Комплектация: модификация" })
		for k = 1, familyMaxLevel(family) do
			local target = weapon.variants[k]
			local title = levelTitle(family, k)
			local room = (target ~= nil) and noRoom(target) or nil
			local desc = family.levels[k] or ""
			if (target == nil) then
				desc = desc .. " Для варианта «" .. weapon.title .. "» этой модификации нет."
			else
				desc = desc .. variantNote(target, utype)
			end
			table.insert(rows, {
				text = title,
				title = "Модификация: " .. title,
				desc = desc,
				chosen = (k == level),
				disabled = (target == nil) or (room ~= nil),
				note = (target == nil) and "нет варианта" or ((room ~= nil) and "десант не войдёт" or nil),
				select = function(st) st.variant = target end,
			})
		end
	end

	for _, slot in ipairs(WTO.VEHICLE_SLOTS) do
		local slotId = slot.id          -- own copies for the closures: Lua 5.0 shares loop variables
		local chosen = optionById(slot, state[slot.id])
		table.insert(rows, { header = slot.title })
		for _, option in ipairs(slot.options) do
			local id = option.id
			local desc = option.desc
			if ((option.pct or 0) > 0) then
				desc = desc .. " Цена — " .. option.pct .. "% цены машины: " .. equipmentOptionPrice(option, state.variant, utype) .. " КО."
			end
			table.insert(rows, {
				text = option.title,
				title = "Оборудование: " .. option.title,
				desc = desc,
				chosen = (option == chosen),
				select = function(st) st[slotId] = id end,
			})
		end
	end
	return rows
end

-- Rows of the current tab. A header: { header = text }. An option:
-- { text, desc, chosen, disabled, note, select = function(state) }; `select` changes the given state.
local function panelRows(unit)
	local p = WTO.panel
	local rows = {}
	if (p.vehicle) then return vehicleRows(unit) end
	local base, state = p.base, p.state
	local applied = p.applied or state       -- what the unit has now: weapons no longer offered stay visible
	local tab = WTO.TABS[p.tab]

	-- slots with a fixed list of options
	for _, slot in ipairs(WTO.SLOTS) do
		if (slot.tab == tab and slotApplies(slot, base, state)) then
			local slotId = slot.id          -- own copies for the closures: Lua 5.0 shares loop variables
			local chosen = optionById(slot, state[slot.id])
			local pair = ({vest="armor", armor="vest", optics="sight", sight="optics"})[slotId]
			local second = slotId == "armor" or slotId == "sight"
			local group = (slotId == "vest" and "Экипировка") or (slotId == "optics" and "Оптика") or slot.title
			if not second then table.insert(rows, { header = group }) end
			for index, option in ipairs(slot.options) do
				local id = option.id
				-- engineers by the tables (sappers) already see mines farther than the demining kit;
				-- W3: an imported rifle only for the PMC, or while the unit has it; the kit the squad has by
				-- the tables (SEAL, `special` of WTO.SQUADS) stays in the list
				if (not (second and index == 1) and (option.mines == nil or WTO.baseSpecialty(base) ~= 1 or option == chosen or id == baseSpecial(base))
				    and (offered(option, base) or option.id == applied[slotId] or option == chosen)) then
					local label = option.title
					if pair and index == 1 then label = "Штатное"
					elseif slotId == "vest" or slotId == "armor" then label = label .. (slotId == "vest" and " разгрузка" or " броня")
					elseif slotId == "optics" then label = "Средства наблюдения"
					elseif slotId == "sight" then label = "Оптические прицелы" end
					table.insert(rows, {
						text = label,
						title = label,
						desc = (pair and index == 1) and "Без дополнительного оснащения этой категории." or option.desc,
						chosen = option == chosen and (not pair or index ~= 1 or state[pair] == (pair == "sight" and "mech" or "std")),
						select = function(st)
							if pair then st[pair] = pair == "sight" and "mech" or "std" end
							st[slotId] = id
							if (id == "inf_mp5a2") then st.sight = "mech" end
						end,
					})
				end
			end
		end
	end

	local squad = WTO.SQUADS[base]

	if (tab == "weapons" and squad ~= nil and squad.snipers ~= nil and state.snw ~= nil) then
		local defaults = sniperDefaults(base)
		local count = 0
		for _ in pairs(defaults) do count = count + 1 end
		local k = 0
		for place = 1, baseSize(base) do
			if (defaults[place] ~= nil) then
				k = k + 1
				local where = place                 -- own copy for the closures
				local group = "Специальное оружие: снайпер" .. ((count > 1) and (" " .. k) or "")
				table.insert(rows, { header = group })
				for _, weapon in ipairs(roleById("sn").weapons) do
					local id = weapon.id
					-- W3: trophy and imported rifles only for the PMC, or while this sniper has one (user, 2026-11-15)
					if (not squad.stockSniper or id == "colt723" or id == defaults[place]) and
					   (offered(weapon, base) or id == defaults[place] or (applied.snw ~= nil and applied.snw[place] == id)) then
						table.insert(rows, {
							text = weapon.title,
							title = group .. ": " .. weapon.title,
							desc = (weapon.desc or "") .. ((id == defaults[place]) and "\nШтатная винтовка." or ""),
							chosen = (state.snw[place] == id),
							select = function(st) st.snw[where] = id end,
						})
					end
				end
			end
		end
	end
	if (tab == "weapons" and squad ~= nil and squad.aux ~= nil) then
		table.insert(rows, { header = "Вспомогательное оружие бойцов" })
		for _, weapon in ipairs(WTO.AUX) do
			local id = weapon.id
			table.insert(rows, {
				text = weapon.title, title = "Вспомогательное оружие: " .. weapon.title, desc = weapon.desc .. "\nВыдаётся обоим бойцам.",
				chosen = (state.aux == id),
				select = function(st) st.aux = id end,
			})
		end
	end

	local editableRoles = squad and not squad.fixed
	local size = baseSize(base)

	-- composition: how many fighters of every role
	if (editableRoles and tab == "composition") then
		local _, included = stockFighters(base)
		for _, role in ipairs(WTO.ROLES) do
			local roleId = role.id
			local firstWeapon = role.weapons[1].id
			local offered = squad.caps[role.id] or 0
			-- fighters bought before the role was closed for this squad can be removed, not added
			local cap = math.max(offered, table.getn(applied.comp[role.id]))
			local have = table.getn(state.comp[role.id])
			local others = compCount(state) - have
			if (cap > 0) then
				local minimum = math.min(included[role.id] or 0, table.getn(applied.comp[role.id]))
				local limits = minimum > 0 and " (штатно " .. minimum .. ")" or " (не больше " .. cap .. ")"
				table.insert(rows, { header = role.plural .. ((offered > 0) and limits or " (новые не выдаются)") })
				for n = minimum, cap do
					local count = n
					local tooMany = (others + n > size - 1)                  -- at least one rifleman stays
					table.insert(rows, {
						text = (n == 0) and "нет" or tostring(n),
						title = role.plural .. ": " .. ((n == 0) and "нет" or tostring(n)),
						desc = (minimum > 0 and "Штатный боец входит в цену отряда. " or "")
							.. role.title .. " заменяет одного стрелка отряда. Цена дополнительного бойца — " .. role.cost .. " КО. Оружие выбирается на вкладке «Оружие»."
							.. (tooMany and " В отряде должен остаться хотя бы один стрелок." or ""),
						chosen = (n == have),
						disabled = tooMany,
						note = tooMany and "нет места" or nil,
						select = function(st)
							local list = st.comp[roleId]
							while (table.getn(list) > count) do table.remove(list) end
							while (table.getn(list) < count) do
								local k = table.getn(list) + 1
								table.insert(list, (k > offered and applied.comp[roleId][k]) or firstWeapon)
							end
						end,
					})
				end
			end
		end
	end

	-- weapons: one group per place of every role, inactive while the place is empty
	if (editableRoles and tab == "weapons") then
		for _, role in ipairs(WTO.ROLES) do
			local roleId = role.id
			local cap = math.max(squad.caps[role.id] or 0, table.getn(applied.comp[role.id]))
			for k = 1, cap do
				local place = k
				local staffed = (state.comp[role.id][k] ~= nil)
				local group = "Специальное оружие: " .. role.title .. ((cap > 1) and (" " .. k) or "")
				table.insert(rows, { header = staffed and group or (group .. " — отряд не укомплектован") })
				for _, weapon in ipairs(role.weapons) do
					local id = weapon.id
					local closed = roleId == "gr" and place > (squad.caps.gr or 0)
					if ((not closed and offered(weapon, base)) or applied.comp[role.id][k] == id) then
						table.insert(rows, {
							text = weapon.title,
							title = group .. ": " .. weapon.title,
							desc = (weapon.desc or "") .. (staffed and "" or "\nДобавьте бойца на вкладке «Комплектация»."),
							chosen = (staffed and state.comp[role.id][k] == id),
							disabled = not(staffed),
							note = (not(staffed)) and "нет бойца" or nil,
							select = function(st) st.comp[roleId][place] = id end,
						})
					end
				end
			end
		end
	end
	if tab == "equipment" then
		table.insert(rows, {header = "Комплектация отряда"})
		table.insert(rows, {text = "Вернуть штатную", title = "Штатная комплектация",
			desc = "Снять улучшения и вернуть их стоимость после нажатия «Применить». Опыт сохранится.",
			chosen = WTO.buildName(base, state) == base,
			select = function(st)
				local _, stock = WTO.parseName(base)
				st.glFirst = nil
				for key, value in pairs(stock) do st[key] = value end
			end})
	end
	if unit then
		local limit = WTO.upgradeLimit(base, unit.exp)
		for _, row in ipairs(rows) do
			if row.select and not row.disabled and not row.chosen then
				local nextState = copyState(state)
				row.select(nextState)
				local used = WTO.upgradeUsed(base, nextState)
				row.desc = (row.desc or "") .. "\nОУ после выбора " .. used .. "/" .. limit
				if not fitsSquad(base, nextState, limit) then
					row.disabled, row.note = true, "нужно " .. used .. " ОУ"
					row.desc = "Недостаточно ОУ. Снимите другое улучшение.\n" .. row.desc
				end
			end
		end
	end
	return rows
end

-- test: the rows of tab `tabIndex` for a squad that has the prototype `sysname` (command "rows")
function WTO.debugRows(sysname, tabIndex)
	local p = WTO.panel
	local saved = { base = p.base, state = p.state, applied = p.applied, other = p.other, tab = p.tab, vehicle = p.vehicle }
	local base, state, other = WTO.parseName(sysname)
	p.base, p.applied, p.other, p.tab, p.vehicle = base, state, other, tabIndex, false
	p.state = copyState(state)
	local ok, rows = pcall(panelRows, nil)
	for key, value in pairs(saved) do p[key] = value end
	if not(ok) then return { "error: " .. tostring(rows) } end
	local lines = {}
	for _, row in ipairs(rows) do
		if (row.header ~= nil) then
			table.insert(lines, "== " .. row.header)
		else
			table.insert(lines, "   " .. row.text .. (row.chosen and " [chosen]" or "") .. (row.disabled and " [disabled]" or ""))
		end
	end
	return lines
end

-- The panel works with a squad (WTO.parseName, buildName, priceOf) or with a vehicle
-- (WTO.parseVehicleName, buildVehicleName, vehiclePrice); p.vehicle tells which.
local function modelPrice(state)
	local p = WTO.panel
	if (p.vehicle) then return WTO.vehiclePrice(p.base, state) end
	return WTO.priceOf(p.base, state)
end

local function modelName(state)
	local p = WTO.panel
	if (p.vehicle) then return WTO.buildVehicleName(p.base, state, p.other) end
	return WTO.buildName(p.base, state, p.other)
end

local function modelCopy(state)
	if not(WTO.panel.vehicle) then return copyState(state) end
	local copy = {}
	for key, value in pairs(state) do copy[key] = value end
	return copy
end

local function pendingChanged()
	local p = WTO.panel
	return modelName(p.state) ~= modelName(p.applied)
end

-- Продажа и карточка используют цену прототипа из сохранения. Каталог мог
-- измениться с прошлой покупки. У пехоты modelPrice учитывает только доплату.
local function choicePrice(state)
	local p = WTO.panel
	if (p.repriced and modelName(state) == modelName(p.applied)) then return p.paid end
	return modelPrice(state)
end

local function pendingPrice()
	return choicePrice(WTO.panel.state) - WTO.panel.paid
end

local function prototypePrice(name, utype)
	local info
	if (utype == 3) then info = wto.squadInfo(name)
	else info = wto.vehicleInfo(name, utype) end
	return info and info.cost
end

-- Как game.dll 100B6320: карточка включает экипаж и пассажиров первого уровня.
-- Продажу выполняет сам магазин, панель меняет КО только на разницу комплекта.
local function cardPrice(unit, cost)
	if (cost == nil) then return nil end
	if (unit.crew) then
		local crew = prototypePrice(unit.crew.sysname, unit.crew.type)
		if (crew == nil) then return nil end
		cost = cost + crew
	end
	for _, passenger in ipairs(unit.passengers or {}) do
		local value = prototypePrice(passenger.sysname, passenger.type)
		if (value == nil) then return nil end
		cost = cost + value
	end
	return cost
end

-- what choosing the row would add to (or take from) the price of the pending choice
local function rowDelta(row)
	local p = WTO.panel
	local try = modelCopy(p.state)
	row.select(try)
	return choicePrice(try) - choicePrice(p.state)
end

-- shows one of the three cost widgets of a row with the text, hides the other two
local function showCost(i, kind, text)
	wto.uiShow("wto_Cost" .. i, kind == "plain")
	wto.uiShow("wto_CostR" .. i, kind == "pay")
	wto.uiShow("wto_CostG" .. i, kind == "back")
	if (kind == "plain") then wto.uiText("wto_Cost" .. i, text) end
	if (kind == "pay") then wto.uiText("wto_CostR" .. i, text) end
	if (kind == "back") then wto.uiText("wto_CostG" .. i, text) end
end

-- W6: show committed configuration only, even when previewing another option.
-- Unknown tags are preserved on purchase but do not count as panel upgrades.
local function appliedMarker(p)
	if (p.vehicle) then
		local state = p.applied
		local family, weapon, level = WTO.vehicleVariant(state.variant)
		if ((level or 1) > 1 or (family and weapon ~= family.weapons[1])
		    or state.fire ~= "none" or state.recon ~= "none" or state.surv ~= "none") then
			return "[+] "
		end
	elseif (WTO.buildName(p.base, p.applied) ~= p.base) then
		return "[+] "
	end
	return ""
end

function WTO.panelRender()
	local p = WTO.panel
	local unit = panelUnit()
	if (unit == nil or p.base == nil) then WTO.panelClose() return end

	local points = wto.shopPoints()
	if (points == nil) then WTO.panelClose() return end
	local price = pendingPrice()
	local budget = ""
	if not p.vehicle then
		local limit = WTO.upgradeLimit(p.base, unit.exp)
		budget = "   Ур. " .. (limit - 1) .. "   ОУ " .. WTO.upgradeUsed(p.base, p.state) .. "/" .. limit
	end
	wto.uiText("wto_Title", appliedMarker(p) .. (p.vehicle and "Машина " or "Отряд ") .. unitTitle(unit) .. budget .. "    КО: " .. tostring(points))
	wto.uiShow("wto_TotalR", price > 0)
	wto.uiShow("wto_TotalG", price < 0)
	if (price > 0) then wto.uiText("wto_TotalR", "К оплате: " .. price .. " КО") end
	if (price < 0) then wto.uiText("wto_TotalG", "Возврат: " .. (-price) .. " КО") end
	-- a vehicle has one section, the tabs are for squads
	for k = 1, table.getn(WTO.TABS) do
		wto.uiShow("wto_Tab" .. k, not(p.vehicle))
		if not(p.vehicle) then wto.uiCheck("wto_Tab" .. k, k == p.tab) end
	end

	local rows = panelRows(unit)
	local total = table.getn(rows)
	if (p.scroll > total - WTO.ROWS) then p.scroll = math.max(0, total - WTO.ROWS) end
	p.rows = rows
	for i = 1, WTO.ROWS do
		local row = rows[p.scroll + i]
		local isHeader = (row ~= nil and row.header ~= nil)
		local isOption = (row ~= nil and row.header == nil)
		wto.uiShow("wto_Hdr" .. i, isHeader)
		wto.uiShow("wto_Buy" .. i, isOption)
		wto.uiShow("wto_Sel" .. i, isOption and row.chosen)
		wto.uiShow("wto_Opt" .. i, isOption and not(row.disabled))
		wto.uiShow("wto_OptG" .. i, isOption and (row.disabled or false))
		if (isHeader) then
			wto.uiText("wto_Hdr" .. i, row.header)
			showCost(i, "none")
		elseif (isOption) then
			wto.uiText(row.disabled and ("wto_OptG" .. i) or ("wto_Opt" .. i), row.text)
			wto.uiDisable("wto_Buy" .. i, row.disabled or false)      -- a chosen row stays clickable: shows its description
			if (row.chosen) then
				showCost(i, "plain", "выбрано")
			elseif (row.disabled) then
				showCost(i, "plain", row.note or "недоступно")
			else
				local delta = rowDelta(row)
				if (delta > 0) then
					showCost(i, "pay", "+" .. delta .. " КО")
				elseif (delta < 0) then
					showCost(i, "back", "-" .. (-delta) .. " КО")
				else
					showCost(i, "plain", "бесплатно")
				end
			end
		else
			showCost(i, "none")
		end
	end

	-- "apply" works only when something is changed and the points suffice
	wto.uiDisable("wto_Apply", not(pendingChanged()) or price > points)

	-- the right part: the option touched last, or a help text of the tab
	local tab = WTO.TABS[p.tab]
	local squadOfBase = WTO.SQUADS[p.base]
	if (p.desc ~= nil) then
		showDescription(p.desc.title, p.desc.text)
	elseif (p.vehicle) then
		showDescription("Улучшения техники", "Комплектация — вариант машины: вооружение и модификация (базовая, Мк.1, Мк.2). "
			.. "Смена стоит разницу цен вариантов по таблицам игры, за более дешёвый вариант очки возвращаются. "
			.. "Оборудование — в каждой группе один вариант, цена — доля цены машины. "
			.. "Продажа без штрафа. Экипаж и его опыт остаются.")
	elseif (tab == "composition" and (squadOfBase == nil or squadOfBase.fixed)) then
		showDescription("Комплектация", "Состав этого отряда постоянный. Ему можно менять экипировку и оружие.")
	elseif (tab == "composition") then
		showDescription("Комплектация", "Бойцы поддержки: пулемётчики, гранатомётчики, снайперы. Каждый заменяет одного стрелка. Их оружие выбирается на вкладке «Оружие».")
	elseif (tab == "weapons") then
		showDescription("Оружие", "Винтовка стрелков и оружие каждого бойца поддержки. Строки бойца, которого в отряде нет, неактивны.")
	elseif (tab == "modules") then
		showDescription("Модули", "Раздел в разработке.")
	else
		showDescription("Экипировка", "В каждой группе выбран один вариант. Нажмите «Выбрать» у нужного варианта, затем «Применить».")
	end

	-- status line
	if (price > 0 and price > points) then
		wto.uiText("wto_Info", "Не хватает командных очков: нужно " .. price .. ", есть " .. points .. ".")
	elseif (total == 0) then
		wto.uiText("wto_Info", "Для этого отряда здесь нет улучшений.")
	elseif (pendingChanged()) then
		wto.uiText("wto_Info", "Есть неприменённые изменения. «Применить» — купить, «Закрыть» — отменить.")
	else
		local cost = p.cardPrice and ("Цена: " .. p.cardPrice .. " КО. ") or ""
		wto.uiText("wto_Info", cost .. "Красным — доплата, зелёным — возврат." .. ((total > WTO.ROWS) and " Прокрутка колесом мыши." or ""))
	end
end

function WTO.panelOpen(listName, index)
	local p = WTO.panel
	p.open = true
	if (p.tab > table.getn(WTO.TABS)) then p.tab = 1 end
	if (wto.uiWheel ~= nil) then wto.uiWheel(true) end
	p.list = listName
	p.index = index
	p.scroll = 0
	p.desc = nil
	for _, name in ipairs(SHOP_LISTS) do wto.uiShow(name, false) end
	hideZoneButtons()
	showPanelWidgets(true)

	-- applied: what the unit has now; state: the pending choice, starts as a copy
	local unit = panelUnit()
	p.base = nil
	if (unit ~= nil) then
		local base, state, other
		p.vehicle = (unit.type ~= 3)
		if (p.vehicle) then
			base, state, other = WTO.parseVehicleName(unit.sysname, unit.type)
		else
			base, state, other = WTO.parseName(unit.sysname)
		end
		p.base = base
		if (base == nil) then WTO.panelClose() return end
		p.applied = state
		p.other = other
		p.state = modelCopy(state)
		p.original = unit.sysname
		p.callsign = unit.callsign
		local current = prototypePrice(unit.sysname, unit.type)
		p.cardPrice = cardPrice(unit, current)
		local stock = 0
		if (not p.vehicle) then stock = prototypePrice(base, unit.type) end
		local catalog = modelPrice(state)
		p.paid = (current and stock and current - stock) or catalog
		p.repriced = p.paid ~= catalog
	end
	WTO.panelRender()
end

-- a row button: choose the option; nothing is bought until "apply"
function WTO.panelSelect(i)
	local p = WTO.panel
	local row = p.rows and p.rows[p.scroll + i]
	if (row == nil or row.header ~= nil) then return end
	p.desc = { title = row.title, text = row.desc }
	if (row.chosen or row.disabled) then WTO.panelRender() return end
	row.select(p.state)
	WTO.panelRender()
end

-- "apply": the unit gets what is chosen, the difference of prices is charged or given back
function WTO.panelApply()
	local p = WTO.panel
	local unit = panelUnit()
	if (not p.open or unit == nil or p.base == nil or not(pendingChanged())) then return end
	if (unit.sysname ~= p.original or unit.callsign ~= p.callsign) then WTO.panelClose() return end
	if not p.vehicle and not fitsSquad(p.base, p.state, WTO.upgradeLimit(p.base, unit.exp)) then return end
	local price = pendingPrice()
	local points = wto.shopPoints()
	if (points == nil) then WTO.panelClose() return end
	if (price > 0 and points < price) then return end

	local newName = modelName(p.state)
	if not p.vehicle and newName ~= p.base then newName = newName .. "__ou1" end
	if (newName == unit.sysname) then return end
	if not(WTO.isPrototype(newName, unit.type)) then
		WTO.log("upgrade cancelled: the engine does not accept '" .. newName .. "'")
		return
	end
	-- Экипаж и пассажиры при замене прототипа остаются прежними.
	local before = prototypePrice(unit.sysname, unit.type)
	local after = prototypePrice(newName, unit.type)
	if (before == nil or after == nil or after - before ~= price) then
		WTO.log("upgrade price mismatch: " .. unit.sysname .. "=" .. tostring(before)
			.. " -> " .. newName .. "=" .. tostring(after) .. ", delta " .. price)
		wto.uiText("wto_Info", "Цена на карточке не совпала с расчётом. Изменения отменены, КО сохранены.")
		return
	end
	local ok, err = wto.shopSetPrototype(p.list, p.index, newName)
	if not(ok) then
		WTO.log("upgrade failed: " .. tostring(err))
		return
	end
	if (price ~= 0 and wto.shopPoints(-price) == nil) then
		local changed = panelUnit()
		local restored = changed and changed.sysname == newName and changed.callsign == p.callsign
			and wto.shopSetPrototype(p.list, p.index, p.original)
		WTO.log("upgrade payment failed: restored=" .. tostring(restored))
		if (restored) then wto.shopRefresh() end
		WTO.panelClose()
		return
	end
	p.cardPrice = cardPrice(unit, after)
	wto.shopRefresh()
	WTO.log("upgrade (" .. tostring(wto.shopKind and wto.shopKind()) .. " shop): " .. p.list .. "[" .. p.index .. "] '" .. tostring(unit.callsign) .. "' " .. p.original .. " -> " .. newName .. ", price " .. price)
	WTO.log("shop card expected=" .. tostring(p.cardPrice) .. ", points=" .. tostring(wto.shopPoints()))

	p.applied = modelCopy(p.state)
	p.original = newName
	p.paid = p.paid + price
	p.repriced = false
	WTO.panelRender()
end

function WTO.onShopShown()
	wto.uiButton("wto_Upgrade")
	wto.uiButton("wto_Apply")
	wto.uiButton("wto_Close")
	for k = 1, table.getn(WTO.TABS) do wto.uiButton("wto_Tab" .. k) end
	for i = 1, WTO.ROWS do wto.uiButton("wto_Buy" .. i) end
	WTO.panelClose()
	-- test helper: "panel <list> <index> <tab> <scroll>" in wto_cmd.txt opens the panel by itself
	local test = WTO.testPanel
	if (test ~= nil) then
		WTO.testPanel = nil
		WTO.panel.tab = test.tab
		WTO.panelOpen(test.list, test.index)
		WTO.panel.scroll = test.scroll
		WTO.panelRender()
	end
end

-- the shop screen is being closed ("Ok", "Cancel", the crew window): the panel closes with it, while its
-- widgets can still be found on the screen
function WTO.onShopHidden()
	if (WTO.panel.open) then WTO.panelClose() end
end

-- mouse wheel over the game window (wto.dll): scrolls the rows of the panel
function WTO.onWheel(up)
	local p = WTO.panel
	if not(p.open) then return end
	if (up) then p.scroll = math.max(0, p.scroll - 1) else p.scroll = p.scroll + 1 end
	WTO.panelRender()
end

function WTO.onClick(name)
	local p = WTO.panel
	if (name == "wto_Upgrade") then
		if (p.open) then WTO.panelClose() return end
		local listName, index = wto.shopSelected()
		if (listName == nil) then
			wto.shopConfirm("Сначала выделите свой отряд или машину в списке «Гарнизон» или «Боевая группа».")
			return
		end
		WTO.panelOpen(listName, index)
	elseif (name == "wto_Close") then
		WTO.panelClose()
	elseif (name == "wto_Apply") then
		WTO.panelApply()
	elseif (name == "wto_Up") then
		p.scroll = math.max(0, p.scroll - 3)
		WTO.panelRender()
	elseif (name == "wto_Down") then
		p.scroll = p.scroll + 3
		WTO.panelRender()
	elseif (string.sub(name, 1, 7) == "wto_Tab") then
		p.tab = tonumber(string.sub(name, 8)) or 1
		p.scroll = 0
		p.desc = nil
		WTO.panelRender()
	elseif (string.sub(name, 1, 7) == "wto_Buy") then
		WTO.panelSelect(tonumber(string.sub(name, 8)) or 0)
	end
end

function WTO.onConfirm(yes)
	-- the yes/no box is used only for messages
end

-------------------------------------------------------------------------
-- hooks on the callbacks of global_map.lua
--
-- global_map.lua defines its callbacks after this file is loaded and may be executed again,
-- so the callbacks are kept out of the globals table: assignments are caught by __newindex and
-- stored in WTO.original, reads go through __index and return a wrapper.
-------------------------------------------------------------------------

WTO.original = WTO.original or {}
WTO.before = {}
WTO.after = {}

local function safeCall(f, name, a, b)
	local ok, err = pcall(f, a, b)
	if not(ok) then WTO.log("error in hook " .. name .. ": " .. tostring(err)) end
end

-- W3: gives the squads of the mission reserve their default state (WTO.DEFAULTS). Only a squad with the plain
-- name of the tables is changed; a name the engine does not take leaves the squad as it is (logged).
function WTO.applyDefaults()
	if not(WTO.loadNative()) then return end
	local pool = wto.getPool()
	if (pool == nil or pool.reserve == nil) then return end
	for i, unit in ipairs(pool.reserve) do
		local d = WTO.DEFAULTS[unit.sysname]
		if (d ~= nil and unit.type == 3) then
			local base, state, other = WTO.parseName(unit.sysname)
			if (d.special ~= nil) then state.special = d.special end
			for roleId, list in pairs(d.comp or {}) do
				for k, weapon in ipairs(list) do state.comp[roleId][k] = weapon end
			end
			local name = WTO.buildName(base, state, other)
			if (name ~= unit.sysname) then
				local ok, err = WTO.setPrototype("reserve", i, name)
				if not(ok) then WTO.log("default state of " .. unit.sysname .. " not applied: " .. tostring(err)) end
			end
		end
	end
end

-- Вложенные отряды тоже принадлежат игроку. Индекс -1 обозначает экипаж.
local function visitArmy(pool, action)
	for _, list in ipairs({"garrison", "vanguard"}) do
		for i, unit in ipairs(pool[list] or {}) do
			action(list, i, unit, 0)
			if unit.crew then action(list, i, unit.crew, -1) end
			for j, passenger in ipairs(unit.passengers or {}) do action(list, i, passenger, j) end
		end
	end
end

local startKits = {
	us_pmc_team_01__v95__c160__b1__ginf_c4__m4__twto_pmc_m79 = true,
	us_pmc_team_01__v95__c130__b1__ginf_c4__rinf_m16__tinf_ak101__m4__twto_pmc_m60 = true
}

-- Старые покупки сбрасываются один раз, до копирования армии в магазин.
-- Сумма из сохранения может отличаться от текущего каталога.
function WTO.migrateArmy()
	if not (wto and wto.getPool and wto.setPrototype and wto.addCommandPoints) then return end
	local pool = wto.getPool()
	if not pool then return end
	visitArmy(pool, function(list, index, unit, sub)
		local name = unit.sysname
		if not string.find(name, "__", 1, true) then return end
		local target, refund
		if unit.type == 3 then
			-- Старая покупка HK у снайперов. Обычная штурмовая винтовка HK остаётся у стрелков.
			if string.find(name, "__ou1$") then
				local squad = WTO.SQUADS[splitName(name)]
				if not (squad and squad.snipers and string.find(name, "__rinf_hkmp5__tinf_hk41__", 1, true)) then return end
				target = string.gsub(name, "__rinf_hkmp5__tinf_hk41__k120_ammo_556", "__rinf_hkmp5__tinf_mp5a2")
				target = string.gsub(target, "__rinf_hkmp5__tinf_hk41__", "__rinf_hkmp5__tinf_mp5a2__")
			elseif not startKits[name] then
				local base, state, other = WTO.parseName(name)
				if not baseInfo(base) or WTO.buildName(base, state) == base and not string.find(name, "__c%d+") then return end
				local _, stock = WTO.parseName(base)
				target = WTO.buildName(base, stock, other)
			end
		else
			target = WTO.migrateVehicle(name, unit.type)
		end
		if not target or target == name then return end
		local before, after = prototypePrice(name, unit.type), prototypePrice(target, unit.type)
		if not before or not after or before < after then return end
		refund = before - after
		if not wto.setPrototype(list, index, target, sub) then return end
		if refund > 0 and not wto.addCommandPoints(refund) then
			wto.setPrototype(list, index, name, sub)
			return
		end
		WTO.log("balance migrate " .. name .. " -> " .. target .. " refund=" .. refund)
	end)
end

-- У этих поставок и у трофеев встречается одна и та же модель.
-- Метка своих бойцов переживает сохранение посреди операции.
local sharedModels = {
	missionN2 = {car_m817_gun=true},
	mission_airport = {car_m817_passenger=true, car_m817_tanker=true, car_hummer_40mm_arm2=true, car_hummer_stinger=true},
	mission_xxx = {car_m817_truck=true, car_m978_truck=true, tank_bradley_muss=true, tank_m113_arm2=true,
		tank_m113_m240_arm2=true, tank_m113_missile=true}
}
if SCRIPTS_PATH then dofile(SCRIPTS_PATH .. "wto_trophies.lua") end

local function markArmy(pool, entering)
	visitArmy(pool, function(list, i, unit, sub)
		if unit.type ~= 3 then return end
		local name = unit.sysname
		local stripped = string.gsub(name, "__own$", "")
		local target = entering and (stripped .. "__own") or stripped
		if target ~= name and wto.squadInfo(target) then wto.setPrototype(list, i, target, sub) end
	end)
end

-- Пустой «Урал» может попасть в гарнизон вместе с пересевшим экипажем,
-- даже если на карте для него указан reserve. Помечаем уже купленные машины
-- перед выездом, чтобы распознать их и после загрузки боевого сохранения.
local capturedTrucks = {car_ural=true, car_ural_cabin=true, car_ural_truck=true, car_ural_tanker=true}
local function markTrucks(pool)
	if not wto.recoverTrophy then return end
	visitArmy(pool, function(list, index, unit)
		if unit.type ~= 2 or not capturedTrucks[unit.sysname] then return end
		local name = unit.sysname .. "__paid"
		if vehicleInfo(name, 2) then wto.setPrototype(list, index, name) end
	end)
end

local function recoverTrucks(pool, mission)
	if not wto.recoverTrophy or not pool or not pool.garrison then return end
	local trophies = WTO.TROPHIES and WTO.TROPHIES[mission]
	local legacy = mission == nil
	if legacy then
		-- Старый итог «Пилигрима» узнаём по совместной выдаче охраны короля
		-- и полиции. До этой правки у машин ещё не было метки покупки.
		local guard, police = false, false
		for _, unit in ipairs(pool.reserve or {}) do
			if unit.sysname == "saudi_bodyguard_01" then guard = true end
			if unit.sysname == "saudi_police" then police = true end
		end
		if not guard or not police then return end
		trophies = {car_ural_truck=true}
	end
	if not trophies then return end
	-- Удаление машины сдвигает только карточки справа от неё.
	for i = table.getn(pool.garrison), 1, -1 do
		local u = pool.garrison[i]
		if u.type == 2 and capturedTrucks[u.sysname] and trophies[u.sysname]
			and (not legacy or (u.crew and u.crew.sysname == "us_btr_crew_01")) then
			local count, err = wto.recoverTrophy(i)
			WTO.log("balance recovered " .. u.sysname .. " returned=" .. tostring(count or err))
		end
	end
end

function WTO.returnCrews(mission)
	local trophies = WTO.TROPHIES and WTO.TROPHIES[mission]
	if not (trophies and wto.unloadTrophy) then return end
	local pool = wto.getPool()
	if not pool then return end
	local shared = sharedModels[mission]
	for i, vehicle in ipairs(pool.reserve or {}) do
		local base = splitName(vehicle.sysname)
		if vehicle.type ~= 3 and trophies[base] and (vehicle.crew or (vehicle.passengers or {})[1]) then
			local count, err = wto.unloadTrophy(i, shared and shared[base] or false)
			WTO.log("balance trophy " .. base .. " returned=" .. tostring(count or err))
		end
	end
	recoverTrucks(pool, mission)
	if shared then markArmy(wto.getPool(), false) end
end

function WTO.after.addMissionReserve(missionName)
	if isDisabledSideMission and isDisabledSideMission(missionName) then return end
	WTO.runCommandFile()
	if wto and wto.recoverTrophy then safeCall(recoverTrucks, "recoverTrucks", wto.getPool()) end
	safeCall(WTO.migrateArmy, "migrateArmy")
	local ok, err = pcall(WTO.applyDefaults)                               -- W3: default states of squads
	if not(ok) then WTO.log("error in applyDefaults: " .. tostring(err)) end
	if (WTO.USE_KITS) then WTO.offerKits() end
	if (wto and wto.getCommandPoints) then WTO.log("balance " .. "shop opened: " .. tostring(missionName) .. " pool=" .. tostring(wto.getCommandPoints())) end
	if (WTO.DUMP_POOL) then WTO.dumpPool("shop opened: " .. tostring(missionName)) end
end

-- W4. После возврата с тактической карты награда уже в пуле.
-- Ограничиваем перенос до автосохранения, базовые КО следующего магазина идут отдельно.
WTO.CARRY_LIMIT = 1000
function WTO.beforeCampaignSave(victory, missionName)
	if not (victory and Missions and wto and wto.getCommandPoints and wto.addCommandPoints) then return end
	for _, name in ipairs(Missions) do
		if name == missionName then
			safeCall(WTO.returnCrews, "returnCrews", missionName)
			local points = wto.getCommandPoints()
			if points and points > WTO.CARRY_LIMIT then
				local banked = wto.addCommandPoints(WTO.CARRY_LIMIT - points)
				WTO.log("balance carry " .. name .. " pool=" .. points .. " saved=" .. tostring(banked))
			end
			return
		end
	end
end

function WTO.after.mapOnLeaveTacticalMap(victory, missionName)
	if (WTO.probeName ~= nil and WTO.loadNative()) then
		WTO.log("after mission: " .. tostring(wto.debugRepo()))
		WTO.log("after mission: isproto " .. WTO.probeName .. ": " .. tostring(WTO.isPrototype(WTO.probeName, 3)))
		WTO.probeName = nil
	end
	if (wto and wto.getCommandPoints) then WTO.log("balance " .. "left mission " .. tostring(missionName) .. " pool=" .. tostring(wto.getCommandPoints())) end
	if (WTO.DUMP_POOL) then WTO.dumpPool("left mission " .. tostring(missionName) .. ", victory=" .. tostring(victory)) end
end

function WTO.before.mapOnOkButton(missionName)
	if isDisabledSideMission and isDisabledSideMission(missionName) then return end
	WTO.panel.open = false
	if (WTO.loadNative() and wto.uiWheel ~= nil) then wto.uiWheel(false) end
	WTO.applyKits()
	if wto and wto.getPool and wto.unloadTrophy then
		local pool = wto.getPool()
		if pool then
			markTrucks(pool)
			if sharedModels[missionName] then markArmy(pool, true) end
		end
	end
	if (wto and wto.getCommandPoints) then WTO.log("balance " .. "mission start: " .. tostring(missionName) .. " pool=" .. tostring(wto.getCommandPoints())) end
	if (WTO.DUMP_POOL) then WTO.dumpPool("mission start: " .. tostring(missionName)) end
end

-- test helper: win the mission shortly after it starts (armed by "autowin <seconds>" in wto_cmd.txt)
function WTO.after.onGameStarted(spawnName)
	if (WTO.listEntities) then
		WTO.listEntities = nil
		console.waitSeconds(3)
		local all = game.getAllEntities()
		local shown = 0
		WTO.log("entities in battle: " .. tostring(all and table.getn(all)))
		-- (game.getSquadContainer is not used here: it crashes the game on some vehicles of the map)
		local counts = {}
		if (type(all) == "table") then
			for _, id in ipairs(all) do
				local name = game.getPrototypeName(id)
				if (type(name) == "string" and (string.find(name, "__", 1, true) ~= nil or string.sub(name, 1, 3) == "us_")) then
					WTO.log("  entity " .. tostring(id) .. ": " .. name)
					counts[name] = (counts[name] or 0) + 1
					shown = shown + 1
				end
			end
		end
		for name, n in pairs(counts) do WTO.log("  count " .. name .. ": " .. n) end
	end
	local sec = WTO.autowinSeconds
	if (sec == nil) then return end
	WTO.autowinSeconds = nil
	WTO.log("autowin: mission " .. tostring(spawnName) .. " started, waiting " .. sec .. " s")
	console.waitSeconds(sec)
	WTO.log("autowin: calling game.win()")
	game.win()
end

local function makeWrapper(name)
	return function(a, b)
		if (WTO.before[name] ~= nil) then safeCall(WTO.before[name], name, a, b) end
		local original = WTO.original[name]
		local r
		if (original ~= nil) then r = original(a, b) end
		if (WTO.after[name] ~= nil) then 
			-- hooks that wait (console.wait*) cannot run under pcall: Lua 5.0 cannot yield across it
			if (WTO.yielding[name]) then WTO.after[name](a, b) else safeCall(WTO.after[name], name, a, b) end
		end
		return r
	end
end

WTO.yielding = { onGameStarted = true }
local HOOKED = { addMissionReserve = true, mapOnOkButton = true, onGameStarted = true, mapOnLeaveTacticalMap = true }

function WTO.installHooks()
	if (WTO.hooksInstalled) then return end
	local globals = getfenv(0)
	if (getmetatable(globals) ~= nil) then
		WTO.log("globals already have a metatable, hooks are not installed")
		return
	end
	WTO.wrappers = {}
	for name, _ in pairs(HOOKED) do
		WTO.wrappers[name] = makeWrapper(name)
		local existing = rawget(globals, name)
		if (existing ~= nil) then
			WTO.original[name] = existing
			rawset(globals, name, nil)
		end
	end
	setmetatable(globals, {
		__newindex = function(t, key, value)
			if (HOOKED[key]) then WTO.original[key] = value else rawset(t, key, value) end
		end,
		__index = function(t, key)
			if (HOOKED[key]) then return WTO.wrappers[key] end
			return nil
		end
	})
	WTO.hooksInstalled = true
end

-------------------------------------------------------------------------

if (type(io) == "table" and type(loadlib) == "function") then
	if (WTO.loadNative()) then
		WTO.installHooks()
		WTO.log("wto.lua loaded, hooks installed: " .. tostring(WTO.hooksInstalled))
		-- AIR: air support (session "Air support", 2026-11-27), next to this file
		if (type(SCRIPTS_PATH) == "string") then
			local ok, err = pcall(dofile, SCRIPTS_PATH .. "wto_air.lua")
			if not(ok) then WTO.log("wto_air.lua: " .. tostring(err)) end
		end
	end
end
