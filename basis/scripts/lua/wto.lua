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
WTO.DUMP_POOL = true      -- write the unit pool to the log when the mission shop opens and on mission start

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
				.. " spw=" .. tostring(state.spw) .. " spaux=" .. tostring(state.spaux) .. " aux=" .. tostring(state.aux) .. " sight=" .. tostring(state.sight))
		end
		-- self-test of the conversion between prototype names and slot states
		if (string.find(line, "^namecheck") ~= nil) then
			for _, n in ipairs({ "us_infantry_01", "us_infantry_01__h110__v81__a110__c80", "us_infantry_01__v121__a90__s110__rinf_m16__tinf_m4", "us_rangers_01__rinf_m4__tinf_hk41", "us_rangers_sniper_01__a110", "us_infantry_01__c80__b2", "us_delta_01__c60__b1__ginf_c4", "us_rangers_01", "us_rangers_01__c330__m4__twto_us_rangers_m24__m5__twto_us_rangers_rpo__m6__twto_us_rangers_m249", "us_infantry_01__m7__twto_us_infantry_m240" }) do
				local base, state, other = WTO.parseName(n)
				WTO.log("namecheck " .. n .. " => " .. base .. " vest=" .. state.vest .. " armor=" .. state.armor .. " optics=" .. state.optics .. " special=" .. tostring(state.special) .. " mg=" .. table.concat(state.comp.mg, "+") .. " gl=" .. table.concat(state.comp.gl, "+") .. " sn=" .. table.concat(state.comp.sn, "+") .. " rifle=" .. tostring(state.rifle) .. " (base " .. tostring(WTO.baseRifle(base)) .. ") => " .. WTO.buildName(base, state, other))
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
					WTO.log("  " .. k .. ". " .. member.name .. ": " .. table.concat(member.mounts, " "))
				end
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
-- upgrade panel (stage D): button "wto_Upgrade" on the mission shop screen
--
-- The panel lives inside the shop dialog (widgets wto_* in scripts\ui\GlobalShop.txt). While it is
-- open, the three unit lists are hidden. wto.dll calls:
--     WTO.onShopShown()   every time the shop screen is shown
--     WTO.onClick(name)   when a subscribed button is pressed
--     WTO.onConfirm(yes)  when the player answers the yes/no box
-- Everything is done on the working copy of the shop, so an upgrade and its price are rolled
-- back by the game itself if the mission is cancelled.
--
-- Upgrades are stored in the prototype name of the unit: <base>__<tag>__<tag>... (see dyn.inc).
-- The concept and the specification: docs\framework\design\upgrade_concept.md, upgrade_panel_spec.md.
--
-- The row buttons only choose; "wto_Apply" changes the unit and charges the difference of prices
-- (selling an upgrade gives everything back); "wto_Close" drops a choice that was not applied.
-------------------------------------------------------------------------

WTO.TABS = { "equipment", "composition", "weapons" }                -- tabs wto_Tab1..3, in this order
WTO.TITLE_LINES = 2
WTO.DESC_LINES = 17                                                   -- lines of the description, as in gen_panel.pl
WTO.DESC_WIDTH = 240                                                  -- their width in pixels
WTO.ROWS = 10                                                         -- rows of the panel, as in tools\native\gen_panel.pl

-- Slots with a fixed list of options. A slot holds exactly one option; the option a squad has without
-- upgrades is its default and is free, the others cost the difference to it (never below zero).
-- Fields of an option: health, speed, ammo, vision - percent of the base value (100 if absent);
-- title - short, shown in the row; desc - shown in the right part of the panel.
WTO.SLOTS =
{
	{ id = "vest", tab = "equipment", title = "Разгрузка", options = {
		{ id = "std",   title = "стандартная", cost = 0, desc = "Обычный боекомплект основного оружия, обычная скорость отряда." },
		{ id = "heavy", title = "тяжёлая", cost = 30, ammo = 110, speed = 90, desc = "+10% к боекомплекту основного оружия. -10% к скорости перемещения отряда." },
		{ id = "light", title = "лёгкая", cost = 30, ammo = 90, speed = 110, desc = "-10% к боекомплекту основного оружия. +10% к скорости перемещения отряда." },
	} },
	{ id = "armor", tab = "equipment", title = "Броня", options = {
		{ id = "std",   title = "стандартная", cost = 0, desc = "Обычная живучесть отряда." },
		{ id = "heavy", title = "тяжёлая", cost = 50, health = 110, speed = 90, desc = "+10% к живучести бойцов. -10% к скорости перемещения отряда." },
		{ id = "light", title = "лёгкая", cost = 50, health = 90, speed = 110, desc = "-10% к живучести бойцов. +10% к скорости перемещения отряда." },
	} },
	{ id = "optics", tab = "equipment", title = "Средства наблюдения", options = {
		{ id = "std",    title = "обычные", cost = 0, desc = "Обычный радиус обзора." },
		{ id = "better", title = "улучшенные", cost = 40, vision = 110, speed = 95, desc = "+10% к радиусу обзора бойцов. -5% к скорости перемещения отряда." },
	} },
	-- Sights of the assault rifles: "optic" replaces the rifle mount of the riflemen by wto_<rifle>_opt
	-- (tools\native\gen_guns.pl: the same rifle with 20% less scattering of bullets).
	{ id = "sight", tab = "equipment", title = "Прицельные приспособления", sight = true, options = {
		{ id = "mech",  title = "механические", cost = 0, desc = "Штатный механический прицел винтовок." },
		{ id = "optic", title = "оптика", cost = 40, speed = 95, desc = "Оптические прицелы на винтовках стрелков: разброс пуль меньше на 20%. -5% к скорости перемещения отряда." },
	} },
	-- Special equipment: one slot, the options exclude each other (`spec` is the specialty of the squad:
	-- 0 none, 1 engineer, 2 may call air support). A C-4 charge works through the gun mount inf_c4 of
	-- the men, so buying C-4 also gives every man that mount (tag g).
	{ id = "special", tab = "equipment", title = "Спецснаряжение (одно из двух)", special = true, options = {
		{ id = "none",  title = "нет", cost = 0, spec = 0, desc = "Отряд не несёт ни радиостанции, ни зарядов." },
		{ id = "radio", title = "радиостанция", cost = 80, spec = 2, speed = 95, desc = "Отряд может вызывать авиаподдержку. -5% к скорости перемещения отряда. Несовместима с зарядами C-4." },
		{ id = "c4",    title = "заряды C-4", cost = 60, spec = 1, give = "inf_c4", speed = 95, desc = "Каждый боец несёт заряд C-4 для подрыва. -5% к скорости перемещения отряда. Несовместимы с радиостанцией." },
	} },
	-- Assault rifles: the id of an option is the gun mount (gun_mounts.xml). All three use the same
	-- ammunition and animations, so only the mount is replaced.
	{ id = "rifle", tab = "weapons", title = "Основное оружие: штурмовая винтовка", rifle = true, options = {
		{ id = "inf_m16",  title = "M16", cost = 0, desc = "Штатная винтовка. Ею вооружены все стрелки отряда." },
		{ id = "inf_m4",   title = "M4", cost = 40, desc = "Карабин M4 для всех стрелков отряда." },
		{ id = "inf_hk41", title = "HK", cost = 60, desc = "Автомат, которым вооружали «Дельту», для всех стрелков отряда." },
	} },
}

-- Support roles. A fighter of a role replaces one rifleman; his weapon is chosen separately.
-- The fighter is the prototype wto_<family>_<weapon id> of humans.xml (tools\native\gen_humans.pl):
-- keep the weapon ids here and there in step. `cost` of a role is paid for every fighter,
-- `cost` of a weapon on top of it. The first weapon is what a new fighter gets.
WTO.ROLES =
{
	{ id = "mg", title = "Пулемётчик", plural = "Пулемётчики", cost = 60, weapons = {
		{ id = "m240", title = "M240", cost = 0, desc = "Единый пулемёт под патрон 7,62 мм." },
		{ id = "m249", title = "M249 с оптикой", cost = 50, desc = "Ручной пулемёт под патрон 5,56 мм с оптическим прицелом. Чуть точнее M240." },
	} },
	{ id = "gl", title = "Гранатомётчик", plural = "Гранатомётчики", cost = 80, weapons = {
		{ id = "smaw",  title = "SMAW", cost = 0, desc = "Многоцелевой реактивный гранатомёт." },
		{ id = "mm1",   title = "ММ-1", cost = 50, desc = "Автоматический 40-мм гранатомёт против пехоты." },
		{ id = "rpo",   title = "РПО", cost = 60, desc = "Пехотный огнемёт с реактивным зарядом. Действует по пехоте и зданиям." },
		{ id = "jav",   title = "«Джавелин»", cost = 150, desc = "Противотанковый ракетный комплекс." },
		{ id = "sting", title = "«Стингер»", cost = 120, desc = "Переносной зенитный ракетный комплекс." },
	} },
	{ id = "sn", title = "Снайпер", plural = "Снайперы", cost = 80, weapons = {
		{ id = "m24", title = "M24", cost = 0, desc = "Снайперская винтовка под патрон 7,62 мм." },
		{ id = "m99", title = "M99", cost = 100, desc = "Крупнокалиберная снайперская винтовка." },
	} },
}

-- Squads that can take support fighters: the family of their men and the limit of every role.
WTO.SQUADS =
{
	us_infantry_01 = { family = "us_infantry", caps = { mg = 1, gl = 1, sn = 1 } },
	us_rangers_01  = { family = "us_rangers",  caps = { mg = 2, gl = 2, sn = 1 } },
	-- unique squads: the composition is fixed (decision of the user, 2026-11-11); fighters bought earlier
	-- stay in the name and in the price, but cannot be changed
	us_delta_01    = { family = "us_delta",    caps = { mg = 1, gl = 1, sn = 2 }, fixed = true },
	uk_infantry    = { family = "uk",          caps = { mg = 1, gl = 1, sn = 2 }, fixed = true },
	-- the fire support group: two riflemen and a specialist on place 3, who is the prototype
	-- wto_fs_<special weapon>_<auxiliary weapon> of humans.xml (tools\native\gen_humans.pl)
	wto_fire_support = { family = "us_infantry", caps = {}, fixed = true, specialist = { place = 3, weapon = "smaw", aux = "m9" } },
	-- snipers: every man carries the auxiliary weapon `aux`; it is replaced for the whole squad
	us_rangers_sniper_01 = { caps = {}, fixed = true, aux = "mp5" },
}

-- Special weapons of the specialist of the fire support group (ids as in WTO.ROLES and gen_humans.pl).
-- The prices are counted from the default, SMAW.
WTO.SPECIAL_WEAPONS =
{
	{ id = "smaw",  title = "SMAW", cost = 0, desc = "Многоцелевой реактивный гранатомёт. Штатное оружие группы." },
	{ id = "m240",  title = "пулемёт M240", cost = 0, desc = "Единый пулемёт под патрон 7,62 мм: группа становится пулемётным расчётом." },
	{ id = "m249",  title = "пулемёт M249 с оптикой", cost = 50, desc = "Ручной пулемёт под патрон 5,56 мм с оптическим прицелом." },
	{ id = "mm1",   title = "ММ-1", cost = 50, desc = "Автоматический 40-мм гранатомёт против пехоты." },
	{ id = "rpo",   title = "РПО", cost = 60, desc = "Пехотный огнемёт с реактивным зарядом. Действует по пехоте и зданиям." },
	{ id = "m24",   title = "снайперская винтовка M24", cost = 0, desc = "Снайперская винтовка под патрон 7,62 мм: специалист становится снайпером группы." },
	{ id = "m99",   title = "снайперская винтовка M99", cost = 100, desc = "Крупнокалиберная снайперская винтовка." },
	{ id = "sting", title = "ПЗРК «Стингер»", cost = 120, desc = "Переносной зенитный ракетный комплекс: группа становится расчётом ПЗРК." },
	{ id = "jav",   title = "ПТРК «Джавелин»", cost = 150, desc = "Противотанковый ракетный комплекс: группа становится расчётом ПТРК." },
}

-- Auxiliary weapons: gun mount, its ammunition and how much of it a man gets.
WTO.AUX =
{
	{ id = "m9",  title = "пистолет M9", cost = 0, mount = "inf_beretta9mm", ammo = "ammo_9mm", count = 75, desc = "Пистолет «Беретта» калибра 9 мм." },
	{ id = "mp5", title = "пистолет-пулемёт MP5K", cost = 30, mount = "inf_hkmp5", ammo = "ammo_9mm", count = 225, desc = "Пистолет-пулемёт калибра 9 мм." },
	{ id = "hk",  title = "автомат HK", cost = 50, mount = "inf_hk41", ammo = "ammo_556", count = 120, desc = "Автомат под патрон 5,56 мм как второе оружие." },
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

-- id of the special equipment a squad has by the tables
local function baseSpecial(base)
	local spec = WTO.baseSpecialty(base)
	for _, option in ipairs(slotByFlag("special").options) do
		if (option.spec == spec) then return option.id end
	end
	return "none"
end

-- is the slot applicable to squad `base`?
local function slotApplies(slot, base)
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
	local squad = WTO.SQUADS[base]
	if (squad ~= nil and squad.specialist ~= nil) then
		state.spw = squad.specialist.weapon
		state.spaux = squad.specialist.aux
	end
	if (squad ~= nil and squad.aux ~= nil) then state.aux = squad.aux end
	local skip = false
	for index, tag in ipairs(tags) do
		local kind = string.sub(tag, 1, 1)
		local rest = string.sub(tag, 2)
		local value = tonumber(rest)
		local nextTag = tags[index + 1]
		local nextIsTarget = (nextTag ~= nil and string.sub(nextTag, 1, 1) == "t")
		if (skip) then
			skip = false           -- the second tag of a pair, already used
		elseif (kind == "r" and nextIsTarget and squad ~= nil and squad.aux ~= nil and rest == listById(WTO.AUX, squad.aux).mount
		        and auxByMount(string.sub(nextTag, 2)) ~= nil) then
			state.aux = auxByMount(string.sub(nextTag, 2)).id
			skip = true
		elseif (kind == "k" and squad ~= nil and squad.aux ~= nil) then
			-- ammunition of the auxiliary weapon, derived
		elseif (kind == "r" and nextIsTarget and isRifle(rest) and isRifle(rifleOfMount(string.sub(nextTag, 2)))) then
			local target = string.sub(nextTag, 2)
			state.rifle = rifleOfMount(target)
			if (state.rifle ~= target) then state.sight = "optic" end
			skip = true
		elseif (kind == "m" and value ~= nil and nextIsTarget) then
			local human = string.sub(nextTag, 2)
			local role, weapon
			local spWeapon, spAux
			if (squad ~= nil and squad.specialist ~= nil and value == squad.specialist.place) then
				local _, _, w, a = string.find(human, "^wto_fs_(.+)_([^_]+)$")
				if (w ~= nil and listById(WTO.SPECIAL_WEAPONS, w) ~= nil and listById(WTO.AUX, a) ~= nil) then spWeapon, spAux = w, a end
			end
			if (spWeapon ~= nil) then
				state.spw, state.spaux = spWeapon, spAux
			elseif (squad ~= nil and squad.family ~= nil) then
				local prefix = "wto_" .. squad.family .. "_"
				if (string.sub(human, 1, string.len(prefix)) == prefix) then
					role, weapon = weaponById(string.sub(human, string.len(prefix) + 1))
				end
			end
			if (spWeapon ~= nil) then
				-- the specialist of the fire support group, taken above
			elseif (role ~= nil) then
				table.insert(fighters, { place = value, role = role.id, weapon = weapon.id })
			else
				table.insert(other, tag)
				table.insert(other, nextTag)
			end
			skip = true
		elseif (kind == "g" and rest == "inf_c4") then
			-- comes with the C-4 option
		elseif (kind == "b" and value ~= nil) then
			for _, option in ipairs(slotByFlag("special").options) do
				if (option.spec == value) then state.special = option.id end
			end
		elseif (kind == "a" and value ~= nil) then
			if (value > 100) then state.vest = "heavy" elseif (value < 100) then state.vest = "light" end
		elseif (kind == "h" and value ~= nil) then
			if (value > 100) then state.armor = "heavy" elseif (value < 100) then state.armor = "light" end
		elseif (kind == "s" and value ~= nil) then
			if (value > 100) then state.optics = "better" end
		elseif ((kind == "v" or kind == "c") and value ~= nil) then
			-- derived
		else
			table.insert(other, tag)
		end
	end
	-- fighters stand on the last places of the squad, the first of them on the very last one
	table.sort(fighters, function(a, b) return a.place > b.place end)
	for _, fighter in ipairs(fighters) do table.insert(state.comp[fighter.role], fighter.weapon) end
	return base, state, other
end

-- price of everything chosen in a state
function WTO.priceOf(base, state)
	local price = 0
	for _, slot in ipairs(WTO.SLOTS) do
		if (slotApplies(slot, base)) then
			price = price + optionCost(slot, optionById(slot, state[slot.id]), base)
		end
	end
	for _, role in ipairs(WTO.ROLES) do
		for _, id in ipairs(state.comp[role.id]) do
			local _, weapon = weaponById(id)
			price = price + role.cost + ((weapon and weapon.cost) or 0)
		end
	end
	local squad = WTO.SQUADS[base]
	if (squad ~= nil and squad.specialist ~= nil and state.spw ~= nil) then
		local sp = squad.specialist
		price = price + math.max(0, listById(WTO.SPECIAL_WEAPONS, state.spw).cost - listById(WTO.SPECIAL_WEAPONS, sp.weapon).cost)
		price = price + math.max(0, listById(WTO.AUX, state.spaux).cost - listById(WTO.AUX, sp.aux).cost)
	end
	if (squad ~= nil and squad.aux ~= nil and state.aux ~= nil) then
		price = price + math.max(0, listById(WTO.AUX, state.aux).cost - listById(WTO.AUX, squad.aux).cost)
	end
	return price
end

-- Builds the canonical name. Order of the tags: h, v, a, s, c, b (with g), the rifle pair, the pairs
-- of the support fighters by place, then the tags not owned by the panel.
-- c<N> raises the price of the squad by the total price of its upgrades.
function WTO.buildName(base, state, other)
	local health, speed, ammo, vision = 100, 100, 100, 100
	for _, slot in ipairs(WTO.SLOTS) do
		if (slotApplies(slot, base)) then
			local option = optionById(slot, state[slot.id])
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
	end

	local default = WTO.baseRifle(base)
	if (default ~= nil and state.rifle ~= nil) then
		local target = state.rifle
		if (state.sight == "optic") then target = "wto_" .. target .. "_opt" end
		if (target ~= default) then name = name .. "__r" .. default .. "__t" .. target end
	end

	-- support fighters: machine gunners first, on the last places of the squad
	local squad = WTO.SQUADS[base]
	-- the auxiliary weapon of every man: the mount is replaced, other ammunition is added
	if (squad ~= nil and squad.aux ~= nil and state.aux ~= nil and state.aux ~= squad.aux) then
		local from, to = listById(WTO.AUX, squad.aux), listById(WTO.AUX, state.aux)
		name = name .. "__r" .. from.mount .. "__t" .. to.mount
		if (to.ammo ~= from.ammo) then name = name .. "__k" .. to.count .. "_" .. to.ammo end
	end
	-- the specialist of the fire support group
	if (squad ~= nil and squad.specialist ~= nil and state.spw ~= nil) then
		local sp = squad.specialist
		if (state.spw ~= sp.weapon or state.spaux ~= sp.aux) then
			name = name .. "__m" .. sp.place .. "__twto_fs_" .. state.spw .. "_" .. state.spaux
		end
	end
	if (squad ~= nil and squad.family ~= nil) then
		local list = {}
		for _, role in ipairs(WTO.ROLES) do
			for _, weapon in ipairs(state.comp[role.id]) do table.insert(list, weapon) end
		end
		local size = baseSize(base)
		local count = table.getn(list)
		for j = count, 1, -1 do                       -- ascending places
			local place = size - j + 1
			if (place >= 1) then
				name = name .. "__m" .. place .. "__twto_" .. squad.family .. "_" .. list[j]
			end
		end
	end

	for _, tag in ipairs(other or {}) do name = name .. "__" .. tag end
	return name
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
		if (code == 32) then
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
		local has = (lines[k] ~= nil)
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

function WTO.panelClose()
	WTO.panel.open = false
	if (wto.uiWheel ~= nil) then wto.uiWheel(false) end
	showPanelWidgets(false)
	for _, name in ipairs(SHOP_LISTS) do wto.uiShow(name, true) end
end

-- Rows of the current tab. A header: { header = text }. An option:
-- { text, desc, chosen, disabled, note, select = function(state) }; `select` changes the given state.
local function panelRows(unit)
	local p = WTO.panel
	local rows = {}
	if (unit.type ~= 3) then return rows end            -- only squads so far
	local base, state = p.base, p.state
	local tab = WTO.TABS[p.tab]

	-- slots with a fixed list of options
	for _, slot in ipairs(WTO.SLOTS) do
		if (slot.tab == tab and slotApplies(slot, base)) then
			local slotId = slot.id          -- own copies for the closures: Lua 5.0 shares loop variables
			local chosen = optionById(slot, state[slot.id])
			table.insert(rows, { header = slot.title })
			for _, option in ipairs(slot.options) do
				local id = option.id
				table.insert(rows, {
					text = option.title,
					title = slot.title .. ": " .. option.title,
					desc = option.desc,
					chosen = (option == chosen),
					select = function(st) st[slotId] = id end,
				})
			end
		end
	end

	local squad = WTO.SQUADS[base]

	-- weapons of the fire support group and of the snipers
	if (tab == "weapons" and squad ~= nil and squad.specialist ~= nil) then
		table.insert(rows, { header = "Специальное оружие специалиста" })
		for _, weapon in ipairs(WTO.SPECIAL_WEAPONS) do
			local id = weapon.id
			table.insert(rows, {
				text = weapon.title, title = "Специальное оружие: " .. weapon.title, desc = weapon.desc,
				chosen = (state.spw == id),
				select = function(st) st.spw = id end,
			})
		end
		table.insert(rows, { header = "Вспомогательное оружие специалиста" })
		for _, weapon in ipairs(WTO.AUX) do
			local id = weapon.id
			table.insert(rows, {
				text = weapon.title, title = "Вспомогательное оружие: " .. weapon.title, desc = weapon.desc,
				chosen = (state.spaux == id),
				select = function(st) st.spaux = id end,
			})
		end
	end
	if (tab == "weapons" and squad ~= nil and squad.aux ~= nil) then
		table.insert(rows, { header = "Вспомогательное оружие бойцов" })
		for _, weapon in ipairs(WTO.AUX) do
			local id = weapon.id
			table.insert(rows, {
				text = weapon.title, title = "Вспомогательное оружие: " .. weapon.title, desc = weapon.desc .. " Выдаётся каждому бойцу отряда.",
				chosen = (state.aux == id),
				select = function(st) st.aux = id end,
			})
		end
	end

	if (squad == nil or squad.fixed) then return rows end
	local size = baseSize(base)

	-- composition: how many fighters of every role
	if (tab == "composition") then
		for _, role in ipairs(WTO.ROLES) do
			local roleId = role.id
			local firstWeapon = role.weapons[1].id
			local cap = squad.caps[role.id] or 0
			local have = table.getn(state.comp[role.id])
			local others = compCount(state) - have
			if (cap > 0) then
				table.insert(rows, { header = role.plural .. " (не больше " .. cap .. ")" })
				for n = 0, cap do
					local count = n
					local tooMany = (others + n > size - 1)                  -- at least one rifleman stays
					table.insert(rows, {
						text = (n == 0) and "нет" or tostring(n),
						title = role.plural .. ": " .. ((n == 0) and "нет" or tostring(n)),
						desc = role.title .. " заменяет одного стрелка отряда. Цена за каждого: " .. role.cost .. " КО. Оружие выбирается на вкладке «Оружие»."
							.. (tooMany and " В отряде должен остаться хотя бы один стрелок." or ""),
						chosen = (n == have),
						disabled = tooMany,
						note = tooMany and "нет места" or nil,
						select = function(st)
							local list = st.comp[roleId]
							while (table.getn(list) > count) do table.remove(list) end
							while (table.getn(list) < count) do table.insert(list, firstWeapon) end
						end,
					})
				end
			end
		end
	end

	-- weapons: one group per place of every role, inactive while the place is empty
	if (tab == "weapons") then
		for _, role in ipairs(WTO.ROLES) do
			local roleId = role.id
			local cap = squad.caps[role.id] or 0
			for k = 1, cap do
				local place = k
				local staffed = (state.comp[role.id][k] ~= nil)
				local group = "Специальное оружие: " .. role.title .. ((cap > 1) and (" " .. k) or "")
				table.insert(rows, { header = staffed and group or (group .. " — отряд не укомплектован") })
				for _, weapon in ipairs(role.weapons) do
					local id = weapon.id
					table.insert(rows, {
						text = weapon.title,
						title = group .. ": " .. weapon.title,
						desc = (weapon.desc or "") .. (staffed and "" or " Отряд не укомплектован этим бойцом: добавьте его на вкладке «Комплектация»."),
						chosen = (staffed and state.comp[role.id][k] == id),
						disabled = not(staffed),
						note = (not(staffed)) and "нет бойца" or nil,
						select = function(st) st.comp[roleId][place] = id end,
					})
				end
			end
		end
	end
	return rows
end

local function pendingPrice()
	local p = WTO.panel
	return WTO.priceOf(p.base, p.state) - WTO.priceOf(p.base, p.applied)
end

local function pendingChanged()
	local p = WTO.panel
	return WTO.buildName(p.base, p.state, p.other) ~= WTO.buildName(p.base, p.applied, p.other)
end

-- what choosing the row would add to (or take from) the price of the pending choice
local function rowDelta(row)
	local p = WTO.panel
	local try = copyState(p.state)
	row.select(try)
	return WTO.priceOf(p.base, try) - WTO.priceOf(p.base, p.state)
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

function WTO.panelRender()
	local p = WTO.panel
	local unit = panelUnit()
	if (unit == nil or p.base == nil) then WTO.panelClose() return end

	local points = wto.shopPoints()
	local price = pendingPrice()
	wto.uiText("wto_Title", "Улучшения отряда " .. unitTitle(unit) .. "    Командные очки: " .. tostring(points))
	wto.uiShow("wto_TotalR", price > 0)
	wto.uiShow("wto_TotalG", price < 0)
	if (price > 0) then wto.uiText("wto_TotalR", "К оплате: " .. price .. " КО") end
	if (price < 0) then wto.uiText("wto_TotalG", "Возврат: " .. (-price) .. " КО") end
	for k = 1, table.getn(WTO.TABS) do wto.uiCheck("wto_Tab" .. k, k == p.tab) end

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
	if (unit.type ~= 3) then
		wto.uiText("wto_Info", "Улучшения пока доступны только пехотным отрядам.")
	elseif (price > points) then
		wto.uiText("wto_Info", "Не хватает командных очков: нужно " .. price .. ", есть " .. points .. ".")
	elseif (total == 0) then
		wto.uiText("wto_Info", "Для этого отряда здесь нет улучшений.")
	elseif (pendingChanged()) then
		wto.uiText("wto_Info", "Есть неприменённые изменения. «Применить» — купить, «Закрыть» — отменить.")
	else
		wto.uiText("wto_Info", "Красным показана доплата, зелёным — возврат очков." .. ((total > WTO.ROWS) and " Строки прокручиваются колесом мыши." or ""))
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
	showPanelWidgets(true)

	-- applied: what the unit has now; state: the pending choice, starts as a copy
	local unit = panelUnit()
	p.base = nil
	if (unit ~= nil) then
		local base, state, other = WTO.parseName(unit.sysname)
		p.base = base
		p.applied = state
		p.other = other
		p.state = copyState(state)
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
	if (unit == nil or p.base == nil or not(pendingChanged())) then return end
	local price = pendingPrice()
	if (wto.shopPoints() < price) then return end

	local newName = WTO.buildName(p.base, p.state, p.other)
	if (newName == unit.sysname) then return end
	if not(WTO.isPrototype(newName, unit.type)) then
		WTO.log("upgrade cancelled: the engine does not accept '" .. newName .. "'")
		return
	end
	local ok, err = wto.shopSetPrototype(p.list, p.index, newName)
	if not(ok) then
		WTO.log("upgrade failed: " .. tostring(err))
		return
	end
	if (price ~= 0) then wto.shopPoints(-price) end
	wto.shopRefresh()
	WTO.log("upgrade: " .. p.list .. "[" .. p.index .. "] '" .. tostring(unit.callsign) .. "' " .. unit.sysname .. " -> " .. newName .. ", price " .. price)

	p.applied = copyState(p.state)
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
			wto.shopConfirm("Сначала выделите свой отряд в списке «Гарнизон» или «Боевая группа».")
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

function WTO.after.addMissionReserve(missionName)
	WTO.runCommandFile()
	if (WTO.USE_KITS) then WTO.offerKits() end
	if (WTO.DUMP_POOL) then WTO.dumpPool("shop opened: " .. tostring(missionName)) end
end

function WTO.after.mapOnLeaveTacticalMap(victory, missionName)
	if (WTO.probeName ~= nil and WTO.loadNative()) then
		WTO.log("after mission: " .. tostring(wto.debugRepo()))
		WTO.log("after mission: isproto " .. WTO.probeName .. ": " .. tostring(WTO.isPrototype(WTO.probeName, 3)))
		WTO.probeName = nil
	end
	if (WTO.DUMP_POOL) then WTO.dumpPool("left mission " .. tostring(missionName) .. ", victory=" .. tostring(victory)) end
end

function WTO.before.mapOnOkButton(missionName)
	WTO.panel.open = false
	if (WTO.loadNative() and wto.uiWheel ~= nil) then wto.uiWheel(false) end
	WTO.applyKits()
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
		if (type(all) == "table") then
			for _, id in ipairs(all) do
				local name = game.getPrototypeName(id)
				if (type(name) == "string" and (string.find(name, "__", 1, true) ~= nil or string.sub(name, 1, 3) == "us_")) then
					WTO.log("  entity " .. tostring(id) .. ": " .. name)
					shown = shown + 1
				end
			end
		end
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
	end
end
