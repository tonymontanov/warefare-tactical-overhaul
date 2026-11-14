# R3. Импорт юнитов из Syrian Warfare (SW) в Warfare

Статус: **черновик, установленные факты** (каталог техники/оружия, шорт-лист и пилоты дособираются ниже).
Источник SW: `D:\Games\Pacs from Syrian Warefare` (только чтение). Эталон Warfare: `D:\Games\Warfare\basis`.
Все выводы получены чтением файлов; в игре ничего не запускалось.

## 1. Главные выводы о совместимости (установлено)

### 1.1. Таблицы species
- Формат одинаковый (Excel Spreadsheet XML). Движок Warfare читает колонки **по имени из строки заголовка**
  (в `bin\outrelease\logic.dll` лежат строки `sysname`, `gun_mounts`, `people_capacity`, `nationality`, `tech_pic`,
  `base_fighting_skill`, `hover_image_enemy`, `crushable_class`, `destroy_spot_texture`). Переносить строку нужно
  **по именам колонок в раскладку Warfare**, а не копировать ячейки по номерам.
- Колонки SW, которых нет в Warfare (при переносе отбросить):

| Таблица | Лишние в SW | Комментарий |
|---|---|---|
| `humans` | `crushable_class`, `destroy_spot_texture` (кол. 35–36) | в хвосте, отбросить |
| `squads` | `sort_priority` (24) | в хвосте |
| `tanks` | `hover_image_player` (**в середине**, перед `mesh`), `status_pic`, `sort_priority`, `call_crew` | сдвиг колонок после 47-й |
| `cars` | `hover_image_player` (в середине), `status_pic`, `sort_priority`, `call_crew` | то же |
| `helicopters` | `hover_image_player` (в середине), `exhaust_effect` (в середине), `status_pic`, `sort_priority` | два сдвига |
| `guns` | `deploy_time` (25) | в хвосте; у расчётного оружия (АГС, миномёт) логика развёртывания в Warfare отсутствует |
| `ammunition` | `hit_building_effect`, `hit_building_sound` (в середине), `hit_*_spot_duration` ×3 (в середине) | три сдвига |
| `gun_mounts` | `forced_vert_angle` (6) | в хвосте |
| `voices` | `ack_air_rockets`, `ack_air_bombs`, `ack_air_missiles` (в середине) | сдвиг |
| `airplanes`, `modules`, `joints`, `missiles`, `exp_levels`, `animations*` | — | заголовки идентичны |

- Строк `sort_priority`, `hover_image_player`, `status_pic`, `call_crew`, `forced_vert_angle`, `deploy_time`
  в DLL Warfare **нет** — старый движок этих полей не знает.
- Таблицы `animations*.xml` SW используют списки вариантов через `;` (`st_run_rifle1;st_run_rifle2;…`) — в Warfare
  таких записей нет ни одной. **Не переносить SW-версии `animations_asrifle/rifle/hmgun/ptur/rpg/animations.xml`**:
  имена строк совпадают 1:1, бойцы с новыми мешами должны работать на ванильных таблицах Warfare.

### 1.2. Модели `.mld`
- Сигнатура и заголовок одинаковы: `MLMS`, версия 2, тот же каталог чанков `STRT/RFAR/MSEX/MGEO/ANIM/VLAR`.
  В Warfare встречаются и v1, и v2 (скины: 129×v1 + 93×v2; техника: 176×v1 + 214×v2; `models\other`: все v2).
  Новые меши SW — v2.
- Набор тегов чанков в новых мешах SW **полностью совпадает** с ванильным (пехота: `BONS BNWT LBOM LCBN MSPC TRLT …`;
  техника: `MSMT MTID MTRG MPEB MPMR SMPL STRO VNRM IDNT INDX POST …`). Новых типов чанков нет.
- Скелет пехоты тот же (`Bip01 … Bip01_Spine`, идентичный список костей) — ванильные анимации Warfare применимы.
- **`.xmdl` (`XMDL` v1) — новый формат SW, движок Warfare его не знает** (в `world2.dll` только `MLMS`). Все юниты
  на `.xmdl` исключаются: T-62 arm/arm2, T-55 sandbags, T-62 demopack, «Тигр», Humvee-Browning, guntrack bmp1/b10,
  toyota b10, ЗУ-23 (буксируемая), Ка-52.
- Пути текстур: ванильные скины/техника хранят относительный путь (`people\us_tank_crew.tga`), новые SW —
  абсолютный: `W:\textures\people\sso.tga`, `w:\textures\vehicle\t90_body.dds`, у части —
  `c:\users\art-block\yandexdisk\work\cats who play\warfare\textures\people\tankist.tga`.
  В ванильной Warfare абсолютные пути вида `w:\textures\…` **есть** (769 моделей зданий и `models\other\vzrivchatka.mld`),
  значит движок обрезает префикс до `textures\` (строка `textures\` есть в `world2.dll`). Риски: регистр буквы
  диска (`W:` против ванильного `w:`) и длинный префикс `c:\users\…` — в ваниле таких нет, не проверено.
  Страховка — однобайтный патч `W`→`w` (длина строки не меняется).
- У новых пехотных мешей SW **нет `_lod1`** и нет `.mats`/`.lbox`. В ваниле это допустимо: без `_lod1` живут
  `ar_mercenary_01..04`, `ar_tank_crew_01`, `saudi_crew_01..03`; без `.mats` — десятки скинов и 72 из 390 моделей техники.
- В SW вообще нет папки `materials` (`.mats` не используются). Для Warfare `.mats` писать самим по шаблону
  (`<material> simple/tex_only` + `Texture = people/<имя>`), имя материала брать из таблицы строк меша
  (`sso_a`, `falcon_a`, `isis_rebel_a`, `Nusra_a`, `pilot_a`, `Tankist` …).

### 1.3. Текстуры
- Обычные DDS DXT1/DXT5 с мипами — формат тот же. Отличается только размер: пехота SW 512×512 (ваниль 256×256,
  есть 2 шт. 1024×1024), техника SW до 2048×2048 и 4096×4096 (Су-24); ваниль — в основном 512×512,
  максимум 2048×1024 (техника) и 2048×2048 (здания). 4096 в ваниле не встречается.

### 1.4. `.lbox`
- Текстовый TSV, `version 1`, тот же синтаксис и тот же словарь типов боксов (`module`, `sight`, `exhaust`,
  `exhaustsmoke`, `exhaust_broken_module`, `crew_enter`, `shoot_target`, `land_wheel`, `man`, `cover`, `passblocker`).
  Лежат в `main\scripts\lboxes\models\vehicles\` → в Warfare `basis\scripts\lboxes\models\vehicles\`.

### 1.5. Анимации пехоты
- Клипы — тоже `.mld` в `animations\new\anim\`. SW: 368 файлов, Warfare: 264; 104 новых, 5 одноимённых отличаются
  (`sit_stay_rpg`, `st_run_m16`, `st_run_ptur`, `st_run_rpg`, `st_stay_rpg` — **не перезаписывать**).
- Ванильные клипы почти все «v1 без геометрии»; новые клипы SW в основном «v2 с геометрией» (87 шт.). В ваниле
  такой вариант встречается (3 файла v2 с геометрией), т.е. формат движку знаком, но массово не обкатан.

(разделы каталога, зависимостей, шорт-листа и пилотов — ниже, дописываются)

## 2. Оружие пехоты из SW: что установлено при переносе (W3, 2026-11-14)

Перенесены ПТРК «Метис» и миномёт 2Б14; ПКМ и СВДМ сделаны на ванильных моделях по числам SW. Что сделано —
[CHANGELOG](../CHANGELOG.md), запись 2026-11-14 · W3. Пометки: [файлы] — проверено по файлам; [не проверено] — в игре не запускалось.

**Поправка к §1.1** [файлы]: списки вариантов через `;` в таблицах анимаций в Warfare **есть** — ванильная
`animations_ptur.xml` (не изменённая модом) так задаёт `die`, `lazy`, `heal`. Таблицы `animations_metis.xml` и
`animations_mortar.xml` SW перенесены как есть.

**Таблицы анимаций** [файлы]: имена `animations_*.txt` в DLL не зашиты (в `logic.dll` только `animations.txt`,
`animations_combat.txt`, `frame_animations.txt`); путь берётся из колонки `animations` бойца или ствола. Новая таблица —
просто новый файл `scripts\species\animations_<имя>.xml`. Нужные клипы SW (`st_stay_ags`, `st_crouch_ags`, `st_crawl_ags`,
`lay_stay_kord`, `st_*_mortar*`, `st_run_ags`) в Warfare отсутствуют и скопированы в `animations\new\anim\`.

**Колонки `guns.xml`** [файлы]: в `logic.dll` из значений `shot_mode` есть только `stay` и `move`; `static` (SW, расчётное
оружие) и `deploy_time` движку неизвестны — при переносе ставить `stay` и отбрасывать колонку. `forced_vert_angle`
(`gun_mounts`) тоже неизвестен. Пустые числовые ячейки допустимы: у стволов техники `dispersion_angle` пуст.

**Точка вылета пули** [файлы]: бокс `sight01` типа `sight` в `.lbox` модели оружия (`scripts\lboxes\models\other\<модель>.lbox`).
Без него пуля вылетает из центра бойца (баг B-03, ванильный `m16lcu.lbox`). У `metis.lbox` то же крепление в руке
`attachment02`, что у `javelin.lbox`; у `podnos.lbox` крепления нет, только `sight01` на высоте ствола и `shoot_target`.

**Модели оружия** [файлы]: `ak`, `aksu`, `pk`, `rpk`, `svd`, `m4`, `m16lcu` в SW побайтно равны ванильным. Новые в SW:
`ak74m`, `ak74gp`, `rpk74`, `metis`, `podnos`, `rpoa` (РПО-А), `rpg`, `rpg29`, `sv94`, `ags17`, `dshk`, `ar_val_p` (`.mld`),
`new_spg9` (`.xmdl`). Модели АКС/АКМС нет ни в одной игре. Модели «Гостомеля» (`akm.model`, `pkm.model`, `svd_s.model`) —
формат `MODL`, Warfare их не читает. Материалов `.mats` у моделей оружия в Warfare нет.

**Пути текстур** [не проверено]: `metis.mld`, `podnos.mld` ссылаются на `c:\build_not_protected\russian_version_1.1.5.0\warf_ver\basis\textures\other\<имя>.dds`,
`82mm.mld` — на `c:\users\art-block\…\textures\weapon\ammo.tga`. Текстуры положены в `textures\other\` и `textures\weapon\`
в расчёте, что движок отрезает путь до `textures\` (§1.2). Если модели белые или розовые — патчить путь строкой той же длины.

**Эффекты** [файлы]: `.psyfx` — байткод Lua 5.0 (версия `0x50`) и в SW, и в Warfare; все классы эффектов SW (`TorusDomain`,
`Turbulence`, `ObjectRot`…) используются и ванильными эффектами, шейдеры `pts_*.fx` в Warfare есть. Текстуры частиц
подключаются по имени из `textures\effects\` без `.mats`. Масштаб эффекта через `:` (`_hit_minethrower_earth:0.66`)
Warfare понимает (так заданы ванильные снаряды 122/155 мм). **[игра, 2026-11-14]** Но эффекты миномёта SW
(`_shot_minethrower`, `_tracer_mine`, `_hit_minethrower_earth`) в Warfare дают графические артефакты дыма — загружаются,
но выглядят плохо. Они заменены ванильными (`shot_auto_big`, `tracer3`, `exp_basis_fr_*`) и удалены из мода;
эффекты SW без проверки в игре не переносить. Колонок `hit_building_*` в Warfare нет; материал воронки
`spots\blast_spot_earth_82mine` из SW не найден ни в одной игре — колонка оставлена пустой, как у всех ванильных снарядов.

**Урон советских патронов** [файлы]: в Warfare `ammo_762x39` — профиль `ap5`, `ammo_762x54` — `ap15`; в SW они бьют по
профилям `ammo_556` и `ammo_762x51`/`ammo_762x51s`. Для оружия игрока заведены `sw_ammo_762x54`, `sw_ammo_762x54s`
с профилями SW; у врага патроны прежние.

**Локаль оружия** [файлы]: `locale\guns.xml` содержит только «особое» оружие (пулемёты, снайперские винтовки,
гранатомёты, ПТРК, дробовик) — у автоматов строк нет. Без строки патрона в `locale\ammunition.xml` подсказка к его
значку пишет «Resources Not Found» (B-04).

**Счётчики строк** [файлы]: `ss:ExpandedRowCount` меньше фактического числа строк был в `ammunition.xml` (112 при 113)
и `locale\guns.xml` (37 при 40) — последние строки при этом в игре, судя по всему, читаются (дробовик работает);
при правке счётчик выставлен по факту.

**Значки и карточки SW другого размера** [файлы]: карточка отряда SW 174×71 (Warfare 170×110), значок боеприпаса
68×31 (Warfare 44×38). Без перерисовки их не брать.

## 3. Модели `.xmdl` (W3, 2026-11-14)

Перенесено в отдельный отчёт [R7](R7_model_formats.md): кто какой формат читает, устройство XMDL, редактор
«Lbox Editor» в «Переднем Крае» (читает `.mld` и `.xmdl`), варианты и план своего конвертера XMDL → MLD.
Коротко: без конвертера машины SW на `.xmdl` (Т-62М, Т-62М усиленный, Т-55 с мешками и др.) не переносятся.

## 4. Перенос техники SW: рецепт (W3, T-55, 2026-11-14)

Отработан на T-55А и T-55МВ; в игре не проверен. Пометки как в §2.

**Файлы машины** (`<v>` — новый sysname, `<m>` — имя модели в SW):

| Что | Откуда (SW) | Куда (мод) | Зачем |
|---|---|---|---|
| модель и `_burn` | `models\models\vehicles\<m>.mld`, `<m>_burn.mld` | `models\vehicles\<v>.mld`, `<v>_burn.mld` | `_burn` движок ищет по имени модели (`logic.dll`: `_burn.mld`) |
| `.lbox` | `main\scripts\lboxes\models\vehicles\<m>.lbox` | `scripts\lboxes\models\vehicles\<v>.lbox` | ищется по имени модели; у SW свои боксы под свою геометрию |
| `.lbox` для `_burn` | — (в SW нет) | копия ванильной заглушки `tank_t55_burn.lbox` (`name\ttype`) | как у ванили |
| анимации люков | `models\animations\vehicles\tank_t55_hatch_*.mld` | `animations\vehicles\sw_tank_t55_hatch_*.mld` | у SW свои (с геометрией), узлы те же (`cap03`); путь — колонка `hatch_animations` |
| текстуры | `textures\textures\vehicle\…` | `textures\vehicle\…` под теми же именами, если таких нет в ванили | модель SW ссылается на `w:\textures\vehicle\<имя>.dds`; `_bump` не нужны (в Warfare их нет) |
| карточка | `ui\pictures\tech_pic\pic_<m>.tga`, 174×71 | `textures\ui\pictures\tech_pic\<v>.tga`, **170×110** | ищется по sysname; переложена по центру, поле — цветом прозрачного фона исходника |
| картинки отсеков | — | `textures\ui\pictures\ots\<v>_{bash,ekipazh,engine,gun,shassi}{,_black,_red}.tga` (15 шт.) | ищутся **по sysname** (`game.dll`: `ui/pictures/ots/`, `_bash`, `_ekipazh`, `_shassi`); взяты ванильные `tank_t55_*` |

`.mats` моделям SW не нужен (в SW их нет, R3 §1.2).

**Строки таблиц** [файлы]:

- `tanks.xml` — по строке Warfare, а не SW: эффекты SW (`_exhaust_tank`, `_dust_tank_medium`, `_destruction_tank_*`)
  в Warfare отсутствуют. Из SW брать числа и `exhaust_points` (у моделей SW T-55 только `korpus.exhaustsmoke01`).
  Экипаж игрока — `us_tank_crew_01`: у `ar_tank_crew_01` бойцы-талибы, голоса `ar_tank_crew` и национальность
  `royal_family`, а она, по памятке §12, может мешать покупке в магазине США. Колонку `category` (`ar.tank`/`usa.tank`)
  движок не читает: строки `category` нет ни в одной DLL Warfare.
- Класс в боевой группе — колонка `unit_set` (R6 §4.29); у танков `tank`, лимит — `unit_class_counts` в `spawns.xml`.
- Модули SW `t55_*` чуть крепче ванильных одноимённых (борта 100 против 77 и т. д.) — перенесены под новыми именами
  `sw_t55a_*`; `t55_arm_*` (динамическая защита) — как `sw_t55mv_*`. Типы брони `reactive_armor`, `reactive_armor2`
  в Warfare есть.
- Ванильная пушка T-55 `gun_d10t2c` принимает только `shell_100ap` и `shell_100hc`, хотя в танке лежат
  `shell_100frag_he:18`; в SW она принимает и осколочно-фугасные. Для T-55А/МВ — ствол `sw_gun_d10t2c`.
- Зенитный пулемёт T-55 в Warfare — СГМТ 7,62 (`mg_sgmt`), в SW — ДШКМ 12,7 (`mg_dshkm`, в Warfare строки нет).
  Ствол `sw_mg_dshkm` — копия ванильного НСВТ `mg_nsvt_utes` с темпом SW (0,07): таблица периодов `mg_dshkm` в SW
  совпадает с `mg_nsvt_utes`, эффекты и звук ванильные.
- Колонки строк SW, которых нет в Warfare (`hover_image_player`, `status_pic`, `sort_priority`, `call_crew`), не переносятся (§1.1).

**Не проверено** (в игре не запускалось): вид моделей SW и их текстур с путями `w:\textures\…`; анимации люков SW;
работа ДШКМ и осколочно-фугасных у T-55А/МВ; покупка машин с новыми картинками отсеков.

**«Хайлакс» (W3, 2026-11-15)** — тот же рецепт для «Тойот» SW `car_toyota_track`, `_gun`, `_40mm`, `_guntruck` [файлы]:

- Строки SW и Warfare совпадают по числам, вооружению, десанту, колёсам и точкам выхлопа; отличаются цены, экипаж, эффекты
  и анимации люков. Новые строки `sw_car_toyota_*` — копии ванильных с моделью SW и экипажем `us_btr_crew_01`;
  модули `toyota_*` и крепления — ванильные (в SW у модулей только богаче эффекты повреждений).
- `.lbox` SW содержат все ванильные боксы плюс `korpus.crew_enter01`. Шарниры совпадают, кроме РСЗО `toyota_type63_*`
  (в SW поворот −180…180 и наклон −20…75 против −90…90 и 20…55) — оставлены ванильные.
- Анимации откидного борта `car_toyota_track_open/close` в SW и Warfare побайтно равны — ссылки ванильные. Анимации
  люков у пулемётной и гранатомётной — свои у SW (`car_toyota_hatch_*`, перенесены как `sw_car_toyota_hatch_*`);
  ванильные строки берут люки «Хамви».
- `_burn`-модели SW ссылаются на свои `*_burn.dds` — их тоже нужно переносить.
- Текстуры SW 2048×2048 DXT1 (`new_car_toyota_hilux`, `new_guntrack_01`, `new_guntrack_mlrs` и их `_burn`) уменьшены
  до 1024×1024 отбрасыванием верхнего мип-уровня (приём — памятка §9, «Текстуры `.dds`»). `ref_maps\desert.dds`
  есть в Warfare — берётся ванильная. Пулемётная «Тойота» SW использует `t55_body.dds` и `tank_t62_turret.dds`.
- Картинки отсеков ванильных «Тойот» есть для всех четырёх (у транспорта без `gun`) — скопированы под `sw_car_toyota_*`.
- **Обмен моделей (решение пользователя, 2026-11-15).** Пулемёт на модели SW — ДШК с танковыми текстурами, на ванильной —
  M2 (текстура `tank_abrams`). Чтобы у игрока был M2, а у противника ДШК, модели поменяли местами: «Хайлакс» игрока
  (`sw_car_toyota_*`) теперь на ванильных моделях `car_toyota_*.mld`, «Такома» противника (`car_toyota_*` для транспорта,
  КП, АГ и РСЗО) — на моделях SW `sw_car_toyota_*.mld`. Обменяны только колонки `mesh` и `hatch_animations` в `cars.xml`,
  файлы моделей не переименовывались; имена `sw_*` у юнитов и файлов остались прежними (`sw_` у юнита «Хайлакса» теперь
  значит лишь «добавлен потоком W3»). Карточки у обеих сторон ванильные (решение пользователя). «Такома» с КП стреляет как
  ДШК: установка `sw_toyota_machine_gun` (ствол `sw_mg_dshkm`, шарниры ванильные) и патроны `ammo_127`. «Тойоты» без пары
  в SW (`car_toyota_stinger`, `_dzhigit`, `_detpak`, `_shahid`) остались на ванильном кузове и с названием «Такома».
  Почему уже расставленные машины не ломаются — памятка §11 («Модель юнита и миссии»).
