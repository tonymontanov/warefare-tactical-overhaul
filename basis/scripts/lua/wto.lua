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
		if (string.find(line, "^dumppool") ~= nil) then WTO.dumpPool("command") end
		-- research: "entities" - list the units of the next battle with their prototypes
		if (string.find(line, "^entities") ~= nil) then WTO.listEntities = true end
		-- self-test of the conversion between prototype names and slot states
		if (string.find(line, "^namecheck") ~= nil) then
			for _, n in ipairs({ "us_infantry_01", "us_infantry_01__h110__v81__a110__c80", "us_infantry_01__v121__a90__s110__rinf_m16__tinf_m4" }) do
				local base, state, other = WTO.parseName(n)
				WTO.log("namecheck " .. n .. " => " .. base .. " vest=" .. state.vest .. " armor=" .. state.armor .. " optics=" .. state.optics .. " => " .. WTO.buildName(base, state, other))
			end
			local base, state, other = WTO.parseName("us_rangers_01")
			state.vest = "heavy" state.armor = "heavy" state.optics = "better"
			local full = WTO.buildName(base, state, other)
			WTO.log("namecheck all heavy: " .. full .. " accepted=" .. tostring(WTO.isPrototype(full, 3)))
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
-- The concept: docs\framework\design\upgrade_concept.md.
--
-- A slot holds exactly one option at a time; the first option is the default and costs nothing.
-- The row buttons only choose options; "wto_Apply" changes the unit and charges the difference of
-- prices (selling an upgrade gives everything back); "wto_Close" drops a choice that was not applied.
-- Fields of an option: health, speed, ammo, vision - percent of the base value (100 if absent).
-------------------------------------------------------------------------

WTO.TABS = { "equipment", "composition", "modules", "weapons" }     -- tabs wto_Tab1..4, in this order
WTO.ROWS = 8                                                          -- rows wto_Buy / wto_Opt / wto_Cost 1..8

WTO.SLOTS =
{
	{ id = "vest", tab = "equipment", title = "Разгрузка", options = {
		{ id = "std",   title = "стандартная", cost = 0 },
		{ id = "heavy", title = "тяжёлая (+10% боекомплект, −10% скорость)", cost = 30, ammo = 110, speed = 90 },
		{ id = "light", title = "лёгкая (−10% боекомплект, +10% скорость)", cost = 30, ammo = 90, speed = 110 },
	} },
	{ id = "armor", tab = "equipment", title = "Броня", options = {
		{ id = "std",   title = "стандартная", cost = 0 },
		{ id = "heavy", title = "тяжёлая (+10% живучесть, −10% скорость)", cost = 50, health = 110, speed = 90 },
		{ id = "light", title = "лёгкая (−10% живучесть, +10% скорость)", cost = 50, health = 90, speed = 110 },
	} },
	{ id = "optics", tab = "equipment", title = "Наблюдение", options = {
		{ id = "std",    title = "обычные средства", cost = 0 },
		{ id = "better", title = "улучшенные средства (+10% обзор)", cost = 40, vision = 110 },
	} },
}

WTO.USE_KITS = false      -- kit cards in the reserve (the older way to buy an upgrade)

WTO.panel = WTO.panel or { open = false, tab = 1 }

local SHOP_LISTS = { "Reserve", "Garrison", "Vanguard", "ReserveText", "GarrisonText", "VanguardText" }

-------------------------------------------------------------------------
-- prototype name <-> state of the slots
-------------------------------------------------------------------------

local function slotById(id)
	for _, slot in ipairs(WTO.SLOTS) do
		if (slot.id == id) then return slot end
	end
	return nil
end

local function optionById(slot, id)
	for _, option in ipairs(slot.options) do
		if (option.id == id) then return option end
	end
	return slot.options[1]
end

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

-- The state of the equipment slots is read back from the numeric tags:
-- ammunition tells the vest, health tells the armor, vision tells the optics.
-- The speed tag is derived from the two and is not read. Other tags are kept as they are.
function WTO.parseName(sysname)
	local base, tags = splitName(sysname)
	local state = { vest = "std", armor = "std", optics = "std" }
	local other = {}
	for _, tag in ipairs(tags) do
		local kind = string.sub(tag, 1, 1)
		local value = tonumber(string.sub(tag, 2))
		if (kind == "a" and value ~= nil) then
			if (value > 100) then state.vest = "heavy" elseif (value < 100) then state.vest = "light" end
		elseif (kind == "h" and value ~= nil) then
			if (value > 100) then state.armor = "heavy" elseif (value < 100) then state.armor = "light" end
		elseif (kind == "s" and value ~= nil) then
			if (value > 100) then state.optics = "better" end
		elseif ((kind == "v" or kind == "c") and value ~= nil) then
			-- derived (speed, price of the squad), rebuilt by buildName
		else
			table.insert(other, tag)
		end
	end
	return base, state, other
end

-- Builds the canonical name: tags always go in the order h, v, a, s, c, then the tags not owned by the slots.
-- c<N> raises the price of the squad by the total price of its upgrades.
function WTO.buildName(base, state, other)
	local health, speed, ammo, vision = 100, 100, 100, 100
	local price = 0
	for _, slot in ipairs(WTO.SLOTS) do
		local option = optionById(slot, state[slot.id])
		health = health * (option.health or 100) / 100
		speed = speed * (option.speed or 100) / 100
		ammo = ammo * (option.ammo or 100) / 100
		vision = vision * (option.vision or 100) / 100
		price = price + (option.cost or 0)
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
	if (price > 0) then name = name .. "__c" .. price end
	for _, tag in ipairs(other or {}) do name = name .. "__" .. tag end
	return name
end

-------------------------------------------------------------------------
-- panel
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

local function showPanelWidgets(visible)
	wto.uiShow("wto_Back", visible)
	wto.uiShow("wto_Title", visible)
	wto.uiShow("wto_Close", visible)
	wto.uiShow("wto_Apply", visible)
	wto.uiShow("wto_Info", visible)
	for k = 1, table.getn(WTO.TABS) do wto.uiShow("wto_Tab" .. k, visible) end
	for i = 1, WTO.ROWS do
		wto.uiShow("wto_Buy" .. i, visible)
		wto.uiShow("wto_Opt" .. i, visible)
		wto.uiShow("wto_Cost" .. i, visible)
	end
end

function WTO.panelClose()
	WTO.panel.open = false
	showPanelWidgets(false)
	for _, name in ipairs(SHOP_LISTS) do wto.uiShow(name, true) end
end

-- total price of the options chosen in `state`
local function statePrice(state)
	local price = 0
	for _, slot in ipairs(WTO.SLOTS) do
		price = price + (optionById(slot, state[slot.id]).cost or 0)
	end
	return price
end

-- what the pending choice costs compared with what the unit has now (negative: points come back)
local function pendingPrice()
	local p = WTO.panel
	return statePrice(p.state) - statePrice(p.applied)
end

local function pendingChanged()
	local p = WTO.panel
	for _, slot in ipairs(WTO.SLOTS) do
		if (p.state[slot.id] ~= p.applied[slot.id]) then return true end
	end
	return false
end

-- rows of the current tab: every option of every slot of that tab; `chosen` is the pending choice
local function panelRows(unit)
	local rows = {}
	if (unit.type ~= 3) then return rows end            -- only squads so far
	local tab = WTO.TABS[WTO.panel.tab]
	for _, slot in ipairs(WTO.SLOTS) do
		if (slot.tab == tab) then
			local chosen = optionById(slot, WTO.panel.state[slot.id])
			for _, option in ipairs(slot.options) do
				table.insert(rows, { slot = slot, option = option, chosen = (option == chosen) })
			end
		end
	end
	return rows
end

function WTO.panelRender()
	local p = WTO.panel
	local unit = panelUnit()
	if (unit == nil) then WTO.panelClose() return end

	local points = wto.shopPoints()
	local price = pendingPrice()
	local title = "Улучшения отряда " .. unitTitle(unit) .. "    Командные очки: " .. tostring(points)
	if (price > 0) then
		title = title .. "    К оплате: " .. price
	elseif (price < 0) then
		title = title .. "    Возврат: " .. (-price)
	end
	wto.uiText("wto_Title", title)
	for k = 1, table.getn(WTO.TABS) do wto.uiCheck("wto_Tab" .. k, k == p.tab) end

	local rows = panelRows(unit)
	p.rows = rows
	for i = 1, WTO.ROWS do
		local row = rows[i]
		wto.uiShow("wto_Buy" .. i, row ~= nil)
		wto.uiShow("wto_Opt" .. i, row ~= nil)
		wto.uiShow("wto_Cost" .. i, row ~= nil)
		if (row ~= nil) then
			wto.uiText("wto_Opt" .. i, row.slot.title .. ": " .. row.option.title)
			if (row.chosen) then
				wto.uiText("wto_Cost" .. i, "выбрано")
			elseif (row.option.cost > 0) then
				wto.uiText("wto_Cost" .. i, row.option.cost .. " КО")
			else
				wto.uiText("wto_Cost" .. i, "бесплатно")
			end
			wto.uiDisable("wto_Buy" .. i, row.chosen)
		end
	end

	-- "apply" works only when something is changed and the points suffice
	wto.uiDisable("wto_Apply", not(pendingChanged()) or price > points)

	if (unit.type ~= 3) then
		wto.uiText("wto_Info", "Улучшения пока доступны только пехотным отрядам.")
	elseif (table.getn(rows) == 0) then
		wto.uiText("wto_Info", "Этот раздел ещё в разработке.")
	elseif (price > points) then
		wto.uiText("wto_Info", "Не хватает командных очков: нужно " .. price .. ", есть " .. points .. ".")
	else
		wto.uiText("wto_Info", "Выберите по одному варианту в каждой группе и нажмите «Применить». «Закрыть» отменяет несохранённый выбор. Возврат к стандартному варианту возвращает очки полностью.")
	end
end

function WTO.panelOpen(listName, index)
	local p = WTO.panel
	p.open = true
	p.list = listName
	p.index = index
	for _, name in ipairs(SHOP_LISTS) do wto.uiShow(name, false) end
	showPanelWidgets(true)

	-- applied: what the unit has now; state: the pending choice, starts as a copy
	local unit = panelUnit()
	p.applied = { vest = "std", armor = "std", optics = "std" }
	if (unit ~= nil) then
		local _, state = WTO.parseName(unit.sysname)
		p.applied = state
	end
	p.state = {}
	for key, value in pairs(p.applied) do p.state[key] = value end
	WTO.panelRender()
end

-- a row button: choose the option; nothing is bought until "apply"
function WTO.panelSelect(i)
	local p = WTO.panel
	local row = p.rows and p.rows[i]
	if (row == nil or row.chosen) then return end
	p.state[row.slot.id] = row.option.id
	WTO.panelRender()
end

-- "apply": the unit gets the chosen options, the difference of prices is charged or given back
function WTO.panelApply()
	local p = WTO.panel
	local unit = panelUnit()
	if (unit == nil or not(pendingChanged())) then return end
	local price = pendingPrice()
	if (wto.shopPoints() < price) then return end

	local base, _, other = WTO.parseName(unit.sysname)
	local newName = WTO.buildName(base, p.state, other)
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

	for key, value in pairs(p.state) do p.applied[key] = value end
	WTO.panelRender()
end

function WTO.onShopShown()
	wto.uiButton("wto_Upgrade")
	wto.uiButton("wto_Apply")
	wto.uiButton("wto_Close")
	for k = 1, table.getn(WTO.TABS) do wto.uiButton("wto_Tab" .. k) end
	for i = 1, WTO.ROWS do wto.uiButton("wto_Buy" .. i) end
	WTO.panelClose()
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
	elseif (string.sub(name, 1, 7) == "wto_Tab") then
		p.tab = tonumber(string.sub(name, 8)) or 1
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
