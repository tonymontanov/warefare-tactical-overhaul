# Отряд «Следопыты» (`us_pathfinders`)

Дата: 2026-07-20  
База: модели `us_tank_crew_02/03` (отобранные из импорта SW).  
Копии: `Warefare Tactical Overhaul\basis` и `Warfare\basis`.

---

## Состав

| ID | Меш | Оружие | Голос |
|----|-----|--------|-------|
| `us_pathfinders_01` | `us_tank_crew_02` | M16+ЛЦУ, M9, осколочные и дымовые | `us_pathfinders` |
| `us_pathfinders_02` | `us_tank_crew_03` | то же | `us_pathfinders` |
| `us_pathfinders_03` | `us_tank_crew_02` | то же | `us_pathfinders` |

Озвучка: `sounds\voices\us_pathfinders\` (62 WAV), запись в `voices.xml`. Смерть — общий пакет `voices/death`.

Оружие: `inf_m16lcu inf_hg inf_sg`  
Боезапас: `ammo_556:240 ammo_556_s:120 inf_hg:6 light_sg:3`

---

## Характеристики бойцов

| Параметр | Значение | Ориентир |
|----------|----------|----------|
| health | `health_us` | как у морпехов |
| vision_radius | 120 | как у снайперов |
| detection stay/move/shoot | 20 / 50 / 120 | маскировка снайперов |

---

## Отряд

| Поле | Значение |
|------|----------|
| ID | `us_pathfinders` |
| Состав | 3 бойца |
| specialty | `bomber` (вызов авиации) |
| driving | `vehicle` |
| icon | `UnitTypeIcon\us_pathfinders` |
| портрет | `tech_pic\us_pathfinders.tga` |
| cost | 280 |
| UI name | Следопыты |

---

## Магазин

`reserves.lua` → `mission_camp`:

```lua
addSquad("us_pathfinders", 1)
```
