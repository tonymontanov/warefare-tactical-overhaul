# R5. Перепрохождение миссий кампании: как устроены кампания и глобальная карта

## Исправление для старых кампаний · 2026-12-24

В профиле проверены без записи 11 автосохранений глобальной карты от 16 ноября по 6 декабря. Байт после нуля на конце имени объекта `ifc__swordNN` и его тени `_shadow` меняется с ходом кампании. После первой победы у меча 01 стоит 0, у тени 1. После одиннадцатой победы активен только меч 07, а у остальных 11 сюжетных меток активны тени. Все эти карты записаны до установки перепрохождения. В декабрьском `progress.sav` уже начата другая кампания. В старом сценарии победа в финале сразу запускала ролик без записи карты.

Чтобы выбрать любую из 12 операций в этом профиле, загрузите **«Автосохранение - Операция "Горячий прием" завершено»**, нажмите на меч «Месть короля» и закройте брифинг. Если метки ещё не появились, откройте подготовку и вернитесь на карту. Для ранних сохранений нажмите на доступную операцию, следующую за пройденной. Движок снова загружает старую видимость при каждом чтении исходного сохранения. Можно сохранить восстановленную карту под отдельным именем. Для повтора с прежним составом армии подойдёт тактическое автосохранение начала нужной миссии, если оно сохранилось.

`restoreReplayMarkers` показывает сюжетные операции до выбранной включительно, убирает их тени и не меняет более поздние метки. Вызывается при клике, формировании резерва и победе. Выбор метки не вызывает автосохранение. При победе в финале скрипт возвращает карту, применяет ограничение КО, показывает все 12 меток, вызывает автосохранение и затем ролик. Перепрохождение использует текущую армию, выдаёт резерв и может заменить одноимённые автосохранения.

В игровой Lua 5.0 с подменой API прошли `tools/tests/replay.lua` и `tools/tests/mog93_map.lua`. Проверены все 12 позиций на старой карте, поражение, повтор ранней операции, порядок вызовов в финале, отключение режима и скрытая операция. Для проверки в игре нужны видимость и кликабельность мечей после закрытия брифинга, загрузка после ролика и сохранность прогресса после повторной победы. В `logs/console.log` искать `W5 replay >>`.

В установленной игре проверено автосохранение после «Горячего приёма». До изменения программный вызов mapOnMouseLeftUp для mission_xxx не вызывал game.showObject. После установки журнал за 21:04:50 зафиксировал 12 вызовов от intro до mission_xxx. Открытие карты сохранило 88 229 КО. При отдельном вызове WTO.beforeCampaignSave с признаком победы в памяти осталось 1 000 КО. В тесте отключено автосохранение карты, контрольная сумма исходного файла не изменилась. Саму победу и переход к ролику тест не воспроизводил.

## Исходное исследование

Дата исследования: 2026-11-11. Игра не запускалась, файлы игры и мода не менялись (кроме этого отчёта).
Вспомогательные скрипты (Perl, т.к. Python на машине не установлен): `C:\Users\369E~1\AppData\Local\Temp\claude\4375e1345573060d\3577204a-5340-4f1a-af4d-60e18b168581\scratchpad\r5\` (`dumpx.pl` — дамп Excel-XML, `strs.pl` — строки из бинарников, `xref.pl`/`fn2.pl` — ссылки кода на строки и поиск вызывающих функций).

Обозначения достоверности: **[факт]** — прочитано в файле; **[бинарь]** — выведено из строк/ссылок в `game.dll` без дизассемблера; **[гипотеза]** — требует проверки в игре.

---

## 0. Короткий ответ

1. Доступность миссий — это **видимость 3D-объектов «мечей» (`ifc__swordNN`) на глобальной карте**. Ею управляет только Lua (`basis\scripts\global_map.lua`): `game.showObject` / `game.hideObject`. Видимость сериализуется в сейв глобальной карты. Отдельного списка «пройдено/доступно» в данных нет.
2. `ALL_MISSIONS_AVAILABLE = true` **не даёт перепрохождения**: он лишь не прячет мечи при старте *новой* кампании. После победы пройденная миссия всё равно прячется (`game.hideObject(objName)`), на существующие сейвы флаг не влияет.
3. Перепрохождение **уже есть в ванили без всяких правок**: игра после каждой миссии сама делает два именованных автосейва — `Автосохранение - Операция "X"` (старт тактики) и `Автосохранение - Операция "X" завершено` (глобальная карта после победы). В профиле пользователя они лежат за все 8 пройденных миссий.
4. Рекомендуемая доработка — маленькая правка `global_map.lua` (не прятать пройденные миссии и «доставать» их в уже идущих кампаниях) под новым флагом в `constants.lua`. Альтернатива «без кода» — штатный dev-режим `DEMO = true`.

---

## 1. `constants.lua` и где используются константы

Файл: `D:\Games\Warfare\basis\scripts\lua\constants.lua` [факт]

```lua
TANK = "tank"
CAR = "car"
HELI = "heli"
SQUAD = "squad"
PLAYER = "usa"
OBJECT_DONE_SUFFIX = "_shadow"
DEMO = false
DEMO_MISSIONS = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 }
ALL_MISSIONS_AVAILABLE = false
```

| Константа | Где используется | Смысл |
|---|---|---|
| `TANK/CAR/HELI/SQUAD` | `lua\tools.lua` → `addUnit()` | тип юнита для `game.add*Reserve` |
| `PLAYER` | `global_map.lua` → `mapOnOkButton` | сторона игрока в `game.enterTacticalMap(PLAYER, spawnName)` |
| `OBJECT_DONE_SUFFIX` | `global_map.lua` → `mapOnStart`, `showNextMissionObjects` | суффикс объекта-«тени» пройденной миссии (`ifc__swordNN_shadow`) |
| `DEMO`, `DEMO_MISSIONS` | `global_map.lua` → `mapOnStartMissionSpecific` | dev/демо-режим: показать перечисленные миссии, сюжетную цепочку не вести |
| `ALL_MISSIONS_AVAILABLE` | `global_map.lua` → `mapOnStart` (единственное место) | не прятать мечи миссий при старте кампании |

Поиск по всему `basis\` (lua/txt/xml/triggers): `ALL_MISSIONS_AVAILABLE` и `DEMO_MISSIONS` встречаются **только** в `scripts\global_map.lua` и `scripts\lua\constants.lua`. В `spawns.lua`, `tools.lua`, `gm_effects.lua`, `triggers.lua`, `autoexec.lua` их нет. В строках `game.dll`/`logic.dll`/`warfare.exe` имён `ALL_MISSIONS_AVAILABLE`, `DEMO`, `Missions`, `HiddenMissions` нет — т.е. это чисто Lua-логика, движок о них не знает [бинарь].

### Мод против игры

| Файл | `D:\Games\Warfare` | `D:\Games\Warefare Tactical Overhaul` |
|---|---|---|
| `scripts\lua\constants.lua` | `ALL_MISSIONS_AVAILABLE = false` | **`ALL_MISSIONS_AVAILABLE = true`** (единственное отличие, так с первого коммита `8b40857`) |
| `scripts\lua\constants_original.lua`, `constants — оригинал.lua` | — | `false` (ванильные копии) |
| `lua\spawns.lua`, `tools.lua`, `gm_effects.lua` | — | побайтно совпадают с игрой |
| `scripts\global_map.lua`, `scripts\triggers.lua` | есть | **в моде отсутствуют** (не менялись) |
| `basis\userexec.lua` | **нет** | есть: `spawn_name = 'mission_camp'` |
| `species\spawns.xml` | лимиты ванильные (напр. `mission_camp`: `infantry:4, light_vehicle:2, armored_transport:1`) | лимиты мода (`infantry:3, light_vehicle:1`, …) |

Следствие: установка мода «как есть» включает `ALL_MISSIONS_AVAILABLE = true` — при новой кампании на карте сразу видны все 12 мечей (см. §5). Если это не задумано для релиза — в моде флаг стоит вернуть в `false`.

### `autoexec.lua` и `userexec.lua`

`D:\Games\Warfare\basis\autoexec.lua` [факт]: задаёт `spawn_name = spawns[4]`, `global_map = "sa"`, затем `loadfile("basis/userexec.lua")` и ветвится по **командной строке**:

```lua
if (string.find(cmdLine, "%-%-loadtm") ~= nil) then
	game.enterMainMenu()
	game.enterGlobalMap(global_map)
	addMissionReserve(missionName)          -- missionName нигде не задан → nil → ERROR в лог, резерв пуст
	game.enterTacticalMap("usa", spawn_path..spawn_name..spawn_ext)
elseif (string.find(cmdLine, "%-%-loadgm") ~= nil) then
	game.enterMainMenu()
	game.enterGlobalMap(global_map)
else
	game.enterLogoVideo()
end
```

Важно: `spawn_name` из `userexec.lua` работает **только при запуске `warfare.exe --loadtm`**. При обычном запуске (лаунчер `Launcher\profile.lsf` запускает `bin\outrelease\warfare.exe` с `arguments = ""`) переменная ни на что не влияет. Строка «Быстрый тест» в `docs\Warfare_Modding_Memo.md` §7 это не оговаривает. Список `spawns[]` в autoexec устаревший (dev): `spawns[1] = "mission_castle"`, `[8] = "missionN"` и т.п. — к порядку кампании отношения не имеет.

---

## 2. `basis\scripts\global_map.lua` — логика кампании

Файл в cp1251, 181 строка. Подключается движком как «events»-скрипт глобальной карты (`global_maps.xml`, колонка `events = global_map`). В начале делает `dofile` для `constants.lua`, `spawns.lua`, `reserves.lua`, `tools.lua`.

### 2.1 Порядок миссий — `lua\spawns.lua`

```lua
Missions = {
	[1] = "intro", [2] = "mission_camp", [3] = "a3_region", [4] = "mission3a",
	[5] = "region1", [6] = "mission11a", [7] = "missionN2", [8] = "mission_airport",
	[9] = "missionN3", [10] = "mission3c", [11] = "mission3c2", [12] = "mission_xxx",
}
HiddenMissions = { "missionN", "mission3b", "mission_port", "mission_urban_coast", "mission_castle" }
```

Следующая миссия — `tools.lua`:

```lua
function getNextMission(lastMission)
    for index, missionName in pairs(Missions) do
		if (missionName == lastMission) then
			return Missions[index + 1]
		end
    end
	return nil
end
```

Порядок кампании **строго линейный и задаётся только этим массивом**. Колонки «next mission» в XML нет.

### 2.2 Обработчики (вызываются движком по имени)

| Функция | Кто вызывает [бинарь] | Что делает |
|---|---|---|
| `mapOnStart()` | движок, строкой `mapOnStart()\nmapOnStartMissionSpecific("<X>")\n` при **создании новой** глобальной карты | включает эффекты (`gm_effects.lua`), прячет все `_shadow`, прячет мечи миссий (если не `ALL_MISSIONS_AVAILABLE`), прячет `HiddenMissions` |
| `mapOnStartMissionSpecific(lastMission)` | движок (там же) и сам Lua из `mapOnLeaveTacticalMap` | продвижение сюжета + `game.autoSaveGlobalMap()` |
| `mapOnMouseLeftUp(missionName)` | движок при клике по мечу | центрирует камеру на миссии |
| `addMissionReserve(missionName)` | движок (`addMissionReserve("…")`) при формировании магазина | вызывает `Reserves[missionName]()` из `reserves.lua` |
| `mapOnOkButton(missionName)` | движок по кнопке запуска операции | `game.enterTacticalMap(PLAYER, "spawns/"..missionName..".spawn")` |
| `mapOnLeaveTacticalMap(victory, currentMission)` | движок (`mapOnLeaveTacticalMap(true|false,"…");`) при выходе с тактики | возврат на карту / финальный ролик |

Ключевые фрагменты:

```lua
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
	for index, hiddenMissionName in pairs(HiddenMissions) do
		hide(hiddenMissionName, true)
	end
end
```

```lua
function showNextMissionObjects(lastMission)
	local nextMission = nil
	if not(isValid(lastMission)) then
		-- "Starting New Campaign"
		nextMission = Missions[1]
	else
		-- "<MISSION> >> hiding completed mission"
		local objName = game.getObjectName(lastMission)
		game.showObject(objName..OBJECT_DONE_SUFFIX)   -- показать «тень» пройденной
		game.hideObject(objName)                       -- СПРЯТАТЬ пройденную ← причина, почему нельзя переиграть
		nextMission = getNextMission(lastMission)
	end
	if (isValid(nextMission)) then
		local object_pos = game.getObjectPos(nextMission, true)
		game.showObject(nextMission, true)             -- открыть следующую
		game.setCameraPos(object_pos.x, object_pos.y)
	else
		console.log("WARNING::global_map.lua >> mapOnStartMissionSpecific() >> End of Campaign Reached")
	end
end
```

```lua
function mapOnStartMissionSpecific(lastMission)
	if ((DEMO == true) and (DEMO_MISSIONS ~= nil)) then
		for index, id in pairs(DEMO_MISSIONS) do
			game.showObject(Missions[id], true)
		end
		local pos = game.getObjectPos(Missions[DEMO_MISSIONS[1]], true)
		game.setCameraPos(pos.x, pos.y)
	else
		showNextMissionObjects(lastMission)
	end
	-- Сохраним глобальную карту сразу после изменения, для возврата на нее с тактической
	game.autoSaveGlobalMap()
end
```

```lua
function mapOnLeaveTacticalMap(victory, currentMission)
	...
	-- Если больше миссий нет
	if (victory and getNextMission(currentMission) == nil) then
		game.enterEndVideo()
	else
		-- Выходим на сохраненную ранее глобальную карту
		game.returnToGlobalMap()
		if (victory) then
			-- Если победили, то выполним действия для продвижения по сюжету
			mapOnStartMissionSpecific(currentMission);
		end
	end
end
```

Что из этого следует:

- **Доступна миссия ⇔ её меч виден.** Никаких проверок «можно ли запускать» в `mapOnOkButton` нет: кликнул видимый меч → брифинг → магазин → `enterTacticalMap`.
- **По завершении миссии**: загружается автосейв глобальной карты (сделанный до миссии), затем Lua показывает тень пройденной, прячет её меч, показывает меч следующей и снова делает автосейв.
- **При поражении** — только `returnToGlobalMap()`: карта в том же виде, миссия остаётся доступной.
- **Победа в `mission_xxx`** (у неё нет следующей) → `game.enterEndVideo()`; `mapOnStartMissionSpecific` не вызывается, автосейв «… завершено» для неё не создаётся.
- Функция `game.getObjectName(mission)` переводит sysname миссии в имя объекта карты (через `spawns.xml`, колонка `global_map_object`); второй аргумент `true` у `showObject/getObjectPos` означает «передано имя миссии, а не объекта».

### 2.3 Что такое `sword01…sword17`

Это **не миссии, а имена 3D-объектов-меток на модели глобальной карты**. В сейве глобальной карты видны сущности `ifc__sword01 … ifc__sword16`, у каждой ещё `ifc__swordNN_highlight` и `ifc__swordNN_shadow` [факт: строки в `progress.sav`]. Привязка «миссия → меч» — колонка `global_map_object` в `spawns.xml` (§3).

Ключи `sword12, sword14, sword15, sword16, sword17` в `reserves.lua` (в конце файла, каждый — `addSquad("us_engineer")`) — рудимент разработки: движок вызывает `addMissionReserve` с sysname миссии, а не с именем меча, так что при нормальной игре эти ключи не срабатывают [гипотеза, по форме вызова `addMissionReserve("` + имя миссии].

### 2.4 Новости, брифинг, магазин, «конвой»

- **Брифинг**: `scripts\ui\GlobalBrief.txt` (виджеты `MissionName`, `GlobalBrief`, `GlobalObjectives`, `GlobalMap`, кнопки `GlobalBriefYes`/`GlobalBriefNo`). Тексты — `locale\global_map_missions.xml` (`sysname | hint | briefing | objectives`), картинка — `ui/pictures/BriefingMaps/…`. Привязан к sysname миссии, поэтому для переигрываемой миссии покажется её же брифинг.
- **Новости**: бегущие строки `GlobalNews.txt` (`NewsMessage*`, `CriticalMessage*`), тексты — `locale\global_map_news.xml` (`text | type(normal/critical) | after_mission`). Колонка `after_mission` привязывает новость к «последней пройденной миссии», имя которой движок хранит в сейве (§4). Параметры скорости `news_speed`, `critical_speed` — `scripts\global_map\strip.xml`.
- **Магазин**: `GlobalShop.txt` — три списка `Reserve` / `Garrison` / `Vanguard`, счётчики по классам, `CommandPointsAmount`. По тексту подсказок (`locale\strres.xml`):
  - Резерв: «силы, которыми располагает командование для данной операции. **Состав резерва обновляется перед каждой операцией**», покупка стоит «Командных очков», возврат в резерв начисляет КО;
  - Гарнизон: «ваши собственные силы» (ветераны переходят между миссиями);
  - Боевая группа: ограничена `unit_class_counts`; «после завершения операции силы боевых групп возвратятся в гарнизон».
- **`GlobalConvoy.txt`**: это просто левая панель карты (`GlobalConvoy` — виджет-список, кнопки прокрутки `ConvoyTopB`/`ConvoyBotB`, `GlobalOptionsMenu`). Никакой игровой механики «конвоя» в Lua/таблицах нет.
- `GlobalButtons.txt` (`GlobalButton0..5`, `GlobalUpdate`), `GlobalInfo.txt`, `GlobalMapHint.txt` (подсказка = `hint` миссии) — интерфейсные панели без логики доступности.

### 2.5 Функции движка, доступные из Lua (таблица `game`) [бинарь]

Регистрация в `game.dll` (функция по адресу ~`1003ca60`), по порядку:

`enterMainMenu, enterGlobalMap, enterTacticalMap, enterCredits, enterStartVideo, enterEndVideo, enterLogoVideo, leaveTacticalMap, loadSavedGame, saveGame, loadSpawn, makeScreenshot, win, lose, autoSaveGlobalMap, returnToGlobalMap, autoSaveTacticalMap, returnToTacticalMapStart, loadGameProgressAutosave, setCameraPos, setCameraProperties, spawnTank, spawnBuilding, selectEntity, move, attack, stop, getSelectedEntities, getAllEntities, exit, haveToRestart, enableFogOfWarRendering, enableHideInvisible, getPrototypeTableName, getPrototypeName, createUnitGroup, selectUnitGroup, pause, getEntityPos, beginCampaign, endCampaign, beginMission, endMission, showObject, hideObject, getObjectPos, getObjectName, getCameraPos, showGroup, hideGroup, showEffect, hideEffect, spawnCar, spawnSquad, disappear, getAvailableAmmo, enableAmmo, deploy, isDeployed, changeFormation, getCurrentFormation, squadEnter, squadLeave, getSquadContainer, canSquadEnter, flyUp, land, isLanded, getLandHeight, isSoldier, isSquad, isBuilding, isTank, isCar, isHeli, getEntityByName, getEntityName, getEntitiesByGroupName, getZoneByName, getZoneRandomPoint, spawnHeli, addTankReserve, addHeliReserve, addCarReserve, addSquadReserve, getZoneInfo, enableZone, forceRefreshZone, showZoneCallRegion, showZone` (+ `addTimerTrigger`, `addEnemyInZoneTrigger`, `startVtuning` из скриптов).

Чего **нет**: функции «виден ли объект»/«пройдена ли миссия», чтения/записи произвольного состояния кампании. Lua — версии 5.0 (`lua_open`, синтаксис `for x in table do` в `triggers.lua`), подключены только `base, math, string, table` — библиотек `io`/`os` нет, записать файл из Lua нельзя. Значит, **Lua не может сам хранить «список пройденного»**; единственный носитель состояния — видимость мечей в сейве и аргумент `lastMission`.

Командная строка: `--loadtm`, `--loadgm`, `--mipdetails` (обрабатываются в `autoexec.lua`). Консольные переменные: `game.enableTriggers`, `game.skipDialogs`, `game.gameDifficulty`, `game.useTestTables` и др. Есть скриптовая консоль (`scripts\ui\ScriptConsole.txt`, класс `ScriptConsoleMenu`, автозагрузка `basis\console\*.lua` с `cheats.*`), но как она открывается в релизной сборке — не установлено (в `hotkeys.xml` привязки нет).

---

## 3. Таблицы и UI

### 3.1 `species\global_maps.xml` [факт]

Одна карта: `sysname=sa`, `mesh=global_map.mld`, `zone_mesh`, `zone_border_mesh`, `roads_mesh`, `railroads_mesh`, `animation=global_map_anim`, **`events=global_map`** (→ `scripts\global_map.lua`).

### 3.2 `species\global_map_zones.xml` [факт]

32 зоны `region_01…region_32`: `global_map=sa`, `tactical_map` (`game.land`/`test.land`), `neighbour_zones`, `force` (usa/riot/royal_family/arabian_rebel/civilian), `base_population=12345`, `cp_per_turn=12`, `oil_level=123`, `buildings`, `actions=attack, defence`. Значения-заглушки одинаковы во всех строках — это остаток задуманного стратегического режима; на доступность миссий не влияет.

### 3.3 `species\spawns.xml` — все колонки [факт]

`sysname | picture | unit_class_counts | unit_class_counts_easy | base_points | base_points_easy | bonus_points | bonus_time | global_map_object | rocket_strike | bomb_strike | missile_strike`

Колонок «следующая миссия», «условие открытия», «пройдена» **нет**. Значения в игре (`D:\Games\Warfare`):

| sysname | меч | base_points (норм/лёгк) | bonus_points / bonus_time | лимиты `unit_class_counts` | авиаудары |
|---|---|---|---|---|---|
| intro | sword01 | 1750 | 600 / 60 | — | — |
| mission_camp | sword02 | 500 | 2000 / 80 | inf 4, light 2, apc 1 | — |
| a3_region | sword03 | 3500 | 2000 / 80 | inf 4, light 2, apc 2, combat 1 | — |
| mission3a | sword04 | 7000 | 2000 / 120 | inf 4, light 2, apc 2, combat 1 | — |
| region1 | sword05 | 7000 | 2000 / 120 | inf 6, tank 2, light 2, apc 2, combat 2 | a10:6, f117:8, f16:4 |
| mission11a | sword06 | 14000 | 4000 / 120 | — | — |
| missionN2 | sword11 | 1500 | 2000 / 120 | — | — |
| mission_airport | sword14 | 4000 | 2000 / 120 | inf 5, tank 2, light 2, apc 2, combat 2 | a10:7, f117:3, f16:3 |
| missionN3 | sword09 | 5000 | 2000 / 120 | — | a10:2, f117:2, f16:2 |
| mission3c | sword12 | 4000 | 2000 / 120 | inf 5, остальное 0 | — |
| mission3c2 | sword13 | 4000 | 2000 / 120 | — | — |
| mission_xxx | sword07 | 10000 | 2000 / 120 | — | a10:6, f117:6, f16:4 |
| missionN / mission3b / mission_port / mission_urban_coast / mission_castle | sword08 / 10 / 15 / 16 / 17 | — | — | — | — |

(В моде лимиты `unit_class_counts` изменены, остальное совпадает.) Таблицу читает `logic.dll` (строки `base_points`, `base_points_easy`, `bonus_points`, `bonus_time`, `unit_class_counts*`, `*_strike`). Очки заданы **на миссию**, т.е. при повторном запуске миссии выдаются заново; переносится ли остаток КО между миссиями — не проверено.

### 3.4 `locale\global_map_missions.xml`

12 строк, `sysname | hint (Операция "…") | briefing | objectives`. `hint` используется и в названиях автосейвов (`autosave_global` = «Автосохранение - %s завершено», `autosave_tactical` = «Автосохранение - %s» в `locale\strres.xml`).

### 3.5 Меню

- `MainMenuCorner.txt`: `GameCampaignButton`, `CampaignContinueButton` (→ `game.loadGameProgressAutosave()` [бинарь]), `CampaignNewButton`, `CampaignLoadrButton`, `MainProfileButton`…
- `MainProfile.txt`: `CurrentProfile` (edit), `ProfilesList`, `New`, `Load`, `Back`, `delete`.
- `LoadMenu.txt` / `MainLoad.txt` / `SaveMenu.txt`: `SavesList`, `SaveScreenshot`, `OkButton` (→ `game.loadSavedGame("…")`), `DeleteButton`.
- `InGameMenuGlobal.txt`: меню на глобальной карте — `Load`, `Save`, `Options`, `BackToMenu`, `ResumeGame`. **С глобальной карты можно вручную сохраняться и грузиться.**

Экрана «выбор миссии» в игре нет, и добавить новый экран без правки бинарников нельзя (имена UI-файлов и виджетов зашиты в `game.dll`).

---

## 4. Профили и сохранения

Игра на этой машине **запускалась** (последние сейвы от 2026-08-09), хотя папка `D:\Games\Warfare` переустановлена 2026-11-11. В самой папке игры `appdata\` нет.

| Что | Где |
|---|---|
| Корень данных пользователя | `C:\Users\<user>\Documents\Warfare\` |
| Указатель текущего профиля | `Documents\Warfare\profiles\current` (текст, 32 символа — имя папки профиля) |
| Профиль | `Documents\Warfare\profiles\<hash>\` : `name.txt` (имя профиля, здесь имя ПК), `gameoptions.xml` (текстовый XML, в т.ч. `game.gameDifficulty`) |
| Сейвы | `…\<hash>\saves\<hash>.sav` — 115 шт. |
| Автосейв прогресса («Продолжить») | `…\<hash>\saves\game_progress\progress.sav` |
| Скриншоты сейвов | `Documents\Warfare\textures\appdata\profiles\<hash>\saves\<hash>.dds` |
| Прочее | `C:\ProgramData\Warfare\PathToRoot.txt` → `D:\Games\Warfare` |
| `%APPDATA%`, `%LOCALAPPDATA%`, `Saved Games`, VirtualStore | папок Warfare нет |

Пути в бинарнике: `appdata\profiles\`, `/name.txt`, `current`, `\saves`, `\game_progress\progress.sav`, `.sav`, `appdata\textures\` (виртуальный `appdata` смонтирован на `Documents\Warfare`).

**Имена папок и файлов** = MD5 от названия (UTF-8), каждые 4 байта записаны в обратном порядке. Проверено: `md5("8_10") = 126adb36 989090ed …` → файл `36db6a12ed909098…sav`; `md5("DESKTOP-S6URQRB") = ccc5ca5c …` → папка `5ccac5cc…`. Значит, сейв с тем же названием **перезаписывает** прежний.

**Формат `.sav` — бинарный**: `<название UTF-8>\0`, для тактических далее `<sysname миссии>\0`, сигнатура `glgc`, таблица имён классов (`[Galileo.Essence.EntityFacets]`, `[Leonardo.GlobalMapViewFacet]`, `[Leonardo.UnitPoolFacet]` …) и сериализованные сущности. Размеры: сейв глобальной карты ≈ 0,73 МБ, тактический 10–38 МБ.

Что лежит в сейве глобальной карты (строки в `progress.sav`):
- весь пул юнитов игрока (`UnitPoolFacet`: `us_infantry_01`, `us_rangers_sniper_01`, `us_mg_team_01`, экипажи, техника — т.е. гарнизон/ветераны);
- сущности мечей `ifc__sword01…16` + `_highlight` + `_shadow` (их видимость = прогресс кампании);
- **имя последней пройденной миссии** одной строкой (в `progress.sav` по смещению `0x203f` — `mission_airport`; в автосейвах «… завершено» — `intro`, `mission_camp`, `a3_region`, `mission3a`, `region1`, `mission11a`, `missionN2`, `mission_airport` соответственно).

**Автосейвы игры** (в профиле присутствуют за все 8 пройденных миссий):

| Название | Тип | Когда создаётся |
|---|---|---|
| `Автосохранение - Операция "X"` | тактика, 10–37 МБ | в начале миссии X (после магазина) — `game.autoSaveTacticalMap()` |
| `Автосохранение - Операция "X" завершено` | глобальная карта, 0,73 МБ | после победы в X — `game.autoSaveGlobalMap()` из `mapOnStartMissionSpecific` |
| `Progress Autosave` (`game_progress\progress.sav`) | глобальная карта | там же; грузится кнопкой «Продолжить» |

Внутренние имена слотов: `Autosave Global`, `Autosave Tactical`, `Progress Autosave`.

### `predefined_saves` в «Гостомеле»

`D:\Games\Pacs from Gostomel\predefined_saves\testSkipSave.sav` (28 КБ, бинарный; начало: `test\0 … spawns/global_map_1.sws … rus_vdv_razvedka …`). На него ссылается `D:\Games\Pacs from Gostomel\scripts\invs.xml`: параметр `skipTutorialSaveFile = predefined_saves/testSkipSave.sav` — «путь к сейву относительно папки basis, который нужно загрузить, если игрок решил проигнорировать [обучение]». То есть это готовое состояние кампании, которое новый движок сам подгружает при пропуске обучения.

Применимость к Warfare 2008: **напрямую нет**. В `game.dll`/`logic.dll` нет ни `skipTutorialSaveFile`, ни `predefined`; `game.loadSavedGame` работает с сейвами текущего профиля. Как идея — применимо ограниченно: можно распространять набор готовых сейвов глобальной карты («перед миссией N»), копируя их в `Documents\Warfare\profiles\<md5(имя профиля)>\saves\` под именами `md5(название)`. Минусы: нужен установщик, знающий имя профиля; сейв жёстко привязан к таблицам юнитов (смена `squads.xml`/`humans.xml` в моде может его сломать); формат закрыт.

---

## 5. Что реально происходит при `ALL_MISSIONS_AVAILABLE = true`

Единственное место использования — `mapOnStart()`: `hide(missionName, not(ALL_MISSIONS_AVAILABLE))`.

**Когда вызывается `mapOnStart`** [бинарь]. В `game.dll` есть одна строка-шаблон `mapOnStart()\nmapOnStartMissionSpecific("` + имя + `")\n`. Её исполняет функция `100514d0`, у которой единственный вызывающий — `10030e86`, сразу после строки `Loading global map...` (создание новой глобальной карты, `game.enterGlobalMap`). Инициализация UI карты (`10050a10`) вызывается из двух мест (`10030dcb` — новая карта, `1003bf0e` — путь загрузки сейва), а функция со стартовым скриптом — только из первого. Вывод: **при загрузке сейва и при `returnToGlobalMap()` стартовый скрипт не выполняется**, видимость мечей берётся из сейва. Это согласуется и с логикой Lua (после `returnToGlobalMap()` скрипт сам зовёт `mapOnStartMissionSpecific`).

Итог по флагу:

| Вопрос | Ответ |
|---|---|
| Все миссии открыты сразу? | Да, но **только в новой кампании**: видны все 12 мечей (5 `HiddenMissions` всё равно спрятаны). В уже существующих сейвах ничего не меняется. |
| Можно повторно запустить пройденную? | **Нет.** После победы `showNextMissionObjects` всё равно делает `game.hideObject(objName)` и показывает `_shadow`. Флаг позволяет только прыгать вперёд. |
| Порядок сюжета | Не соблюдается: можно начать с любой. После победы в миссии M открывается (уже и так открытая) M+1, камера прыгает на неё, движок запоминает M как «последнюю» — новости (`after_mission`) и название автосейва идут от M. |
| Победа в `mission_xxx` | Сразу финальный ролик (`enterEndVideo`), даже если остальные не пройдены. |
| Армия/ветераны | Сохраняются как обычно (пул юнитов в сейве карты). Но, начав с поздней миссии, игрок приходит с пустым гарнизоном и только с резервом этой миссии из `reserves.lua`. |
| Очки | `base_points` выдаются по таблице на каждую миссию. |

То есть `ALL_MISSIONS_AVAILABLE` — это dev-флаг «пропуск миссий», а не «перепрохождение».

**`DEMO = true`** ближе к цели: `mapOnStartMissionSpecific` при каждом вызове показывает все миссии из `DEMO_MISSIONS` и **не вызывает** `showNextMissionObjects` — пройденные не прячутся, тени не появляются. Срабатывает и в старой кампании — после следующей победы (тогда вызывается `mapOnStartMissionSpecific`).

---

## 6. Варианты реализации (без правки бинарников)

### Вариант 0. Ничего не править — штатные автосейвы

Меню «Загрузить» → `Автосохранение - Операция "X"` (переиграть X с той же боевой группой) или `Автосохранение - Операция "X−1" завершено` (выйти на карту перед X, заново собрать группу).

- Плюсы: ноль риска, работает уже сейчас, честная экономика/ветераны «на тот момент».
- Минусы: это откат, а не возврат — более поздний прогресс не переносится; для `intro` нужен новый старт кампании; после переигрывания M автосейв «M завершено» и `progress.sav` перезаписываются; игрок может удалить автосейвы; тактический автосейв содержит **старое** состояние карты — правки мода в `.spawn/.triggers` в нём не появятся (в сейве глобальной карты миссия стартует из актуальных файлов).
- Стоит описать в README как основной «официальный» способ.

### Вариант A. `DEMO = true` (одна строка в `constants.lua`)

`DEMO = true`, `ALL_MISSIONS_AVAILABLE` можно оставить `false`.

- Эффект: все 12 миссий всегда видны и запускаются в любом порядке, пройденные не исчезают.
- Побочные эффекты: сюжетный порядок снят полностью (открыты и ещё не пройденные); нет отметок «пройдено»; камера после каждой победы уезжает на `Missions[1]`; победа в `mission_xxx` → финальный ролик; в старом сейве заработает только после следующей победы.
- Риск: низкий (ванильная ветка кода), но это «режим песочницы», а не кампания.

### Вариант B (рекомендуется). Правка `global_map.lua`: пройденные миссии остаются доступными

Новый флаг в `constants.lua`:

```lua
REPLAY_COMPLETED_MISSIONS = true
```

В `global_map.lua`, в `showNextMissionObjects`, ветка `else` (вместо безусловных `showObject(_shadow)` + `hideObject`):

```lua
local objName = game.getObjectName(lastMission)

if (REPLAY_COMPLETED_MISSIONS == true) then
	-- пройденные миссии остаются на карте; заодно возвращаем уже спрятанные
	-- (починка кампаний, начатых до установки правки)
	for index = 1, table.getn(Missions) do
		game.showObject(Missions[index], true)
		if (Missions[index] == lastMission) then
			break
		end
	end
else
	game.showObject(objName..OBJECT_DONE_SUFFIX)
	game.hideObject(objName)
end

nextMission = getNextMission(lastMission)
```

(Lua 5.0: оператора `#` нет, использовать `table.getn`. Файл в cp1251 — сохранять в той же кодировке.)

Почему это корректно при линейной кампании: если пройденные никогда не прячутся, видимое множество всегда `{1 … L+1}` (L — самая дальняя пройденная). При переигрывании M ≤ L скрипт покажет `1…M` и `M+1` — они и так видны, «фронт» L+1 не теряется. Сюжетный порядок для непройденных сохраняется.

Что править:
1. `basis\scripts\lua\constants.lua` — добавить флаг; **вернуть `ALL_MISSIONS_AVAILABLE = false`** в моде.
2. `basis\scripts\global_map.lua` — фрагмент выше. Файла в моде сейчас нет → добавить его в репозиторий мода (скопировать из игры и править).
3. (Опционально) финал: чтобы после `mission_xxx` тоже остался сейв карты со всеми миссиями, в `mapOnLeaveTacticalMap` для последней миссии сначала `game.returnToGlobalMap(); mapOnStartMissionSpecific(currentMission)`, затем `game.enterEndVideo()`. Порядок переключения состояний движка здесь не проверен — делать отдельным шагом после теста основного.

Побочные эффекты:
- **Сюжет/новости**: движок запоминает последней ту миссию, которую только что выиграли; после переигрывания M лента новостей (`after_mission`) откатится к новостям M, автосейв `Операция "M" завершено` и `progress.sav` перезапишутся (уже с новым, более полным состоянием — прогресс не теряется).
- **Камера** после переигрывания M прыгнет на M+1 (косметика; можно не двигать камеру, если `nextMission` уже был открыт — но Lua этого узнать не может, так что либо терпеть, либо убрать `setCameraPos` под флагом).
- **Экономика**: повторный запуск снова даёт `base_points`/`bonus_points` миссии и обновлённый резерв из `reserves.lua`; ветераны копят опыт на лёгких ранних миссиях, потери — постоянны. Это «фарм», сознательная цена режима. Лимиты `unit_class_counts` ранних миссий ограничивают, сколько поздней техники туда можно взять.
- **Отметка «пройдено»**: тень `_shadow` в режиме перепрохождения не показываем (неизвестно, перекрывает ли она клик по мечу). Можно попробовать показывать и тень, и меч — только после проверки в игре.
- **Сейвы**: формат не меняется; старые сейвы совместимы. В кампании, начатой до правки, ранние миссии появятся после **следующей победы** (или после загрузки сейва тактики и победы) — до этого скрипт на карте не вызывается.
- Финальная миссия без п.3 по-прежнему ведёт в ролик без нового сейва карты; к карте можно вернуться через `Автосохранение - Операция "Горячий приём" завершено`.

Риск: низкий. Используются только уже применяемые в этом же файле вызовы (`game.showObject(name, true)`), удаляется один `hideObject`.

### Вариант C. Запуск миссии в обход кампании (`userexec.lua` + `--loadtm`)

`basis\userexec.lua`: `spawn_name = 'mission3a'`, ярлык `warfare.exe --loadtm`.

- Эффект: сразу тактическая карта выбранной миссии.
- Побочные эффекты: гарнизона/ветеранов нет; `addMissionReserve(missionName)` в autoexec получает `nil` → резерв пустой (можно дописать в `userexec.lua` `missionName = spawn_name`, тогда резерв миссии добавится, но магазин не показывается — попадут ли юниты на карту, не проверено); после победы `mapOnLeaveTacticalMap` поведёт сюжет от этой миссии на свежесозданной карте. Требует ярлыка с параметром на каждую миссию.
- Риск: средний; годится для тестов мода, не для игрока.

### Вариант D. Набор готовых сейвов (идея `predefined_saves`)

Положить в мод сейвы глобальной карты «перед миссией N» и скрипт установки в `Documents\Warfare\profiles\<md5>\saves\`. Риск высокий (привязка к таблицам юнитов, закрытый формат, зависимость от имени профиля). Не рекомендуется.

### Рекомендация

**Вариант B** как основная функция мода + описать в README **вариант 0** как способ «переиграть честно, с армией того времени». Вариант A держать как отладочный переключатель. `ALL_MISSIONS_AVAILABLE` в моде вернуть в `false`.

---

## 7. План проверки в игре

Подготовка: скопировать папку `Documents\Warfare\profiles` в резерв; сделать бэкап `constants.lua` и `global_map.lua` в игре. Смотреть `console.log` (строки `>> hiding completed mission`, `Activating next mission >>`) в логе/консоли, если доступны.

1. **Базовая проверка флага (без правок кода)**: `ALL_MISSIONS_AVAILABLE = true` → «Новая кампания» → убедиться, что видны 12 мечей; пройти `intro` → меч `intro` исчез, появилась тень (подтверждение §5). Затем загрузить старый сейв карты → состав мечей не изменился (подтверждение, что флаг не действует на сейвы).
2. **Вариант B, новая кампания**: флаги `ALL_MISSIONS_AVAILABLE = false`, `REPLAY_COMPLETED_MISSIONS = true`. Новая кампания → виден только `intro`. Пройти → видны `intro` и `mission_camp`. Кликнуть `intro` → брифинг «Нить судьбы» → магазин → миссия стартует.
3. **Переигрывание не ломает прогресс**: пройти `mission_camp` (видны 1–3), переиграть `intro` и победить → на карте по-прежнему 1–3; проверить гарнизон (опыт/потери сохранились), состав резерва и КО в магазине `a3_region`.
4. **Поражение/выход** из переигрываемой миссии → карта без изменений.
5. **Существующая кампания**: загрузить `Автосохранение - Операция "Мертвец" завершено` → ранние миссии ещё скрыты (ожидаемо) → пройти `missionN3` → должны появиться все мечи 1–10.
6. **Сейвы**: после п.3 проверить «Продолжить» (`progress.sav`), ручное сохранение/загрузку на карте, что автосейв `… "Нить судьбы" завершено` перезаписался и грузится.
7. **Новости**: после переигрывания ранней миссии посмотреть бегущую строку (ожидается откат к новостям этой миссии) — решить, приемлемо ли.
8. **Отметки**: при желании включить показ `_shadow` вместе с мечом и проверить, кликается ли меч.
9. **Финал** (если делать п.3 варианта B): пройти `mission_xxx` → ролик проигрывается, после него в списке сейвов есть `Автосохранение - Операция "Месть короля" завершено`, на карте видны все 12.
10. **Регресс**: `REPLAY_COMPLETED_MISSIONS = false` → поведение ванили.

---

## 8. Что не удалось проверить без запуска игры

- Вывод «`mapOnStart` не выполняется при загрузке сейва» сделан по ссылкам на строки и вызовам в `game.dll` без полноценного дизассемблера — подтверждается п.1 плана.
- Что именно движок передаёт как `<X>` в стартовый скрипт и как использует сохранённое имя последней миссии (новости, название автосейва) при переигрывании.
- Перекрывает ли объект `_shadow` клик по мечу; есть ли у меча визуальная разница «доступна/пройдена».
- Точная семантика `base_points`/`bonus_points` (стартовые КО магазина или очки подкреплений в бою) и переносится ли остаток между миссиями.
- Корректность последовательности `returnToGlobalMap()` → `autoSaveGlobalMap()` → `enterEndVideo()` для финала.
- Доступна ли скриптовая консоль в релизной сборке (через неё можно было бы открывать миссии в текущем сейве командой `game.showObject("intro", true)` без ожидания следующей победы).
- Работает ли `--loadtm` в установленной сборке и попадает ли резерв на карту без экрана магазина.
- Сюжетные зависимости внутри `.triggers` (напр. именные юниты, ожидаемые из предыдущей миссии) не анализировались.
