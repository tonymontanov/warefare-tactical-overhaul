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
