--************************************************************************
--* Вспомогательные функции и константы									 *
--************************************************************************
-- utility variables
-- constants
SCRIPTS_PATH = "basis/scripts/lua/"
dofile(SCRIPTS_PATH.."constants.lua")
-- соответствие объекта спауну
dofile(SCRIPTS_PATH.."spawns.lua")
-- соответстиве объекта резервам
dofile(SCRIPTS_PATH.."reserves.lua")
-- вспомогательные функции
dofile(SCRIPTS_PATH.."tools.lua")
--*****************************************************************************
--* Global map: start event handler											  *
--*****************************************************************************
-- W5. Сохраняем уровень и старые сохранения на время доработки.
MOG93_ENABLED = false
-- W4. Метка скрыта, сама карта доступна для прямого запуска по ID.
BENG12_ENABLED = false

local function updateMarker(name, enabled)
	local marker = game.getObjectName(name)
	game.hideObject(marker..OBJECT_DONE_SUFFIX)
	if enabled then
		game.showObject(name, true)
	else
		game.hideObject(marker)
	end
end

local function hideDisabledMissions()
	if not MOG93_ENABLED then updateMarker(MOG93_MISSION, false) end
	if not BENG12_ENABLED then updateMarker(BENG12_MISSION, false) end
end

function isDisabledSideMission(name)
	if type(name) ~= "string" then return false end
	local id = string.lower(name)
	return (not MOG93_ENABLED and id == MOG93_MISSION)
		or (not BENG12_ENABLED and id == BENG12_MISSION)
end

local function blockedMission(name)
	-- Старая карта может восстановить видимые метки без вызова mapOnStart.
	hideDisabledMissions()
	return isDisabledSideMission(name)
end

function mapOnStart()
	dofile(SCRIPTS_PATH.."gm_effects.lua")
	
	local hide = function(mName, mission_too)
		local objName = game.getObjectName(mName)
		
		game.hideObject(objName..OBJECT_DONE_SUFFIX)

		if ((mission_too ~= nil) and (mission_too == true)) then
			game.hideObject(objName)
		end
	end
	
	for index, missionName in pairs(Missions) do
		hide(missionName, not(ALL_MISSIONS_AVAILABLE))
	end
	
	hide(MOG93_MISSION, true)
	hide(BENG12_MISSION, true)
	for index, hiddenMissionName in pairs(HiddenMissions) do
		hide(hiddenMissionName, true)
	end
	
end

-- W5. При загрузке старой карты mapOnStart может не вызываться.
-- Метка доступной операции в линейной кампании открывает путь до неё.
local function restoreReplayMarkers(missionName)
	if not REPLAY_COMPLETED_MISSIONS or DEMO then return end
	for i = 1, table.getn(Missions) do
		if Missions[i] == missionName then
			if BENG12_ENABLED then updateMarker(BENG12_MISSION, true) end
			for j = 1, i do
				local name = Missions[j]
				game.hideObject(game.getObjectName(name)..OBJECT_DONE_SUFFIX)
				game.showObject(name, true)
			end
			console.log("W5 replay >> ", missionName, " >> ", tostring(i))
			return
		end
	end
end

function showNextMissionObjects(lastMission)
	
	updateMarker(MOG93_MISSION, MOG93_ENABLED)
	updateMarker(BENG12_MISSION, BENG12_ENABLED)
	if lastMission == MOG93_MISSION or lastMission == BENG12_MISSION then
		return
	end

	local nextMission = nil
	
	if not(isValid(lastMission)) then
		console.log("**********************************************************************")
		console.log("*                      Starting New Campaign                         *")
		
		nextMission = Missions[1]
	else
		console.log("**********************************************************************")
		if REPLAY_COMPLETED_MISSIONS then
			restoreReplayMarkers(lastMission)
		else
			console.log(string.upper(lastMission), " >> hiding completed mission")
			local objName = game.getObjectName(lastMission)
			game.showObject(objName..OBJECT_DONE_SUFFIX)
			game.hideObject(objName)
		end
		nextMission = getNextMission(lastMission)
	end
	
	if (isValid(nextMission)) then
		console.log("**********************************************************************")
		console.log("Activating next mission >> ", string.upper(nextMission))
		console.log("**********************************************************************")
		
		local object_pos = game.getObjectPos(nextMission, true)
		
		game.showObject(nextMission, true)	
		game.setCameraPos(object_pos.x, object_pos.y)
	else
		console.log("WARNING::global_map.lua >> mapOnStartMissionSpecific() >> End of Campaign Reached")
	end
end

--*****************************************************************************
--* Global map: start event handler	for last mission						  *
--*****************************************************************************
function mapOnStartMissionSpecific(lastMission)
	-- Покажем следующие объекты для продвижения по сюжету
	if ((DEMO == true) and (DEMO_MISSIONS ~= nil)) then
		hideDisabledMissions()
		for index, id in pairs(DEMO_MISSIONS) do
			game.showObject(Missions[id], true)
		end
		
		local pos = game.getObjectPos(Missions[DEMO_MISSIONS[1]], true)
		
		game.setCameraPos(pos.x, pos.y)
		
	else
		showNextMissionObjects(lastMission)
	end
	-- Сохраним глобальную карту после изменений, для возврата на нее с тактической
	game.autoSaveGlobalMap()
end

--*****************************************************************************
--* Global map: mouse left click event handler								  *
--*****************************************************************************
function mapOnMouseLeftUp(missionName)
	if blockedMission(missionName) then return end

	if not(isValid(missionName)) then
		console.log("ERROR::global_map.lua >> mapOnMouseLeftUp() >> Wrong argument: ", missionName, ".")
		return
	end
	
	restoreReplayMarkers(missionName)
	local object_pos = game.getObjectPos(missionName, true)
	
	game.setCameraPos(object_pos.x, object_pos.y)
end

--*****************************************************************************
--* addMissionReserve														  *
--*****************************************************************************
function addMissionReserve(missionName)
	if blockedMission(missionName) then return end

	if not(isValid(missionName)) then
		console.log("ERROR::global_map.lua >> addMissionReserve >> Wrong argument: ", missionName, ".")
		return
	end

	restoreReplayMarkers(missionName)
	local setReserve = Reserves[missionName]
	
	if (isFunction(setReserve)) then
		console.log("**********************************************************************")
		console.log(string.upper(missionName), " >> setting reserve")
		console.log("**********************************************************************")

		setReserve()

	else
		console.log("ERROR::global_map.lua >> addMissionReserve() >> Nonmanaged or Wrong object name:", missionName)
	end

end

--*****************************************************************************
--* Global map briefing window: "OK"-button click event handler				  *
--*****************************************************************************
function mapOnOkButton(missionName)
	if blockedMission(missionName) then return end

	if not(isValid(missionName)) then
		console.log("ERROR::global_map.lua >> mapOnOkButton >> Wrong argument: ", missionName, ".")
		return
	end
	
	if (isValid(missionName)) then
		local spawnName = "spawns/"..missionName..".spawn"
		console.log("**********************************************************************")
		console.log("loading spawn >> ", spawnName)
		
		game.enterTacticalMap(PLAYER, spawnName)
	else
		-- nonmanaged object_name
		console.log("ERROR::global_map.lua >> mapOnOkButton() >> Nonmanaged or Wrong object name:", missionName)
	end

end

--*****************************************************************************
--* Global map: leave TacticalMap                                             *
--*****************************************************************************
function mapOnLeaveTacticalMap(victory, currentMission)
	
	if not(isValid(victory)) then
		console.log("ERROR::global_map.lua >> mapOnLeaveTacticalMap >> Wrong argument: ", victory, ". ", "Setting to true")
		victory = true
	end
	
	local finale = victory and currentMission == Missions[table.getn(Missions)]
	if finale and (not REPLAY_COMPLETED_MISSIONS or DEMO) then
		game.enterEndVideo()
		return
	end

	game.returnToGlobalMap()
	if not victory then hideDisabledMissions() end
	if victory then
		if WTO and WTO.beforeCampaignSave then WTO.beforeCampaignSave(victory, currentMission) end
		mapOnStartMissionSpecific(currentMission)
		-- W5. После ролика игрок сможет продолжить с карты всех операций.
		if finale then game.enterEndVideo() end
	end
end
