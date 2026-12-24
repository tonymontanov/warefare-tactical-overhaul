# R1. Механика апгрейдов в «Гостомельских Богатырях» (исследование данных)

Источник: распакованные архивы `D:\Games\Pacs from Gostomel` (только данные; исполняемых файлов в распаковке нет).
Сравнение: `D:\Games\Warfare\basis\scripts\species`.
Метод: species-XML (Excel Spreadsheet XML, UTF-8) разобраны Perl-скриптами с учётом `ss:Index`/`ss:MergeAcross`
(Python на машине отсутствует — только заглушка Microsoft Store). Скрипты и TSV-выгрузки лежат в scratchpad:
`C:\Users\369E~1\AppData\Local\Temp\claude\4375e1345573060d\3577204a-5340-4f1a-af4d-60e18b168581\scratchpad\r1\`
(`x2t.pl` — XML→TSV, `kv.pl` — TSV→«колонка=значение», `out\*.tsv`).

Номера строк ниже (`R47`) — номера строк листа Excel.

---

## 0. Краткий вывод

1. Апгрейд в Гостомеле — это **строка-дельта поверх базовой строки юнита**. Таблицы `squad_upgrades.xml`,
   `tank_/car_/heli_ armor/engine/gun _upgrades.xml` повторяют колонки `humans/squads`, `tanks`, `cars`, а в ячейках
   стоят операции: `*1.1` (умножить), `ADD x` / `REMOVE x` (правка списка), либо просто новое значение (замена).
2. Игрок получает апгрейды тремя каналами: **предметы инвентаря** (`inventory_items.xml`: оружие в слоты + «апгрейд-предметы»),
   **тренировки/медали** (`infantry_training.xml`) и **пресеты** (`*_upgrade_presets.xml` — готовые комбинации, которыми
   дизайнер спавнит уже улучшенный юнит через триггеры с параметром `upgrade_sysname`).
3. Вся логика применения (слияние дельт, слоты, drag-n-drop, покупка, проверка уровня/родителя, перки) — **в коде движка**.
   UI — чистая разметка виджетов без скриптов; Lua в архиве — рудименты старого Warfare/Syrian Warfare, API апгрейдов в нём нет.
4. В старом Warfare ничего из этого не заработает «как есть»: нет ни таблиц, ни колонок (`weapon_slots_*`, `inventory_items`,
   `aim_level`, `morale`, `stamina`, `*_upgraded`), ни окон. Но **результат** почти каждого апгрейда — это обычные значения
   в `humans/squads/guns/tanks/cars/modules/exp_levels`, поэтому эмуляция «отдельным вариантом юнита» реалистична
   для статов, оружия, брони и боекомплекта, и нереалистична для перков, морали, стамины, дронов.

---

## 1. Пехота

### 1.1. Файлы и связи

```
squads.xml ──weapon_slots_standard/special──► weapon_slots.xml ──squad_default_item──► inventory_items.xml
   │  inventory_items (стартовые предметы)                            │ squad_gunmount ──► gun_mounts.xml ──► guns.xml
   │  aim_level ─────────────────────────────────────────────────────►│ guns.aim_deviation "arifle, advanced:arifle_adv, ..." ──► exp_levels.xml
   │  morale / stamina / morale_aura / base_fighting_skill ──► exp_levels.xml (строки по уровням 0..5)
   │
inventory_items.xml ──squad_upgrades──► squad_upgrades.xml (дельты humans+squads)
infantry_training.xml ──upgrades──────► squad_upgrades.xml
squad_upgrade_presets.xml ──upgrades / trainings / upgrade_items──► три таблицы выше
```

| Файл (`scripts\species\`) | Строк данных | Роль |
|---|---|---|
| `squad_upgrades.xml` (лист `humans`) | ~155 | Дельты характеристик отряда |
| `squad_upgrade_presets.xml` | ~95 | Именованные комбинации апгрейдов для спавна |
| `inventory_items.xml` | ~105 | Предметы: оружие (`weapon`) и апгрейды (`upgrade`), цена, вес, родитель |
| `weapon_slots.xml` | ~55 | Типы слотов оружия и оружие по умолчанию |
| `infantry_training.xml` | 16 | «Медали» — тренировки, покупаемые отряду |
| `infantry_preview_config.xml` | 11 | Только 3D-превью отряда в окне (камера, позы) — к механике не относится |
| `gunseditor.xml` | 11 + комментарии | Служебный файл редактора (sysname предмета + комментарий «тип: machinegun»), на механику не влияет |
| `shop_presets.xml` | 0 (только заголовок) | Заготовка ассортимента магазина: колонки `sysname, squads, tanks, cars, helicopters, inventory_items` — **пусто** |
| `scripts\shop_unit_filter.xml` | 4 | Список категорий фильтра магазина: `squads, tanks, cars, helicopters` |

`scripts\json\*.json` к апгрейдам не относятся: `abilities.json` (группировка кнопок способностей), `zonesImprovements.json`
(бонусы **зон** на тактической карте: Spawn/Evacuate/Morale/Slot по `unit_set`), `featureSettings.json`, `hotkeys*.json`,
`playerListProperty.json`, `textAttributes.json`, `triggerinit.json`, `ambientocclusioninit.json`.

### 1.2. `squad_upgrades.xml` — формат дельты

Заголовок (R1) — объединение колонок `humans.xml` и `squads.xml`:

`sysname, squad_sysname, members, health, run_anim_factor, max_velocity, max_acceleration, max_deceleration, climb_wall_velocity,
max_walk_velocity, max_crouch_velocity, max_crawl_velocity, angle_velocity, morale, stamina, category, mesh,
weapon_slots_standard, weapon_slots_special, inventory_items, cp_cost, gun_mounts_standard, gun_mounts_special, ammunition,
ammunition_multiplier, cost_of_dead, command_points, animations, abilities, perks, driving_classes, base_fighting_skill,
formation_place, reaction_blackboard, sprite_type, vision_radius, detection_radius_stay, detection_radius_move,
detection_radius_shoot, unit_class, detection_radius_mine, unit_type, voices, ..., hover_image_*, garrison_pic*, preview_config,
stamina_amount, voice_state_fmod, generic_voice_state_fmod, aim_level, morale_aura, recon_drone, max_sprint_radius`

| Поле | Смысл |
|---|---|
| `sysname` | Имя апгрейда (на него ссылаются предметы, тренировки, пресеты) |
| `squad_sysname` | К какому отряду применим. Пусто = универсальный. Один предмет может ссылаться на несколько строк — по одной на тип отряда (см. `radio_upgrade_item`) |
| остальные | Дельта: пусто = не трогать; `*1.1` = множитель; `ADD a, b` / `REMOVE a` = правка списка; `name:value` / просто значение = замена |

Виды операций, встреченные в данных:

| Операция | Пример строки |
|---|---|
| Множитель | `R94 vdv_velocity_upgrade: run_anim_factor=*1.1, max_velocity=*1.1, max_acceleration=*1.1` |
| Множитель HP | `R100 vdv_armor_upgrade_1: health=*1.1`; `R104 vdv_vest_heavy_upgrade: health=*1.15` + скорость `*0.9` |
| Замена ссылки на строку `exp_levels` | `R89 morale_upgrade_vdv: morale=vdv_moral_upgraded`; `R91 stamina_upgrade_vdv_1: stamina=vdv_stamina_upgraded` |
| Множитель на ссылку | `R147 rus_vdv_combat_skill_upgrade: base_fighting_skill=*1.2` |
| Добавление слота | `R107 vdv_sniper_slot (rus_rosgvar): weapon_slots_special=ADD inf_spec_sniper_slot_lvl_1`; `R120: weapon_slots_standard=ADD inf_sg` |
| Добавление/удаление предмета | `R3 vdv_ak12_rifle: inventory_items=inf_ak12_item`; `R17: ADD inf_nlaw_item:2`; `R20 ua_atgm_kornet: REMOVE inf_javelin_default_item` |
| Перк | `R98 vdv_firerate_squads_upgrade: perks=ADD alteredShotBurstPeriod` |
| Замена значения | `R133 vdv_scopes_upgrade: aim_level=advanced_2`; `R171: max_sprint_radius=85`; `R105: ammunition_multiplier=ALL:1.25` |
| Замена состава | `R15 rus_vdv_unarmed_3: members=rus_vdv_03`; `R21 ua_atgm_add_member: members=ua_hmg_squad_01, ua_hmg_squad_02, ua_hmg_squad_03` |
| Дрон | `R129 rus_mavic_rosgvar_upgrade: perks=ADD use_recon_drone, recon_drone=mavic3:4` |
| Смена иконок/голоса | `R13 rus_vdv_ags: hover_image_*, garrison_pic*, voice_state_fmod=rus_vdv_ags_squad` |

Блок `test1…test72` (отряд `weapon_test`) — тестовые строки «один слот + один предмет» для каждого оружия.

### 1.3. «Типы вооружения» — `weapon_slots.xml` + `inventory_items.xml`

Оружие отряда в Гостомеле **не прописано у человека** (`humans.xml` у `rus_vdv_01` колонки `gun_mounts`/`ammunition` пустые).
Оно задаётся слотами отряда:

`squads.xml`, `R88 rus_vdv`: `weapon_slots_standard=inf_rifles_slot_lvl_2, inf_hg, inf_sg`,
`weapon_slots_special=inf_spec_rpg, inf_spec_lmg_slot_lvl_1`, `inventory_items=inf_pkm_item`, `aim_level=advanced`,
`personal_weight=17`, `perks=sprint,additionalAmmunitionTypes`, `max_sprint_radius=70`.

`weapon_slots.xml`: `sysname, slot_type, icon, squad_default_item, properties`

| Пример | slot_type | squad_default_item | properties |
|---|---|---|---|
| `inf_rifles_slot_lvl_2` | `rifles_lvl2` | `inf_ak74m_default_item` | |
| `inf_rifles_slot_lvl_3` | `rifles_lvl3` | `inf_asval_default_item` | |
| `inf_spec_lmg_slot_lvl_1` | `inf_machinegun` | `inf_rpk74m_default_item` | |
| `inf_spec_sniper_slot_lvl_1` / `_lvl_2` | `sniper_rifle` | `inf_svds_default_item` / `inf_vintorez_item` | |
| `inf_spec_rpg` | `rpg` | `inf_rpg7_item` | |
| `inf_spec_pzrk_slot_lvl_1` | `pzrk` | `inf_verba_default_item` | |
| `inf_hg`, `inf_sg`, `inf_c4`, `inf_mine`… | `hand_grenade`, `smoke_grenade`… | `inf_hg_default_item`… | `hidden` (не показывается в UI) |
| `heavy_cannon_slot`, `mounted_gun_slot`, `RWS_mounted_gun_slot`, `btr82_slot`, `tow_slot` | слоты техники | — | |

Смысл: `standard` — оружие каждого бойца (автомат, гранаты, дымы); `special` — по одному «спец-стволу» на слот
(РПГ, пулемёт, СВД). Слот принимает любой предмет, у которого в `slot_type` перечислен тип слота; пустой слот заполняется
`squad_default_item`.

`inventory_items.xml`: `sysname, sort_index, item_type, slot_type, icon, hover_icon_priority, hover_icon_exclude_squads,
car_engine_upgrades, car_armor_upgrades, car_gun_upgrades, tank_engine_upgrades, tank_armor_upgrades, tank_gun_upgrades,
squad_gunmount, squad_upgrades, properties, cost, cp_cost, parent, weight, overrided_voice_state, hover_image_*, garrison_pic*`

| Поле | Смысл |
|---|---|
| `item_type` | `weapon` (ставится в слот оружия) или `upgrade` (ставится в слот апгрейда) |
| `slot_type` | Список типов слотов, куда предмет можно положить (`rifles_lvl2,rifles_lvl3`; `sniper_rifle,universal_slot`) |
| `squad_gunmount` | Какой `gun_mounts` получает пехотинец с этим предметом (`inf_ak12`) |
| `squad_upgrades` | Какие строки `squad_upgrades.xml` применяются (список — движок берёт подходящую по `squad_sysname`) |
| `car_*_upgrades`, `tank_*_upgrades` | То же для техники: строка в соответствующей таблице апгрейдов техники |
| `cost`, `cp_cost` | Цена в магазине глобальной карты и цена в командных очках (в данных всегда равны, кроме `vdv_razvedka_sniper_slot_item` 120/90) |
| `parent` | Предмет-предшественник: требуется для установки (2-я ступень) |
| `weight` | Вес (расходует `personal_weight` отряда); `single:1,5` — вес на одного бойца |
| `properties` | `no_taking_off` — нельзя снять после установки |
| `overrided_voice_state`, `hover_image_*` | Смена озвучки и иконки отряда при установленном предмете (расчёт СПГ/АГС) |

### 1.4. «Модули на оружие» — что это в данных

Отдельной сущности «обвес на ствол» (прицел/глушитель/цевьё как модуль конкретного оружия) **в данных нет**. Есть три вещи,
которые игрок воспринимает как «модули»:

1. **Апгрейд-предмет «Прицелы»** `scopes_upgrade_item` (цена 60, вес 0.5) → `vdv_scopes_upgrade: aim_level=advanced_2`.
   `aim_level` — уровень прицельных приспособлений всего отряда. В `guns.xml` колонка `aim_deviation` стала таблицей по уровню:
   `arifle, advanced:arifle_adv, advanced_2:arifle_adv2` (так же `srifle*`, `lmg*`, `kord_aim*`). Сами строки — в `exp_levels.xml`,
   раздел `#aim_deviation` (три диапазона разброса × 6 уровней опыта):

   | Строка | level_0 | level_5 |
   |---|---|---|
   | `arifle` | `1.2-1.6, 1.1-1.3, 1-1.2` | `0.8-1.3, 0.7-1.0, 0.6-0.9` |
   | `arifle_adv` | `1-1.3, 0.9-1.2, 0.8-1` | `0.6-0.9, 0.5-0.8, 0.3-0.7` |
   | `arifle_adv2` | `0.9-1.3, 0.8-1.1, 0.7-0.9` | `0.5-0.8, 0.4-0.7, 0.2-0.6` |
   | `srifle` → `srifle_adv2` | `0.85-1.2,…` → `0.7-1,…` | `0.7-0.9,…` → `0.4-0.5, 0.3-0.4, 0.2-0.3` |
   | `lmg` → `lmg_adv2` | `1.2-1.6,…` → `0.9-1.2,…` | `0.8-1.3,…` → `0.5-0.8, 0.4-0.7, 0.2-0.6` |

   Отряды ВДВ стартуют с `aim_level=advanced`, предмет поднимает до `advanced_2`.
2. **Варианты ствола как отдельные `guns`**: глушитель — это другое оружие `inf_ak12_silent` (комментарий «АК12 с глушителем»,
   `detection_radius_shoot_multiplier=0.7`, патрон `ammo_545sl`, свой звук `AK_silence`), а не модуль на `inf_ak12`.
   В `guns.xml` появились множители заметности/обзора оружия: `vision_radius_multiplier`, `detection_radius_stay/move/shoot_multiplier`
   (РПГ-7: shoot ×1.2; Корнет: stay ×1.2, move ×1.5, shoot ×2.5; Винторез: shoot ×0.7).
3. **Колонки `*_upgraded` в `guns.xml`**, включаемые перками: `shot_period_upgraded=*0.9`, `burst_period_upgraded=*0.9`
   (перк `alteredShotBurstPeriod`), `deploy_time_upgraded=6` против `deploy_time=8` (перк `acceleratedGunDeploy`),
   `ammunition_upgraded=inf_rpg7heat:4,inf_rpg7he:4` против `inf_rpg7heat:6` (перк `additionalAmmunitionTypes`).

### 1.5. «Медали» — `infantry_training.xml`

Колонки: `sysname, squads, upgrades, icon, cost, cp_cost, parent, required_level` + неименованная колонка с русским описанием
(единственный русский текст по апгрейдам во всём архиве). В UI это «тренировки» (`TrainingWindow`, 5 слотов `training_slot_1..5`
в `InfantryInfoPanel`), иконки — `ui/pictures/inventory/medal_*.dds`. `cp_cost` везде 0, т.е. покупается только на глобальной карте.

| sysname | Описание из файла | Апгрейд → эффект | Цена | Условие |
|---|---|---|---|---|
| `georgy_cross_vdv` | Георгиевский крест, +10% морали | `morale_upgrade_vdv`: `morale=vdv_moral_upgraded` (2500→2750 на ур.0, 3500→3850 на ур.5) | 40 | |
| `valor_reward_2` | Медаль «За доблесть» 2-й ст., +10% стамины | `stamina=vdv_stamina_upgraded` (200→220 … 300→330) | 20 | |
| `valor_reward_1` | «За доблесть» 1-й ст., ещё +стамина | `stamina=vdv_stamina_upgraded_2` (240 … 350) | 50 | parent `valor_reward_2` |
| `honor_reward_squads_vdv` | Медаль «За отвагу», +10% скорости отрядов | `run_anim_factor, max_velocity, max_acceleration *1.1` | 15 | |
| `honor_reward_crews_vdv` | «За отвагу», +10% скорости техники | перк `experiencedDriver` | 15 | только экипажи |
| `distinction_reward_squads` | «За боевые отличия», +10% скорость самолечения | перк `alteredHumanHealSpeed` | 10 | |
| `distinction_reward_crews` | «За боевые отличия», +10% скорость ремонта | перк `acceleratedRepairing` | 10 | только экипажи |
| `zhukov_reward_squads` | Медаль Жукова, +10% скорострельность отрядов | перк `alteredShotBurstPeriod` → `*_period_upgraded=*0.9` | 30 | |
| `zhukov_reward_crews` | Медаль Жукова, +10% скорострельность техники | перк `alteredShotBurstVehiclePeriod` | 30 | только экипажи |
| `merit_reward_2` | «За заслуги перед Отечеством» 2-й ст., +10% здоровья | `health=*1.1` | 20 | |
| `merit_reward_1` | то же 1-й ст., +15% здоровья сверху | `health=*1.15` | 50 | parent `merit_reward_2` |
| `order_of_courage` | Орден Мужества, раз в 5 мин +500 морали | перк `morale_self_recovery` | 70 | `required_level=3` |
| `bravery_reward_2` | «За храбрость» 2-й ст., дальность спринта | `max_sprint_radius=85` (база 70) | 50 | |
| `bravery_reward_1` | «За храбрость» 1-й ст., увороты в спринте | перк `upgrade_sprint_miss` | 40 | parent `bravery_reward_2` |
| `hero_of_russia` | Герой России, раз в 10 мин +500 морали всем в радиусе | перк `morale_around_recovery` | 100 | `required_level=5` |
| `suvorov_reward` | Медаль Суворова, −20% длительности моральных событий | перк `morale_event_scale` | 50 | |

Ограничения: список допустимых отрядов (`squads`), цепочка `parent`, минимальный уровень опыта `required_level`,
число слотов тренировок в UI (5).

### 1.6. Пресеты — `squad_upgrade_presets.xml`

Колонки: `sysname, squad_sysname, upgrades, trainings, upgrade_items`. Пресет = «отряд + набор апгрейдов/медалей/предметов»,
адресуемый параметром `upgrade_sysname` в триггерах (`a_spawnUnitGroupToZone`, `a_gmAddUnitToPool`, `a_gmAddUnitToCityShop`,
`a_networkAddToPool` — см. `locale\trigger_actions.xml`).

Примеры: `R3 vdv_ak12_rifle | rus_vdv | upgrades=vdv_ak12_rifle`; `R24 ua_atgm_kornet | ua_atgm_squad | upgrades=ua_atgm_kornet,ua_atgm_add_member`;
`R94 rus_vdv_stamina_up_2 | rus_vdv | trainings=valor_reward_1,valor_reward_2`; `R101 rus_vdv_hmg_scopes | rus_vdv_hmg_squad | upgrade_items=scopes_upgrade_item`;
`R105 rus_vdv_combat | (8 типов отрядов) | upgrade_items=vdv_combat_skill_upgrade_item`.

То есть «отряд + оптика как отдельный вариант» — идея, которую сами разработчики Гостомеля используют для спавна врагов и наград.

### 1.7. Опыт — `exp_levels.xml`

Тот же принцип, что в Warfare (строка = 6 значений по уровням 0..5), но разделов больше:

| Раздел | Формат | Примеры |
|---|---|---|
| `#levels` | пороги опыта | `infantry 0/99/399/1200/2400/3999` |
| `#health` | HP | `health_infantry 70…105` |
| `#close_combat` (= `base_fighting_skill`) | коэффициент | `storm 3…8`, `storm_upgraded 3.5…9`, `infantry_combat_upgraded`, `spec_squad_upgraded`, `crew_upgraded` |
| `#aim_deviation` | 3 диапазона | `arifle`, `arifle_adv`, `arifle_adv2`, `srifle*`, `lmg*`, `kord_aim*` |
| `#direct_damage` | урон патрона по уровням | `ammo_762 ap7 fl8 … fl32` |
| `#shot_period/burst_period` | темп | `inf_ak74 2-5 … 1-3` |
| `#stamina` | `стамина : реген : задержка` | `vdv_stamina 200:3:3 … 300:4:2`, `_upgraded`, `_upgraded_2` |
| `#morale` | `макс : реген : снижение потери при смерти` | `vdv_moral 2500:3:0.10 … 3500:5:0.10`, `vdv_moral_upgraded` |
| `#morale_aura` | `реген : радиус` | `common_morale_aura 2:15 … 6:90`, `_upgraded 2:18 … 6:108` |

Строки `*_upgraded` для `close_combat` существуют, но в `squad_upgrades.xml` боевой навык повышается множителем `*1.2`,
а не ссылкой — т.е. `*_upgraded`-строки навыка, вероятно, задел/остаток.

---

## 2. Техника

### 2.1. Структура

Три таблицы на класс (`tank_`, `car_`, `heli_`): `*_armor_upgrades.xml`, `*_engine_upgrades.xml`, `*_gun_upgrades.xml`
+ `*_upgrade_presets.xml`. Формат тот же — дельта над строкой `tanks.xml`/`cars.xml`/`helicopters.xml`, привязка через `unit_sysname`.

| Таблица | Колонки (подмножество базовой таблицы) |
|---|---|
| `*_armor_upgrades` | `sysname, unit_sysname, mass, max_acceleration, max_deceleration, max_velocity, deceleration_factor, max_reverse_velocity, max_oscillation_angle, max_vert_angle, angle_accel, angle_velocity, turn_radius, abilities, perks, [vision_radius], detection_radius_stay, detection_radius_move, fuel_consumption, modules, unit_class, supply_cost, mesh` |
| `*_engine_upgrades` | `… ходовые …, fuel_consumption, fuel_tank_capacity, supply_cost, mesh, voices, exhaust_points, exhaust_effect, sound_chassis` (у машин ещё `people_capacity, perks, modules, max_trailer_angle, max_wheel_angle`) |
| `*_gun_upgrades` | `… ходовые …, abilities, perks, vision_radius, detection_radius_*, sprite_type, fuel_consumption, people_capacity, capacity_ammo_recharger, supply_cost, unit_set, reaction_blackboard, [modules], gun_slots, gun_mounts, ammunition, mesh, [voice_state], hatch_animations, [call_crew], tech_pic, garrison_pic` |
| `*_upgrade_presets` | `sysname, unit_sysname, engine, armor, gun, inventory_items` |

В базовых `tanks.xml`/`cars.xml`/`helicopters.xml` добавлена колонка `gun_slots` (ссылки на `weapon_slots.xml`), остальное —
как в Warfare (`gun_mounts`, `ammunition`, `modules`, `mesh`), плюс `cp_cost`, `supply_*`, `unit_set` и т.п.

Цена апгрейда техники берётся **не** из этих таблиц (`supply_cost` везде пуст), а из `inventory_items.cost/cp_cost` предмета,
который на них ссылается. Пресеты, выдаваемые триггером, цены не имеют.

### 2.2. Что реально заполнено

**Танки** (`tanks.xml`): апгрейды только у `t72_b`, `btr_d`, `2c1`.

| Апгрейд | Юнит | Дельта |
|---|---|---|
| armor `t72b_mangal` | `t72_b` | `modules=t72_b_tracks, t72_b_mangal_turret, t72_b_gun, t72_b_engine, t72_b_base` |
| armor `t72b_stock` | `t72_b` | `modules=…, t72_b_turret, …` |
| gun `t72b_mangal_gun` | `t72_b` | `gun_mounts=t72b_cannon_mangal, t72b_machine_gun_coaxial, t72b_smoke_grenade_launcher` + боекомплект |
| gun `t72b_kord_gun` | `t72_b` | `gun_mounts=t72b_cannon, …coaxial, t72b_machine_gun_kord, …smoke`; `ammunition=… , ammo_127:300, …` |
| gun `btr_d_addSlot_gun` | `btr_d` | `gun_slots=ADD mounted_gun_slot` |
| gun `btr_d_kord_gun` | `btr_d` | `gun_mounts=btr_d_kord`, `ammunition=ammo_127:1200`, `mesh=btrd_chassis.model`, `reaction_blackboard=infantry,light_vehicle,helicopter`, анимации люка |
| gun `btr_d_ags_gun` | `btr_d` | `gun_mounts=btr_d_ags`, `ammunition=ammo_30mm_ags30:300` |
| gun `btr_d_atmg_gun` | `btr_d` | `gun_mounts=btr_d_atgm`, `ammunition=missile_tow:12`, `mesh=btrd_ptur.model`, `people_capacity=0`, `detection_radius_shoot=250` |
| gun `2c1_ua_turret` | `2c1` | `gun_mounts=2c1_ua_howitzer`, `mesh=2c1_ua_chassis.model` |

Разница модулей башни Т-72Б (`modules.xml`): `t72_b_turret` — борт `tank_steel_armor:180`, крыша `reactive_armor:120`,
лоб `reactive_armor2:410`; `t72_b_mangal_turret` — борт `220`, крыша `175`, лоб `480` + дополнительные видимые узлы брони
(`top_armor_nodes=armor_base_turret_21..24…`). То есть **апгрейд брони = подмена набора модулей** (слои брони + видимые
навесные узлы модели) и, при необходимости, `mesh`.

`tank_engine_upgrades.xml` — только заголовок, строк нет.

**Машины** (`cars.xml`):

| Апгрейд | Юнит | Дельта |
|---|---|---|
| armor `btr3e_cage_armor` | `btr3e` | `mass *1.1`, `max_acceleration/deceleration/velocity/reverse *0.9`, `deceleration_factor *1.1`, модули `btr3e_cage_*` (борт/лоб/корма `vehicle_slat_armor:50` вместо `vehicle_steel_armor`) |
| armor `btr82a_armor`, `gaz2975_tigr_armor`, `ural4320_*_armor` | соотв. | подмена модулей на `*_armor_*` (в основном добавляются видимые узлы навесной брони `armor_body_regular_*`, `armor_base_punk_*`; толщины у `btr82a`/`tigr` те же) |
| armor `brdm2ms_armor` | `brdm2` | модули `brdm2ms_*` (борт 30→50) + `mesh=brdm_2ms_chassis.model` |
| armor `brdm2_9p148_armor` | `brdm2` | модули `brdm2_9p148_*` + `mesh=brdm_2_9p148_chassis.model` |
| engine `brdm2ms_engine` | `brdm2` | `max_acceleration *1.1`, `max_velocity *1.1` |
| engine `kraz_convoy_slow` | `kraz6322` | `max_velocity *0.45` (сценарный) |
| gun `brdm2ms_gun` | `brdm2` | `gun_mounts=brdm2ms_hmg, brdm2ms_mg` |
| gun `brdm2_9p148_gun` | `brdm2` | `gun_mounts=brdm_9p148_atmg`, `ammunition=missile_shturmb:10` |
| gun `mitsubishi_l200_ua_HMG/AGS/MG` | пикап | `gun_mounts` + боекомплект + `mesh` + анимации люка |
| gun `gaz2975_tigr_2a42` | Тигр | `gun_mounts=tigr_2a42, tigr_pkt`, `ammunition=shell_30hei:500, ammo_762x54:1000` |
| gun `kozak2_ags30`, `kozak2_kord` | Козак-2 | `gun_mounts` + боекомплект |

Пресеты (`car_upgrade_presets.xml`) комбинируют их: `brdm2ms = engine+armor+gun`, `gaz2975_tigr_2a42_armor = armor+gun`,
`brdm2_9p148 = armor+gun` и т.д. `tank_upgrade_presets.xml`: `btr_d_kord = inventory_items: mount_slot_item_rus, mounted_kord_item`;
`t72b_mangal = armor t72b_mangal + gun t72b_mangal_gun`; `t72b_kord = armor t72b_stock + gun t72b_kord_gun`.

**Вертолёты**: все четыре `heli_*` файла содержат только заголовок — механика для вертолётов заготовлена, но не наполнена.

Игроку-покупателю из апгрейдов техники реально доступно только то, что обёрнуто в `inventory_items`: слот под оружие на БТР-Д
(`mount_slot_item_rus`, 100) и оружие в него (`mounted_kord_item` 100, `mounted_gl_ags_item` 50, `mounted_atgm_launcher_item` 800).
Остальное (мангал Т-72, решётки БТР-3Е, БРДМ-2МС) выдаётся **только пресетами** — как готовые варианты юнита.
Ссылки `car_gun_upgrades=hamvee_*` в `inventory_items` битые (таких строк в `car_gun_upgrades.xml` нет) — наследие предыдущей игры.

---

## 3. UI и скрипты

### 3.1. Окна (`scripts\ui`)

| Файл | Что это |
|---|---|
| `ArmyManagerWindow.txt` | Главный экран армии на глобальной карте: `army_grid_*`, `shop_grid`, `unit_info`, `inventory_player`, `inventory_shop`, `supplies_panel`, `reinforcement_panel`, ресурсы `goodwill_credits_text`, `manpower_text`, `supply_text`, кнопки `button_repair_all/heal_all/resupply_all/refuel_all` |
| `ArmyManagerWindow\UpgradeSlot.txt`, `WeaponSlot.txt`, `TrainingSlot.txt` | Шаблоны слотов: `background`, `drop_zone` / `empty, active, weapon_icon, drop_zone, unavailable` / `disabled, empty_inactive, empty_active, icon` |
| `InfantryInfoPanel.txt` | Карточка отряда: `training_slot_1..5`, `weapon_slot_1..6`, `ammo_slot_1..6`, `exp_progress`, `rank_icon`, `preview_widget`, `button_heal/resupply/del` |
| `VehicleInfoPanel.txt` | Карточка техники: `upgrade_slot_1..5`, `weapon_slot_1..6`, `ammo_slot_1..6`, прогресс-бары топлива/запчастей/БК, `button_repair/resupply/refuel/del` |
| `InventoryGrid.txt`, `InventoryItemWeapon.txt`, `InventoryItemUpgrade.txt`, `InventoryItemEmpty.txt`, `DragnDropSlot.txt` | Сетка инвентаря и ячейки предметов (`price`, `slot_highlight`), drag-n-drop |
| `TrainingWindow.txt`, `TrainingItem.txt`, `TrainingTooltip.txt` | Окно медалей: `items_first_line`, `items_second_line`; элемент: `icon, name, description, price, train_button` |
| `SellBuyConfirmWindow.txt` | Подтверждение покупки/продажи с тремя ценами `price_gp, price_mp, price_rp` |
| `UnitsGrid.txt`, `UnitsShopGrid.txt`, `UnitGridItemSquad/Tech/Empty.txt`, `ArmyManagerWindow\FilterButton.txt` | Сетки юнитов игрока и магазина, фильтр |
| `WeaponTooltip.txt`, `ExperienceTooltip.txt`, `ModulesView.txt`, `ArmoringView.txt` | Подсказки оружия/опыта, схема модулей и бронирования |
| `Improvements\*.txt` | **Не апгрейды юнитов**: значки бонусов зон (`CommandPoints`, `CommandPointsGrowth`, `EnemyReinforcementBlockage`, `Evacuate`, `Morale`, `Slot`, `Spawn`) — пара к `zonesImprovements.json` и триггеру `a_setIconImprovements` |
| `GlobalShop.txt`, `GlobalShopUnit.txt`, `GlobalShopUnitManage.txt`, `ReinforcementShop.txt`, `StatisicAwardsMenu.txt` | Одноимённые с Warfare файлы, унаследованы; новый экран армии построен не на них, а на `ArmyManagerWindow` |

### 3.2. На чём написана логика

Все `.txt` в `scripts\ui` — табличная разметка: `name | type | region | link | tip | property | value`. Типы виджетов по всему
каталогу: `widget, text, button, text_button, progress_bar, list_box, combobox, slider, grid, edit, memo, animated_widget`.
Свойства — только внешний вид (`image*`, `font*`, `color*`, `align`, `sound_pressed`, `enabled`, `is_interactable`…).
**Ни одного обработчика, имени функции или ссылки на скрипт нет.** Движок находит виджеты по жёстко заданным именам
(`weapon_slot_3`, `train_button`, `drop_zone`) и сам вешает поведение. Переименование/удаление виджета = поломка окна.

### 3.3. Lua

| Файл | Содержимое |
|---|---|
| `autoexec.lua` | Консольные переменные, выбор режима запуска (`game.enterSelectLanguage()`, `game.enterGlobalMap`, `game.enterTacticalMap`, `game.startSkirmish`) |
| `scripts\global_map.lua` | Старые обработчики глобальной карты (`mapOnStart`, `addMissionReserve`, `mapOnLeaveTacticalMap`) |
| `scripts\lua\tools.lua` | `addUnit` → `game.addTankReserve / addSquadReserve / addCarReserve / addHeliReserve(uid)` — **один аргумент, без апгрейда** |
| `scripts\lua\reserves.lua` | Таблица резервов из Syrian Warfare (`sirian_police`, `tank_t72_arm`…) — мёртвые данные |
| `scripts\triggers.lua` | `game.spawnTank/Car/Heli/Squad(unit_id, x, y, z, angle, side)` — без параметра апгрейда; демо-функции старого Warfare |
| `scripts\lua\constants.lua`, `spawns.lua`, `gm_effects.lua`, `skirmish.lua`, `network.lua` | Константы, список из двух миссий, эффекты карты, служебное |

Lua-функций вида «дать апгрейд / предмет / медаль / уровень» в распакованных скриптах **нет**. Управление апгрейдами в миссиях
идёт через редактор триггеров (`locale\trigger_actions.xml`, `trigger_conditions.xml`):

- `a_spawnUnitGroupToZone … апгрейдом [upgrade_sysname] … экипажем [crew_sysname], уровнем [number]`
- `a_gmAddUnitToPool … апгрейдом [upgrade_sysname], опытом [number]`; `a_networkAddToPool` — то же для сети
- `a_gmAddUnitToCityShop` / `a_gmDeleteUnitFromCityShop … апгрейдом [upgrade_sysname]`, `a_gmSetCityShop … [shop_preset]`,
  `a_gmEnableCityShop`, `a_gmSetBuyFilterCityShop`
- `a_gmPlayerItemAction [add/remove] [item] [number]`, `a_gmShopItemAction` — выдать/убрать предмет инвентаря
- `a_gmEnableTraining [gm_point_name] [yes/no]` — включить покупку медалей в точке карты
- условие `c_gmCheckPlayItem [item]`

---

## 4. Данные против движка

### 4.1. Чистые данные (значения, которые можно перенести руками)

- Сами числа: множители HP/скорости, строки `exp_levels` (`*_adv`, `*_upgraded`), параметры `guns`, слои брони в `modules`,
  наборы `gun_mounts`/`ammunition`/`mesh` для вариантов техники.
- Состав комбинаций (пресеты) и цены.
- Вёрстка окон (координаты, картинки).

### 4.2. Требует кода движка Гостомеля (в Warfare отсутствует)

| Что | Почему не заработает в Warfare |
|---|---|
| Загрузка таблиц `squad_upgrades`, `*_upgrades`, `*_upgrade_presets`, `inventory_items`, `weapon_slots`, `infantry_training` | Warfare читает фиксированный список species-файлов; лишние файлы просто не откроются |
| Разбор операций `*1.1`, `ADD`, `REMOVE` и слияние дельты с базовой строкой при создании юнита | Парсер ячеек Warfare таких выражений не знает |
| Колонки `weapon_slots_standard/special`, `inventory_items`, `aim_level`, `morale`, `morale_aura`, `stamina`, `max_sprint_radius`, `recon_drone`, `personal_weight`, `gun_slots`, `cp_cost` | В Warfare оружие — `humans.gun_mounts` + `humans.ammunition`; неизвестные колонки игнорируются либо ломают загрузку (не проверено) |
| Условный синтаксис `aim_deviation = arifle, advanced:arifle_adv, …`, колонки `*_upgraded`, `detection_radius_*_multiplier` в `guns` | В Warfare `aim_deviation` — одно имя строки `exp_levels` |
| Перки: `alteredShotBurstPeriod`, `alteredShotBurstVehiclePeriod`, `acceleratedGunDeploy`, `acceleratedRepairing`, `acceleratedMiningDemining`, `alteredHumanHealSpeed`, `experiencedDriver`, `additionalAmmunitionTypes`, `artillery_correction`, `use_recon_drone`, `morale_event_scale`, `morale_self_recovery`, `morale_around_recovery`, `upgrade_sprint_miss`, `sprint` | Перк — имя, зашитое в код. В Warfare колонки `abilities`/`perks` в `humans.xml` есть, но пусты во всех 230 строках; в `tanks.xml` колонка `perks` пуста, в `abilities` встречается только `artillery` (3 строки) |
| Системы морали, стамины/спринта, дронов, корректировки артиллерии, веса снаряжения | Отсутствуют как подсистемы |
| Окна `ArmyManagerWindow`, `InfantryInfoPanel`, `VehicleInfoPanel`, `TrainingWindow`, `Inventory*`, drag-n-drop, превью | Вёрстка без кода мертва: поведение привязано к именам виджетов внутри exe |
| Триггеры `a_gm*Item*`, `a_gmEnableTraining`, параметр `upgrade_sysname` у спавна | Набор действий триггеров зашит в движок/редактор |
| Постоянное хранение инвентаря, медалей и опыта отряда между миссиями | Формат сохранений/гарнизона |

### 4.3. Что это значит для мода

В Warfare единственный рабочий носитель «апгрейда» — **отдельная строка юнита** (вариант), причём игра и сама так устроена:
`tank_abrams_base` / `_guidsys` / `_arm` / `_muss`, `tank_t72_base` / `_smoke` / `_arm`, `car_btr80_base` / `_arm` / `_gun`,
`car_hummer_m240` / `_m240_arm` / `_m240_arm2` (проверено по `tanks.xml` и `cars.xml` Warfare).
Вариант-юнит в Warfare может отличаться: HP (`humans.health` → своя строка `exp_levels`), скоростью, оружием и боекомплектом
(`gun_mounts`, `ammunition`), точностью (своя копия `guns` с другой строкой `aim_deviation`), уроном (своя строка патрона в
`exp_levels`/`ammunition`), темпом (`shot_period`/`burst_period`), обзором и заметностью (`vision_radius`, `detection_radius_*`),
ближним боем (`squads.base_fighting_skill`), порогами опыта (`squads.exp_levels`), бронёй (`modules`), моделью (`mesh`), ценой.
«Покупка апгрейда» тогда = обмен юнита на вариант в магазине/подкреплениях (с потерей накопленного опыта, если движок
не умеет подменять тип у живого юнита — это надо проверять отдельно).

---

## 5. Каталог апгрейдов Гостомеля

Русских названий предметов в распаковке нет: `locale\strres.xml` содержит 5 строк (выбор языка), строковые ресурсы игры
в эти архивы не попали. Названия ниже — по комментариям в данных (`infantry_training`, `guns.comment`) и по смыслу sysname;
там, где это моя расшифровка, стоит «≈».

### 5.1. Апгрейд-предметы пехоты (`item_type=upgrade`)

| Предмет | Название | Эффект | Цена / CP | Вес | Ограничения |
|---|---|---|---|---|---|
| `vdv_vest_light_item` | ≈ Лёгкий бронежилет | HP ×1.05 | 20 / 20 | 3 | |
| `vdv_vest_heavy_item` | ≈ Тяжёлый бронежилет | HP ×1.15; скорость, ускорение, анимация бега ×0.9 | 20 / 20 | 6 | parent: лёгкий |
| `vdv_ammovest_item` | ≈ Разгрузка | весь боекомплект ×1.25 (`ammunition_multiplier=ALL:1.25`) | 30 / 30 | 1 | |
| `scopes_upgrade_item` | ≈ Прицелы | `aim_level=advanced_2` (разброс автомата на ур.0: 1–1.3 → 0.9–1.3 ближний, 0.8–1 → 0.7–0.9 дальний) | 60 / 60 | 0.5 | |
| `vdv_combat_skill_upgrade_item` | ≈ Рукопашная подготовка | `base_fighting_skill ×1.2` | 20 / 20 | | 12 типов отрядов |
| `radio_upgrade_item` | ≈ Рация | аура морали: радиус +20% (`2:15…6:90` → `2:18…6:108`) | 30 / 30 | 0.3 | 12 типов отрядов |
| `vdv_sniper_slot_item` | ≈ Слот снайпера | Росгвардии +слот СВД-С | 90 / 90 | | `rus_rosgvar` |
| `vdv_razvedka_sniper_slot_item` | ≈ Слот снайпера разведки | разведке +слот (по умолчанию Винторез) | 120 / 90 | | `rus_vdv_razvedka` |
| `vdv_rpg_slot_1_item` | ≈ Слот гранатомётчика | +слот РПГ-7 | 100 / 100 | | `rus_rosgvar`, `rus_vdv` |
| `vdv_rpg_slot_2_item` | ≈ Второй гранатомётчик | +ещё слот РПГ | 120 / 120 | | parent: слот 1 |
| `vdv_machinegun_slot_1_item` | ≈ Слот пулемётчика | +слот РПК-74М | 80 / 80 | | `rus_rosgvar` |
| `vdv_machinegun_slot_2_item` | ≈ Второй пулемётчик | +ещё слот | 100 / 100 | | parent: слот 1 |
| `vdv_pzrk_slot_item` | ≈ Слот ПЗРК | +слот «Верба» | 60 / 60 | | `rus_vdv` |
| `vdv_c4_slot_upgrade_item` | ≈ Взрывчатка | сапёрам +слот C4 | 70 / 70 | | `rus_vdv_engineers` |
| `smoke_upgrade_item` | ≈ Дымовые гранаты | +слот дымов | 30 / 30 | | Росгвардия, РПГ, расчёты |
| `vdv_grenades_upgrade_item` | ≈ Ручные гранаты | +слот гранат | 30 / 30 | | расчёты, снайперы, экипажи, командиры |
| `vdv_deploy_upgrade_item` | ≈ Быстрое развёртывание | перк `acceleratedGunDeploy` (Корнет 8 с → 6 с) | 20 / 20 | | расчёты ПТРК, миномёта, станковые |
| `vdv_correction_upgrade_item` | ≈ Корректировка огня | перк `artillery_correction` | 40 / 40 | 1.5 на бойца | снайперы, сапёры, РПГ |
| `mavic_upgrade_item` | ≈ Квадрокоптер Mavic | перк `use_recon_drone`, `recon_drone=mavic3:4` | 80 / 80 | 1.5 на бойца | `rus_vdv`, `rus_rosgvar` |
| `mining_demining_upgrade_item` | ≈ Сапёрный набор | перк `acceleratedMiningDemining` | 20 / 20 | | сапёры |
| `vdv_atgm_ammunition_types_item` | ≈ Доп. типы ракет | перк `additionalAmmunitionTypes` → `guns.ammunition_upgraded` | 50 / 50 | | расчёт ПТРК |

### 5.2. Оружие пехоты с ненулевой ценой (`item_type=weapon`)

| Предмет | Оружие | Слот | Цена |
|---|---|---|---|
| `inf_ak12_item`, `inf_ak15_item` | АК-12 / АК-15 | `rifles_lvl2, rifles_lvl3` | 40 |
| `inf_a545_item`, `inf_a762_item` | А-545 / А-762 (рассеивание 9 против 20 у АК-74М) | `rifles_lvl2, rifles_lvl3` | 80 |
| `inf_ak12k_item`, `inf_ak15k_item`, `inf_aks74u_item` | укороченные | `pistols` | 20 / 20 / 10 |
| `inf_ak12_silent_item` | АК-12 с глушителем (заметность выстрела ×0.7) | `rifles` | 200 |
| `inf_m4_item`, `inf_NGSW-R_item` | M4 / NGSW-R | `rifles` | 100 / 200 |
| `inf_pkm_item`, `inf_pkp_default_item`, `inf_lwmmg_item` | ПКМ / ПКП «Печенег» / LWMMG | `inf_machinegun` | 20 / 80 / 300 |
| `inf_asvk_item`, `inf_barret_item`, `inf_vintorez_item`, `inf_tslv_item`, `inf_m2010_default_item` | АСВК / Barrett / Винторез / ЦСЛВ / M2010 | `sniper_rifle` | 100 / 100 / 100 / 120 / 80 |
| `inf_nlaw_item`, `inf_rshg2_item`, `inf_rpo_item` | NLAW / РШГ-2 / РПО | `rpg` | 60 / 50 / 80 |
| `inf_javelin_default_item` | Javelin | `light_atgm` | 50 |
| `inf_hand_gl_default_item` | ручной гранатомёт 40 мм | `hand_gl` | 40 |
| `inf_hkmp5_item` | HK MP5 | `pistols` | 100 |
| `inf_sg_heavy_default_item`, `inf_tnt_default_item`, `inf_tnt_item` | тяжёлый дым / тротил | `smoke_grenade` / `c4_explosive` | 10 / 30 / 40 |
| `mounted_recoilless_gun_rus_item`, `mounted_gl_ags_item` | СПГ / АГС-30 для расчёта (меняет иконку и озвучку отряда) | `inf_mounted_weapon` | 80 / 50 |

Оружие по умолчанию (АК-74М, РПК-74М, СВД-С, РПГ-7, «Верба», Корнет, ПЯ) — цена 0 или пусто.

### 5.3. Медали

См. таблицу в 1.5 (16 медалей, 10–100 очков, две с требованием уровня 3 и 5, три двухступенчатые цепочки).

### 5.4. Техника

| Апгрейд | Название | Эффект | Цена |
|---|---|---|---|
| `mount_slot_item_rus` + `mounted_kord_item` | ≈ БТР-Д: турель + «Корд» | 12.7 мм, 1200 патронов, может бить по вертолётам | 100 + 100 |
| `mount_slot_item_rus` + `mounted_gl_ags_item` | ≈ БТР-Д: АГС-30 | 300 гранат | 100 + 50 |
| `mount_slot_item_rus` + `mounted_atgm_launcher_item` | ≈ БТР-Д: ПТРК (БТР-РД) | 12 ракет, десант 0, другая модель | 100 + 800 |
| пресет `t72b_mangal` | ≈ Т-72Б3 с «мангалом» | башня: крыша 120→175, борт 180→220, лоб 410→480; навесные узлы | только пресет |
| пресет `t72b_kord` | ≈ Т-72Б3 с «Кордом» | +зенитный 12.7 мм, 300 патронов | только пресет |
| пресет `btr3e_cage` | ≈ БТР-3Е с решётками | решётчатая броня по бортам/лбу/корме; масса ×1.1, динамика ×0.9 | только пресет |
| пресет `brdm2ms` | ≈ БРДМ-2МС | борт 30→50, скорость и ускорение ×1.1, новые пулемёты, новая модель | только пресет |
| пресет `brdm2_9p148` | ≈ 9П148 «Конкурс» на БРДМ-2 | ПТРК, 10 ракет «Штурм» | только пресет |
| пресеты `gaz2975_tigr_armor`, `gaz2975_tigr_2a42`, `gaz2975_tigr_2a42_armor` | ≈ Тигр: навесная броня / модуль с 2А42 | 30 мм пушка 500 снарядов + ПКТ | только пресет |
| пресеты `btr82a_armor`, `ural4320_*_armor` | ≈ навесная броня / «мангал» | визуальные узлы брони (толщины те же) | только пресет |
| пресеты `kozak2_ags30`, `kozak2_kord`, `mitsubishi_l200_ua_*` | ≈ варианты вооружения | АГС / Корд / ПК | только пресет |

### 5.5. Идеи для эмуляции в Warfare вариантами юнитов

| Идея | Откуда | Как сделать в Warfare | Переносимость |
|---|---|---|---|
| Отряд + оптика | `scopes_upgrade_item`, `*_adv`/`*_adv2` | Копии стволов в `guns.xml` с `aim_deviation` на новую строку `exp_levels` (взять числа `arifle_adv2`, `srifle_adv2`, `lmg_adv2`), вариант людей/отряда с этими `gun_mounts` | высокая |
| Отряд + бронежилеты | `vdv_vest_light/heavy` | Новая строка `health_*` в `exp_levels` (×1.05 / ×1.15), у тяжёлого — `max_velocity`, `max_acceleration` ×0.9 | высокая |
| Отряд + разгрузка | `vdv_ammovest_item` | `humans.ammunition` ×1.25 | высокая |
| Отряд + пулемётчик / гранатомётчик / снайпер | `vdv_*_slot_*` | Вариант `squads` с заменой одного `member` на бойца с ПК/РПГ/СВД | высокая |
| Отряд + глушители | `inf_ak12_silent` | Копия ствола с меньшим `detection_radius_shoot` у людей варианта (в Warfare это поле у человека, не у оружия) и другим `shot_sound` | средняя |
| «Обстрелянный» отряд (скорострельность) | Медаль Жукова | Копии стволов с `burst_period`/`shot_period` ×0.9 (своя строка в `exp_levels`) | высокая |
| Отряд + рукопашная подготовка | `vdv_combat_skill_upgrade` | `squads.base_fighting_skill` → новая строка `exp_levels` ×1.2 (в Гостомеле есть готовые `storm_upgraded`, `infantry_combat_upgraded`) | высокая |
| Быстрый отряд | Медаль «За отвагу» | `max_velocity`, `max_acceleration` ×1.1 | высокая |
| Танк + ДЗ / «мангал» | `t72b_mangal` | Вариант танка с другим набором `modules` (слои `reactive_armor`, большие толщины); визуал — только если есть модель | высокая по статам, визуал под вопросом |
| БТР + решётки | `btr3e_cage` | `modules` с противокумулятивным типом брони (если в `armor_types.xml` Warfare есть аналог), масса ×1.1, динамика ×0.9 | средняя |
| Машина/БТР + смена вооружения | `btr_d_*`, `tigr_2a42`, `kozak2_*` | Обычные варианты `gun_mounts` + `ammunition` (Warfare уже так делает: `car_btr80_gun`) | высокая |
| Форсированный двигатель | `brdm2ms_engine` | `max_velocity`, `max_acceleration` ×1.1 | высокая |

Не эмулируется вариантами: медали морали (Георгиевский крест, Орден Мужества, Герой России, Суворова), стамина и спринт,
рация (аура морали), квадрокоптер, корректировка артиллерии, ускоренный ремонт/лечение/минирование, ускоренное развёртывание
(в `guns.xml` Warfare нет `deploy_time`), дополнительные типы боеприпасов по перку (но можно просто дать варианту другой `ammunition`).

---

## 6. Что не удалось проверить

1. **Русские названия и описания предметов из локализации** — в распаковке `locale\strres.xml` почти пуст (10 строковых ячеек),
   тексты UI/предметов отсутствуют. Названия в каталоге — расшифровка sysname, кроме медалей (описания есть в самом XML).
2. **Поведение движка**: порядок применения нескольких дельт, складываются ли множители, как выбирается строка из списка
   `squad_upgrades` предмета, что именно значит `cost` против `cp_cost`, лимит слотов апгрейдов, семантика `weight`/`personal_weight`
   (штраф или жёсткий лимит), точные числа перков («+10%» взято из комментариев дизайнеров, не из кода). Исполняемых файлов
   в архивах нет, код не смотрел.
3. **Наполнение магазина**: `shop_presets.xml` пуст; ассортимент, видимо, задаётся триггерами в файлах миссий/глобальной карты,
   которые я не разбирал (`spawns`, `logic_box`, `predefined_saves` не открывал).
4. **`gun_mounts.xml`, `ammunition.xml`, `armor_types.xml` Гостомеля** подробно не разбирал — только ссылки на них.
5. **Реакция Warfare на незнакомые колонки и файлы** — утверждение «не заработает» основано на отсутствии таблиц и колонок
   в данных Warfare, а не на запуске игры. Не проверено, игнорирует ли движок Warfare лишние колонки или падает.
6. **Сохранение опыта при подмене юнита на вариант** в Warfare — не проверялось, а от этого зависит, насколько «вариант»
   будет ощущаться апгрейдом, а не новой покупкой.
7. Полнотекстовый поиск по всему архиву (66 МБ `scripts`) не завершился по таймауту; поиск ограничивал `scripts\species`,
   `scripts\ui`, `scripts\json`, `scripts\lua`, `locale`. Упоминания апгрейдов в других каталогах могли остаться незамеченными.
