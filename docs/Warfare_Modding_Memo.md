# Warfare — памятка по ресурсам и моддингу

Документ собран по результатам разбора игры и работы над Remaster-модом.  
Цель: быстро вспомнить, **где что лежит** и **как безопасно править**, без повторного ресёрча.

---

## 1. Каталоги

| Путь | Назначение |
|------|------------|
| `d:\Games\Warfare` | Рабочая установка игры (сюда применяются правки для теста) |
| `d:\Games\Warefare Remaster` | Зеркало мода / бэкапы / docs (орфография **Warefare**, не Warfare) |
| Steam-копия | `...\steamapps\common\Warfare` — не основная рабочая папка |

Игровые данные: `Warfare\basis\`.

### Верхний уровень `basis\`

| Папка | Что внутри |
|-------|------------|
| `scripts\species\` | Таблицы юнитов, оружия, техники (Excel-XML) |
| `scripts\lua\` | Магазин подкреплений, константы, спавн |
| `locale\` | Названия и описания на русском/английском |
| `animations\new\skin\` | 3D-меши солдат (`.mld`) |
| `textures\people\` | Текстуры солдат (`.dds`) |
| `materials\skin\` | Материалы кожи (`.mats`) — привязка текстуры |
| `models\other\` | Модели оружия и прочего |
| `textures\ui\pictures\tech_pic\` | Картинки отрядов в магазине + `UnitTypeIcon\` |
| `scripts\lboxes\` | Прицелы/логика боксов оружия на модели |
| `spawns\` | Карты миссий (`.spawn` бинарные) + `.triggers` |
| `sounds\`, `shaders\`, `video\` и др. | Прочие ресурсы |

---

## 2. Формат данных (важно)

Большинство `basis\scripts\species\*.xml` и `basis\locale\*.xml` — это **не обычный XML**, а **Excel Spreadsheet XML** (экспорт из Excel):

- namespace: `urn:schemas-microsoft-com:office:spreadsheet`
- таблица: `<Table>`, строки: `<Row>`, ячейки: `<Cell><Data ss:Type="String|Number">…`
- пустые колонки часто пропускаются через `ss:Index="N"` — при чтении/правке учитывать смещение колонок
- при добавлении строки увеличивать `ss:ExpandedRowCount` у `<Table>`
- **Нумерация строк должна идти по возрастанию и не превышать `ss:ExpandedRowCount`** (колонок — `ss:ExpandedColumnCount`). У `<Row>` тоже бывает `ss:Index="N"` (часто у пустых строк в конце таблицы). Загрузчик игры (`game.dll`, `FUN_100c51c0`: `readXml`, затем таблица по заявленным размерам) кладёт ячейки по номерам **без проверки границ**. Если вставить строки выше строки с явным `ss:Index` и не сдвинуть его, номера пойдут назад: в лучшем случае строки молча затрут друг друга, в худшем — игра упадёт при первом обращении к таблице (так `cars.xml` ронял игру при добавлении любой машины в резерв, W3 2026-11-15). Проверка: пройти строки, считая номер (`ss:Index` или предыдущий + 1), и убедиться, что он растёт и последний ≤ `ExpandedRowCount`.

Локаль: сохранять **UTF-8** (как у соседних русских строк). Иначе названия превратятся в «кракозябры».

---

## 3. Иерархия: боец → отряд → магазин

```
guns.xml + ammunition.xml + gun_mounts.xml + exp_levels (burst)
        ↓
humans.xml          ← один пехотинец (mesh, оружие, HP-профиль, скорость…)
        ↓
squads.xml          ← отряд (member1…member12, cost, иконка, nationality)
        ↓
locale\squads.xml   ← название и описание в UI
        ↓
reserves.lua        ← что продаётся в магазине конкретной миссии
```

**Урон** почти никогда не в `humans.xml` — он в **оружии** (`guns.xml`) и **патронах** (`ammunition.xml`).  
**HP / скорость по опыту** — ссылки вроде `health_us`, `velocity_us`, `health_assault` → числа в `exp_levels.xml`.

---

## 4. Ключевые файлы species

| Файл | Роль |
|------|------|
| `humans.xml` | Тип бойца |
| `squads.xml` | Состав отряда, цена, иконка, нация |
| `guns.xml` | Оружие (модель, звук, магазин, тип патрона) |
| `ammunition.xml` | Патроны / урон / цели |
| `gun_mounts.xml` | Как держать оружие / прицел (`sight01`) |
| `exp_levels.xml` | HP, скорость, рукопашка, `burst_period` по уровням |
| `voices.xml` | Голосовые наборы |
| `cameras.xml` | Камера (зум/FOV) |
| `tanks.xml` / `cars.xml` / `helicopters.xml` | Техника |
| `reinforcements.xml` | Связанные подкрепления (не основной магазин) |

Бэкапы часто лежат рядом: `*_original.xml`, `* — оригинал.xml`.

---

## 5. Колонки `humans.xml` (пехотинец)

| # | Поле | Смысл |
|---|------|--------|
| 1 | `sysname` | ID бойца (`us_infantry_01_m16`) |
| 2 | `health` | Профиль HP (`health_us`, `health_assault`…) |
| 3 | `mass` | Обычно `0.1` |
| 4 | `max_velocity` | Профиль скорости (`velocity_us`…) |
| 5–11 | ускорение / walk / crouch / crawl / угол | Числа/строки |
| 13 | `mesh` | Имя 3D-модели (файл `skin\<mesh>.mld`) |
| 14 | `gun_mounts` | Список оружия через пробел |
| 15 | `ammunition` | Боезапас: `ammo_556:240 inf_hg:6 …` |
| 16 | `cost_of_dead` | Очки за убийство |
| 17 | `command_points` | Командные очки |
| 21 | `animations` | `scripts/species/animations_*.txt` |
| 24 | `close_combat` | (часто пусто; рукопашка чаще у отряда) |
| 25 | `formation_place` | Место в строе |
| 27–30 | vision / detection | Обзор и обнаружение |
| 31 | `unit_class` | Обычно `infantry` |
| 33 | `unit_type` | `engineer` и т.п. (способности) |
| 34 | `voices` | Голос |

Анимации по типу оружия:

- автомат / ПП: `animations_asrifle.txt`
- снайперка / Barrett: `animations_rifle.txt`
- пулемёт: `animations_hmgun.txt`
- РПГ / ПТУР / РПО: `animations_ptur.txt`

---

## 6. Колонки `squads.xml` (отряд)

| # | Поле | Смысл |
|---|------|--------|
| 1 | `sysname` | ID отряда |
| 2–13 | `member1`…`member12` | ID из `humans.xml` |
| 14 | `voices` | Голос отряда |
| 15 | `driving_classes` | `none` / `vehicle` / … |
| 16 | `reaction_blackboard` | Цели ИИ (`infantry`, `tank`…) |
| 17 | `exp_levels` | Профиль опыта (`infantry`, `commando`…) |
| 18 | `base_fighting_skill` | Рукопашка: `us_infantry`, `us_commando`… |
| 19 | `specialty` | `bomber`, `engineer`… |
| 20 | `hover_image` | `UnitTypeIcon\infantry` |
| 21 | `hover_image_enemy` | Обычно `UnitTypeIcon\infantry_enemy` |
| 22 | `nationality` | `usa`, `royal_family`… |
| 23 | `cost` | Цена в магазине |

Названия: `basis\locale\squads.xml` — `sysname`, RU name, RU desc, EN desc.

---

## 7. Магазин и миссии (`reserves.lua`)

```lua
Reserves = {
  mission_camp = function()
    addSquad("us_infantry_01", 3)
    addTank("tank_m113_m240_arm", 1)
    addCar("car_hummer_m240", 1)
  end,
  -- ...
}
```

Функции: `addSquad`, `addTank`, `addCar`, `addHeli` — аргументы `(sysname, количество)`.

Известные ключи миссий:  
`intro`, `mission_camp`, `a3_region`, `mission3a`, `region1`, `mission11a`, `missionN2`, `mission_airport`, `missionN3`, `mission3c`, `mission3c2`, `mission_xxx`, `sword12`…`sword17`.

**2-я миссия («Клад») = `mission_camp`.**

### Быстрый тест

| Файл | Что сделать |
|------|-------------|
| `scripts\lua\constants.lua` | `ALL_MISSIONS_AVAILABLE = true` |
| `basis\userexec.lua` | `spawn_name = 'mission_camp'` |

Чтобы вернуть обычный запуск — удалить/закомментировать `userexec.lua`.

Карты: `basis\spawns\*.spawn` (бинарные) + `*.triggers` (задания/триггеры, править осторожно).

---

## 8. Оружие: полный набор файлов

Чтобы добавить пушку:

1. `guns.xml` — запись оружия  
2. `ammunition.xml` — патрон (если новый)  
3. `gun_mounts.xml` — крепление в руках  
4. `exp_levels.xml` — `burst_period` (темп очередей), при необходимости damage-строки  
5. `locale\guns.xml` (+ `locale\ammunition.xml`) — названия  
6. `models\other\<gun>.mld` — модель (можно скопировать похожую)

В `humans.xml` в `gun_mounts` перечисляются ID оружия; в `ammunition` — расходники.

Тип урона патрона должен ссылаться на **существующий** тип в `exp_levels` (например `ammo_9mm`). Новый ID вроде `ammo_12ga` как «damage type» может не подхватиться — безопаснее переиспользовать известный тип, оставив свой sysname патрона.

Ещё о стволах (W3, 2026-11-14; подробности — `docs/framework/research/R3_sw_units_import.md` §2):

- **Точка вылета пули** — бокс `sight01` в `scripts\lboxes\models\other\<модель>.lbox`. Нет бокса — пуля летит из центра бойца.
- **`shot_mode`** движок знает только `stay` и `move`. `static` и `deploy_time` из Syrian Warfare не работают.
- **Таблица анимаций** — любой файл `scripts\species\animations_<имя>.xml`, на который ссылается колонка `animations`; списки клипов через `;` допустимы.
- **Строка в `locale\ammunition.xml` обязательна** для каждого патрона, иначе подсказка «Resources Not Found». В `locale\guns.xml` подписано только «особое» оружие (пулемёты, снайперские, гранатомёты, ПТРК).

### Полезные «маски» имён в игре

| ID в данных | Как называется в RU-локали |
|-------------|----------------------------|
| `inf_minimi` | M240 |
| `inf_minimi_optics` | M249 с оптикой |
| `inf_barret` | M99 |
| `inf_m16lcu` | M-16 с ЛЦУ |
| `inf_hk41` | HK 41 (≈ HK-53) |
| `inf_hkmp5` | МП-5 Compact |
| `inf_mp5a2` | MP-5A2 (добавлен в моде) |
| `inf_rpo` | РПО |
| `inf_c4` | Радиоуправляемая взрывчатка |
| `inf_sg` / `light_sg` | Граната / её боезапас (не дробовик!) |
| `inf_shotgun` | Дробовик (добавлен в моде) |

---

## 9. Модели и текстуры солдат

### Цепочка загрузки

1. `humans.xml` → колонка `mesh` = `us_sapper_02`  
2. Движок ищет `animations\new\skin\us_sapper_02.mld` (+ `_lod1`)  
3. Внутри `.mld` **зашит** путь вида `people\us_sapper_02_mp5.tga`  
4. Берётся `textures\people\us_sapper_02_mp5.dds` (расширение `.tga` в пути — условность)  
5. `materials\skin\*.mats` дублирует `Texture = people/...`

### Правила копирования модели

1. **Не править оригиналы** (`us_delta_*`, `us_sapper_*` и т.д.).  
2. Скопировать `.mld` / `_lod1.mld` под новое имя.  
3. **Патч пути текстуры в `.mld` только строкой той же длины** (байт-в-байт).  
   - Пример: `people\us_sapper_02_mp5.tga` (27) → `people\us_assault_01_high.tga` (27).  
4. Положить свой `.dds` с этим именем.  
5. Написать `.mats` под новую текстуру.  
6. При необходимости скопировать `.lbox`.

Если путь в `.mld` не пропатчить — модель продолжит грузить **чужую** текстуру (типичный баг «всё ещё Delta»).

### Текстуры `.dds`

- Типичный солдатский атлас: **256×256, DXT1, с mipmaps**, размер **~43832** байт.  
- Без мипмапов файл ~32896 — в игре может вести себя плохо; кодировать с 9 мипами по шаблону ванильного DDS.  
- В проекте есть хелперы: `Warfare\_tmp_extract\decode_dds.ps1` и скрипты перекодирования.
- **Уменьшить DDS вдвое без перекодирования** (DXT1/DXT3/DXT5 с мипами): отбросить верхний мип-уровень. Размер уровня — `ceil(w/4)·ceil(h/4)·8` байт для DXT1 и `·16` для DXT3/DXT5; в заголовке (смещения от начала файла) высота — 12, ширина — 16, `pitchOrLinearSize` — 20 (если флаг `0x80000`), число мипов — 28. Новый файл = заголовок 128 байт с половинными размерами и мипами − 1 + данные после первого уровня. Перед этим сверить: размер файла = 128 + сумма уровней (иначе есть заголовок DX10). Так текстуры «Хайлакса» SW 2048×2048 стали 1024×1024 (2,7 → 0,7 МБ), см. R3 §4.

### UI-картинки отряда

| Файл | Размер / роль |
|------|----------------|
| `tech_pic\<squad_sysname>.tga` | Картинка в магазине (~170×110 у пехоты) |
| `tech_pic\UnitTypeIcon\<name>.tga` | Иконка типа (+ `_selected`, `_preselected`) |

Можно скопировать у похожего отряда (морпехи → пулемётная команда).

---

## 10. Рецепт: новый пехотный отряд

1. Выбрать донора в `humans.xml` → скопировать строки бойцов, сменить `sysname`, оружие, mesh.  
2. Добавить отряд в `squads.xml` (members + `cost` + иконки + `usa`).  
3. Добавить имя/описание в `locale\squads.xml`.  
4. Вписать `addSquad("…", 1)` в нужную миссию `reserves.lua`.  
5. Положить `tech_pic\<id>.tga` (и при желании UnitTypeIcon).  
6. Увеличить `ExpandedRowCount` во всех затронутых XML.  
7. Проверить в игре на `mission_camp`.

### Рецепт: только сменить внешность

1. Копия `.mld` + патч пути текстуры (равной длины).  
2. Свой `.dds` + `.mats`.  
3. В `humans.xml` указать новый `mesh`.

### Рецепт: новое оружие

См. раздел 8. Для теста можно дать существующему бойцу новое оружие в `gun_mounts`/`ammunition`.

---

## 11. Миссии, враги, диалоги (кратко)

| Задача | Куда смотреть |
|--------|----------------|
| Больше врагов на карте | `spawns\*.spawn` (бинарно) + связанные скрипты/триггеры |
| Задания / условия | `spawns\*.triggers`, `locale\trigger_*.xml`, `locale\dialogs.xml`, `locale\messages.xml` |
| Глобальная карта | `locale\global_map_missions.xml`, `species\global_maps.xml` |

Спавн-файлы не правятся как текст — нужен осторожный подход или инструменты игры.

---

## 12. Уроки из практики мода (подводные камни)

1. **Не валить в магазин десятки тестовых отрядов сразу** — игра может вылететь. Лучше пачками по 5–10.  
2. **Национальность `royal_family`** у вражеских AR-отрядов — для теста в магазине США может мешать покупке; для своих юнитов ставить `usa`.  
3. Красные/жёлтые солдаты = сломанный материал/текстура (или «сырой» скин).  
4. Закрытый формат `.mld` — новую геометрию (ПНВ на шлем и т.п.) без редактора не добавить; максимум текстура/копия существующего меша. Модели SW в `.xmdl` Warfare не читает; готовых конвертеров нет, варианты (свой конвертер XMDL → MLD, редактор «Переднего Края», который читает `.mld` и `.xmdl`) — [R7](framework/research/R7_model_formats.md).  
5. Писать локаль в той же кодировке, что и соседние русские строки.  
6. Держать зеркало в Remaster, но для быстрого теста править и копировать в `Warfare`.  
7. Оригиналы Delta/сапёров/морпехов не перезаписывать — только копии.

---

## 13. Что уже добавлено в Remaster (снимок на момент документа)

| ID | Суть |
|----|------|
| `inf_mp5a2` | MP-5A2 на базе HK41 |
| `us_mg_team_01` | Пулемётная команда: 2×M249 optics + 2×M240 |
| `us_rangers_sniper_01` | 3 бойца: M24 + M99 + M16 ЛЦУ; у снайперов доп. MP-5A2 |
| `us_green_berets` | Зелёные береты: Javelin + MM-1 + M99 + M249 optics; вторичное M16 ЛЦУ; навыки us_commando |
| `inf_shotgun` / `ammo_12ga` | Новый дробовик (отряд assault снят) |

Тестовый магазин 2-й миссии: см. актуальный `reserves.lua` → `mission_camp`.  
Лимит боевой группы «Клад»: `spawns.xml` → `infantry:3, light_vehicle:1`.  
Десант Blackhawk (`mission3a.triggers` / `spawn_heli`): heli1 = `us_green_berets_group`; heli2 = `us_rangers_sniper_01`.  
Учёт врагов-моджахедов: `docs/Mojahed_Spawn_Counts.md`.  
Карты и миссии (названия ↔ файлы): `docs/Maps_and_Missions.md`.

---

## 14. Полезные пути-шпаргалка

```
basis\scripts\species\humans.xml
basis\scripts\species\squads.xml
basis\scripts\species\guns.xml
basis\scripts\species\ammunition.xml
basis\scripts\species\gun_mounts.xml
basis\scripts\species\exp_levels.xml
basis\scripts\lua\reserves.lua
basis\scripts\lua\constants.lua
basis\userexec.lua
basis\locale\squads.xml
basis\locale\guns.xml
basis\animations\new\skin\*.mld
basis\textures\people\*.dds
basis\materials\skin\*.mats
basis\models\other\*.mld
basis\textures\ui\pictures\tech_pic\
basis\spawns\
```

Референсы мода: `Warefare Remaster\docs\Reference\`.

---

*Памятка живая: при новых находках дополняй этот файл, а не начинай ресёрч с нуля.*

## Внутреннее устройство движка (по результатам потока W6)

Кратко; адреса, раскладки и опыты — в `docs/framework/research/R6_engine_notes.md`, состояние работ — в `docs/framework/handoff/W6_HANDOFF.md`.

- **Запуск.** Рабочий каталог процесса должен быть корнем игры (`D:\Games\Warfare`), exe лежит в `bin\outrelease`. Из другого каталога игра падает через несколько секунд. Запуск одной командой: `tools\native\play.cmd`.
- **Журналы.** `console.log(...)` из Lua пишет в `logs\console.log` в корне игры. Мод пишет в `wto_log.txt`.
- **Lua.** Версия 5.0.2, `lua_Number` — `double`. После патча `lua.dll` (ставит `tools\native\install.ps1`) доступны `io`, `os`, `loadlib`. Скрипты исполняются как сопрограммы; `yield` через `pcall` невозможен.
- **Отладочный вход.** `warfare.exe --loadgm` — сразу свежая глобальная карта; `--loadtm` — глобальная карта, вызов `addMissionReserve(missionName)` и загрузка боя (см. `basis\autoexec.lua`). `basis\userexec.lua` исполняется из `autoexec.lua` при старте.
- **Функции `game.*`.** Их 90; кроме перечисленных раньше есть `move`, `attack`, `beginCampaign`, `endCampaign`, `beginMission`, `endMission`. `game.win()` выигрывает миссию.
- **Таблицы `species`.** Читаются один раз при старте игры. Строка, дописанная в XML во время игры, видна только после перезапуска. Объекты описаний создаются при первом запросе имени; у каждой загруженной карты свой набор.
- **Имена прототипов.** Движок обращается к описанию по идентификатору вида `scripts/species/squads.txt#<sysname>`. При спауне отряда имя сверяется со списком sysname из `squads.xml`; неизвестное имя молча заменяется другим отрядом.
- **Пул юнитов.** Три списка: резерв, гарнизон, боевая группа. Запись юнита: sysname, тип (0 танк, 1 вертолёт, 2 машина, 3 отряд), опыт и счётчики, имя и фамилия командира, пол, сторона, звание, позывной, экипаж, десант. Все характеристики берутся из прототипа по sysname. Опыт техники продублирован в записи экипажа.
- **Магазин миссии.** При открытии делает две копии пула: «до» (для отмены) и рабочую. Число КО на экране = накопленные очки + `base_points` миссии из `spawns.xml`. По кнопке «В бой» рабочая копия становится пулом, затем вызывается `mapOnOkButton`. Остаток КО после покупок (вместе с неистраченными `base_points`) записывается в накопленные и переносится в следующую миссию (по журналу сессий пользователя: 4 179 + 500 без покупок → 4 679). Разбор экономики — `framework/design/balance.md`.
- **Класс юнита для лимитов боевой группы** (`unit_class_counts` в `spawns.xml`) — колонка `unit_set` техники; движок ищет sysname машины в таблице, поэтому имя с тегами требует перехвата (`wto.dll` 0.31, R6 §4.29).
- **Интерфейс.** `scripts\ui\*.txt` — дерево виджетов. Подпись кнопки с текстом (`text_button`) — ключ из `locale\strres.xml` в свойстве `text`, менять её на лету нельзя; у виджета `text` текст меняется. Обработчики кнопок привязаны в коде по именам виджетов.
- **Сейвы.** `Документы\Warfare\profiles\<id>\saves\*.sav`. Сейв глобальной карты около 0,7 МБ, сейв боя — десятки мегабайт. Sysname юнитов лежат открытым текстом, строки без поля длины.
- **Бинарники.** `game.dll`, `logic.dll`, `lua.dll`, `galileo.dll`, `stlport.dll` не упакованы и не защищены; при загрузке перемещаются на другие адреса. Сборка MSVC 7.1 со STLport. Перед вызовом или перехватом функции движка её соглашение о вызове проверять по инструкциям `ret N`, а не по декомпиляции.
