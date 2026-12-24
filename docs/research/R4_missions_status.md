# R4. Состояние переработки миссий кампании (мод против ванили)

Снимок на 2026-11-11. Сравнивались `D:\Games\Warfare\basis` (ваниль) и `D:\Games\Warefare Tactical Overhaul\basis` (мод, HEAD `cca0087`, рабочее дерево без незакоммиченных правок в отслеживаемых файлах).
Игра не запускалась; всё ниже получено статическим разбором файлов.

## 0. Главное

- **Переработаны 8 миссий из 12**: `intro`, `mission_camp`, `a3_region`, `mission3a`, `region1`, `mission11a`, `missionN2`, `mission_airport`.
- **Не тронуты 4 миссии**: `missionN3`, `mission3c`, `mission3c2`, `mission_xxx` — их `.spawn` и `.triggers` побайтно равны ванильным. Их затрагивают только общие правки (см. раздел 2) и +2 позиции в магазине.
- Основной объём усложнения сделан **в редакторе карт** (бинарный `.spawn`): в 6 миссиях добавлено от 16 до 72 вражеских отрядов и до 28 единиц бронетехники. Текстом (`.triggers`) сделаны волны только в `mission_camp`, `a3_region` и `mission_airport`.
- Найдены **3 несоответствия имён** между триггерами и картой в `region1` и `mission11a` (раздел 1, «Дефекты»).
- В моде лежат **отладочные настройки**, которые нельзя ставить игроку: `basis\userexec.lua` (`spawn_name = 'mission_camp'`) и `ALL_MISSIONS_AVAILABLE = true` в `constants.lua`.
- Из `.triggers` **можно** спавнить юнитов в любую существующую именованную зону и сажать их в существующие именованные здания — редактор карт для этого не нужен (раздел 5.1).

## 1. Миссии: мод против ванили

### 1.1 Как считалось

- `.triggers` — текстовый XML. Считались действия `a_spawnGroupToZone` / `a_spawnUnitToZone`; параметры: 1 — имя группы/юнита, 2 — класс (`squad`/`tank`/`car`/`helicopter`), 3 — sysname, 4 — зона, 5 — сторона, 6 — `prm=?`/`none`/`garrison`/`reserve`, 7 — `prm=?` или экипаж (`ar_btr_crew_01`, `ar_tank_crew_01`). Счёт точный.
- `.spawn` — бинарный, но формат простой: заголовок (версия, число записей), затем записи с маркером `DTA\0`, внутри поля «имя\0 + тип (0 — id, 1 — float, 2 — строка, 4 — структура) + значение». Число маркеров `DTA` совпадает со счётчиком в заголовке (проверено на `mission3c2`: 2542). Считались записи со `script_id` = `squads.txt#…`, `humans.txt#…`, `tanks.txt#…`, `cars.txt#…`, `helicopters.txt#…`; сторона — поле `team`. У бойцов поле `team` ненадёжно (часто `usa` по умолчанию), поэтому сторона бойца бралась у его отряда по `squad_id`. Это счёт по записям, а не по подстрокам, он точнее таблицы из `Mojahed_Spawn_Counts.md`.
- Стороны врага: `terrorists`, `taliban`, `enemy`. Свои: `usa` (игрок), `royal_family` (союзник).

### 1.2 Сводка по файлам `.spawn`

| Миссия | Размер ваниль → мод | SHA-1 (12 знаков) ваниль / мод | Отличается |
|---|---|---|---|
| intro | 507 490 → 547 047 | 04c4008e0b71 / 5b7987f1ada6 | да |
| mission_camp | 800 804 → 804 640 | c8fdd6780bf6 / eae8f0e61fd6 | да |
| a3_region | 448 866 → 506 649 | db7e65684e85 / 3d8688b48666 | да |
| mission3a | 977 501 → 1 064 422 | 1e05d3512241 / 9ed79d21690a | да |
| region1 | 1 646 644 → 1 709 993 | 80a672fb0a99 / 7de10efe38f2 | да |
| mission11a | 1 814 276 → 2 015 904 | 289a1d9831b0 / f1c98b57262c | да |
| missionN2 | 2 951 709 → 3 085 213 | de56834f7348 / fb2f2e7e5c12 | да |
| mission_airport | 1 881 261 → 1 882 137 | fbc0efb62590 / f4b1db35b5ad | да (минимально) |
| missionN3 | 808 835 | 0504ba987891 | нет |
| mission3c | 1 196 619 | 721f784790c4 | нет |
| mission3c2 | 617 812 | 7b4e37084975 | нет |
| mission_xxx | 2 174 158 | bb150505528b | нет |

Новых зон автор не добавлял ни в одной миссии: число зон в `.spawn` везде равно ванильному. Добавлялись юниты и **имена существующим зданиям** (`house_1xx`).

### 1.3 По миссиям

#### 1. intro («Нить судьбы») — переработана
- `.triggers`: 73 → 74 триггера, спавн-вызовов 16 → 18. Добавлен триггер `mi24_palace_attack` (guid 5301, изначально выключен, включается из `close_door`): 2 × `vertolet_mi24_base` в зону `heli_spawn`, агрессивное поведение, `a_attackZone(…, palace)`.
- `.spawn`, враг (`terrorists`): отрядов 43 → 59, бойцов 248 → 376, машин 13 → 31, танков 21 → 22. Добавлено: `ar_commando_01` +4, `ar_infantry_heavy_01` +3, `ar_infantry_medium_01` +2, `ar_infantry_pk` +2, `ar_infantry_rpg_squad_01` +5; БТР-70 ×4, БТР-80 с пушкой, «тойоты» ×10, «Уралы» ×3. Десять `tank_leclerc` заменены на `tank_t72_arm`, `tank_warrior` убран.
- `.spawn`, игрок (`usa`): танков 2 → 0 (убраны `tank_bradley_base` и `tank_m113_m240`), вместо `car_hummer_m240` — `car_hummer_ptur` и `car_dpv`, добавлен отряд `us_pathfinders`.
- Магазин: без изменений (2 позиции). Лимитов группы у миссии нет ни в ванили, ни в моде.

#### 2. mission_camp («Клад») — переработана
- `.triggers`: 70 триггеров, спавн-вызовов 71 → 80; враг (`enemy`) 41 → 48.
  - `Alarma`: +`ar_mojahed_01` в `spawnattack5`, +`ar_infantry_heavy_01` в `zone_heli_attack2`; обе группы агрессивные, `mobile`, идут в `Spawn_start` (на стартовую позицию игрока).
  - `spawnattack2`: +2 × `ar_mojahed_01`, +`ar_merc_ptur_squad_01`, +2 × `ar_mojahed_rpg_squad_01`.
  - `activateflag2`: включает зону `spawnattack5` и ванильный, но спящий триггер 1857 (`spawnattack5_caravan`).
  - Союзные подкрепления: `us_rangers_01` и `us_engineer` заменены на `us_mg_team_01` / `us_smaw_team_01`; добавлены вторые группы в вертолёты (`supp1b`, `supp2b`) и расчёт ПЗРК (`supp32`).
- `.spawn`: враг — отрядов 52 → 54 (+2 `ar_commando_01`), бойцов 279 → 293, танков 1 → 3 (`tank_t72_base`, `tank_tunguska`). Игрок — машин 2 → 1 (два `car_m817_passenger` заменены одним `car_m817_gun`).
- Лимиты группы: `infantry 4 → 3`, `light_vehicle 2 → 1`, `armored_transport 1 → 0`.
- Магазин: 6 → 8 позиций.

#### 3. a3_region («Змея») — переработана
- `.triggers`: 104 → 105 триггеров, спавн-вызовов 59 → 63; враг (`taliban`) 36 → 42, игрок (`usa`) 4 → 2.
  - `attack_escort_01_1`: +2 × `ar_mojahed_01`.
  - `spawn_attack_escort_02`: два `tank_bmp3` заменены на три `tank_bmp1_base`, третий везёт `ar_infantry_heavy_01`; новый триггер `attack_escort_02_bmp3_3` (guid 5110) высаживает десант и ставит БМП в патруль `flag_zone_01, flag_escort, flag_zone_02`.
  - `attack_escort_02_toyota`, `attack_escort_03_01`: `car_hummer_ptur` заменены на `car_brdm_missile` и `tank_bmp1_base` + 2 × `ar_mojahed_01`.
  - Десант «Блэкхоков»: вместо рейнджеров, ПТУР и двух инженеров — два отряда `uk_infantry`.
- `.spawn`, враг: отрядов 28 → 53, бойцов 154 → 338, танков 5 → 23, машин 5 → 17. Добавлено: `ar_infantry_pk` +10, `ar_infantry_heavy_01` +6, снайперы +2; `tank_bmp1_*` +8, `tank_t72_*` +5, `tank_shilka_base` +3, `tank_gvozdika` +2. Трофейный `tank_abrams_base` убран.
- Лимиты: `armored_transport 2 → 0`, `combat_vehicle 1 → 0`.
- `reinforcements.xml`: `a3r_reinf1` — `combat_vehicle 2 → 1`, `armored_transport 0 → 1`; `a3r_reinf2` — `armored_transport 2 → 0`.
- Магазин: 13 → 15 позиций.

#### 4. mission3a («Оазис») — переработана
- `.triggers`: 81 → 83 триггера, спавн-вызовов 21 → 21 (состав изменён).
  - `mi24_patrol_start` (guid 3001): патруль `heli_03`, `heli_04` по трём зонам каждый, топливо 100.
  - `infantry_1xx_enter_buildings` (guid 3100): `infantry_101…116` и `ptur_112` входят в `house_101…116`.
  - `counterattack`: `tank_challenger2` → `tank_t72_base`, `tank_warrior_ptur` → `tank_bmp1_ptur`.
  - `spawn_heli`: два `us_rangers_01` → `us_green_berets` и `us_green_berets_group`.
  - Добавлены 5 переменных (`dialog`, `dialog2`, `reinforcementgo`, `reinforcmenetdialog`, `vari1`); в триггерах они не используются.
- `.spawn`, враг: отрядов 71 → 109, бойцов 335 → 597, танков 6 → 34, машин 6 → 14, вертолётов 0 → 2 (`vertolet_mi24_nurs`). Добавлено: `ar_infantry_pk` +19, `ar_infantry_heavy_01` +7, `ar_commando_01` +5; `tank_gvozdika` +6, `tank_t72_*` +9, ЗСУ +6.
- `.spawn`, игрок: +`car_hummer_stinger`, +`car_m978_truck`.
- Лимиты: `light_vehicle 2 → 1`, `armored_transport 2 → 1`.
- `reinforcements.xml`: `mission3a_police` — `tank 2 → 1`, `infantry 0 → 2`; `mission3a_judge` — `combat_vehicle 2 → 1`; `mission3a_school` — `armored_transport 2 → 1`.
- Магазин: 14 → 16 позиций.

#### 5. region1 («Пилигрим») — переработана
- `.triggers`: 53 → 54 триггера, спавн-вызовов 52 → 50; враг 46 → 46, союзник 5 → 3.
  - `squad_1xx_enter_buildings` (guid 3100): `squad_101…121` → `house_101…121`.
  - `counteraftersafe`: `tank_warrior`, `tank_warrior_ptur` → 2 × `tank_bmp3`.
  - `spawnchinook`: десант из ПТУР и двух пехотных отрядов заменён одним `us_rangers_01`.
- `.spawn`, враг: отрядов 131 → 161, бойцов 429 → 611, танков 21 → 38, машин 14 → 21. Добавлено: `ar_commando_01` +9, `ar_mojahed_pk` +8, `ar_infantry_heavy_01` +4; `tank_t72_*` +6, `tank_bmp3` +4, `tank_tunguska` +3.
- Лимиты: `tank 2 → 1`, `light_vehicle 2 → 3`, `armored_transport 2 → 1`, `combat_vehicle 2 → 0`.
- `reinforcements.xml`: `region1_reinf` — `infantry 5 → 2`, `tank 1 → 0`, `light_vehicle 2 → 0`, `helicopter 0 → 1`.
- Магазин: 23 → 25 позиций.

#### 6. mission11a («Огненный дождь») — переработана
- `.triggers`: 187 → 189 триггеров, спавн-вызовов 129 → 130; враг 91 → 92.
  - `mi24_patrol_start` (guid 5401): спавн двух `vertolet_mi24_nurs` в `zone_spawnenemy`, патруль по `zone_battlefield…3` и `flag1z…4z`.
  - `squad_1xx_enter_buildings` (guid 5500): `squad_101…159` (без 129) → `house_1xx`.
  - `artank3dead`, `artank4dead`, `contattack2`: `tank_warrior*`, `tank_t55`, `car_btr70` → `tank_bmp3`, `tank_t72_base`, +`ar_infantry_rpg_squad_01`.
- `.spawn`, враг: отрядов 132 → 204, бойцов 436 → 1121, танков 45 → 55, машин 45 → 49. Добавлено: `ar_mojahed_01` +24, `ar_infantry_heavy_01` +23, `ar_mojahed_pzrk_squad_01` +6; `tank_t72_*` +12, `tank_gvozdika` +3. Убраны `tank_abrams_muss`, `tank_challenger2`, `tank_leclerc`.
- Лимитов группы у миссии нет. `reinforcements.xml`: `reinf1_11a` — `infantry 7 → 4`, `tank 2 → 1`, `armored_transport 3 → 1`, `combat_vehicle 2 → 0`; `reinf2_11a` — `artillery 2 → 1`, `infantry 7 → 5`, `tank 3 → 1`, `helicopter 2 → 1`, `light_vehicle 2 → 1`, `armored_transport 3 → 1`, `combat_vehicle 4 → 2`; `reinf3_11a` — `infantry 7 → 3`, `tank 1 → 0`, `combat_vehicle 2 → 0`.
- Магазин: 23 → 25 позиций.

#### 7. missionN2 («Спасти рядового Али») — переработана
- `.triggers`: 140 → 143 триггера, спавн-вызовов 98 → 99; враг 73 → 73.
  - `squad_1xx_enter_buildings` (guid 5500): `squad_101…160` → `house_101…160`.
  - `mi8_city_patrol` (guid 5601) и `refuel_mi8_patrol` (guid 5610, цикл): патруль `mi8_patrol` по `pat1…pat5` с дозаправкой каждые 500 секунд.
  - `spawnfence2`: `car_hummer_m240_arm2` → `car_toyota_gun`.
  - `spawbcrazyarv`: смена стороны `crazydelta` заменена удалением и спавном `us_delta_01` в `zone_house41`.
- `.spawn`, враг: отрядов 162 → 233, бойцов 542 → 970, машин 32 → 39, вертолётов 0 → 1 (`vertolet_mi8_base`). Добавлено: `ar_mojahed_pk` +25, `ar_mojahed_01` +16, `ar_infantry_pk` +8, `ar_mojahed_sniper` +7. У игрока `us_engineer` заменён на `us_pathfinders`.
- Лимитов группы нет. `reinforcements.xml`: `N2_reinf1` — `infantry 5 → 3`, `light_vehicle 3 → 2`, `armored_transport 2 → 0`.
- Магазин: 9 → 11 позиций.

#### 8. mission_airport («Мертвец») — переработана (только волны)
- `.triggers`: 343 триггера, изменено 43; спавн-вызовов 418 → 595; враг 383 → 564 (+47 %), игрок 10 → 6.
  - Пехотных отрядов врага в волнах 208 → 386 (+86 %): почти в каждый ванильный триггер атаки (`spawnfirstattack*`, `myattack*`, `enemy_reinf*`, `spawnloop*`, `casquadsattack`, `leftattack`, `radarlose` и др.) дописано по 2–6 отрядов в те же группы и зоны `spawn_atack1…4`. Чаще всего добавлялись `ar_infantry_pk` (40 → 79), `ar_infantry_rpg_squad_01` (39 → 76), `ar_sniper_squad_01` (30 → 60).
  - Техника: `tank_warrior*` ×9, `tank_challenger2` ×4, `tank_leclerc` ×2 заменены на `tank_bmp3` (9 → 18) и `tank_t72_*`; `tank_gvozdika` 5 → 8.
  - Таймеры сдвинуты: `myprespawnartillery` 240 → 360 с, `carsattack` 150 → 270 с, `casquadsattack` 0 → 120 с.
  - `scriptreinforcement1`: колонна из трёх машин с пехотой, ПТУР и ПЗРК заменена на 4 × `us_rangers_01` и экипаж вертолёта пешком.
- `.spawn`: враг без изменений; у игрока +1 отряд `us_rangers_sniper_01`. Заселения зданий и патрулей вертолётов нет.
- Лимиты: `tank 2 → 1`, `combat_vehicle 2 → 1`.
- `reinforcements.xml`: `mis_airport_reinf1` — `infantry 4 → 2`, `tank 1 → 0`, `light_vehicle 1 → 0`, `armored_transport 2 → 0`, `combat_vehicle 1 → 0`.
- Магазин: 28 → 30 позиций.

#### 9–12. missionN3, mission3c, mission3c2, mission_xxx — не тронуты
- `.spawn`, `.triggers`, строки в `spawns.xml` и `reinforcements.xml` равны ванильным.
- Магазин: +`us_mg_team_01` и +`us_smaw_team_01` (35 → 37, 28 → 30, 17 → 19, 32 → 34 позиции).

### 1.4 Магазин (`reserves.lua`)

Единственное отличие от ванили — в 11 миссиях (кроме `intro`) дописаны `us_mg_team_01` и `us_smaw_team_01` (по 1 или 2 штуки). Ничего не убрано. Ключи `sword12`, `sword14`…`sword17` не менялись (`sword13` в файле нет).

Комментарии в первых четырёх строках файла мода испорчены (кириллица cp1251 превратилась в `U+FFFD`); на работу не влияет.

История: в бэкапах и в первом коммите в магазине побывали `us_marksmen_01` (camp), `us_green_berets_group` (mission3a), `us_pathfinders` — сейчас их там нет.

### 1.5 Дефекты, найденные при сверке

| Миссия | Что не так |
|---|---|
| region1 | Триггер `squad_1xx_enter_buildings` ссылается на `squad_115`, такого юнита в `.spawn` нет (есть `house_115`). |
| mission11a | Триггер ссылается на `squad_101`, `squad_102`, `squad_104`, `squad_105` — в `.spawn` их нет. Вместо них на карте `squad_101-01`, `squad_101-02`, `squad_104-01`, `squad_104-02`, которые в триггере не упомянуты. |
| mission11a | Здание названо `house129` (без подчёркивания), отряд `squad_129` есть, но строки `squad_129 → house_129` в триггере нет. |

Как движок реагирует на ссылку на несуществующий юнит — не проверялось.

### 1.6 Бэкапы в моде

| Файл | Равен ванили |
|---|---|
| `a3_region.triggers.bak_uk_infantry`, `mission3a.triggers.bak_before_mission3a_2026-07-17` | да |
| `a3_region.triggers.bak_before_a3_buff_2026-07-17`, `mission_camp.triggers.bak_*`, `mission_airport.triggers.bak_before_airport_buff` | нет, промежуточные версии |
| все `*_original.*` и `* — оригинал.*` в `scripts\lua` и `scripts\species` | да |

`mission_airport.triggers.bak_before_airport_buff` отличается от ванили только триггером `scriptreinforcement1`, то есть урезание союзного подкрепления сделано раньше волн.

## 2. Общие правки баланса

| Файл | Строк ваниль → мод | Что изменено |
|---|---|---|
| `squads.xml` | 55 → 61 | Новые: `us_smaw_team_01` (200), `us_mg_team_01` (250), `us_green_berets` (500), `us_green_berets_group` (420), `us_pathfinders` (280), `us_bunker_team` (350). **Вражеские отряды увеличены**, см. ниже. Всем `ar_*` проставлен `cost = 1`. `us_rangers_sniper_01`: второй боец с M99. `uk_infantry`: 7 → 5 бойцов, свой голос и иконка. |
| `humans.xml` | 117 → 133 | 16 новых бойцов США. Вражеские `ar_*` не менялись. `eng_infantry_01…03` перевооружены. |
| `guns.xml` | 127 → 131 | Новые `inf_mp5a2`, `inf_val`, `inf_shotgun`, `inf_striker`. **`inf_ak47`, `inf_ak74`, `inf_aksu74`: очередь `1-6` → `3-6`** (усиление врага). `inf_m16lcu`: рассеивание 14 → 0.125. `inf_rpo`: боезапас 2 → 4, тип `bazooka`. |
| `ammunition.xml` | 112 → 113 | Новый `ammo_12ga`. `ammo_40mm`: навесная траектория, скорость 60 → 40. `ammo_9ap`: дальность 80 → 65. |
| `exp_levels.xml` | 121 → 127 | Новые профили `health_assault`, `velocity_assault`, `srifle_80`, `inf_mp5a2`, `inf_val`, `inf_shotgun`. Существующие не менялись. |
| `cars.xml` | 94 → 94 | Все «Хаммеры»: `people_capacity 0 → 3`, пополнение боезапаса 400. `car_dpv`: цена 150, расход топлива вдвое меньше. |
| `helicopters.xml` | 90 → 90 | `vertolet_kiowa_base/nurs`: вместимость 2, модуль `troops`. |
| `cameras.xml` | 3 → 3 | `tactical`: зум 320–570 → 80–700, FOV 30 → 40. |
| `airplanes.xml` | 37 → 37 | Миг-29 и Су-25: `cruise_height = 40`. |
| `gun_mounts.xml`, `voices.xml`, `modules.xml` | +3, +6, 2 изменены | Крепления и голоса новых юнитов, правка модулей DPV. |
| `constants.lua` | — | `ALL_MISSIONS_AVAILABLE = false → true` (отладка). |
| `tanks.xml`, `spawns.lua` | — | **Равны ванили.** |

Размеры вражеских отрядов:

| Отряд | Бойцов ваниль → мод |
|---|---|
| `ar_infantry_01` | 8 → 12 |
| `ar_mojahed_01` | 7 → 12 |
| `ar_infantry_light_01`, `ar_infantry_medium_01`, `ar_infantry_heavy_01` | 8 → 12 |
| `ar_infantry_rpg_squad_01`, `ar_mojahed_rpg_squad_01` | 3 → 6 |
| `ar_mojahed_pzrk_squad_01` | 3 → 6 |
| `ar_infantry_pk` | 3 → 5 |

Следствие для непереработанных миссий: отряды, которые спавнятся из `.triggers`, уже выходят увеличенными. Отряды, расставленные в `.spawn`, хранят своих бойцов поимённо и остаются ванильного размера: в `a3_region` после пересохранения в редакторе старые отряды не выросли, прирост бойцов объясняется только новыми отрядами.

## 3. Итоговая таблица

Обозначения: «триггеры» — вражеские спавн-вызовы в `.triggers`; «карта» — вражеские отряды / бойцы / танки в `.spawn`; «магазин» — число позиций в `reserves.lua`.

| # | Миссия | Статус | Триггеры, враг | Карта: отряды | Карта: бойцы | Карта: танки | Магазин | Лимиты группы | Что сделано |
|---|---|---|---|---|---|---|---|---|---|
| 1 | intro | переработана | 14 → 16 | 43 → 59 | 248 → 376 | 21 → 22 | 2 → 2 | нет | карта, налёт 2 Ми-24, у игрока убраны 2 танка |
| 2 | mission_camp | переработана | 41 → 48 | 52 → 54 | 279 → 293 | 1 → 3 | 6 → 8 | пехота 4→3, лёгкие 2→1, БТР 1→0 | волны, состав союзного десанта |
| 3 | a3_region | переработана | 36 → 42 | 28 → 53 | 154 → 338 | 5 → 23 | 13 → 15 | БТР 2→0, БМП 1→0 | карта, волны, замена техники, десант `uk_infantry` |
| 4 | mission3a | переработана | 17 → 17 | 71 → 109 | 335 → 597 | 6 → 34 | 14 → 16 | лёгкие 2→1, БТР 2→1 | карта, 17 отрядов в зданиях, патруль 2 Ми-24 |
| 5 | region1 | переработана | 46 → 46 | 131 → 161 | 429 → 611 | 21 → 38 | 23 → 25 | танки 2→1, лёгкие 2→3, БТР 2→1, БМП 2→0 | карта, 21 отряд в зданиях, урезан десант |
| 6 | mission11a | переработана, есть дефекты | 91 → 92 | 132 → 204 | 436 → 1121 | 45 → 55 | 23 → 25 | нет | карта, 58 отрядов в зданиях, патруль 2 Ми-24, урезаны 3 подкрепления |
| 7 | missionN2 | переработана | 73 → 73 | 162 → 233 | 542 → 970 | 0 → 0 | 9 → 11 | нет | карта, 60 отрядов в зданиях, патруль Ми-8 |
| 8 | mission_airport | переработана (волны) | 383 → 564 | 27 → 27 | 79 → 79 | 0 → 0 | 28 → 30 | танки 2→1, БМП 2→1 | волны +47 %, замена западной техники, урезаны подкрепления |
| 9 | missionN3 | не тронута | 69 | 118 | 392 | 16 | 35 → 37 | нет | только магазин |
| 10 | mission3c | не тронута | 37 | 190 | 580 | 14 | 28 → 30 | пехота 5, остальное 0 | только магазин |
| 11 | mission3c2 | не тронута | 45 | 65 | 197 | 5 | 17 → 19 | нет | только магазин |
| 12 | mission_xxx | не тронута | 185 | 109 | 391 | 25 | 32 → 34 | нет | только магазин |

## 4. Почерк переработки (рецепт)

1. **Плотность врага на карте (редактор).** Вражеских отрядов +23…+89 % (`mission_camp` — исключение, +4 %), бойцов +42…+157 %. Основные добавки: `ar_infantry_pk`, `ar_infantry_heavy_01`, `ar_mojahed_01`, `ar_mojahed_pk`, `ar_commando_01`, снайперы, расчёты РПГ.
2. **Бронетехника врага (редактор).** Танков в 1,2–5,7 раза больше. Добавляются `tank_t72_base` / `tank_t72_arm`, `tank_bmp1_*`, `tank_bmp3`, `tank_gvozdika`, `tank_shilka_*`, `tank_tunguska`, «тойоты» с вооружением, `car_btr80_gun`.
3. **Замена западной техники у врага на советскую** — и на карте, и в триггерах: `tank_warrior*` → `tank_bmp3` / `tank_bmp1_ptur`; `tank_challenger2`, `tank_leclerc`, `tank_abrams_*` → `tank_t72_base` / `tank_t72_arm`; `car_hummer_*` → `car_brdm_missile`, `car_toyota_gun`, `tank_bmp1_base`.
4. **Враги в зданиях.** На карте ставится отряд с именем `squad_1NN` (в `mission3a` — `infantry_1NN`, `ptur_1NN`), зданию даётся имя `house_1NN`. В `.triggers` один триггер `squad_1xx_enter_buildings`: `active="1"`, `ExecNumber 1`, условие `c_triggerTimeOut(1)`, по одному `a_enterBuildingUnit(squad_1NN, house_1NN)` на пару. Масштаб: 17, 21, 58, 60 пар.
5. **Патруль вертолёта.** Триггер с `c_triggerTimeOut(2)`: `a_changeUnitBehavior(X, aggressive)` → `a_setUnitPatrolZones(X, зона1,зона2,зона3)` → `a_changeUnitAiType(patrol, X)` → `a_setUnitFuelQuantity(X, 100)`; между двумя вертолётами `a_waitTime(4)`. Вертолёт либо стоит на карте (`heli_03`, `heli_04`, `mi8_patrol`), либо спавнится тем же триггером (`mission11a`: `a_spawnUnitToZone(mi24_frontline, helicopter, vertolet_mi24_nurs, zone_spawnenemy, terrorists, prm=?, prm=?)`). В `missionN2` есть цикл дозаправки (`ExecNumber 0`, `a_waitTime(500)`).
6. **Волны в триггерах.** Новые триггеры почти не создаются: в существующий триггер атаки дописываются 2–6 `a_spawnGroupToZone` с **тем же именем группы и той же зоной**, поэтому ванильные команды движения и поведения применяются и к добавленным отрядам. В `mission_airport` число пехотных отрядов в волнах выросло на 86 %. Отдельные группы (`alarma_lake`, `alarma_road`) получают `a_changeGroupBehavior(aggressive)`, `a_changeGroupAiType(mobile, …)`, `a_moveGroupToZone(…)`.
7. **Меньше союзников.** Скриптовые подкрепления игрока сокращаются и теряют технику (`region1`: три отряда → один; `mission_airport`: три машины с пехотой → четыре пеших отряда рейнджеров; `a3_region`: четыре отряда → два). В `reinforcements.xml` квоты режутся примерно вдвое, сильнее всего — `tank`, `armored_transport`, `combat_vehicle`.
8. **Лимиты боевой группы** (`spawns.xml`, колонки 3 и 4 одинаковые): минус 1–2 в классах `tank`, `armored_transport`, `combat_vehicle`, `light_vehicle`; пехота почти не трогается. Очки (`base_points`) не менялись.
9. **Магазин:** в каждую миссию +`us_mg_team_01`, +`us_smaw_team_01`; ничего не убирается.
10. **Нумерация.** Имена юнитов и зданий — `*_101` и далее. Guid новых триггеров и действий — выше ванильного максимума файла, круглыми блоками: 3001–3118, 5001+, 5110+, 5301+, 5401+, 5500+, 5601+, 9000+. В `mission_camp` и `a3_region` дубли guid есть уже в ванили (7 и 24), мод новых не добавил.

## 5. Непереработанные миссии

### 5.1 Что можно делать текстом, без редактора карт

Подтверждено по файлам:

- **Спавн в любую существующую именованную зону.** Ваниль спавнит в зоны типа `passive` и `escort`, а не только `spawn`. Мод спавнит в `zone_heli_attack2` (`mission_camp`), куда ваниль не спавнила никогда. Имена зон берутся из записей `trigger_zones.txt#…` в `.spawn`.
- **Посадка заспавненной группы в существующее именованное здание.** В ванильной `mission11a` группа спавнится триггером и тем же триггером получает `a_enterBuildingGroup(группа, house18)`. Именованных зданий в оставшихся миссиях: `missionN3` — 44, `mission3c` — 31, `mission3c2` — 30, `mission_xxx` — 54.
- **Вертолёт-патруль** со спавном из триггера (как в `mission11a`).
- **Дополнение ванильных волн**, замена техники в них, сдвиг таймеров, включение спящих триггеров.
- **Урезание союзников:** `reinforcements.xml`, `spawns.xml`, скриптовые десанты в `.triggers`, `reserves.lua`.

Требует редактора карт:

- враги, стоящие на карте с первой секунды в произвольных точках;
- новые зоны и имена для безымянных зданий;
- изменение уже расставленных юнитов (тип, уровень, сторона).

Не проверено: формат `.spawn` выглядит пригодным для скриптовой правки (например, дописать имя зданию), но попыток записи не было.

### 5.2 missionN3 («Волшебная лампа»)
- **Сценарий.** Высадка на побережье, захват окраин Хакля (АЗС, флаги `zone_flag1…3`), удержание от контратак, затем город. Победа — переменные `win = 1` и `win2 = 2`; поражение — гибель всех юнитов `usa`.
- **Силы.** На карте враг: 118 отрядов, 392 бойца, 16 танков, 21 машина, 2 вертолёта (`arheli1`, `arheli2`). Игрок: 2 отряда, десант двумя «Блэкхоками» (6 отрядов), подкрепления `N3_reinf1` и `N3_reinf2`, авиаудары по 2.
- **Волны.** 69 вражеских вызовов, 44 из них в `zone_spawn2`. `counterattack` (275 с) и `counterattack2` (150 с) — техника с пехотой; `counterreserv1/2` — по гибели `artank1/2`; циклы `loopca1`, `spawntoyota1/2`, `counterattak2on2flag`, `counterattak3on2flag`; патруль `spawnpatrolheli1` (Ми-24).
- **Текстом.** Дописать по 2–4 отряда в `counterattack*`, `counterreserv*`, циклы; заменить `car_hummer_40mm_arm`, `car_hummer_pulemet` на советскую технику; второй Ми-24 с патрулём; гарнизоны в `house1…37` через спавн + `a_enterBuildingGroup`; урезать `N3_reinf1/2`; ввести лимиты группы в `spawns.xml` (сейчас пусто).
- **Редактор.** Уплотнение обороны города и окраин на карте.

### 5.3 mission3c («Чистое небо»)
- **Сценарий.** Прикрыть отход спецназа с «Чёрным Саидом» к «Чинуку», затем уничтожить ПВО (`allaa = 10`). Поражение: гибель «Саида», «Чинука» или всех своих.
- **Силы.** Враг на карте: 190 отрядов, 580 бойцов, 14 танков, 29 машин. Игрок стартует только пехотой (лимит `infantry:5`), позже скриптовая колонна `spawnreinforcment` (7 машин, 5 отрядов) и `reinf1_3c`.
- **Волны.** 37 вражеских вызовов: `spawnattack` (танки Т-72 и пехота из `zone_spawnatk`), `spawnca4`, пять бесконечных циклов `spawnloopca1…3`, `loopca4`, `loopca5`, вертолёты `arhelispawn` (Ми-24 ×2, Ми-26), колонна `escort3spawn`.
- **Текстом.** Усилить циклы и `spawnattack`; добавить патруль Ми-24 по зонам `pat1…pat4`; гарнизоны в `house1…21` и `tower1…12`; сократить `spawnreinforcment` и `reinf1_3c`.
- **Редактор.** Карта уже самая плотная по пехоте; новые позиции ПВО и бронетехники — только там.
- **Поправка (W0, 2026-12-03).** Колонна `spawnreinforcment` игроку не приходит никогда: её условие `tanks = 2` считают
  триггеры `tank1dead`/`tank2dead`, а `tank1`, `tank2` на карте нет. Всего в ванили 37 из 152 триггеров никогда не
  срабатывают (ничто их не включает): обстрел «Урагана» `arttest1–4`, колонна `escort3`, вертолёты `arhelispawn`,
  реакция патрулей `pat1see`/`pat2see` и др. Что из этого включено — CHANGELOG 2026-12-03.

### 5.4 mission3c2 («Горячий приём»)
- **Сценарий.** Засада на кортеж (`start_caravan`: 2 × `car_hummer_h2` с `saudi_coucil`, БТР-80 ×2, `tank_leclerc`, пехота, Ми-24), уничтожить обоих лидеров, затем оборона и зачистка `town`. Поражение: побег любого лидера, гибель шейха, гибель всех своих.
- **Силы.** Враг на карте: 65 отрядов, 197 бойцов, 5 танков, 12 машин — самая слабая карта. Игрок: подкрепления `reinf1_3c2` (дважды) и `reinf2_3c2` (2 вертолёта).
- **Волны.** 45 вражеских вызовов: `sheikhreinf1/2`, `spawnca1…4`, циклы `loopca1/2`.
- **Текстом.** Усилить эскорт кортежа (заменить `tank_leclerc` на `tank_t72_arm`, добавить БМП с десантом в `m10_1…m10_4`); усилить `spawnca*` и `sheikhreinf*`; гарнизоны в `house1…20`; урезать `reinf1_3c2` (`armored_transport 3`).
- **Осторожно.** Миссия на скрытность и тайминг: рост эскорта напрямую повышает шанс побега лидеров.
- **Редактор.** Уплотнение патрулей и города.

### 5.5 mission_xxx («Месть короля»)
- **Сценарий.** Штурм столицы: уничтожить артиллерию, захватить полицию и бизнес-центр (`win = 2`). По ходу — корректировщик `arkiowa`, ПВО на блокпосту, спасение колонны «Куница».
- **Силы.** Враг на карте: 109 отрядов, 391 боец, 25 танков, 21 машина, 5 вертолётов. Игрок: 7 отрядов, 5 подкреплений `xxx_reinf1…5`, десант, колонна, авиаудары 6/6/4.
- **Волны.** 185 вражеских вызовов — крупнейший набор после аэропорта: `starttooyotas` (16 отрядов), `enemyrein1…8` по счётчикам, 6 циклов `spawntoyota*`, `spawnsq`, `ca*loop`, десанты Ми-8, `spawnartillery1/2`.
- **Текстом.** Рецепт аэропорта применим почти без изменений: +2–3 отряда в каждый из ~40 триггеров волн; заменить `tank_abrams_*`, `tank_challenger2`, `tank_leclerc`, `tank_warrior_ptur`, `car_hummer_*` в `enemyrein*`; гарнизоны в `h1…h48`; урезать `xxx_reinf1…5`.
- **Редактор.** Плотность пехоты в зданиях на старте, новая техника на перекрёстках.
- **Сделано (W0, 2026-12-06, CHANGELOG):** гарнизоны (196 отрядов в 102 зданиях), рация у десанта, советская техника врага
  в триггерах, урезанные `xxx_reinf1–4` и магазин. **Дефекты разработчиков**: в `ca3loop` (4591)
  `a_setVariable(enemyrein2, set, 1)` вместо `increase` — `enemyrein2/4/6/8` (пороги 5/10/16/21) не срабатывали никогда;
  ничем не включались `boom` (4444; к тому же выключал передачу колонны `r2zone` и двигал несуществующие группы
  `r2t2team2`, `r2t3team2`), `preca3loop`/`preca3loop2` (4505, 4507) → `ca3nonstop1/2` (без приёма повтора),
  сообщение `xxx_miss4` не использовалось — **исправлено и включено во втором заходе** (W0, 2026-12-06, CHANGELOG).
  Остались мёртвыми: `spawnheli3` (1492), `pretoyotadead1` (2464), `precapsloop` (2689), `prebcloop` (2714), `centercam`
  (4255), `r2t5test` (4270; юнита `r2t5` нет). На старте все зоны высадки игрока на карте неактивны (`spawnarmy`,
  `spawnhammers`, `spawnhammers2`): [вывод] у игрока только десант, остальное — подкрепления.

## 6. Состав мода и состояние игры

### 6.1 Игра сейчас без мода
- В `D:\Games\Warfare\basis` нет ни одного из 654 файлов, существующих только в моде; все 41 различающийся файл в игре — ванильный.
- В `basis\scripts`, `basis\spawns`, `basis\locale` игры нет файлов новее 2008 года.
- `basis\userexec.lua` в игре отсутствует.
- `bin\outrelease\warfare.exe` в игре: 120 152 байта, 2008-08-26. В моде: 98 304 байта, 2008-06-19. Это разные сборки; что именно исправляет exe мода, по файлам установить нельзя.

### 6.2 Файлы мода
- Всего в `basis\` мода 816 файлов: 654 только в моде, 41 отличается от ванили, 121 равен ванили.
- **Отличаются (41):** 5 `locale` (`ammunition`, `cars`, `guns`, `helicopters`, `squads`); `constants.lua`, `reserves.lua`; 13 `species` (`airplanes`, `ammunition`, `cameras`, `cars`, `exp_levels`, `gun_mounts`, `guns`, `helicopters`, `humans`, `modules`, `reinforcements`, `spawns`, `squads`, `voices`); 8 пар `.spawn` + `.triggers`; `car_dpv.mld`; 3 иконки `cia*.tga`.
- **Балласт, равен ванили (121):** 34 файла `species` (включая `tanks.xml`), 43 файла `spawns\sets`, 8 файлов четырёх нетронутых миссий, 14 `locale` и 7 `locale\blog`, `gm_effects.lua`, `spawns.lua`, `tools.lua`, 6 `.mld` в `animations\new\skin`, `hk41.mld`, 5 текстур `textures\people`.
- **Только в моде, но не нужны игре:** 15 `.bak_*`, 23 копии `*_original` / `— оригинал` / `— улучшенная`, исходники `.pdn`, промежуточные `.dds`, озвучка `ru_sso_01` и `ru_sso_02` (114 файлов; README называет ССО снятыми).
- В ванили нет файлов, которых «не хватает» моду: мод — надмножество по затронутым путям.

### 6.3 Для инструкции по установке
- Не копировать `basis\userexec.lua` — он запускает игру сразу в `mission_camp`.
- Вернуть `ALL_MISSIONS_AVAILABLE = false` в `constants.lua` перед выпуском.
- Не копировать `.bak_*`, `*_original`, `— оригинал`, `.pdn`.

## 7. Что не проверено

- Поведение в игре любых изменений, включая найденные дефекты имён.
- Реакция движка на `a_enterBuildingUnit` с несуществующим юнитом.
- Действительно ли отряды из `.spawn` в нетронутых миссиях остаются ванильного размера при загрузке (вывод сделан по структуре файла и по `a3_region`).
- Возможность записи в `.spawn` скриптом.
- Содержание патча `warfare.exe`.
- Свежесть игры проверена по датам в трёх каталогах и по побайтному сравнению 162 общих файлов; остальные 17 тысяч файлов игры не сверялись ни с чем.

## 8. Вспомогательные скрипты

Лежат в `C:\Users\369E~1\AppData\Local\Temp\claude\4375e1345573060d\3577204a-5340-4f1a-af4d-60e18b168581\scratchpad\r4\` (Perl; Python на машине не установлен):

| Скрипт | Назначение |
|---|---|
| `trig.pl` | разбор `.triggers`: `stats`, `spawns`, `diff` |
| `waves.pl` | сводка триггеров со спавном, подкреплениями и концом миссии |
| `spawn2.pl` | подсчёт юнитов в `.spawn` по сторонам |
| `names.pl`, `zones.pl` | именованные объекты и зоны в `.spawn` |
| `rows.pl`, `rowdiff.pl` | построчное сравнение Excel-XML по sysname |
