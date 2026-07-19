# Импорт US tank crew (`us_tank_crew_*` / `us_crew_*`) из Syrian Warfare

Дата: 2026-07-19  
Импорт моделей/текстур/озвучки танкового экипажа из SW; оружие — уже существующий в Warfare `inf_m4`.

Копии: `Warefare Tactical Overhaul\basis` и `Warfare\basis`.  
Источник: `D:\Games\Pacs from Syrian Warefare`.

---

## Важно: совпадение с оригиналом Warfare

Меши `us_tank_crew_01..04.mld` и текстура `us_tank_crew.dds` из SW **байт-в-байт совпадают** с файлами оригинального Warfare (проверено по MD5).

В Warfare эти бойцы уже были как экипажи техники:

- люди `us_crew_01..04` (M4)
- отряды `us_tank_crew_01`, `us_btr_crew_01`, `us_heli_crew_01`

Чтобы не ломать ванильные экипажи, для мода заведены **новые** ID.

---

## Что добавлено в мод

### Бойцы (`humans.xml`)

| ID | Меш | Оружие | Голос |
|----|-----|--------|-------|
| `us_sw_crew_02` | `us_tank_crew_02` | `inf_m4 inf_hg inf_sg` | `voices_enemies` |
| `us_sw_crew_03` | `us_tank_crew_03` | то же | `voices_enemies` |

Меши `us_tank_crew_01` и `us_tank_crew_04` отсеяны в тесте (лишние силуэты).

Анимация: `scripts/species/animations_asrifle.txt` (как в SW).  
Отдельных новых animation-клипов в SW нет.

### Отряды (`squads.xml`)

| ID | Состав | Цена | Название в UI |
|----|--------|------|----------------|
| `us_sw_crew` | `us_sw_crew_02`, `us_sw_crew_03` | 250 | Экипаж США (шлем и маска) |

`nationality=usa`, иконка `UnitTypeIcon\tank_crew`.

Одиночные `us_sw_crew_solo_*` убраны — оставлен один сквад только из моделей экипажа.

### Озвучка

- Папка WAV: `sounds\voices\enemy\` (из SW)
- Запись `voices_enemies` в `voices.xml` (боевые 3D-реплики: sighted / shooting / under_attack / die)

В SW у `us_crew_*` как раз `voices_enemies`.  
Полного command-пакета (ack_move и т.п.) у этой озвучки нет — в отличие от ванильного `us_tank_crew`.

### Ассеты

- `animations\new\skin\us_tank_crew_0{1..4}.mld` (+ `_lod1`)
- `textures\people\us_tank_crew.dds`
- `materials\skin\us_tank_crew_*.mats` (материал `us_tank_crew_01` → `people/us_tank_crew`)
- `tech_pic\us_sw_crew*.tga` (копии `us_tank_crew_01.tga`)

Путь текстуры в `.mld` уже относительный (`people\us_tank_crew.tga`) — патч не требовался.

### Магазин 2-й миссии

В `reserves.lua` → `mission_camp`:

```lua
addSquad("us_sw_crew", 1)
```

---

## Тест

1. Запуск `D:\Games\Warfare`, миссия «Клад»
2. В магазине: «Экипаж США (SW)» и четыре одиночных танкиста
3. Проверить модель, M4, боевые реплики при огне/контакте

---

## Заметки

- Если нужны приказы на английском как у ванильного экипажа — можно сменить голос на `us_tank_crew` (не трогая SW-пакет).
- Ванильные `us_crew_*` / `us_tank_crew_01` не изменялись.
