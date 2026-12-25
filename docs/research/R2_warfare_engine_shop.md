# R2. Движок Warfare (2008): предмиссионный магазин, Lua-API, экономика и что из этого годится для «апгрейдов»

Исследование по реальным файлам установленной игры `D:\Games\Warfare` (данные `basis\`, бинарники `bin\outrelease\`).
Игра не запускалась, файлы игры не менялись. Строки из бинарников извлечены скриптом
`...\scratchpad\r2\strs.pl` (ASCII + UTF-16), таблицы species — `...\scratchpad\r2\xdump.pl`.

Пометки достоверности:

- **[факт]** — видно прямо в файле/строках бинарника/руководстве (`Manual.pdf`).
- **[вывод]** — логически следует из фактов, но в работающей игре не проверялось.
- **[не проверено]** — гипотеза, требует теста в игре.

---

## 0. Короткий ответ

1. Отдельной системы апгрейдов, инвентаря, перков, медалей в движке **нет**. В строках `game.dll`/`logic.dll` нет ни `upgrade`, ни `inventory`, ни `medal`, ни `perk` (колонка `perks` в таблицах техники/людей есть, но движок её имя не содержит, то есть не читает).
2. Зато в ванили уже есть ровно тот механизм, которым апгрейды эмулируются: **варианты юнита как отдельные прототипы** (`tank_abrams_base` → `_arm` → `_muss`, `car_hummer_m240` → `_arm` → `_arm2`) со своими модулями брони, мешем, ценой и картинкой, плюс **появление вариантов в резерве по мере кампании** через `reserves.lua`.
3. Постоянный прогресс между миссиями движок ведёт сам: **гарнизон** (юниты игрока), **командные очки (КО)**, **опыт отрядов и экипажей** (6 уровней, `exp_levels.xml`). Всё это сохраняется в `.sav` самим движком.
4. UI-файлы `scripts\ui\*.txt` — только раскладка. Обработчики привязаны в C++ по **именам виджетов**; новую работающую кнопку без патча `game.dll` добавить нельзя.
5. Lua (5.0.2) видит очень мало: может наполнять резерв, показывать/прятать объекты глобальной карты, спаунить юниты; **не может** читать/менять КО, состав гарнизона, параметры юнита и не может писать файлы.

---

## 1. Предмиссионный магазин

### 1.1. Как он устроен (с точки зрения игрока) — [факт], `Manual.pdf`, стр. 5–7, и `basis\locale\strres.xml`

Экран после брифинга — три списка:

| Список (виджет) | Что это |
|---|---|
| `Reserve` — «Резерв» | Силы командования на эту операцию. **Обновляется перед каждой операцией** (это и есть `reserves.lua`). |
| `Garrison` — «Гарнизон» | Собственные силы игрока, переходят из миссии в миссию. |
| `Vanguard` — «Боевая группа» | Кого берём на операцию; после операции возвращаются в гарнизон. |

Цитата из руководства:

> Каждая БЕ имеет свою стоимость, которая выражена в Командных Очках. Командные Очки (далее КО) – это ваш персональный командирский рейтинг, который вы можете заработать исключительно на поле боя, выполняя задачи и убивая врагов. Перетаскивая БЕ из резерва в гарнизон или в боевую группу, вы теряете то количество КО, которое требуется для приобретения данной БЕ. При возврате БЕ обратно в резерв КО возвращается.

Подсказка `tooltip_globalshop_garrison` (strres.xml): «…отправить часть сил в резерв, чтобы получить дополнительные "Командные очки". (Внимание: отправленные в резерв боевые единицы будут недоступны после его обновления.) Операции по замене экипажей, посадке десанта возможны только для сил гарнизона.»

Сообщения отказа (strres.xml): `reinf_nocommandpoints` (не хватает КО), `reinf_noslot` (превышен лимит класса или класс не разрешён на операцию), `reinf_nocrew` (техника без экипажа), `reinf_freeslot_warning`.

### 1.2. Что такое «Manage» — [факт]

- В `GlobalShop.txt` кнопка `Manage` (подсказка `tooltip_shop_manage_button` = «Перейти на экран снаряжения техники»).
- В `GlobalShopUnit.txt` виджет `Manage` 40×40 в правом верхнем углу карточки (в файле `image wrong_texture`, движок подставляет иконку типа БЕ/экипажа).
- Экран `GlobalShopUnitManage.txt`: списки `Technics` (техника гарнизона), `Crew` (слот экипажа), `Passengers` (слоты десанта), `Squads` (доступная пехота и экипажи); заголовки `GS_UM_vehicles/crew/troops/infantry` = «Техника в гарнизоне / Назначенный экипаж / Назначенный десант / Доступные отряды».

Руководство: «На этом экране вы можете заменить экипаж техники или вообще оставить технику без экипажа (для последующего списания в резерв). Также, если у техники есть десантный отсек, то вы можете назначить десант…»

То есть «Manage» — это **не** апгрейд-экран, а экран «экипаж + десант». Но он даёт родной для игры приём: **опытный экипаж пересаживается в новую (лучшую) машину**, а старая сдаётся в резерв за КО. Экипаж — отдельный отряд из `squads.xml` (`us_tank_crew_01` цена 300, `us_btr_crew_01` 40, `us_heli_crew_01` 300) со своим профилем опыта.

### 1.3. Формат UI-файлов — [факт]

Табличный текст с табуляцией, шапка: `name  type  region  link  tip  property  value`.
Строка с `name`/`type` открывает виджет, следующие строки с пустыми первыми пятью колонками — его свойства.

- Типы (встречаются в файлах и как строки в `game.dll`): `widget`, `button`, `text_button`, `text`, `list_box`, `progress_bar`, `memo`, `edit`, `slider`, `combobox`, `animated_widget`.
- Свойства (полный список по всем 76 файлам): `align, arrow_click, arrow_select, client_pic, color, direction, down_normal, down_pressed, edit_client_pic, enabled, font, highlight_pic, hl_color, hl_font, image, image_disabled, image_normal, image_pressed, image_pressed_sel, image_selected, item_click, item_height, item_interval, items_type, left_shift, link, list_client_pic, mode, mouse_behaviour, progress_image, read_only, scaled, select_pic, selector_pic, single_line, sound_pressed, sound_selected, text, thumb, thumb_click, thumb_color, tooltip_type, up_normal, up_pressed` (+ в dll ещё `visible_items_num`).
- `text` — ключ из `locale\strres.xml`; колонка `tip` — ключ подсказки; `tooltip_type` = `simple | tactical_text | global_text | global_special | tactical_special | ammunition_text`.

**Свойства «команда/скрипт/обработчик» в формате нет.** Поиск по всем `ui\*.txt` слов `script|lua|command|handler|onclick` даёт только совпадения в именах (`CommandPoints`, `Description`). Привязка идёт по именам виджетов, зашитым в `game.dll`:

```
Cost | Count | Aircraft | Heli | Tank | HeavyVehicle | MediumVehicle | LightVehicle | Infantry |
ZoneSwitchRight | ZoneSwitchLeft | command_points | CommandPointsAmount | CommandPoints |
Qualified | AllUnits | Vanguard | Garrison | Reserve | %d/%d |
reinf_nocommandpoints | reinf_noslot | reinf_nocrew | scripts/species/reinforcements.txt |
scripts/ui/GlobalShopUnitManage.txt | ... | Squads | Technics | GlobalBriefYes | GlobalBriefNo | ...
```

Следствия:

| Что можно без патча | Что нельзя |
|---|---|
| Двигать/менять размер/картинки/шрифты/цвета существующих виджетов; менять подсказки и тексты (через strres). | Добавить кнопку с новым действием: движок не знает её имени, клик ничего не вызовет. |
| Добавить **статичный** `widget`/`text` (картинка, надпись из strres) — например, легенду «★ = улучшенная версия». [вывод: парсер читает произвольные строки; не проверено в игре, что «лишние» виджеты не мешают] | Добавить новый список, панель «улучшения», drag-n-drop слот. |
| Менять `item_height` списков, чтобы помещалось больше карточек. | Вызвать Lua из UI (нет ни свойства, ни триггерного действия). |
| Удалять/переименовывать нельзя: движок ищет виджет по имени, пропажа вероятно приведёт к падению. [вывод] | |

Единственное место, где UI вызывает Lua, — консоль (`ScriptConsole.txt`: `ConsoleEdit`/`ConsoleList`, строка `console.log("` в dll) и жёстко зашитые вызовы из раздела 2.2.

### 1.4. Разбор остальных UI-файлов из задания

| Файл | Содержимое | Вывод |
|---|---|---|
| `GlobalShop.txt` | Фильтры классов `Infantry, LightVehicle, MediumVehicle, HeavyVehicle, Tank, Aircraft, Heli` + счётчики `*Count` (формат `%d/%d`), вкладки `AllUnits`/`Qualified`, списки `Reserve/Garrison/Vanguard` (`item_height 101`), `Manage`, `Ok`, `Cancel`, `CommandPoints`, `CommandPointsAmount`, `TooltipPos`. | Основной экран. |
| `GlobalShopUnit.txt` | Карточка: `Image` (tech_pic), `Name` (командир+позывной), `Unit` (тип), `Rank` (иконка уровня опыта), `Manage` (иконка), `SquadMemberCount`, `Cost`, `PassengerPercent`, `PassengerCount`. | Шаблон элемента списка. |
| `ReinforcementShop.txt` | То же, что GlobalShop, плюс `ZoneSwitchLeft/Right`. | Экран подкреплений в бою (см. 3.4). |
| `ReinforcementCall.txt` | Одна кнопка `Call`. | Кнопка «Доступны подкрепления». |
| `GlobalBrief.txt` | `GlobalBriefYes/No`, `GlobalBrief`, `MissionName`, `GlobalObjectives`, `GlobalMap`. | Брифинг; тексты из `locale\global_map_missions.xml`. |
| `GlobalConvoy.txt` | `GlobalConvoy`, `ConvoyTopB/BotB`, `GlobalOptionsMenu`. | Левая панель глобальной карты (остаток стратегического слоя). |
| `SelectedUnit*.txt` | `picture`, `back%d`, `picture%d`, `SwitchPage`, `Selection`. | Портреты выделенного юнита и десанта в бою. |
| `StatisicAwardsMenu.txt` | `awards_exp`, `awards_epb`, `awards_lp`, `awards_ln`, счётчики убитых по классам `awards_kci/kclv/kcmv/kchv/kct/kch/kca`, `Units`, `awards_squad_pic/name/type`, `Description`, `RankProgress`, `awards_AcceptButton`. | Экран «наград» = опыт/уровень/счёт убийств по отрядам. Класс `Leonardo.AwardStatisticMenu` в `game.dll` есть. Тексты `awards_points = "AWARD POINT:"`, `awards_unit_list = "QUALIFIED UNITS"` не переведены — похоже на недоделанную/отключённую функцию. **[не проверено]**, вызывается ли экран в игре. Медалей как сущности нет. |
| `StatisticAwardsUnit.txt` | Копия карточки магазина без `Cost`. | Элемент списка наград. |
| `Main_new_rank.txt` | `NewRank`, `New_rank_pic_1/2`, `New_rank_text`. | Всплывашка «новый уровень опытности» в бою. |
| `ArmoringView.txt` | ~130 виджетов `tank_/bmp_/mashinka_/gruzo_/vertoleto_infogramm_{b,y,r}_N`. | Схема брони по секторам (цвет = уровень защиты). Тип схемы — колонка `infogramm_type` техники; данные текста — `locale\armor_levels.xml`. |
| `ModulesView.txt` | `Tech_img`, `module_turret/crew/gun/cargo/chassis/engine`. | Индикация состояния модулей (`modules.xml`, колонка `link_to_gui`/`module_type`). |
| `WeaponTooltip.txt` | `Tooltip_title`, `Description`, `Additional`. | Подсказка по оружию (`locale\guns.xml`, `locale\ammunition.xml`). |

Подсказка юнита в магазине (`gm_main_tooltip.txt`: `Tooltip_title`, `Description`, `Additional`) берёт название и описание из `locale\squads.xml` / `tanks.xml` / `cars.xml` / `helicopters.xml` (колонки `sysname | content | description`). Значит, у варианта-«апгрейда» можно дать собственное имя и описание («Абрамс», «Абрамс, Мк.1»), а картинку — `textures\ui\pictures\tech_pic\<sysname>.tga`.

---

## 2. Lua

### 2.1. Среда — [факт]

- `lua.dll`: `Lua 5.0.2`.
- `galileo.dll` импортирует только `luaopen_base`, `luaopen_math`, `luaopen_string`, `luaopen_table`. Библиотек `io`, `os`, `debug`, `loadlib` **нет** → Lua не может писать и читать файлы как данные. Доступны `dofile`/`loadfile`/`loadstring` (база), то есть можно только исполнять `.lua`.
- Скрипты исполняются как корутины (импорт `lua_newthread/lua_resume/lua_yield`), отсюда `console.wait*`.
- Файлы в кодировке cp1251.

### 2.2. Точки входа, которые вызывает движок — [факт], строки `game.dll`

| Строка в dll | Где определена | Когда |
|---|---|---|
| `mapOnStart()` | `scripts\global_map.lua` | вход на глобальную карту |
| `mapOnStartMissionSpecific("…")` | там же | после победы, имя пройденной миссии |
| `mapOnMouseLeftUp` | там же | клик по объекту миссии |
| `addMissionReserve("…")` | там же → `Reserves[mission]()` из `lua\reserves.lua` | при открытии миссии (рядом в dll со строками брифинга `GlobalBriefYes`, `mapOnOkButton("`) |
| `mapOnOkButton("…")` | там же | старт миссии → `game.enterTacticalMap(PLAYER, "spawns/<m>.spawn")` |
| `mapOnLeaveTacticalMap(` victory, mission `)` | там же | выход из боя |
| `onGameStarted("…")` | `scripts\triggers.lua` | загрузка спауна (аргумент — путь спауна) |
| `game.autoSaveTacticalMap()`, `game.loadSavedGame("`, `game.saveGame("`, `game.enterCredits()`, `game.enterGlobalMap()` | — | внутренние вызовы меню |

Скрипт глобальной карты задаётся колонкой `events` в `species\global_maps.xml` (`sa … events=global_map`).
Порядок кампании — `lua\spawns.lua` (`Missions[1..12]`, `HiddenMissions`), переход — `getNextMission()` в `lua\tools.lua`.

### 2.3. Полный список `game.*` — [факт], таблица имён в `game.dll` (0xEF9B8–0xEFEA4)

Резерв магазина:
`addSquadReserve, addCarReserve, addHeliReserve, addTankReserve`

Спаун и сущности:
`spawnSquad, spawnCar, spawnTank, spawnHeli, spawnBuilding, disappear, getAllEntities, getSelectedEntities, selectEntity, getEntityByName, getEntityName, getEntitiesByGroupName, getEntityPos, getPrototypeName, getPrototypeTableName, isHeli, isCar, isTank, isBuilding, isSquad, isSoldier, createUnitGroup, selectUnitGroup`

Приказы/состояние юнита:
`stop, land, flyUp, isLanded, deploy, isDeployed, changeFormation, getCurrentFormation, squadEnter, squadLeave, canSquadEnter, getSquadContainer, enableAmmo, getAvailableAmmo`

Зоны/карта:
`getZoneByName, getZoneRandomPoint, getZoneInfo, enableZone, showZone, showZoneCallRegion, forceRefreshZone, getLandHeight`

Глобальная карта и визуал:
`showObject, hideObject, getObjectName, getObjectPos, showGroup, hideGroup, showEffect, hideEffect, getCameraPos, setCameraPos, setCameraProperties, enableHideInvisible, enableFogOfWarRendering`

Состояния игры и сейвы:
`enterMainMenu, enterGlobalMap, enterTacticalMap, enterLogoVideo, enterStartVideo, enterEndVideo, enterCredits, leaveTacticalMap, returnToGlobalMap, returnToTacticalMapStart, autoSaveGlobalMap, autoSaveTacticalMap, loadGameProgressAutosave, saveGame, loadSavedGame, loadSpawn, win, lose, pause, exit, haveToRestart, makeScreenshot`

`console.*` (`galileo.dll`): `log, setvar, getCommandLine, wait, waitSeconds, waitFrames, enableReport`. Функции `getvar` нет.

Замечания:

- `triggers.lua` использует `game.move`, `game.addTimerTrigger`, `game.addEnemyInZoneTrigger`, а `console\utils.lua` — `game.startVtuning`. Этих имён в таблице релизной `game.dll` **нет** (остатки демо-версии; вызов даст ошибку Lua).
- Сигнатуры известны только там, где есть примеры в скриптах: `game.addXReserve(sysname)`, `game.spawnTank/Car/Heli/Squad(sysname, x, y, z, angle, side)` → id, `game.getZoneRandomPoint(zone)` → x,y,z, `game.squadEnter(squad, container)`, `game.showObject(name, bool)`, `game.getObjectPos(name, true)` → `{x,y}`. Сигнатура `enableAmmo` не проверена.
- 25 декабря 2026 года в «Кладе» проверено, что `game.getAvailableAmmo(id)` для ID отряда из `game.spawnSquad` возвращает массив строк с типами боеприпасов. Для трёх M4 с оптикой и одной SDM-R получены `ammo_556`, `inf_hg` и `light_sg`. Количества в этом списке нет.

### 2.4. Ответы на вопросы задания

| Вопрос | Ответ |
|---|---|
| Менять состав магазина в зависимости от **прогресса** | **Да.** `Reserves[missionName]` — обычная Lua-функция, вызывается перед каждой миссией. Кампания линейна, поэтому «имя миссии» = «пройдены все предыдущие». Можно писать любую логику: общие функции-наборы, циклы, таблицы «вариант открыт с миссии N». |
| …в зависимости от **денег (КО)** | **Нет.** Геттера КО нет. Но это и не нужно: движок сам не даёт купить то, на что не хватает КО. |
| Выдавать/отбирать очки из Lua | **Нет** функций. Очки задаются таблицей `spawns.xml` (`base_points`, `bonus_points`) и триггером `a_incTaskCounter`. |
| Читать состояние кампании | Только имя текущей/пройденной миссии (аргументы колбэков) и `victory`. Гарнизон, КО, опыт, сложность Lua не видны. |
| Менять параметры юнита | **Нет.** Только спаун/удаление, посадка, формация, `enableAmmo` (включение типа боеприпаса — не проверено). |
| Хранить переменные между миссиями | Только глобальные переменные Lua в пределах одного запуска процесса [вывод]. В `.sav` состояние Lua не попадает, файлов Lua писать не может. После «загрузить игру» переменные потеряны. Надёжный носитель состояния один — сам пул юнитов движка (гарнизон). |
| Триггеры миссии → Lua | **Нет.** Среди действий триггеров (раздел 2.5) нет «выполнить скрипт»; переменные триггеров (`a_setVariable`) живут только внутри миссии. |

### 2.5. Действия и условия триггеров — [факт], строки `logic.dll` (+ описания в `locale\trigger_actions.xml`, `trigger_conditions.xml`)

Действия (72):
`a_attackEnemyUnit, a_attackZone, a_callReinforcement, a_changeGroupAiType, a_changeGroupBehavior, a_changeGroupTeam, a_changeUnitAiType, a_changeUnitBehavior, a_changeUnitTeam, a_deleteGroup, a_deleteUnit, a_endGame, a_endMission, a_endScriptScene, a_enterBuildingGroup, a_enterBuildingUnit, a_enterGroupToTech, a_enterUnitToTech, a_explosion, a_gamePaused, a_getUserCamera, a_groupAttackEnemyUnit, a_groupAttackZone, a_hideBuildingIcon, a_hideUnitIcon, a_hideZoneIcon, a_incTaskCounter, a_killUnit, a_killUnitGroup, a_loadCrewToTransport, a_moveGroupToBuilding, a_moveGroupToVehicle, a_moveGroupToZone, a_moveUnitToBuilding, a_moveUnitToVehicle, a_moveUnitToZone, a_pauseCutScene, a_placeLogMessage, a_playSound, a_runScene, a_setCameraForUnit, a_setCameraForZone, a_setGroupAmmoQuantity, a_setGroupFuelQuantity, a_setGroupPatrolZones, a_setHeliDontStopBlades, a_setUnitAmmoQuantity, a_setUnitFuelQuantity, a_setUnitPatrolZones, a_setUserCamera, a_setVariable, a_setZonesCapture, a_showBuildingIcon, a_showDialog, a_showMessage, a_showText, a_showUnitIcon, a_showZoneIcon, a_smoke, a_spawnGroupToZone, a_spawnUnitToZone, a_startScriptScene, a_stopGroup, a_stopUnit, a_switchTriggerState, a_switchZoneState, a_unloadCrew, a_unloadFromTransport, a_unloadFromTransports, a_unpauseCutScene, a_waitTime`

Условия (22):
`c_enemySightedGroup, c_enemySightedUnit, c_escortCrash, c_escortLeaveUnit, c_escortStop, c_groupInZone, c_groupLoadToTransport, c_groupTeam, c_killedAllEnemiesForTeam, c_killedAllUnitsForTeam, c_killedUnit, c_killedUnitGroup, c_showDialogEnd, c_teamInZone, c_triggerState, c_triggerTimeOut, c_unitChassisBreak, c_unitInZone, c_unitLoadToTransport, c_unitTeam, c_variableOperations, c_zonesCaptured`

Важные для прогресса:

- `a_spawnUnitToZone` / `a_spawnGroupToZone` — «заспаунить юнит с именем [unit_name], типом [tank|squad|car|helicopter], системным именем [sysname], в зону [zone_name], за команду [team_name], **поместить в пул юнитов [none|garrison|reserve]**, экипажем [crew_sysname]». В ванильных `.triggers` пул `garrison` используется 80 раз, `reserve` — 7, `none` — 68. Пример (`a3_region.triggers`): `blackhawk_rangers / squad / us_rangers_01 / ar_car_spawn / usa / garrison / prm=?`. То есть **триггер может подарить игроку юнит, который останется в гарнизоне на следующие миссии**.
- `a_incTaskCounter` — «увеличить счётчик заданий, добавив очки [number]». В ванили: `a3_region` — 400/800/1200/1600/2000, `missionN2` — 5/10/90. Это канал выдачи КО за второстепенные задачи (в статистике: «Второстепенных задач выполнено», «Полученные КО»).
- `a_callReinforcement [sysname] [zone]` — открыть подкрепление из `reinforcements.xml`.
- `a_changeUnitTeam` — смена стороны (захват/передача техники).

---

## 3. Экономика и прогресс

### 3.1. Командные очки

`species\spawns.xml`, шапка: `sysname | picture | unit_class_counts | unit_class_counts_easy | base_points | base_points_easy | bonus_points | bonus_time | global_map_object | rocket_strike | bomb_strike | missile_strike` (все имена колонок есть в `logic.dll` → читаются).

| Миссия | unit_class_counts | base_points | bonus_points | bonus_time | Авиаудары |
|---|---|---|---|---|---|
| intro | — | 1750 | 600 | 60 | — |
| mission_camp | infantry:4, light_vehicle:2, armored_transport:1 | 500 | 2000 | 80 | — |
| a3_region | infantry:4, light_vehicle:2, armored_transport:2, combat_vehicle:1 | 3500 | 2000 | 80 | — |
| mission3a | то же | 7000 | 2000 | 120 | — |
| region1 | infantry:6, tank:2, light_vehicle:2, armored_transport:2, combat_vehicle:2 | 7000 | 2000 | 120 | a10:6, f117:8, f16:4 |
| mission11a | — | 14000 | 4000 | 120 | — |
| missionN2 | — | 1500 | 2000 | 120 | — |
| mission_airport | infantry:5, tank:2, light_vehicle:2, armored_transport:2, combat_vehicle:2 | 4000 | 2000 | 120 | 7/3/3 |
| missionN3 | — | 5000 | 2000 | 120 | 2/2/2 |
| mission3c | infantry:5 (остальное 0) | 4000 | 2000 | 120 | — |
| mission3c2 | — | 4000 | 2000 | 120 | — |
| mission_xxx | — | 10000 | 2000 | 120 | 6/6/4 |

(Значения — из установленной игры; в репозитории мода `mission_camp` уже изменён.)

- `unit_class_counts` — лимиты боевой группы по «наборам» (`unit_set` техники: `tank, combat_vehicle, armored_transport, light_vehicle, artillery`; плюс `infantry`, `helicopter`). [факт: имена; вывод: что именно `unit_set` сопоставляется с лимитом — по совпадению значений]
- `base_points` — КО, выдаваемые на миссию. **[не проверено]**: прибавляются к накопленным или заменяют их. По тексту руководства КО — накопительный рейтинг, а подсказка говорит о возврате КО при сдаче в резерв, так что скорее прибавляются.
- `bonus_points` / `bonus_time` — **[не проверено]**; по смыслу — премия КО за выполнение быстрее `bonus_time` минут.
- Заработок в бою [факт по строкам статистики `stat_col_earned` «Полученные КО», `stat_col_lost` «Потерянные КО», `stat_ocp` «Всего командных очков»; вывод по колонкам]: `cost_of_dead` убитого врага идёт в плюс, `command_points` потерянной своей БЕ — в минус. У техники `command_points` = `cost`/10 (Abrams: cost 1500, command_points 150, cost_of_dead 150).

### 3.2. Цены (ванильные, США)

Пехота (`squads.xml`, колонка 23 `cost`): `us_infantry_01` 200, `us_engineer` 200, `us_rangers_01` 300, `us_rangers_sniper_01` 300, `us_infantry_ptur_squad_01` 300, `us_infantry_pzrk_squad_01` 300, `us_delta_01` 500.

Техника (`cost`): готовые «лестницы апгрейдов» в ванили:

| Линейка | Варианты (цена) |
|---|---|
| Abrams | `tank_abrams_base` 1500 → `tank_abrams_arm` 2000 → `tank_abrams_muss` 2500 |
| Bradley | `_base` 1250 → `_arm` 1500 → `_muss` 2000 |
| M113 (M240) | `tank_m113_m240` 250 → `_arm` 400 → `_arm2` 600 |
| M113 (Mk19) | `tank_m113_40mm_base` 550 → `_arm` 700 → `_arm2` 900 |
| M163 | `_base` 550 → `_arm` 700 → `_arm2` / `_stinger` 900 |
| Stryker (arv) | `car_arv_base` 500 → `_arm` 700 → `_muss` 900; `_40mm_*` 700/900/1100; `_gun*` 800/1000/1200 |
| Hummer M240 | `car_hummer_m240` 100 → `_arm` 150 → `_arm2` 200; `pulemet` 150/200/250; `40mm` 250/300/350; `ptur` 350; `stinger` 300 |
| Вертолёты | `vertolet_apache_base` 1500, `_nurs`/`_stinger` 2500, `_ptur` 3000; `blackhawk_base` 1000, `_nurs` 2000, `_ptur` 2500 |

Чем отличаются варианты (пример Abrams, `tanks.xml`): колонка 40 `modules` (`abrams_*` → `abrams_arm_*`), 48 `mesh` (`tank_abrams_base.mld` → `_arm.mld` → `_muss.mld`), 6 `deceleration_factor`, 20 `detection_radius_move`, 25 `fuel_consumption`, цена. Вариант `_muss` (комплекс защиты) — отдельный меш и запись.

### 3.3. Опыт, звания, «награды»

`species\exp_levels.xml` — колонки `sysname | level_0 … level_5`, секции:

| Секция | Примеры строк | Что даёт уровень |
|---|---|---|
| `#levels` | `tank_crew` 0/250/750/1500/3000/6000; `vehicle_crew`; `heli_crew`; `infantry` 0/50/200/600/1200/2000; `commando`; `at_squad`; `aa_squad` | Пороги опыта. Профиль выбирается колонкой 17 `exp_levels` в `squads.xml`. |
| `#health` | `health_us_infantry` 80…130, `health_spec_squad` 50…100 | HP бойца (колонка `health` в `humans.xml`). |
| `#max_velocity` | `velocity_us` 3.7…4.2 | Скорость. |
| `#close_combat` | `us_infantry` 1.5…4, `us_commando` 3…8 | Рукопашная (`base_fighting_skill`). |
| `#aim_deviation` | `arifle`, `srifle`, `machineguns`, `ptur`, `guns`, `chainguns`… | Разброс по трём дистанциям. |
| `#direct_damage` | `ammo_556` `ap5 fl5` … `ap6 fl30`; `ammo_inf_bazooka` `cm400…cm499` | Урон боеприпаса по уровням. |
| `#shot_period/burst_period` | `gun_m256` 9 … 7.5; `inf_m16` 2-4 … 1-2 | Темп стрельбы/перезарядка. |

Названия уровней (`strres.xml`): `exp_level_0..5` = Новобранец, Способный, Опытный, Эксперт, Ветеран, Элита.

Перенос между миссиями (руководство, стр. 28): «Ваша пехота переходит из операции к операции, если вы держите её в своем гарнизоне. Пехота сохраняет полученный опыт. Если в прошлой операции отряд пехоты понёс потери, состав отряда будет восполнен без потери опытности. Отряд продолжает существовать и сохранять опыт, пока жив хотя бы один его член.» Опыт техники — у экипажа: «улучшается точность огня и увеличивается скорость перезарядки».

Это и есть штатные «медали»: опыт = встроенная прокачка, причём её числа полностью редактируются таблицей. Отдельной сущности «награда/медаль» нет (см. `StatisicAwardsMenu` в 1.4).

Хранение: сейв глобальной карты (`Документы\Warfare\profiles\<id>\saves\*.sav`, ~0.7 МБ) содержит сериализованный `[Leonardo.UnitPoolFacet]` со списком sysname юнитов гарнизона открытым текстом (в проверенном сейве видны и трофеи: `car_ural_truck`, `car_brdm`). Следствие: **удаление или переименование sysname, который есть в сейве игрока, скорее всего ломает загрузку** [вывод]. Новые варианты нужно только добавлять.

### 3.4. Подкрепления в бою

`species\reinforcements.xml`: `sysname | unit_class_counts | unit_class_counts_easy` — 24 набора лимитов (`mission3a_police`, `xxx_reinf1..5`, `N3_reinf1..2`, `reinf1_11a`…). Вызываются триггером `a_callReinforcement <sysname> <zone>`; игрок набирает группу из гарнизона и резерва на экране `ReinforcementShop.txt` в пределах лимитов. Свой состав у подкрепления не задаётся — только лимиты по классам.

### 3.5. Прочие таблицы из задания

- `armies.xml` (`sysname | force | mesh`: army1..4) и `global_map_zones.xml` (`neighbour_zones, force, base_population, cp_per_turn, oil_level, buildings, actions`) — **остатки вырезанного стратегического слоя**. Имена колонок есть в `logic.dll`, данные заглушечные (`cp_per_turn=12`, `oil_level=123` во всех регионах). Логика «КО за ход» в кампании не используется. **[не проверено]**, работает ли что-то из этого; полагаться нельзя.
- `forces.xml` — стороны и цвета (`usa, royal_family, foreign, arabian_rebel, riot, enemy, taliban, terrorists, abandoned, civilian`); `forces_relations.xml` — матрица отношений.
- `difficulty_modes.xml` (в `scripts\`, не в `species\`): `damageToEnemyFactor, damageToPlayerFactor, damageToPlayerModuleFactor, damageToPlayerHumanFactor`; easy = 1/1/0.5/0.5, normal = 1/1/1/1.
- `modules.xml`: `sysname | module_function | boxes | health | left/right/top/bottom/forward/backward_armor_layers | link_to_gui | module_type | speed_repair | burn_effect_name | exhaust_box_name | modify_objects | durability | reliability`. Броня задаётся слоями `тип:толщина` на 6 сторон каждого модуля. Пример: `abrams_turret` лоб `tank_steel_armor:670` → `abrams_arm_turret` лоб `tank_steel_armor:770`; `t72_arm_base` борт `reactive_armor:175`. `durability`/`reliability` движком не читаются (имён нет в dll).
- `armor_types.xml`: `sysname | comment | ap_quality | cm_quality | he_quality | fr_quality | fl_quality` (коэффициент:порог). Типы: `steel_armor, tank_steel_armor, reactive_armor, reactive_armor2, vehicle_steel_armor, vehicle_slat_armor(2,3), unarmoured, human_armor, …`. Это готовые кирпичи для «ДЗ» и «решёток»: `reactive_armor` cm 4.4 против 1.5 у обычной, `vehicle_slat_armor` cm 15.

---

## 4. Какие таблицы читает движок и есть ли скрытые возможности

Имена таблиц в `logic.dll`/`game.dll` (движок обращается как к `.txt`, на диске лежат `.xml`):

`airplanes, ammunition, animations, animations_combat (animation_combat), armies, armor_types, building_species, building_types, building_zones, buildings, cameras, cars, console_messages, exp_levels, flares, forces, forces_relations, frame_animations, global_map_zones, global_maps, gun_mounts, guns, helicopters, hotkeys, humans, joints, landscapes, level_effects, mine_species, minefields, missiles, module_messages, modules, objects, reinforcements, relation_colors, roads, smoking_flares, spawns, squads, tanks, trigger_zones, voices`; вне species: `scripts/difficulty_modes`, `scripts/land_types`, `scripts/themes.xml`, `scripts/destruction_material.xml`.

Локаль: `strres, squads, tanks, cars, helicopters, guns, ammunition, armor_levels, building_species, call_signs, person_names, console_messages, module_messages, dialogs, messages, global_map_missions, global_map_news, credits`.

Поиск по ключевым словам в `game.dll`, `logic.dll`, `logicbox.dll`:

| Слово | Результат |
|---|---|
| `upgrade`, `inventory`, `medal`, `perk`, `veteran`, `unlock` (кроме служебного `_unlock`) | нет |
| `award` | только UI-класс `AwardStatisticMenu` и имена его виджетов |
| `skill` | `base_fighting_skill`, `maxFightSkill` (рукопашная) |
| `bonus` | `bonus_points`, `bonus_time` (spawns), `speed_bonus`, `defence_bonus`, `cover/lie/sitDefenceBonus` (укрытия/здания) |
| `Qualified` | фильтр магазина |

Колонки-пустышки (есть в XML, имени нет в dll → не читаются): `perks`, `hide` (у техники), `durability`, `reliability`, `material_capacity`. Колонка `abilities` читается (значения в данных: `artillery`, `refuel`, `ammunition_recharge`), `specialty` отряда (`bomber`, `engineer`, `crew`), `unit_type` бойца (`engineer`).

Итог: скрытой системы апгрейдов нет. Единственная «спящая» функциональность — экран `AwardStatisticMenu` и стратегические таблицы зон/армий; обе без данных и без гарантий.

---

## 5. Варианты реализации «апгрейдов» без правки бинарников

### Вариант А (рекомендуемый): апгрейд = отдельный прототип-товар в резерве

Суть: для каждой линейки заводим 2–3 прототипа и продаём их как разные позиции.

- Пехота: `us_infantry_01` (база, 200) / `us_infantry_01_opt` (оптика: `inf_m16lcu`, `inf_minimi_optics`) / `us_infantry_01_at` (+ПТРК). Делается копией строк `humans.xml` + `squads.xml` + `locale\squads.xml` + `tech_pic\<sysname>.tga` (рецепт уже есть в памятке, раздел 10).
- Техника: по образцу ванильных `_arm/_arm2/_muss`: копия строки `tanks.xml`/`cars.xml`, новый набор модулей в `modules.xml` (слои `reactive_armor`, `vehicle_slat_armor`), при желании другие `gun_mounts`/`ammunition`, цена, запись в `locale\tanks.xml` и `locale\armor_levels.xml`.

Плюсы: 100 % штатный механизм, цена и нехватка КО обрабатываются движком, описание и картинка в подсказке, совместимо с сейвами (только добавление).
Минусы: это покупка другого юнита, а не улучшение имеющегося. **Опыт отряда не переносится** на купленный вариант. Для техники это решается штатно: через «Manage» опытный экипаж пересаживается в новую машину, старая сдаётся в резерв с возвратом КО. Для пехоты решения нет.
Внешний вид: новый обвес = новый `.mld`; без редактора моделей доступны только существующие меши (ванильные `_arm`, `_arm2`, `_muss`) и текстуры.

### Вариант Б: цепочки «открывается после миссии N» через `reserves.lua`

Суть: таблица открытий в Lua вместо ручных списков. Эскиз (обычный Lua 5.0, функции уже существуют):

```lua
-- tier[sysname] = { add=функция, from=номер миссии, n=количество }
local Catalog = {
  { addSquad, "us_infantry_01",      1, 3 },
  { addSquad, "us_infantry_01_opt",  4, 2 },   -- открывается с 4-й миссии
  { addTank,  "tank_abrams_arm",     6, 1 },
}
local function missionIndex(name)
  for i, m in pairs(Missions) do if m == name then return i end end
end
function fillReserve(name)
  local idx = missionIndex(name)
  for _, it in ipairs(Catalog) do
    if idx >= it[3] then it[1](it[2], it[4]) end
  end
end
```

и `Reserves.mission3a = function() fillReserve("mission3a") end`.

Плюсы: одна таблица на всю кампанию, не зависит от сейвов (номер миссии известен всегда).
Ограничение: условие открытия — только номер миссии. «Открыть, если выполнил побочное задание» через Lua сделать нельзя (нет состояния). Для этого — вариант В.
Замечание: `addUnit` вызывает `game.addXReserve` по одному разу на штуку, каждая штука — отдельная карточка в списке.

### Вариант В: награды через триггеры миссии (юнит в гарнизон, КО за задачи)

Суть: в `.triggers` на выполнение условия (`c_variableOperations`, `c_zonesCaptured`, `c_killedUnitGroup`…) ставится `a_spawnGroupToZone … garrison` с улучшенным вариантом и/или `a_incTaskCounter <очки>`. Юнит попадает в гарнизон и остаётся на следующие миссии. Это штатная практика ванили (80 спаунов в `garrison`).

Плюсы: единственный способ дать **условную** награду, которая переживает сохранение. Хорошо ложится на «медаль → элитный отряд/улучшенная машина в подарок».
Минусы: ручная правка триггеров каждой миссии; награда — юнит или КО, а не модификатор.
**[не проверено]**: появляется ли такой юнит физически на карте сразу (в ванили — да, это десант с вертолёта) и можно ли заспаунить его «только в пул» вне поля зрения.

### Вариант Г: баланс прокачки через `exp_levels.xml` (аналог медалей)

Суть: сделать уровни опыта ощутимее и раздать разным отрядам разные профили (`exp_levels`, `health`, `base_fighting_skill`, профили `aim_deviation` у оружия). Добавлять новые строки-профили можно (в моде уже добавлялись `burst_period`).
Плюсы: настоящая «прокачка того же отряда», сохраняется движком, видна в UI (иконка уровня, полоса опыта, всплывашка `Main_new_rank`).
Минусы: выбора у игрока нет (не покупается), уровней ровно 6, эффекты ограничены перечнем секций.
Памятка предупреждает: новый тип урона патрона в `#direct_damage` может не подхватиться.

### Вариант Д (экспериментальный): Lua в начале боя

`onGameStarted(spawn)` вызывается при загрузке спауна. Теоретически там можно пройтись `game.getAllEntities()`, по `game.getPrototypeName(e)` найти юниты игрока и применить `game.enableAmmo(...)` или доспаунить что-то рядом (`game.spawnSquad`).
**Всё [не проверено]**: сигнатуры, вызывается ли `onGameStarted` при загрузке сейва, как отличить своих от чужих (геттера стороны в списке нет). Не закладывать в план без отдельного теста.

### Что возможно только патчем exe/dll

- Экран «улучшения» с кнопками, слотами обвесов, выбором оружия у отряда; любая новая кнопка с действием.
- Изменение характеристик **существующего** юнита (модификаторы, перки, медали с эффектом).
- Перенос опыта пехотного отряда при замене на вариант.
- Lua-доступ к КО/гарнизону/опыту, вызов Lua из триггеров, сохранение переменных Lua.
- Больше 6 уровней опыта, новые типы эффектов уровня.

Про патчи: `game.dll` (1.35 МБ) и `logic.dll` (3.96 МБ) не упакованы (строки читаются, сборка MSVC 7.1 / STLport, 11.08.2008, пути `d:\projects\warfare\src\...`), PDB нет. `warfare.exe` (120 КБ) — загрузчик под защитой Protection Technology (StarForce: `protect.dll/.exe/.x86/.x64`). Патч dll технически возможен, но это реверс без символов.

---

## 6. Жёсткие ограничения и риски

1. **Число позиций в резерве.** Ванильный максимум: `mission11a` — 23 строки `add*`, **62 карточки**; `missionN3` — 56; `mission_airport` — 50; `mission3c` — 49. В репозитории мода сейчас до 66 (`mission11a`). Жёсткого лимита в строках dll не найдено. Падение «от десятков тестовых отрядов», описанное в памятке, вероятнее связано с конкретными записями (нет `tech_pic`, чужая нация/экипаж), чем с количеством — **[не проверено]**. Практическое правило: не выходить заметно за ~60–70 карточек, добавлять пачками по 5–10 и тестировать.
2. **Лимиты боевой группы** задаются по классам (`unit_class_counts`), а не по вариантам. Дорогой вариант занимает тот же слот, что базовый. У новых прототипов `unit_class`/`unit_set` должны быть из существующих значений (`infantry, light_vehicle, medium_vehicle, heavy_vehicle, tank, helicopter, aircraft` / `tank, combat_vehicle, armored_transport, light_vehicle, artillery`).
3. **Сейвы**: sysname юнитов лежат в `.sav`. Только добавлять прототипы; не удалять и не переименовывать те, что могли попасть в гарнизон.
4. **Резерв обнуляется** перед каждой операцией; сданное в резерв пропадает.
5. **Картинки**: `textures\ui\pictures\tech_pic\<sysname>.tga` на каждый вариант (в ванили 156 файлов), иначе пустая/битая карточка.
6. **Локаль** в UTF-8 в `locale\*.xml`, Lua и UI-файлы — в cp1251.
7. **UI**: существующие виджеты не удалять и не переименовывать.
8. Функции `game.move`, `game.addTimerTrigger`, `game.addEnemyInZoneTrigger`, `game.startVtuning` из старых скриптов в релизной dll отсутствуют.

---

## 7. Что не удалось проверить (нужен тест в игре)

1. `base_points`: прибавляются к накопленным КО или заменяют их; точная формула `bonus_points`/`bonus_time`.
2. Точная формула заработка/потери КО в бою (`cost_of_dead`, `command_points`).
3. Используется ли экран `StatisicAwardsMenu` в игре.
4. Переживают ли глобальные переменные Lua переход «глобальная карта ↔ бой» в рамках одного запуска.
5. Вызывается ли `onGameStarted` при загрузке сейва; сигнатуры `game.enableAmmo`, `game.getZoneInfo`, `game.createUnitGroup`.
6. Реальная причина падений при большом числе позиций резерва и фактический потолок.
7. Отрисуются ли без побочных эффектов дополнительные статичные виджеты, добавленные в `GlobalShop.txt`.
8. Сопоставление лимита именно с `unit_set` (а не `unit_class`) — определено по совпадению значений, не по коду.
9. Работоспособность `armies.xml` / `global_map_zones.xml` (стратегический слой).

---

## 8. Источники

| Что | Путь |
|---|---|
| UI | `D:\Games\Warfare\basis\scripts\ui\*.txt` (76 файлов) |
| Lua | `D:\Games\Warfare\basis\autoexec.lua`, `basis\scripts\global_map.lua`, `basis\scripts\triggers.lua`, `basis\scripts\lua\{constants,spawns,reserves,tools,gm_effects}.lua`, `basis\console\utils.lua` |
| Таблицы | `D:\Games\Warfare\basis\scripts\species\{spawns,reinforcements,armies,forces,forces_relations,exp_levels,modules,armor_types,tanks,cars,helicopters,squads,humans,hotkeys,global_maps,global_map_zones}.xml`, `basis\scripts\difficulty_modes.xml` |
| Локаль | `D:\Games\Warfare\basis\locale\{strres,trigger_actions,trigger_conditions,tanks,squads,unit_types,armor_levels}.xml` |
| Триггеры | `D:\Games\Warfare\basis\spawns\*.triggers` (XML-текст) |
| Бинарники | `D:\Games\Warfare\bin\outrelease\{game,logic,galileo,lua}.dll`, `warfare.exe` |
| Руководство | `D:\Games\Warfare\Manual.pdf` (стр. 5–7, 28) |
| Сейвы (только чтение строк) | `Документы\Warfare\profiles\<id>\saves\*.sav` |
| Вспомогательные скрипты и выгрузки | `C:\Users\369E~1\AppData\Local\Temp\claude\4375e1345573060d\3577204a-5340-4f1a-af4d-60e18b168581\scratchpad\r2\` (`strs.pl`, `xdump.pl`, `out\*.txt`, `manual.txt`, `strres.txt`) |
